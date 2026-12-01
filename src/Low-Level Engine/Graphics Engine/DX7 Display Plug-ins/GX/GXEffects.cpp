// GX effects (include/gx/GX.h GXEFFECT): what GX draws besides Direct3D 7's picture. Per-pixel lighting is the
// fixed-function shader's (GXDevice.cpp). This file has the scene (GXInternal.h): the 3D view of a frame, drawn with
// each pixel's view-space depth and normal besides the picture, multisampled with antialiasing. When the scene ends
// the target is darkened by the sun shadows (a shadow map of the lit draws, from the scene's directional light) and
// the ambient occlusion (the ground around what stands on it).
//
// The approach follows Empire Earth Re-Vision's Direct3D 11 renderer (MIT licence, Copyright (c) Muatasim2272). A
// draw tells what it is by its state: lit, it is a unit, a building or a tree; unlit, the ground or water. The game
// gives the ground and its objects different projections into one view space, so positions come from a target of
// view-space depths, not from the Z buffer. The game's sun is its slanted directional light.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "platform/PlatTime.h"

#include "GXInternal.h"

// ---- the switches

static GXEffects sEffects;

const GXEffects& GXGetEffects()
{
    return sEffects;
}

bool GXEffectSupported(unsigned long inEffect)
{
    return inEffect >= GXEFFECT_ANTIALIAS && inEffect <= GXEFFECT_RECEIVER;
}

GXRESULT GXSetEffect(unsigned long inEffect, unsigned long inValue)
{
    GX_GUARD;
    if (!GXEffectSupported(inEffect))
        return GXERR_INVALIDPARAMS;
    if (inEffect == GXEFFECT_LIGHTSOURCE) {   // (the next draws': the scene goes on)
        sEffects.mLightSource = inValue != 0;
        return GX_OK;
    }
    GXFlushParts();   // (the parts waiting are drawn with the effects as they were)
    if (inEffect == GXEFFECT_SHADE) {   // (what is drawn is darkened and lit now: the scene goes on)
        GXSceneShade(inValue);
        return GX_OK;
    }
    if (inEffect == GXEFFECT_RECEIVER) {   // (the next draws')
        sEffects.mReceiver = inValue != 0;
        return GX_OK;
    }
    if (inEffect == GXEFFECT_TEXTUREFILTER) {   // (the next draws' too)
        sEffects.mTextureFilter = inValue != 0;
        GXLog("GX: effect %lu is %lu", inEffect, inValue);
        return GX_OK;
    }
    GXEffects theEffects = sEffects;
    switch (inEffect) {
    case GXEFFECT_ANTIALIAS: theEffects.mAntiAlias = std::min<unsigned long>(inValue, GXAA_MSAA4); break;
    case GXEFFECT_AMBIENTOCCLUSION: theEffects.mAmbientOcclusion = inValue != 0; break;
    case GXEFFECT_PIXELLIGHTING: theEffects.mPixelLighting = inValue != 0; break;
    case GXEFFECT_SUNSHADOWS: theEffects.mSunShadows = inValue != 0; break;
    case GXEFFECT_FIRELIGHT: theEffects.mFireLight = inValue != 0; break;
    }
    if (theEffects.mAntiAlias == sEffects.mAntiAlias && theEffects.mAmbientOcclusion == sEffects.mAmbientOcclusion &&
        theEffects.mPixelLighting == sEffects.mPixelLighting && theEffects.mSunShadows == sEffects.mSunShadows &&
        theEffects.mFireLight == sEffects.mFireLight)
        return GX_OK;
    GXSceneEnd();   // the open scene was drawn the other way
    sEffects = theEffects;
    GXLog("GX: effect %lu is %lu", inEffect, inValue);
    return GX_OK;
}

// ---- shaders

// the vertex stage of the passes that cover the whole target: one triangle
static const char* const kWholeTargetShader = R"WGSL(
@vertex fn vertex_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
    let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
    return vec4f(p * vec2f(2.0, -2.0) + vec2f(-1.0, 1.0), 0.0, 1.0);
}
)WGSL";

// A multisampled scene starts as the target and its Z buffer: the HUD's areas, the sky, the Z the frame was
// cleared to
static const char* const kCopyInShader = R"WGSL(
@group(0) @binding(0) var picture: texture_2d<f32>;
@group(0) @binding(1) var z: texture_depth_2d;
struct Out {
    @location(0) picture: vec4f, @location(1) depth: f32, @location(2) normal: vec4f, @builtin(frag_depth) z: f32,
};
@fragment fn fragment_main(@builtin(position) p: vec4f) -> Out {
    let ip = vec2i(p.xy);
    return Out(textureLoad(picture, ip, 0), 0.0, vec4f(0.0), textureLoad(z, ip, 0));
}
)WGSL";

// and gives its Z back when it ends (the picture is resolved): a scene that begins again in the same frame, after a
// 2D draw broke the 3D view, starts from it, so what it draws still hides behind what was drawn before
static const char* const kCopyOutShader = R"WGSL(
@group(0) @binding(0) var z: texture_depth_multisampled_2d;
@fragment fn fragment_main(@builtin(position) p: vec4f) -> @builtin(frag_depth) f32 {
    return textureLoad(z, vec2i(p.xy), 0);
}
)WGSL";

// FXAA (Timothy Lottes's, in its short form): the pixels the scene drew, each blurred along the edge that the
// brightness around it shows. The picture is a copy of the target, which the pass draws again
static const char* const kSmoothShader = R"WGSL(
@group(0) @binding(0) var picture: texture_2d<f32>;
@group(0) @binding(1) var blend: sampler;
@group(0) @binding(2) var depths: texture_2d<f32>;

const kLongestBlur = 8.0;   // pixels along an edge

fn color(p: vec2f) -> vec3f {
    return textureSampleLevel(picture, blend, p / vec2f(textureDimensions(picture)), 0.0).rgb;
}
fn brightness(c: vec3f) -> f32 {
    return dot(c, vec3f(0.299, 0.587, 0.114));
}

@fragment fn fragment_main(@builtin(position) p: vec4f) -> @location(0) vec4f {
    let here = textureLoad(picture, vec2i(p.xy), 0);
    if (textureLoad(depths, vec2i(p.xy), 0).x <= 0.0) { return here; }   // not the scene's
    let nw = brightness(color(p.xy + vec2f(-1.0, -1.0)));
    let ne = brightness(color(p.xy + vec2f(1.0, -1.0)));
    let sw = brightness(color(p.xy + vec2f(-1.0, 1.0)));
    let se = brightness(color(p.xy + vec2f(1.0, 1.0)));
    let middle = brightness(here.rgb);
    let darkest = min(middle, min(min(nw, ne), min(sw, se)));
    let brightest = max(middle, max(max(nw, ne), max(sw, se)));

    // along the edge: across the way the brightness changes, longer the straighter the edge runs
    let across = vec2f((sw + se) - (nw + ne), (nw + sw) - (ne + se));
    let least = max((nw + ne + sw + se) * 0.03125, 0.0078125);
    let along = clamp(across / (min(abs(across.x), abs(across.y)) + least), vec2f(-kLongestBlur), vec2f(kLongestBlur));

    // two colours near the pixel, and four with two further out: unless those reach past the edge's own colours
    let near = 0.5 * (color(p.xy - along / 6.0) + color(p.xy + along / 6.0));
    let far = 0.5 * near + 0.25 * (color(p.xy - along * 0.5) + color(p.xy + along * 0.5));
    let farBrightness = brightness(far);
    if (farBrightness < darkest || farBrightness > brightest) { return vec4f(near, here.a); }
    return vec4f(far, here.a);
}
)WGSL";

// The casters into the shadow map: depth only, their cut-out texels left out
static const char* const kCasterShader = R"WGSL(
struct Caster {
    toShadowMap: mat4x4f,   // the caster's vertices -> the shadow map
    cutOut: vec4f,          // texels at or below this alpha are left out; cut out at all
};
@group(0) @binding(0) var<uniform> u: Caster;
@group(0) @binding(1) var tex: texture_2d<f32>;
@group(0) @binding(2) var smp: sampler;
struct VOut { @builtin(position) pos: vec4f, @location(0) uv: vec2f };
@vertex fn vertex_main(@location(0) pos: vec3f, @location(1) uv: vec2f) -> VOut {
    return VOut(u.toShadowMap * vec4f(pos, 1.0), uv);
}
// a model's part (GXDevice::DrawPart): its vertices in the parts' pool, 9 words each, and its instance, whose
// transform is its world one (the uniform's then takes world space to the shadow map: the view's and the map's)
struct Part { world: mat4x4f, diffuse: vec4f, ambient: vec4f, frames: vec4u };
@group(1) @binding(0) var<storage, read> partVertices: array<u32>;
@group(1) @binding(1) var<storage, read> parts: array<Part>;
fn partWord(at: u32) -> f32 { return bitcast<f32>(partVertices[at]); }
@vertex fn vertex_part(@builtin(vertex_index) index: u32, @builtin(instance_index) instance: u32) -> VOut {
    let p = parts[instance];
    let a = (p.frames.x + index) * 9u;
    let b = (p.frames.y + index) * 9u;
    let pos = mix(vec3f(partWord(a), partWord(a + 1u), partWord(a + 2u)),
                  vec3f(partWord(b), partWord(b + 1u), partWord(b + 2u)), bitcast<f32>(p.frames.z));
    return VOut(u.toShadowMap * (p.world * vec4f(pos, 1.0)), vec2f(partWord(a + 7u), partWord(a + 8u)));
}
@fragment fn fragment_main(i: VOut) {
    if (u.cutOut.y > 0.0 && textureSampleLevel(tex, smp, i.uv, 0.0).a <= u.cutOut.x) { discard; }
}
)WGSL";

// The ambient occlusion of the ground, and the pass that darkens the target by it and by the sun's shadows. SCENE is
// the type of the scene's depth and normal: multisampled or not (the first sample is read)
static const char* const kDarkenShader = R"WGSL(
struct Scene {
    toShadowMap: mat4x4f,   // view space -> the shadow map
    projection: vec4f,      // the 3D view's projection: _11 _22 _31 _32
    viewport: vec4f,        // and its viewport: x, y, width, height
    sun: vec4f,             // towards the sun in view space; the shadows' strength
    shadow: vec4f,          // the map's texel (uv); the normal offset; the depth bias; shadows on
    occlusion: vec4f,       // occlusion on; its strength; its radius; the receivers only (GXSHADE_RECEIVERS)
};
@group(0) @binding(0) var<uniform> u: Scene;
@group(0) @binding(1) var depths: SCENE;
@group(0) @binding(2) var normals: SCENE;
@group(0) @binding(3) var shadowMap: texture_depth_2d;
@group(0) @binding(4) var shadowCompare: sampler_comparison;
@group(0) @binding(5) var occlusionMap: texture_2d<f32>;

// what the scene drew at a pixel: its view-space depth (0: nothing) and normal, whether a lit draw (an object: a
// unit, a building, a tree) or an unlit one (the ground) drew it, and how much of the pixel a receiver's draw is
// (the water: its alpha; 0 for anything else)
struct Drawn { z: f32, normal: vec3f, object: bool, ground: bool, receiver: f32 };
fn drawn(ip: vec2i) -> Drawn {
    let z = textureLoad(depths, ip, 0).x;
    let n = textureLoad(normals, ip, 0);
    return Drawn(z, normalize(n.xyz * 2.0 - vec3f(1.0)), z > 0.0 && n.w >= 0.75, z > 0.0 && n.w < 0.75,
                 select(0.0, clamp(n.w / 0.49, 0.0, 1.0), z > 0.0 && n.w < 0.495));
}

// the view-space position of a pixel centre at depth z
fn view_position(p: vec2f, z: f32) -> vec3f {
    let n = vec2f((p.x - u.viewport.x) / u.viewport.z * 2.0 - 1.0, 1.0 - (p.y - u.viewport.y) / u.viewport.w * 2.0);
    return vec3f((n.x - u.projection.z) * z / u.projection.x, (n.y - u.projection.w) * z / u.projection.y, z);
}

// the pixel of a view-space point
fn pixel_of(q: vec3f) -> vec2f {
    let n = vec2f(q.x * u.projection.x / q.z + u.projection.z, q.y * u.projection.y / q.z + u.projection.w);
    return vec2f(u.viewport.x + (n.x + 1.0) * 0.5 * u.viewport.z, u.viewport.y + (1.0 - n.y) * 0.5 * u.viewport.w);
}

// How much the objects around a ground pixel hide it (the ground's own bumps are in its lighting): 12 points on a
// spiral around it, lifted along its normal, each hidden when an object is drawn in front of it. The spiral turns
// with the pixel's place in a 4x4 pattern, which the darkening pass averages away
@fragment fn occlusion_main(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let ip = vec2i(pos.xy);
    let here = drawn(ip);
    if (!here.ground) { return vec4f(0.0); }
    let P = view_position(pos.xy, here.z);
    let N = here.normal;
    var up = vec3f(0.0, 1.0, 0.0);
    if (abs(N.y) >= 0.9) { up = vec3f(1.0, 0.0, 0.0); }
    let T = normalize(cross(N, up));
    let B = cross(N, T);
    var bayer = array<f32, 16>(0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    let turn = (bayer[u32(ip.x & 3) + u32(ip.y & 3) * 4u] + 0.5) * (6.2831853 / 16.0);
    let size = vec2i(textureDimensions(depths));
    var hidden = 0.0;
    for (var s = 0; s < 12; s = s + 1) {
        let angle = turn + f32(s) * 2.3999632;   // the golden angle
        let reach = u.occlusion.z * (0.25 + 0.75 * (f32(s) + 0.5) / 12.0);
        let q = P + (T * cos(angle) + B * sin(angle)) * reach + N * (reach * 0.5);
        if (q.z <= 0.1) { continue; }
        let sp = vec2i(pixel_of(q));
        if (any(sp < vec2i(0)) || any(sp >= size)) { continue; }
        let there = drawn(sp);
        if (there.object && there.z < q.z - 0.05) {
            // less the farther in front of the pixel the object is, and fading in over the first third of a unit
            hidden = hidden + clamp(u.occlusion.z / max(here.z - there.z, 1e-3), 0.0, 1.0) *
                              clamp((q.z - there.z) * 3.0, 0.0, 1.0);
        }
    }
    return vec4f(clamp(hidden * (1.6 / 12.0), 0.0, 1.0));
}

// how much of the sun's light reaches a view-space point with normal N: 1, down to 1 less the shadows' strength
// behind a caster (16 compared taps: soft edges). A surface turned away from the sun is dark by its lighting already
fn sunlight(P: vec3f, N: vec3f) -> f32 {
    let facing = dot(N, u.sun.xyz);
    let weight = clamp(facing * 4.0, 0.0, 1.0);
    if (weight <= 0.0) { return 1.0; }
    let L = u.toShadowMap * vec4f(P + N * (u.shadow.y * (1.5 - facing)), 1.0);
    let uv = vec2f(L.x * 0.5 + 0.5, 0.5 - L.y * 0.5);
    if (any(uv <= vec2f(0.0)) || any(uv >= vec2f(1.0))) { return 1.0; }
    let z = min(L.z - u.shadow.z, 1.0);
    var lit = 0.0;
    for (var j = 0; j < 4; j = j + 1) {
        for (var i = 0; i < 4; i = i + 1) {
            lit = lit + textureSampleCompareLevel(shadowMap, shadowCompare,
                                                  uv + (vec2f(f32(i), f32(j)) - 1.5) * u.shadow.x, z);
        }
    }
    return 1.0 - u.sun.w * (1.0 - lit / 16.0) * weight;
}

// the occlusion of a ground pixel: the mean of the 4x4 block around it (the spiral's pattern), over the ground at
// about its depth only, so that it does not bleed across edges
fn occlusion(ip: vec2i, z: f32) -> f32 {
    let size = vec2i(textureDimensions(depths));
    var sum = 0.0;
    var count = 0.0;
    for (var y = -2; y < 2; y = y + 1) {
        for (var x = -2; x < 2; x = x + 1) {
            let p = clamp(ip + vec2i(x, y), vec2i(0), size - vec2i(1));
            let there = drawn(p);
            if (there.ground && abs(there.z - z) < z * 0.03) {
                sum = sum + textureLoad(occlusionMap, p, 0).x;
                count = count + 1.0;
            }
        }
    }
    return sum / max(count, 1.0);
}

// what a pixel of the 3D view keeps of its colour (multiplied into the target)
@fragment fn darken_main(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let ip = vec2i(pos.xy);
    let here = drawn(ip);
    if (here.z <= 0.0) { discard; }
    var keep = 1.0;
    if (u.shadow.w > 0.0) { keep = sunlight(view_position(pos.xy, here.z), here.normal); }
    if (u.occlusion.w > 0.0) {
        // the receivers only, each by how much of its pixel it is: what shows through it was darkened as the world
        if (here.receiver <= 0.0) { discard; }
        keep = mix(1.0, keep, here.receiver);
        return vec4f(keep, keep, keep, 1.0);
    }
    if (u.occlusion.x > 0.0 && here.ground) { keep = keep * (1.0 - u.occlusion.y * occlusion(ip, here.z)); }
    return vec4f(keep, keep, keep, 1.0);
}
)WGSL";

// The scene's lights, added to its picture: each is something the scene drew added to the picture (a fire, a
// blast, a beam), a point with the size and the colour of what was drawn, or a line along what was drawn long and
// thin (a beam from a unit to its target lights what it passes near, not a circle around its middle). What was
// drawn near one another is one light with the light of all of it (a fire's flames, a unit's sparks: none is left
// out when they are many), and a light's brightness follows what is drawn over a few frames (a flame's pictures are
// not equally bright). A pixel gains its own colour times the lights' that reach it, so that the ground and the
// models keep their colours and nothing is lit that was not drawn
static const char* const kLightenShader = R"WGSL(
struct Light {
    place: vec4f,    // where it is in view space; its size (what was drawn reaches this far from there)
    color: vec4f,    // its colour; how far it lights
    along: vec4f,    // a line's half: it is from the place less this to the place and this (a point's: 0)
};
struct Lights {
    projection: vec4f,   // the 3D view's projection: _11 _22 _31 _32
    viewport: vec4f,     // and its viewport: x, y, width, height
    count: vec4f,        // how many lights
    lights: array<Light, 32>,
};
@group(0) @binding(0) var<uniform> u: Lights;
@group(0) @binding(1) var depths: SCENE;
@group(0) @binding(2) var normals: SCENE;

@fragment fn lighten_main(@builtin(position) pos: vec4f) -> @location(0) vec4f {
    let ip = vec2i(pos.xy);
    let z = textureLoad(depths, ip, 0).x;
    if (z <= 0.0) { discard; }
    let N = normalize(textureLoad(normals, ip, 0).xyz * 2.0 - vec3f(1.0));
    let n = vec2f((pos.x - u.viewport.x) / u.viewport.z * 2.0 - 1.0, 1.0 - (pos.y - u.viewport.y) / u.viewport.w * 2.0);
    let P = vec3f((n.x - u.projection.z) * z / u.projection.x, (n.y - u.projection.w) * z / u.projection.y, z);
    var light = vec3f(0.0);
    let count = i32(u.count.x);
    for (var i = 0; i < count; i = i + 1) {
        let along = u.lights[i].along.xyz;
        let part = clamp(dot(P - u.lights[i].place.xyz, along) / max(dot(along, along), 1e-6), -1.0, 1.0);
        let to = u.lights[i].place.xyz + along * part - P;   // (to the nearest of the light)
        let far = dot(to, to);
        let reach = u.lights[i].color.w * u.lights[i].color.w;
        if (far >= reach) { continue; }
        // the whole of it at the fire, a fifth of it two sizes away, none where it ends; a surface turned away
        // from it keeps a third (what it is drawn on is lit too)
        let size = u.lights[i].place.w * u.lights[i].place.w;
        let fade = 1.0 - far / reach;
        let facing = clamp((dot(N, to) * inverseSqrt(max(far, 1e-6)) + 0.5) / 1.5, 0.0, 1.0);
        light = light + u.lights[i].color.rgb * (size / (far + size) * fade * fade * facing);
    }
    return vec4f(light, 0.0);
}
)WGSL";

struct GXCasterUniform {
    float mToShadowMap[16];
    float mCutOut[4];
};

struct GXDarkenUniform {
    float mToShadowMap[16];
    float mProjection[4], mViewport[4], mSun[4], mShadow[4], mOcclusion[4];
};

struct GXLight {
    float mPlace[4], mColor[4], mAlong[4];
};

static const size_t kMaxLights = 32;                 // (kLightenShader's array)

struct GXLightenUniform {
    float mProjection[4], mViewport[4], mCount[4];
    GXLight mLights[kMaxLights];
};

// ---- the scene

static const float kLightStrength = 4.0f;            // a light's colour: what was drawn's mean colour times this
static const float kLightReach = 6.0f;               // how far a light lights, in sizes of what was drawn
static const float kLongLight = 3.0f;                // what was drawn is a line when this many times longer than wide
static const float kLightMerge = 0.5f;               // lights are one when nearer than their sizes times this
static const size_t kMostGathered = 128;             // the lights gathered at once: more are merged from farther
static const size_t kMaxLineLights = 8;              // the lines among a pass's lights (the brightest)
static const float kLightRise = 0.03f;               // seconds in which a light follows what is drawn: brighter,
static const float kLightFall = 0.3f;                // dimmer,
static const float kLightResize = 0.1f;              // and of another size
static const unsigned long long kLightKept = 500;    // milliseconds a light not drawn is remembered
static const unsigned long kShadowMapSize = 4096;
static const float kShadowStrength = 0.5f;           // how much of its light a shadowed pixel loses
static const float kLowestSun = 0.5235988f;          // 30 degrees: a lower sun would stretch every shadow
static const float kShadowCasterReach = 40.0f;       // how far towards the sun of what is seen a caster may stand
static const float kShadowDistance = 70.0f;          // what is farther from the camera has no shadows (NotePoint)
static const float kShadowSizeStep = 4.0f;           // the shadow map's sides go in steps of this many units
static const float kShadowSlopeBias = 2.5f;          // the casters' depth pushed back by their slope (CreatePipeline)
static const float kShadowNormalOffset = 3.0f;       // a receiver's point moved out along its normal, in map texels
static const float kSunGlide = 0.25f;                // the time constant in which the shadows' sun follows the game's
static const float kDuskLow = 2.0f;                  // degrees of the sun over the horizon: no shadows below,
static const float kDuskHigh = 12.0f;                // all of them above (SunShare)
static const float kDuskSeconds = 1.5f;              // the share's whole way from none to all
static const float kDuskTurn = 0.94f;                // a light turned by more than 20 degrees at once is another light
static const float kOcclusionStrength = 0.6f;
static const float kOcclusionRadius = 1.0f;          // in world units (a citizen is about 1 tall)
static const size_t kMaxShadowPoints = 262144;
// the shadows and the occlusion are the 3D view's: a scene whose viewport is less than this part of its target is
// something else drawn in perspective (a portrait, a preview)
static const unsigned long kSmallestViewPart = 5;

// a draw whose vertices go into the shadow map
struct GXCaster {
    size_t mVertexOffset;      // bytes into GXScene::mCasterVertices
    unsigned long mVertexCount;
    size_t mIndexOffset;       // elements into GXScene::mCasterIndices
    unsigned long mIndexCount;
    float mWorldView[16];
    GXSurface* mCutOut;        // held (a reference) until the scene ends
    float mCutOutAlpha;
};

// a model's part whose triangles go into the shadow map (GXSceneNotePart)
struct GXPartCaster {
    GXPartInstance mInstance;
    unsigned long mView;           // its view: GXScene::mPartViews' (16 floats each)
    unsigned long mIndexOffset;    // bytes into GXCore::mPartIndices
    unsigned long mIndexCount;
    GXSurface* mCutOut;            // (GXScene::mPartCutOuts holds it)
    float mCutOutAlpha;
};

// Lights being gathered into one, in the world: sums over what was drawn, each weighed by its light (its colour
// times its size's square)
struct GXGlow {
    double mWeight;        // the weights
    double mPlace[3];      // the places, weighed
    double mSpread;        // the squares of each one's distance from the world's origin and of its size, weighed
    double mPower[3];      // the colours times the sizes' squares
    float mAt[3];          // where they are and their size, from the sums (GlowPlace: kept by Gather, which
    float mSize;           // compares each light that comes with all of those gathered)
};

// A light a scene had: what the next scene's light at its place starts from
struct GXLitBefore {
    float mPlace[3];
    float mPower[3];       // its colour times its size's square
    float mSize;
    unsigned long long mSeen;   // PlatTimeMilliseconds64
};

struct GXScene {
    // shared objects (Start)
    bool mStarted = false;
    WGPUBindGroupLayout mCopyInLayout = NULL, mCopyOutLayout = NULL, mDarkenLayout[2] = {NULL, NULL};
    WGPUBindGroupLayout mSmoothLayout = NULL, mLightenLayout[2] = {NULL, NULL};
    WGPURenderPipeline mCopyInPipeline = NULL, mCopyOutPipeline = NULL, mCasterPipeline = NULL;
    WGPURenderPipeline mPartCasterPipeline = NULL;   // (the models' parts: vertex_part)
    WGPURenderPipeline mSmoothPipeline = NULL, mLightenPipeline[2] = {NULL, NULL};   // [multisampled]
    WGPURenderPipeline mOcclusionPipeline[2] = {NULL, NULL}, mDarkenPipeline[2] = {NULL, NULL};   // [multisampled]
    WGPUSampler mShadowCompare = NULL, mBlend = NULL;
    WGPUTexture mShadowMap = NULL, mNoOcclusion = NULL;   // (1x1: bound in the pass that draws the occlusion map)
    WGPUTextureView mShadowMapView = NULL, mNoOcclusionView = NULL;

    // the textures of a target (Resources): made for its size and the sample count
    GXSurfaceData* mOwner = NULL;
    GXSurfaceData* mOwnerZ = NULL;
    unsigned long mWidth = 0, mHeight = 0, mSamples = 0;
    WGPUTexture mPicture = NULL, mZ = NULL;               // multisampled only: the target and its Z buffer
    WGPUTexture mDepth = NULL, mNormal = NULL, mOcclusion = NULL;
    WGPUTexture mCopy = NULL;                             // FXAA only (made when it first runs): the target, copied
    WGPUTextureView mPictureView = NULL, mZView = NULL, mDepthView = NULL, mNormalView = NULL, mOcclusionView = NULL;
    WGPUTextureView mCopyView = NULL;
    WGPUBindGroup mCopyInGroup = NULL, mCopyOutGroup = NULL, mOcclusionGroup = NULL, mDarkenGroup = NULL;
    WGPUBindGroup mSmoothGroup = NULL, mLightenGroup = NULL;

    // the open scene
    GXSurfaceData* mTarget = NULL;      // NULL: none is open
    // the largest viewport of its draws and that draw's projection (_11 _22 _31 _32)
    GXVIEWPORT mViewport = {};
    float mProjection[4] = {};
    // the sun: its world direction, and the camera (the view matrix) of the lit draw that had it
    bool mHasSun = false;
    bool mSunFromGround = false;   // the sun is the ground's (NoteView)
    float mSun[3] = {};
    float mCamera[16] = {};
    // the shadows: the casters, and the view-space points of what is seen (the box the map covers)
    std::vector<GXCaster> mCasters;
    std::vector<unsigned char> mCasterVertices;
    std::vector<unsigned short> mCasterIndices;
    std::vector<GXPartCaster> mPartCasters;
    std::vector<float> mPartViews;             // the parts' views, 16 floats each (a scene has one, as a rule)
    std::vector<GXSurface*> mPartCutOuts;      // the textures that cut the parts out, held (a reference each)
    std::vector<float> mPoints;
    std::vector<float> mAroundPoints;   // the ground's points before the camera but out of view (PlaceShadowMap)
    // what was drawn added to the picture, in the world: the points gathered into lights, and the lines; the
    // view matrix of the last of them; and how far apart the points are gathered (in sizes: kLightMerge at first)
    std::vector<GXGlow> mGlows;
    std::vector<GXLight> mLines;
    float mLightView[16] = {};
    float mMerge = kLightMerge;
    std::vector<GXLitBefore> mLitBefore;   // the lights of the scenes before (not a scene's: kept between them)

    // GXSceneShade: whether the open scene's world is darkened and lit already; the shadows of the last world
    // darkened (whether it had any, and the pass's uniform), kept for the receivers drawn after it, also in a scene
    // that begins again in the same frame; and what was drawn added to the picture after the world was lit, which
    // lights the next frame's world
    bool mShaded = false;
    bool mHasShadows = false;
    // the last shadow map's texel and depth, and the shadows' share (SunShare): LogScene
    float mShadowTexel = 0.0f, mShadowDepth = 0.0f, mSunShare = 0.0f;
    GXDarkenUniform mShadows = {};
    std::vector<GXGlow> mGlowsAfter;
    std::vector<GXLight> mLinesAfter;

    unsigned long mCount = 0;           // the scenes ended (the log's)
};

static GXScene sScene;

// ---- wgpu helpers

static WGPUStringView Name(const char* inText)
{
    WGPUStringView theView;
    theView.data = inText;
    theView.length = WGPU_STRLEN;
    return theView;
}

static void Release(WGPUTextureView& ioView)
{
    if (ioView)
        wgpuTextureViewRelease(ioView);
    ioView = NULL;
}

static void Release(WGPUTexture& ioTexture)
{
    if (ioTexture)
        wgpuTextureRelease(ioTexture);   // (not destroyed: recorded commands may still use it)
    ioTexture = NULL;
}

static void Release(WGPUBindGroup& ioGroup)
{
    if (ioGroup)
        wgpuBindGroupRelease(ioGroup);
    ioGroup = NULL;
}

static WGPUTexture CreateTexture(unsigned long inWidth, unsigned long inHeight, WGPUTextureFormat inFormat,
                                 unsigned long inSamples, WGPUTextureUsage inUsage, WGPUTextureView& outView)
{
    WGPUTextureDescriptor theDescriptor = {};
    theDescriptor.dimension = WGPUTextureDimension_2D;
    theDescriptor.size.width = inWidth;
    theDescriptor.size.height = inHeight;
    theDescriptor.size.depthOrArrayLayers = 1;
    theDescriptor.mipLevelCount = 1;
    theDescriptor.sampleCount = inSamples;
    theDescriptor.format = inFormat;
    theDescriptor.usage = inUsage;
    WGPUTexture theTexture = wgpuDeviceCreateTexture(GXGetCore().mDevice, &theDescriptor);
    outView = theTexture ? wgpuTextureCreateView(theTexture, NULL) : NULL;
    return theTexture;
}

static WGPUBindGroupLayoutEntry TextureEntry(uint32_t inBinding, WGPUTextureSampleType inType, bool inMultisampled)
{
    WGPUBindGroupLayoutEntry theEntry = {};
    theEntry.binding = inBinding;
    theEntry.visibility = WGPUShaderStage_Fragment;
    theEntry.texture.sampleType = inType;
    theEntry.texture.viewDimension = WGPUTextureViewDimension_2D;
    theEntry.texture.multisampled = inMultisampled ? 1 : 0;
    return theEntry;
}

static WGPUBindGroupLayout CreateLayout(const WGPUBindGroupLayoutEntry* inEntries, size_t inCount)
{
    WGPUBindGroupLayoutDescriptor theDescriptor = {};
    theDescriptor.entryCount = inCount;
    theDescriptor.entries = inEntries;
    return wgpuDeviceCreateBindGroupLayout(GXGetCore().mDevice, &theDescriptor);
}

static WGPUBindGroupEntry TextureBinding(uint32_t inBinding, WGPUTextureView inView)
{
    WGPUBindGroupEntry theEntry = {};
    theEntry.binding = inBinding;
    theEntry.textureView = inView;
    return theEntry;
}

static WGPUBindGroup CreateGroup(WGPUBindGroupLayout inLayout, const WGPUBindGroupEntry* inEntries, size_t inCount)
{
    WGPUBindGroupDescriptor theDescriptor = {};
    theDescriptor.layout = inLayout;
    theDescriptor.entryCount = inCount;
    theDescriptor.entries = inEntries;
    return wgpuDeviceCreateBindGroup(GXGetCore().mDevice, &theDescriptor);
}

static WGPUColorTargetState Target(WGPUTextureFormat inFormat, const WGPUBlendState* inBlend = NULL)
{
    WGPUColorTargetState theTarget = {};
    theTarget.format = inFormat;
    theTarget.blend = inBlend;
    theTarget.writeMask = WGPUColorWriteMask_All;
    return theTarget;
}

// A pipeline of triangles, unculled: inGroupLayout's bindings (NULL: GX's own, GXCore::mLayout), the shader's
// vertex_main and its fragment entry point, colour targets, a Z buffer written where inZCompare passes
// (Undefined: none), vertices from a buffer (NULL: none, the whole-target triangle); inSlopeBias: the depth written
// pushed back by this times the triangle's slope (the shadow map's casters)
static WGPURenderPipeline CreatePipeline(WGPUBindGroupLayout inGroupLayout, WGPUShaderModule inShader,
                                         const char* inFragment, const WGPUColorTargetState* inTargets,
                                         size_t inTargetCount, WGPUCompareFunction inZCompare, unsigned long inSamples,
                                         const WGPUVertexBufferLayout* inVertices = NULL, bool inParts = false,
                                         float inSlopeBias = 0.0f)
{
    GXCore& theCore = GXGetCore();
    // (a models' parts' pipeline: GX's own bindings and the parts' (GXCore::mPartLayout), and vertex_part)
    WGPUPipelineLayout theLayout = inParts ? theCore.mPartPipelineLayout : theCore.mPipelineLayout;
    if (inGroupLayout) {
        WGPUPipelineLayoutDescriptor theLayoutDescriptor = {};
        theLayoutDescriptor.bindGroupLayoutCount = 1;
        theLayoutDescriptor.bindGroupLayouts = &inGroupLayout;
        theLayout = wgpuDeviceCreatePipelineLayout(theCore.mDevice, &theLayoutDescriptor);
    }
    WGPUFragmentState theFragment = {};
    theFragment.module = inShader;
    theFragment.entryPoint = Name(inFragment);
    theFragment.targetCount = inTargetCount;
    theFragment.targets = inTargets;
    WGPUDepthStencilState theZ = {};
    theZ.format = WGPUTextureFormat_Depth32Float;
    theZ.depthWriteEnabled = WGPUOptionalBool_True;
    theZ.depthCompare = inZCompare;
    theZ.depthBiasSlopeScale = inSlopeBias;
    theZ.stencilFront.compare = theZ.stencilBack.compare = WGPUCompareFunction_Always;
    theZ.stencilFront.failOp = theZ.stencilBack.failOp = WGPUStencilOperation_Keep;
    theZ.stencilFront.depthFailOp = theZ.stencilBack.depthFailOp = WGPUStencilOperation_Keep;
    theZ.stencilFront.passOp = theZ.stencilBack.passOp = WGPUStencilOperation_Keep;
    WGPURenderPipelineDescriptor theDescriptor = {};
    theDescriptor.layout = theLayout;
    theDescriptor.vertex.module = inShader;
    theDescriptor.vertex.entryPoint = Name(inParts ? "vertex_part" : "vertex_main");
    theDescriptor.vertex.bufferCount = inVertices ? 1 : 0;
    theDescriptor.vertex.buffers = inVertices;
    theDescriptor.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    theDescriptor.primitive.cullMode = WGPUCullMode_None;
    theDescriptor.depthStencil = inZCompare != WGPUCompareFunction_Undefined ? &theZ : NULL;
    theDescriptor.multisample.count = inSamples;
    theDescriptor.multisample.mask = 0xffffffff;
    theDescriptor.fragment = &theFragment;
    WGPURenderPipeline thePipeline = wgpuDeviceCreateRenderPipeline(theCore.mDevice, &theDescriptor);
    if (inGroupLayout)
        wgpuPipelineLayoutRelease(theLayout);
    return thePipeline;
}

// the open encoder (GXCore's command stream), with no pass open
static WGPUCommandEncoder Encoder()
{
    GXCore& theCore = GXGetCore();
    theCore.EndPass();
    if (!theCore.mEncoder)
        theCore.mEncoder = wgpuDeviceCreateCommandEncoder(theCore.mDevice, NULL);
    return theCore.mEncoder;
}

static WGPURenderPassColorAttachment ColorAttachment(WGPUTextureView inView, WGPULoadOp inLoad)
{
    WGPURenderPassColorAttachment theColor = {};
    theColor.view = inView;
    theColor.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
    theColor.loadOp = inLoad;
    theColor.storeOp = WGPUStoreOp_Store;
    return theColor;
}

static WGPURenderPassDepthStencilAttachment ZAttachment(WGPUTextureView inView, WGPULoadOp inLoad)
{
    WGPURenderPassDepthStencilAttachment theZ = {};
    theZ.view = inView;
    theZ.depthLoadOp = inLoad;
    theZ.depthStoreOp = WGPUStoreOp_Store;
    theZ.depthClearValue = 1.0f;
    return theZ;
}

static WGPURenderPassEncoder BeginPass(const WGPURenderPassColorAttachment* inColors, size_t inCount,
                                       const WGPURenderPassDepthStencilAttachment* inZ)
{
    WGPURenderPassDescriptor theDescriptor = {};
    theDescriptor.colorAttachmentCount = inCount;
    theDescriptor.colorAttachments = inColors;
    theDescriptor.depthStencilAttachment = inZ;
    GXGetCore().mPassesBegun++;
    return wgpuCommandEncoderBeginRenderPass(Encoder(), &theDescriptor);
}

static void EndPass(WGPURenderPassEncoder inPass)
{
    wgpuRenderPassEncoderEnd(inPass);
    wgpuRenderPassEncoderRelease(inPass);
}

// the whole-target triangle (kWholeTargetShader) with a pipeline and its bindings
static void DrawWholeTarget(WGPURenderPassEncoder inPass, WGPURenderPipeline inPipeline, WGPUBindGroup inGroup,
                            const uint32_t* inUniformOffset = NULL)
{
    wgpuRenderPassEncoderSetPipeline(inPass, inPipeline);
    wgpuRenderPassEncoderSetBindGroup(inPass, 0, inGroup, inUniformOffset ? 1 : 0, inUniformOffset);
    wgpuRenderPassEncoderDraw(inPass, 3, 1, 0, 0);
}

// a uniform into GXCore's ring; returns its offset (a full ring submits: call with no pass of one's own open)
static uint32_t Uniform(const void* inData, unsigned long inBytes)
{
    GXCore& theCore = GXGetCore();
    return (uint32_t)theCore.Ring(theCore.mUniformRing, theCore.mUniformOffset, GXCore::kUniformRingSize - 2048, inData,
                                  inBytes, 256);
}

// ---- what the scene is made of

// the pipelines, the shadow map and the other objects that do not depend on the target (once)
static bool Start()
{
    GXScene& s = sScene;
    if (s.mStarted)
        return true;
    if (!GXGetCore().mDevice)
        return false;
    const std::string theWholeTarget(kWholeTargetShader);
    WGPUCompareFunction theNoZ = WGPUCompareFunction_Undefined;

    // a multisampled scene's start and end
    WGPUBindGroupLayoutEntry theCopyIn[2] = {TextureEntry(0, WGPUTextureSampleType_UnfilterableFloat, false),
                                             TextureEntry(1, WGPUTextureSampleType_Depth, false)};
    s.mCopyInLayout = CreateLayout(theCopyIn, 2);
    WGPUColorTargetState theSceneTargets[3] = {Target(WGPUTextureFormat_BGRA8Unorm), Target(kGXSceneDepthFormat),
                                               Target(kGXSceneNormalFormat)};
    WGPUShaderModule theShader = GXCreateShader((theWholeTarget + kCopyInShader).c_str());
    s.mCopyInPipeline = CreatePipeline(s.mCopyInLayout, theShader, "fragment_main", theSceneTargets, 3,
                                       WGPUCompareFunction_Always, 4);
    wgpuShaderModuleRelease(theShader);
    WGPUBindGroupLayoutEntry theCopyOut = TextureEntry(0, WGPUTextureSampleType_Depth, true);
    s.mCopyOutLayout = CreateLayout(&theCopyOut, 1);
    theShader = GXCreateShader((theWholeTarget + kCopyOutShader).c_str());
    s.mCopyOutPipeline = CreatePipeline(s.mCopyOutLayout, theShader, "fragment_main", NULL, 0,
                                        WGPUCompareFunction_Always, 1);
    wgpuShaderModuleRelease(theShader);

    // the casters: GX's own bindings (a uniform in the ring, the texture, its sampler) and vertices (position, uv)
    WGPUVertexAttribute theAttributes[2] = {};
    theAttributes[0].format = WGPUVertexFormat_Float32x3;
    theAttributes[0].offset = 0;
    theAttributes[0].shaderLocation = 0;
    theAttributes[1].format = WGPUVertexFormat_Float32x2;
    theAttributes[1].offset = 28;
    theAttributes[1].shaderLocation = 1;
    WGPUVertexBufferLayout theVertices = {};
    theVertices.stepMode = WGPUVertexStepMode_Vertex;
    theVertices.arrayStride = 36;
    theVertices.attributeCount = 2;
    theVertices.attributes = theAttributes;
    theShader = GXCreateShader(kCasterShader);
    // (the casters' depth pushed back by their slope to the sun: a surface the sun grazes - a tree's side, a unit's
    // flank - no longer shadows itself in stripes, which slid over everything while the sun moved)
    s.mCasterPipeline = CreatePipeline(NULL, theShader, "fragment_main", NULL, 0, WGPUCompareFunction_Less, 1,
                                       &theVertices, false, kShadowSlopeBias);
    s.mPartCasterPipeline = CreatePipeline(NULL, theShader, "fragment_main", NULL, 0, WGPUCompareFunction_Less, 1,
                                           NULL, true, kShadowSlopeBias);
    wgpuShaderModuleRelease(theShader);

    // the occlusion and the darkening, for a scene without and with multisampling
    WGPUBlendState theMultiply = {};
    theMultiply.color.operation = theMultiply.alpha.operation = WGPUBlendOperation_Add;
    theMultiply.color.srcFactor = WGPUBlendFactor_Zero;
    theMultiply.color.dstFactor = WGPUBlendFactor_Src;
    theMultiply.alpha.srcFactor = WGPUBlendFactor_Zero;
    theMultiply.alpha.dstFactor = WGPUBlendFactor_One;
    WGPUColorTargetState theOcclusionTarget = Target(WGPUTextureFormat_R8Unorm);
    WGPUColorTargetState theDarkenTarget = Target(WGPUTextureFormat_BGRA8Unorm, &theMultiply);
    for (int m = 0; m < 2; m++) {
        WGPUBindGroupLayoutEntry theEntries[6] = {};
        theEntries[0].binding = 0;
        theEntries[0].visibility = WGPUShaderStage_Fragment;
        theEntries[0].buffer.type = WGPUBufferBindingType_Uniform;
        theEntries[0].buffer.hasDynamicOffset = 1;
        theEntries[1] = TextureEntry(1, WGPUTextureSampleType_UnfilterableFloat, m != 0);
        theEntries[2] = TextureEntry(2, WGPUTextureSampleType_UnfilterableFloat, m != 0);
        theEntries[3] = TextureEntry(3, WGPUTextureSampleType_Depth, false);
        theEntries[4].binding = 4;
        theEntries[4].visibility = WGPUShaderStage_Fragment;
        theEntries[4].sampler.type = WGPUSamplerBindingType_Comparison;
        theEntries[5] = TextureEntry(5, WGPUTextureSampleType_UnfilterableFloat, false);
        s.mDarkenLayout[m] = CreateLayout(theEntries, 6);
        std::string theSource = theWholeTarget + kDarkenShader;
        for (size_t p; (p = theSource.find("SCENE")) != std::string::npos;)
            theSource.replace(p, 5, m ? "texture_multisampled_2d<f32>" : "texture_2d<f32>");
        theShader = GXCreateShader(theSource.c_str());
        s.mOcclusionPipeline[m] = CreatePipeline(s.mDarkenLayout[m], theShader, "occlusion_main", &theOcclusionTarget,
                                                 1, theNoZ, 1);
        s.mDarkenPipeline[m] = CreatePipeline(s.mDarkenLayout[m], theShader, "darken_main", &theDarkenTarget, 1,
                                              theNoZ, 1);
        wgpuShaderModuleRelease(theShader);
    }

    // the lights, added to the picture as the picture times them
    WGPUBlendState theLighten = {};
    theLighten.color.operation = theLighten.alpha.operation = WGPUBlendOperation_Add;
    theLighten.color.srcFactor = WGPUBlendFactor_Dst;
    theLighten.color.dstFactor = WGPUBlendFactor_One;
    theLighten.alpha.srcFactor = WGPUBlendFactor_Zero;
    theLighten.alpha.dstFactor = WGPUBlendFactor_One;
    WGPUColorTargetState theLightenTarget = Target(WGPUTextureFormat_BGRA8Unorm, &theLighten);
    for (int m = 0; m < 2; m++) {
        WGPUBindGroupLayoutEntry theEntries[3] = {};
        theEntries[0].binding = 0;
        theEntries[0].visibility = WGPUShaderStage_Fragment;
        theEntries[0].buffer.type = WGPUBufferBindingType_Uniform;
        theEntries[0].buffer.hasDynamicOffset = 1;
        theEntries[1] = TextureEntry(1, WGPUTextureSampleType_UnfilterableFloat, m != 0);
        theEntries[2] = TextureEntry(2, WGPUTextureSampleType_UnfilterableFloat, m != 0);
        s.mLightenLayout[m] = CreateLayout(theEntries, 3);
        std::string theSource = theWholeTarget + kLightenShader;
        for (size_t p; (p = theSource.find("SCENE")) != std::string::npos;)
            theSource.replace(p, 5, m ? "texture_multisampled_2d<f32>" : "texture_2d<f32>");
        theShader = GXCreateShader(theSource.c_str());
        s.mLightenPipeline[m] = CreatePipeline(s.mLightenLayout[m], theShader, "lighten_main", &theLightenTarget, 1,
                                               theNoZ, 1);
        wgpuShaderModuleRelease(theShader);
    }

    // FXAA: the copied target read between its pixels, and the scene's depth
    WGPUBindGroupLayoutEntry theSmooth[3] = {TextureEntry(0, WGPUTextureSampleType_Float, false), {},
                                             TextureEntry(2, WGPUTextureSampleType_UnfilterableFloat, false)};
    theSmooth[1].binding = 1;
    theSmooth[1].visibility = WGPUShaderStage_Fragment;
    theSmooth[1].sampler.type = WGPUSamplerBindingType_Filtering;
    s.mSmoothLayout = CreateLayout(theSmooth, 3);
    WGPUColorTargetState theSmoothTarget = Target(WGPUTextureFormat_BGRA8Unorm);
    theShader = GXCreateShader((theWholeTarget + kSmoothShader).c_str());
    s.mSmoothPipeline = CreatePipeline(s.mSmoothLayout, theShader, "fragment_main", &theSmoothTarget, 1, theNoZ, 1);
    wgpuShaderModuleRelease(theShader);
    WGPUSamplerDescriptor theBlend = {};
    theBlend.addressModeU = theBlend.addressModeV = theBlend.addressModeW = WGPUAddressMode_ClampToEdge;
    theBlend.magFilter = theBlend.minFilter = WGPUFilterMode_Linear;
    theBlend.mipmapFilter = WGPUMipmapFilterMode_Nearest;
    theBlend.lodMaxClamp = 0.0f;
    theBlend.maxAnisotropy = 1;
    s.mBlend = wgpuDeviceCreateSampler(GXGetCore().mDevice, &theBlend);

    // the shadow map, compared less-or-equal (1: the sun's light reaches the point)
    WGPUSamplerDescriptor theCompare = {};
    theCompare.addressModeU = theCompare.addressModeV = theCompare.addressModeW = WGPUAddressMode_ClampToEdge;
    theCompare.magFilter = theCompare.minFilter = WGPUFilterMode_Linear;
    theCompare.mipmapFilter = WGPUMipmapFilterMode_Nearest;
    theCompare.lodMaxClamp = 0.0f;
    theCompare.compare = WGPUCompareFunction_LessEqual;
    theCompare.maxAnisotropy = 1;
    s.mShadowCompare = wgpuDeviceCreateSampler(GXGetCore().mDevice, &theCompare);
    s.mShadowMap = CreateTexture(kShadowMapSize, kShadowMapSize, WGPUTextureFormat_Depth32Float, 1,
                                 WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding, s.mShadowMapView);
    s.mNoOcclusion = CreateTexture(1, 1, WGPUTextureFormat_R8Unorm, 1, WGPUTextureUsage_TextureBinding,
                                   s.mNoOcclusionView);
    s.mStarted = true;
    return true;
}

static void ReleaseResources()
{
    GXScene& s = sScene;
    Release(s.mCopyInGroup);
    Release(s.mCopyOutGroup);
    Release(s.mOcclusionGroup);
    Release(s.mDarkenGroup);
    Release(s.mSmoothGroup);
    Release(s.mLightenGroup);
    Release(s.mCopyView);
    Release(s.mCopy);
    Release(s.mPictureView);
    Release(s.mZView);
    Release(s.mDepthView);
    Release(s.mNormalView);
    Release(s.mOcclusionView);
    Release(s.mPicture);
    Release(s.mZ);
    Release(s.mDepth);
    Release(s.mNormal);
    Release(s.mOcclusion);
    s.mOwner = s.mOwnerZ = NULL;
    s.mWidth = s.mHeight = s.mSamples = 0;
}

// the bindings of the occlusion and darkening passes, with the occlusion map the pass reads
static WGPUBindGroup DarkenGroup(WGPUTextureView inOcclusion)
{
    GXScene& s = sScene;
    WGPUBindGroupEntry theEntries[6] = {};
    theEntries[0].binding = 0;
    theEntries[0].buffer = GXGetCore().mUniformRing;
    theEntries[0].size = 256;
    theEntries[1] = TextureBinding(1, s.mDepthView);
    theEntries[2] = TextureBinding(2, s.mNormalView);
    theEntries[3] = TextureBinding(3, s.mShadowMapView);
    theEntries[4].binding = 4;
    theEntries[4].sampler = s.mShadowCompare;
    theEntries[5] = TextureBinding(5, inOcclusion);
    return CreateGroup(s.mDarkenLayout[s.mSamples > 1 ? 1 : 0], theEntries, 6);
}

// the scene's textures for a target and a sample count, made again when they are another's
static bool Resources(GXSurfaceData* inTarget, unsigned long inSamples)
{
    GXScene& s = sScene;
    GXSurfaceData* theTargetZ = inTarget->mDepth;
    unsigned long theWidth = inTarget->mWidth, theHeight = inTarget->mHeight;
    if (s.mOwner == inTarget && s.mOwnerZ == theTargetZ && s.mWidth == theWidth && s.mHeight == theHeight &&
        s.mSamples == inSamples)
        return true;
    ReleaseResources();
    if (!theWidth || !theHeight)
        return false;
    bool theMultisampled = inSamples > 1;
    WGPUTextureUsage theUsage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
    if (theMultisampled) {
        s.mPicture = CreateTexture(theWidth, theHeight, WGPUTextureFormat_BGRA8Unorm, inSamples,
                                   WGPUTextureUsage_RenderAttachment, s.mPictureView);
        s.mZ = CreateTexture(theWidth, theHeight, WGPUTextureFormat_Depth32Float, inSamples, theUsage, s.mZView);
    }
    s.mDepth = CreateTexture(theWidth, theHeight, kGXSceneDepthFormat, inSamples, theUsage, s.mDepthView);
    s.mNormal = CreateTexture(theWidth, theHeight, kGXSceneNormalFormat, inSamples, theUsage, s.mNormalView);
    s.mOcclusion = CreateTexture(theWidth, theHeight, WGPUTextureFormat_R8Unorm, 1, theUsage, s.mOcclusionView);
    if ((theMultisampled && (!s.mPicture || !s.mZ)) || !s.mDepth || !s.mNormal || !s.mOcclusion) {
        GXLog("GX: no scene textures (%lux%lu, %lu samples)", theWidth, theHeight, inSamples);
        ReleaseResources();
        return false;
    }
    s.mOwner = inTarget;
    s.mOwnerZ = theTargetZ;
    s.mWidth = theWidth;
    s.mHeight = theHeight;
    s.mSamples = inSamples;
    if (theMultisampled) {
        WGPUBindGroupEntry theCopyIn[2] = {TextureBinding(0, inTarget->mView), TextureBinding(1, theTargetZ->mView)};
        s.mCopyInGroup = CreateGroup(s.mCopyInLayout, theCopyIn, 2);
        WGPUBindGroupEntry theCopyOut = TextureBinding(0, s.mZView);
        s.mCopyOutGroup = CreateGroup(s.mCopyOutLayout, &theCopyOut, 1);
    }
    s.mOcclusionGroup = DarkenGroup(s.mNoOcclusionView);
    s.mDarkenGroup = DarkenGroup(s.mOcclusionView);
    WGPUBindGroupEntry theLighten[3] = {{}, TextureBinding(1, s.mDepthView), TextureBinding(2, s.mNormalView)};
    theLighten[0].binding = 0;
    theLighten[0].buffer = GXGetCore().mUniformRing;
    theLighten[0].size = sizeof(GXLightenUniform);
    s.mLightenGroup = CreateGroup(s.mLightenLayout[theMultisampled ? 1 : 0], theLighten, 3);
    GXLog("GX: scene textures %lux%lu, %lu sample%s", theWidth, theHeight, inSamples, theMultisampled ? "s" : "");
    return true;
}

// ---- opening the scene, and its passes

// forgets what the scene's draws told (GXSceneNote)
static void ClearNotes()
{
    GXScene& s = sScene;
    // the cut-outs the casters hold, released last: a release may delete the surface (GXSceneForget). The lists
    // keep their room for the next scene's
    std::vector<GXSurface*> theHeld;
    for (size_t i = 0; i < s.mCasters.size(); i++)
        if (s.mCasters[i].mCutOut)
            theHeld.push_back(s.mCasters[i].mCutOut);
    theHeld.insert(theHeld.end(), s.mPartCutOuts.begin(), s.mPartCutOuts.end());
    s.mCasters.clear();
    s.mPartCasters.clear();
    s.mPartViews.clear();
    s.mPartCutOuts.clear();
    s.mCasterVertices.clear();
    s.mCasterIndices.clear();
    s.mPoints.clear();
    s.mAroundPoints.clear();
    s.mGlows.clear();
    s.mLines.clear();
    s.mMerge = kLightMerge;
    s.mViewport = GXVIEWPORT();
    s.mHasSun = false;
    s.mSunFromGround = false;
    for (size_t i = 0; i < theHeld.size(); i++)
        theHeld[i]->Release();
}

// opens the scene on a target: its depth and normal start empty, and a multisampled scene's picture and Z as the
// target's
static void Open(GXSurfaceData* inTarget)
{
    GXScene& s = sScene;
    GXSurfaceData* theTargetZ = inTarget->mDepth;
    unsigned long theSamples = sEffects.mAntiAlias == GXAA_MSAA4 ? 4 : 1;
    if (!inTarget->mTexture || !theTargetZ->mTexture || !Start() || !Resources(inTarget, theSamples))
        return;
    bool theMultisampled = theSamples > 1;
    WGPURenderPassColorAttachment theColors[3] = {
        theMultisampled ? ColorAttachment(s.mPictureView, WGPULoadOp_Clear)
                        : ColorAttachment(inTarget->mTargetView, WGPULoadOp_Load),
        ColorAttachment(s.mDepthView, WGPULoadOp_Clear), ColorAttachment(s.mNormalView, WGPULoadOp_Clear)};
    WGPURenderPassDepthStencilAttachment theZ = theMultisampled ? ZAttachment(s.mZView, WGPULoadOp_Clear)
                                                                : ZAttachment(theTargetZ->mTargetView, WGPULoadOp_Load);
    WGPURenderPassEncoder thePass = BeginPass(theColors, 3, &theZ);
    if (theMultisampled)
        DrawWholeTarget(thePass, s.mCopyInPipeline, s.mCopyInGroup);
    EndPass(thePass);
    inTarget->mUsedSerial = theTargetZ->mUsedSerial = GXGetCore().mSerial;
    s.mTarget = inTarget;
    s.mShaded = false;
}

bool GXSceneTakes(GXSurfaceData* inTarget, bool inPerspective, bool inTestsZ)
{
    GXScene& s = sScene;
    // a draw that only tests Z is laid over the 3D view between its parts: it stays in a scene, and opens none
    bool theWanted = (inPerspective || (inTestsZ && s.mTarget == inTarget)) && inTarget->mDepth &&
                     (sEffects.mAntiAlias || sEffects.mAmbientOcclusion || sEffects.mSunShadows || sEffects.mFireLight);
    if (s.mTarget && (s.mTarget != inTarget || !theWanted))
        GXSceneEnd();
    if (theWanted && !s.mTarget)
        Open(inTarget);
    return s.mTarget == inTarget;
}

GXSurfaceData* GXSceneTarget()
{
    return sScene.mTarget;
}

unsigned long GXSceneSamples()
{
    return sScene.mSamples;
}

WGPURenderPassEncoder GXSceneBeginPass()
{
    GXScene& s = sScene;
    bool theMultisampled = s.mSamples > 1;
    WGPURenderPassColorAttachment theColors[3] = {
        ColorAttachment(theMultisampled ? s.mPictureView : s.mTarget->mTargetView, WGPULoadOp_Load),
        ColorAttachment(s.mDepthView, WGPULoadOp_Load), ColorAttachment(s.mNormalView, WGPULoadOp_Load)};
    WGPURenderPassDepthStencilAttachment theZ = ZAttachment(theMultisampled ? s.mZView : s.mTarget->mDepth->mTargetView,
                                                  WGPULoadOp_Load);
    return BeginPass(theColors, 3, &theZ);
}

// ---- what the draws tell

// row vectors (v * M): the product of two 4x4 matrices, a then b
static void Multiply(const float* a, const float* b, float* out)
{
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            out[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] +
                             a[r * 4 + 3] * b[12 + c];
}

static void TransformPoint(const float* p, const float* m, float* out)
{
    for (int c = 0; c < 3; c++)
        out[c] = p[0] * m[c] + p[1] * m[4 + c] + p[2] * m[8 + c] + m[12 + c];
}

static void TransformDirection(const float* d, const float* m, float* out)
{
    for (int c = 0; c < 3; c++)
        out[c] = d[0] * m[c] + d[1] * m[4 + c] + d[2] * m[8 + c];
}

static float Dot(const float* a, const float* b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void Cross(const float* a, const float* b, float* out)
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static bool Normalize(float* a)
{
    float theLength = sqrtf(Dot(a, a));
    if (theLength <= 1e-12f)
        return false;
    for (int i = 0; i < 3; i++)
        a[i] /= theLength;
    return true;
}

// a view-space point of what is drawn: inside the view (by its draw's projection) and nearer than kShadowDistance
// (a camera low over the ground, a cutscene's, stretched the map to the horizon), the shadow map has to cover it.
// inAround: a ground point before the camera but out of view is kept apart, for a view too close to the ground to
// hold any of its points
static void NotePoint(const float* inPoint, const float* inProjection, bool inAround = false)
{
    GXScene& s = sScene;
    float z = inPoint[2];
    if (z < 0.5f || z > kShadowDistance || s.mPoints.size() >= kMaxShadowPoints * 3)
        return;
    float theEdge = z * 1.05f;
    if (fabsf(inPoint[0] * inProjection[0] + z * inProjection[8]) > theEdge ||
        fabsf(inPoint[1] * inProjection[5] + z * inProjection[9]) > theEdge) {
        if (inAround && s.mAroundPoints.size() < kMaxShadowPoints * 3)
            s.mAroundPoints.insert(s.mAroundPoints.end(), inPoint, inPoint + 3);
        return;
    }
    s.mPoints.insert(s.mPoints.end(), inPoint, inPoint + 3);
}

// the ground: some of its vertices are the points (a terrain kept on the GPU is drawn a texture at a time, each draw
// the chunks of it in view side by side, which bound no better than a sample of their vertices): one for each 256 of
// them, 16 to 256 a draw. Only the terrain's and the water's draws (GXSceneDraw::mGround), however small: zoomed in
// close each of the ground's textures is a few chunks, and the other unlit draws are not the ground - the sky's dome,
// counted as ground, stretched the map to a thousand units once the horizon was in view, the shadows a faint flicker;
// what lies on the ground (a unit's shadow, a mark) is within the ground's own points
static void NoteGround(const GXSceneDraw& inDraw)
{
    if (!inDraw.mGround)
        return;
    unsigned long thePoints = std::min(256ul, std::max(16ul, inDraw.mVertexCount / 256));
    unsigned long theStep = std::max(1ul, inDraw.mVertexCount / thePoints);
    for (unsigned long i = 0; i < inDraw.mVertexCount; i += theStep) {
        float thePoint[3];
        TransformPoint((const float*)(inDraw.mVertices + (size_t)i * 36), inDraw.mWorldView, thePoint);
        NotePoint(thePoint, inDraw.mProjection, true);
    }
}

// a caster: its origin is a point (it stands on ground that is counted), its vertices are kept for the shadow map
static void NoteCaster(const GXSceneDraw& inDraw)
{
    GXScene& s = sScene;
    NotePoint(inDraw.mWorldView + 12, inDraw.mProjection);
    size_t theBytes = (size_t)inDraw.mVertexCount * 36;
    if (s.mCasterVertices.size() + theBytes > GXCore::kVertexRingSize / 2)
        return;   // more than the ring takes in one piece: the rest of this scene casts no shadow
    GXCaster theCaster = {};
    theCaster.mVertexOffset = s.mCasterVertices.size();
    theCaster.mVertexCount = inDraw.mVertexCount;
    s.mCasterVertices.insert(s.mCasterVertices.end(), inDraw.mVertices, inDraw.mVertices + theBytes);
    if (inDraw.mIndices) {
        theCaster.mIndexOffset = s.mCasterIndices.size();
        theCaster.mIndexCount = inDraw.mIndexCount;
        s.mCasterIndices.insert(s.mCasterIndices.end(), inDraw.mIndices, inDraw.mIndices + inDraw.mIndexCount);
    }
    memcpy(theCaster.mWorldView, inDraw.mWorldView, sizeof(theCaster.mWorldView));
    theCaster.mCutOut = inDraw.mCutOut;
    theCaster.mCutOutAlpha = inDraw.mCutOutAlpha;
    if (theCaster.mCutOut)
        theCaster.mCutOut->AddRef();
    s.mCasters.push_back(theCaster);
}

// the viewport, the projection and the sun of a draw into the scene
static void NoteView(const GXVIEWPORT& inViewport, const float* inProjection, const float* inView,
                     const GXVECTOR* inSun, bool inGround = false)
{
    GXScene& s = sScene;
    const GXVIEWPORT& v = inViewport;
    if ((unsigned long long)v.dwWidth * v.dwHeight >= (unsigned long long)s.mViewport.dwWidth * s.mViewport.dwHeight) {
        s.mViewport = v;
        s.mProjection[0] = inProjection[0];
        s.mProjection[1] = inProjection[5];
        s.mProjection[2] = inProjection[8];
        s.mProjection[3] = inProjection[9];
    }
    // the ground's sun is the game's own (its world's lights); once the scene has it, a model's light is not taken: the
    // game lights its trees with the sun's height times ten, which passes for a sun once the evening's is low, and the
    // shadows then went by whichever was drawn last
    if (inSun && (inGround || !s.mSunFromGround)) {
        // the game's sun is the light that slants down (it lights its trees from straight above)
        float theSun[3] = {inSun->x, inSun->y, inSun->z};
        if (Normalize(theSun) && theSun[2] < 0.0f && sqrtf(theSun[0] * theSun[0] + theSun[1] * theSun[1]) > 0.25f) {
            memcpy(s.mSun, theSun, sizeof(s.mSun));
            memcpy(s.mCamera, inView, sizeof(s.mCamera));
            s.mHasSun = true;
            s.mSunFromGround = inGround;
        }
    }
}

void GXSceneNotePart(const GXScenePart& inPart)
{
    GXScene& s = sScene;
    if (!s.mTarget)
        return;
    NoteView(*inPart.mViewport, inPart.mProjection, inPart.mView, inPart.mSun);
    if (!sEffects.mSunShadows || !inPart.mLit)
        return;
    // its place (the world transform's origin) in view space
    const float* W = inPart.mInstance.mWorld + 12;
    const float* V = inPart.mView;
    const float thePlace[3] = {W[0] * V[0] + W[1] * V[4] + W[2] * V[8] + V[12],
                               W[0] * V[1] + W[1] * V[5] + W[2] * V[9] + V[13],
                               W[0] * V[2] + W[1] * V[6] + W[2] * V[10] + V[14]};
    NotePoint(thePlace, inPart.mProjection);
    GXPartCaster theCaster;
    theCaster.mInstance = inPart.mInstance;
    // its view (the last one noted, as a rule) and its cut-out (held once a scene)
    size_t theViews = s.mPartViews.size() / 16, theView = theViews;
    if (theViews && !memcmp(&s.mPartViews[(theViews - 1) * 16], V, 16 * sizeof(float)))
        theView = theViews - 1;
    for (size_t i = 0; i + 1 < theViews && theView == theViews; i++)
        if (!memcmp(&s.mPartViews[i * 16], V, 16 * sizeof(float)))
            theView = i;
    if (theView == theViews)
        s.mPartViews.insert(s.mPartViews.end(), V, V + 16);
    theCaster.mView = (unsigned long)theView;
    theCaster.mIndexOffset = inPart.mIndexOffset;
    theCaster.mIndexCount = inPart.mIndexCount;
    theCaster.mCutOut = inPart.mCutOut;
    theCaster.mCutOutAlpha = inPart.mCutOutAlpha;
    if (theCaster.mCutOut && (s.mPartCutOuts.empty() || s.mPartCutOuts.back() != theCaster.mCutOut) &&
        std::find(s.mPartCutOuts.begin(), s.mPartCutOuts.end(), theCaster.mCutOut) == s.mPartCutOuts.end()) {
        theCaster.mCutOut->AddRef();
        s.mPartCutOuts.push_back(theCaster.mCutOut);
    }
    s.mPartCasters.push_back(theCaster);
}

void GXSceneForgetParts()
{
    GXScene& s = sScene;
    s.mPartCasters.clear();   // (their cut-outs stay held until the scene ends)
}

void GXSceneNote(const GXSceneDraw& inDraw)
{
    GXScene& s = sScene;
    if (!s.mTarget)
        return;
    NoteView(*inDraw.mViewport, inDraw.mProjection, inDraw.mView, inDraw.mSun, inDraw.mGround);
    if (!sEffects.mSunShadows)
        return;
    if (inDraw.mLit)
        NoteCaster(inDraw);
    else
        NoteGround(inDraw);
}

// the mean colour of a texture's texels (a keyed texel is not drawn: black), from at most 32 x 32 of them; grey
// for a texture whose texels are not in memory
static const float* Glow(GXSurfaceData* inTexture)
{
    GXSurfaceData* t = inTexture;
    if (t->mGlowKnown)
        return t->mGlow;
    t->mGlow[0] = t->mGlow[1] = t->mGlow[2] = 0.25f;
    t->mGlowKnown = true;
    if (!t->mMemory || !t->mCPUValid || t->mLocked || !t->mFormat.mBits || !t->mWidth || !t->mHeight)
        return t->mGlow;
    unsigned long theStepX = std::max(1ul, t->mWidth / 32), theStepY = std::max(1ul, t->mHeight / 32);
    unsigned long theKeyMask = ~t->mFormat.mMask[3];
    unsigned long theSum[3] = {}, theCount = 0;
    for (unsigned long y = theStepY / 2; y < t->mHeight; y += theStepY) {
        for (unsigned long x = theStepX / 2; x < t->mWidth; x += theStepX, theCount++) {
            unsigned long thePixel = t->ReadPixel(x, y);
            if (t->mHasKey && (thePixel & theKeyMask) == (t->mKey & theKeyMask))
                continue;
            unsigned char theBGRA[4];
            t->mFormat.ToBGRA(thePixel, theBGRA);
            theSum[0] += theBGRA[2];
            theSum[1] += theBGRA[1];
            theSum[2] += theBGRA[0];
        }
    }
    for (int k = 0; k < 3 && theCount; k++)
        t->mGlow[k] = theSum[k] / (255.0f * theCount);
    return t->mGlow;
}

// where gathered lights are, and their size: how far their light is spread around there
static float GlowPlace(const GXGlow& inGlow, float* outPlace)
{
    double theFar = 0.0;
    for (int k = 0; k < 3; k++) {
        double p = inGlow.mPlace[k] / inGlow.mWeight;
        outPlace[k] = (float)p;
        theFar += p * p;
    }
    return (float)sqrt(std::max<double>(inGlow.mSpread / inGlow.mWeight - theFar, 1e-6));
}

// a light to those gathered: into the nearest of them that is near enough, or one more
static void Gather(std::vector<GXGlow>& ioGlows, const GXGlow& inGlow, float inMerge)
{
    float thePlace[3], theSize = GlowPlace(inGlow, thePlace);
    size_t theNearest = ioGlows.size();
    float theLeast = 0.0f;
    for (size_t i = 0; i < ioGlows.size(); i++) {
        const float* theOther = ioGlows[i].mAt;
        float theReach = (ioGlows[i].mSize + theSize) * inMerge;
        const float d[3] = {theOther[0] - thePlace[0], theOther[1] - thePlace[1], theOther[2] - thePlace[2]};
        float theDistance = Dot(d, d);
        if (theDistance < theReach * theReach && (theNearest == ioGlows.size() || theDistance < theLeast)) {
            theNearest = i;
            theLeast = theDistance;
        }
    }
    if (theNearest == ioGlows.size()) {
        ioGlows.push_back(inGlow);
        GXGlow& g = ioGlows.back();
        memcpy(g.mAt, thePlace, sizeof(g.mAt));
        g.mSize = theSize;
        return;
    }
    GXGlow& g = ioGlows[theNearest];
    g.mWeight += inGlow.mWeight;
    g.mSpread += inGlow.mSpread;
    for (int k = 0; k < 3; k++) {
        g.mPlace[k] += inGlow.mPlace[k];
        g.mPower[k] += inGlow.mPower[k];
    }
    g.mSize = GlowPlace(g, g.mAt);
}

// the gathered lights gathered again from twice as far: fewer of them, with the same light
static void GatherFarther()
{
    GXScene& s = sScene;
    std::vector<GXGlow> theGlows;
    theGlows.swap(s.mGlows);
    s.mMerge *= 2.0f;
    for (size_t i = 0; i < theGlows.size(); i++)
        Gather(s.mGlows, theGlows[i], s.mMerge);
}

void GXSceneNoteGlow(const GXSceneGlow& inGlow)
{
    GXScene& s = sScene;
    if (!s.mTarget || !inGlow.mVertexCount)
        return;
    const float kWhite[3] = {1.0f, 1.0f, 1.0f};
    const float* theTexels = inGlow.mTexture ? Glow(inGlow.mTexture) : kWhite;
    float theColor[3];
    for (int k = 0; k < 3; k++)
        theColor[k] = theTexels[k] * inGlow.mColor[k] * kLightStrength;
    if (theColor[0] + theColor[1] + theColor[2] < 0.02f)
        return;
    // where it is: the middle of its vertices; its size: the farthest of them from there, which is also its length
    float theMiddle[3] = {};
    for (unsigned long i = 0; i < inGlow.mVertexCount; i++) {
        const float* p = (const float*)(inGlow.mVertices + (size_t)i * 36);
        for (int k = 0; k < 3; k++)
            theMiddle[k] += p[k] / inGlow.mVertexCount;
    }
    float theSize = 0.0f, theLength[3] = {};
    for (unsigned long i = 0; i < inGlow.mVertexCount; i++) {
        const float* p = (const float*)(inGlow.mVertices + (size_t)i * 36);
        const float d[3] = {p[0] - theMiddle[0], p[1] - theMiddle[1], p[2] - theMiddle[2]};
        float theFar[3];
        TransformDirection(d, inGlow.mWorld, theFar);
        if (Dot(theFar, theFar) > theSize) {
            theSize = Dot(theFar, theFar);
            memcpy(theLength, theFar, sizeof(theLength));
        }
    }
    theSize = sqrtf(theSize);
    if (theSize <= 0.0f)
        return;
    float thePlace[3];
    TransformPoint(theMiddle, inGlow.mWorld, thePlace);
    memcpy(s.mLightView, inGlow.mView, sizeof(s.mLightView));
    // its width: the farthest of its vertices from its length. Long and thin, it is a line of its width
    float theWidth = 0.0f;
    for (unsigned long i = 0; i < inGlow.mVertexCount; i++) {
        const float* p = (const float*)(inGlow.mVertices + (size_t)i * 36);
        const float d[3] = {p[0] - theMiddle[0], p[1] - theMiddle[1], p[2] - theMiddle[2]};
        float theFar[3];
        TransformDirection(d, inGlow.mWorld, theFar);
        float theAlong = Dot(theFar, theLength) / theSize;
        theWidth = std::max<float>(theWidth, Dot(theFar, theFar) - theAlong * theAlong);
    }
    theWidth = sqrtf(std::max<float>(theWidth, 0.0f));
    if (theWidth > 0.0f && theSize > theWidth * kLongLight) {
        if (s.mLines.size() >= kMostGathered)
            return;
        GXLight theLine = {};
        for (int k = 0; k < 3; k++) {
            theLine.mPlace[k] = thePlace[k];
            theLine.mColor[k] = theColor[k];
            theLine.mAlong[k] = theLength[k] * ((theSize - theWidth) / theSize);
        }
        theLine.mPlace[3] = theWidth;
        s.mLines.push_back(theLine);
        return;
    }
    GXGlow theGlow = {};
    theGlow.mWeight = (double)(theColor[0] + theColor[1] + theColor[2]) * theSize * theSize;
    theGlow.mSpread = theGlow.mWeight * ((double)Dot(thePlace, thePlace) + (double)theSize * theSize);
    for (int k = 0; k < 3; k++) {
        theGlow.mPlace[k] = theGlow.mWeight * thePlace[k];
        theGlow.mPower[k] = (double)theColor[k] * theSize * theSize;
    }
    Gather(s.mGlows, theGlow, s.mMerge);
    if (s.mGlows.size() > kMostGathered)
        GatherFarther();
}

// ---- ending the scene

// how much light a light gives: its colour over the area of what was drawn
static float Brightness(const GXLight& a)
{
    return (a.mColor[0] + a.mColor[1] + a.mColor[2]) * a.mPlace[3] * (a.mPlace[3] + sqrtf(Dot(a.mAlong, a.mAlong)));
}

static bool Brighter(const GXLight& a, const GXLight& b)
{
    return Brightness(a) > Brightness(b);
}

// A value following another over time: nearer to it by the part that inSeconds are of the time it takes
static float Follow(float inFrom, float inTo, float inSeconds, float inTakes)
{
    return inFrom + (inTo - inFrom) * (1.0f - expf(-inSeconds / inTakes));
}

// The scene's lights (in the world) after those of the scenes before: each follows the light that was at its place,
// quickly when it is brighter and slowly when it is dimmer, so that what is drawn brighter and dimmer from frame to
// frame lights steadily. A light where none was is as it is drawn (a blast is at once)
static void Steady(std::vector<GXLight>& ioLights)
{
    GXScene& s = sScene;
    unsigned long long theNow = PlatTimeMilliseconds64();
    for (size_t i = 0; i < s.mLitBefore.size();) {
        if (theNow - s.mLitBefore[i].mSeen > kLightKept) {
            s.mLitBefore[i] = s.mLitBefore.back();
            s.mLitBefore.pop_back();
        } else
            i++;
    }
    std::vector<bool> theTaken(s.mLitBefore.size(), false);
    size_t theCount = s.mLitBefore.size();
    for (size_t i = 0; i < ioLights.size(); i++) {
        GXLight& l = ioLights[i];
        float theSize = l.mPlace[3], theReach = theSize + sqrtf(Dot(l.mAlong, l.mAlong));
        size_t theNearest = theCount;
        float theLeast = 0.0f;
        for (size_t j = 0; j < theCount; j++) {
            const GXLitBefore& b = s.mLitBefore[j];
            const float d[3] = {b.mPlace[0] - l.mPlace[0], b.mPlace[1] - l.mPlace[1], b.mPlace[2] - l.mPlace[2]};
            float theDistance = Dot(d, d), theNear = std::max<float>(theReach, b.mSize);
            if (!theTaken[j] && theDistance < theNear * theNear && (theNearest == theCount || theDistance < theLeast)) {
                theNearest = j;
                theLeast = theDistance;
            }
        }
        GXLitBefore theLit = {};
        if (theNearest < theCount) {
            theLit = s.mLitBefore[theNearest];
            float theSeconds = (theNow - theLit.mSeen) / 1000.0f;
            theLit.mSize = Follow(theLit.mSize, theSize, theSeconds, kLightResize);
            for (int k = 0; k < 3; k++) {
                float thePower = l.mColor[k] * theSize * theSize;
                theLit.mPower[k] = Follow(theLit.mPower[k], thePower, theSeconds,
                                          thePower > theLit.mPower[k] ? kLightRise : kLightFall);
                l.mColor[k] = theLit.mPower[k] / (theLit.mSize * theLit.mSize);
            }
            l.mPlace[3] = theLit.mSize;
        } else {
            theLit.mSize = theSize;
            for (int k = 0; k < 3; k++)
                theLit.mPower[k] = l.mColor[k] * theSize * theSize;
        }
        memcpy(theLit.mPlace, l.mPlace, sizeof(theLit.mPlace));
        theLit.mSeen = theNow;
        if (theNearest < theCount) {
            s.mLitBefore[theNearest] = theLit;
            theTaken[theNearest] = true;
        } else
            s.mLitBefore.push_back(theLit);
    }
}

// the scene's lights added to the target: the lines, the brightest of them when they are many, and the points,
// gathered from farther until a pass takes them all
static void Lighten(GXSurfaceData* inTarget)
{
    GXScene& s = sScene;
    if (s.mGlows.empty() && s.mLines.empty())
        return;
    if (s.mLines.size() > kMaxLineLights) {
        std::partial_sort(s.mLines.begin(), s.mLines.begin() + kMaxLineLights, s.mLines.end(), Brighter);
        s.mLines.resize(kMaxLineLights);
    }
    while (s.mGlows.size() + s.mLines.size() > kMaxLights)
        GatherFarther();
    std::vector<GXLight> theLights(s.mLines);
    for (size_t i = 0; i < s.mGlows.size(); i++) {
        GXLight theLight = {};
        float theSize = GlowPlace(s.mGlows[i], theLight.mPlace);
        theLight.mPlace[3] = theSize;
        for (int k = 0; k < 3; k++)
            theLight.mColor[k] = (float)(s.mGlows[i].mPower[k] / ((double)theSize * theSize));
        theLights.push_back(theLight);
    }
    Steady(theLights);
    GXLightenUniform theUniform = {};
    memcpy(theUniform.mProjection, s.mProjection, sizeof(s.mProjection));
    theUniform.mViewport[0] = (float)s.mViewport.dwX;
    theUniform.mViewport[1] = (float)s.mViewport.dwY;
    theUniform.mViewport[2] = (float)s.mViewport.dwWidth;
    theUniform.mViewport[3] = (float)s.mViewport.dwHeight;
    theUniform.mCount[0] = (float)theLights.size();
    for (size_t i = 0; i < theLights.size(); i++) {
        GXLight& l = theUniform.mLights[i];
        TransformPoint(theLights[i].mPlace, s.mLightView, l.mPlace);
        TransformDirection(theLights[i].mAlong, s.mLightView, l.mAlong);
        l.mPlace[3] = theLights[i].mPlace[3];
        memcpy(l.mColor, theLights[i].mColor, 3 * sizeof(float));
        l.mColor[3] = l.mPlace[3] * kLightReach;
    }
    uint32_t theOffset = Uniform(&theUniform, sizeof(theUniform));
    WGPURenderPassColorAttachment thePicture = ColorAttachment(inTarget->mTargetView, WGPULoadOp_Load);
    WGPURenderPassEncoder thePass = BeginPass(&thePicture, 1, NULL);
    DrawWholeTarget(thePass, s.mLightenPipeline[s.mSamples > 1 ? 1 : 0], s.mLightenGroup, &theOffset);
    EndPass(thePass);
}

// the multisampled scene into its target: the picture resolved, the Z's first sample
static void CopyOut(GXSurfaceData* inTarget)
{
    GXScene& s = sScene;
    WGPURenderPassColorAttachment thePicture = ColorAttachment(s.mPictureView, WGPULoadOp_Load);
    thePicture.resolveTarget = inTarget->mTargetView;
    thePicture.storeOp = WGPUStoreOp_Discard;
    EndPass(BeginPass(&thePicture, 1, NULL));
    WGPURenderPassDepthStencilAttachment theZ = ZAttachment(inTarget->mDepth->mTargetView, WGPULoadOp_Load);
    WGPURenderPassEncoder thePass = BeginPass(NULL, 0, &theZ);
    DrawWholeTarget(thePass, s.mCopyOutPipeline, s.mCopyOutGroup);
    EndPass(thePass);
}

// The shadow map's place: view space -> the map (an orthographic box along the sun's light around the points of what
// is seen), the direction towards the sun, a texel's size in the world, and the box's depth
struct GXShadowBox {
    float mToShadowMap[16];
    float mTowardsSun[3];
    float mTexel;
    float mDepth;
};

static bool PlaceShadowMap(GXShadowBox& outBox)
{
    GXScene& s = sScene;
    // (the points in view; zoomed in so close that none of the ground's is, the ground drawn around the view)
    const std::vector<float>& thePoints = s.mPoints.empty() ? s.mAroundPoints : s.mPoints;
    if (!s.mHasSun || thePoints.empty())
        return false;
    // the sun the map is laid along glides toward the game's (kSunGlide): the game moves its sun a step at each of its
    // ticks (EEPhysics::UpdateWeather), and a scenario's quick day made the shadows jump at the ticks' pace. A light
    // turned by more than kDuskTurn at once (the moon's handing over) is taken at once
    static float sShownSun[3] = {};
    static uint64_t sShownAt = 0;
    uint64_t theNow = PlatTimeMilliseconds64();
    float theFollow = sShownAt ? 1.0f - expf(-(float)(theNow - sShownAt) / (kSunGlide * 1000.0f)) : 1.0f;
    sShownAt = theNow;
    if (Dot(s.mSun, sShownSun) < kDuskTurn)
        theFollow = 1.0f;
    for (int k = 0; k < 3; k++)
        sShownSun[k] += (s.mSun[k] - sShownSun[k]) * theFollow;
    Normalize(sShownSun);
    // the light's axes in view space: along the sun's light, never lower than kLowestSun, and across it
    float theSun[3] = {sShownSun[0], sShownSun[1], sShownSun[2]};
    float theLevel = sqrtf(theSun[0] * theSun[0] + theSun[1] * theSun[1]);
    if (atan2f(-theSun[2], theLevel) < kLowestSun) {
        theSun[0] *= cosf(kLowestSun) / theLevel;
        theSun[1] *= cosf(kLowestSun) / theLevel;
        theSun[2] = -sinf(kLowestSun);
    }
    const float* theCamera = s.mCamera;
    float theAlong[3], theRight[3], theUp[3];
    TransformDirection(theSun, theCamera, theAlong);
    if (!Normalize(theAlong))
        return false;
    // across it: square to the world's up (its x when the sun is overhead), not the view's: turned with the camera,
    // the map's texels turned against the ground and every shadow's edge shimmered while a cutscene's camera turned
    const float kWorldX[3] = {1.0f, 0.0f, 0.0f}, kWorldZ[3] = {0.0f, 0.0f, 1.0f};
    float theWorldUp[3], theWorldX[3];
    TransformDirection(kWorldZ, theCamera, theWorldUp);
    TransformDirection(kWorldX, theCamera, theWorldX);
    Cross(fabsf(Dot(theWorldUp, theAlong)) > 0.95f ? theWorldX : theWorldUp, theAlong, theRight);
    Normalize(theRight);
    Cross(theAlong, theRight, theUp);
    // the points' box in those axes, with room for the ground's triangles that cross its sides
    float theMin[3] = {1e30f, 1e30f, 1e30f}, theMax[3] = {-1e30f, -1e30f, -1e30f};
    for (size_t i = 0; i + 2 < thePoints.size(); i += 3) {
        const float* p = &thePoints[i];
        const float q[3] = {Dot(p, theRight), Dot(p, theUp), Dot(p, theAlong)};
        for (int k = 0; k < 3; k++) {
            theMin[k] = std::min(theMin[k], q[k]);
            theMax[k] = std::max(theMax[k], q[k]);
        }
    }
    for (int k = 0; k < 2; k++) {
        theMin[k] -= 1.5f;
        theMax[k] += 1.5f;
    }
    // Sizes in steps of kShadowSizeStep, held while what is seen still fits and is not two steps smaller (Age of AI's
    // dynamic shadows do the same): a size changed with every step of a moving camera moved every texel against the
    // ground, the shadows flickering. A centre on a grid of texels fixed to the world (the camera's translation is the
    // world's origin): the shadow's texels stay where they are while the camera scrolls, so its edges do not crawl
    static float sHeldSize[2] = {};
    float theSize[2], theCentre[2];
    for (int k = 0; k < 2; k++) {
        const float* theAxis = k ? theUp : theRight;
        float theNeeded = ceilf((theMax[k] - theMin[k]) / kShadowSizeStep) * kShadowSizeStep + 2.0f;
        if (theNeeded > sHeldSize[k] || theNeeded < sHeldSize[k] - 2.0f * kShadowSizeStep)
            sHeldSize[k] = theNeeded;
        theSize[k] = std::max<float>(4.0f, sHeldSize[k]);
        float theTexel = theSize[k] / kShadowMapSize, theOrigin = Dot(theCamera + 12, theAxis);
        theCentre[k] = theOrigin + floorf(((theMin[k] + theMax[k]) * 0.5f - theOrigin) / theTexel + 0.5f) * theTexel;
    }
    // casters may stand towards the sun of what is seen
    float theNear = theMin[2] - kShadowCasterReach, theDepth = theMax[2] + 2.0f - theNear;
    float theHalfWidth = theSize[0] * 0.5f, theHalfHeight = theSize[1] * 0.5f;
    const float theMatrix[16] = {
        theRight[0] / theHalfWidth, theUp[0] / theHalfHeight, theAlong[0] / theDepth, 0.0f,
        theRight[1] / theHalfWidth, theUp[1] / theHalfHeight, theAlong[1] / theDepth, 0.0f,
        theRight[2] / theHalfWidth, theUp[2] / theHalfHeight, theAlong[2] / theDepth, 0.0f,
        -theCentre[0] / theHalfWidth, -theCentre[1] / theHalfHeight, -theNear / theDepth, 1.0f};
    memcpy(outBox.mToShadowMap, theMatrix, sizeof(theMatrix));
    for (int k = 0; k < 3; k++)
        outBox.mTowardsSun[k] = -theAlong[k];
    outBox.mTexel = std::max(theSize[0], theSize[1]) / kShadowMapSize;
    outBox.mDepth = theDepth;
    return true;
}

// the casters into the shadow map; false when there are none (or more than the rings take)
static bool DrawCasters(const GXShadowBox& inBox)
{
    GXScene& s = sScene;
    GXCore& theCore = GXGetCore();
    // what they draw with goes into the rings first, in one piece: a full ring submits, which would lose the offsets
    size_t theCount = s.mCasters.size(), theSlack = theCount * 8 + 4096;
    size_t thePartCount = s.mPartCasters.size();
    size_t theVertexBytes = s.mCasterVertices.size(), theIndexBytes = s.mCasterIndices.size() * 2;
    size_t theUniformBytes = theCount * 256, thePartBytes = (thePartCount + 1) * sizeof(GXPartInstance);
    // (a uniform for each view and cut-out the parts draw with: at most one a part)
    theUniformBytes += thePartCount * 256;
    if ((!theCount && !thePartCount) || theIndexBytes + theSlack > GXCore::kIndexRingSize ||
        theUniformBytes + theSlack > GXCore::kUniformRingSize - 2048 || thePartBytes > GXCore::kPartRingSize)
        return false;
    if (theCore.mVertexOffset + theVertexBytes + theSlack > GXCore::kVertexRingSize ||
        theCore.mIndexOffset + theIndexBytes + theSlack > GXCore::kIndexRingSize ||
        theCore.mUniformOffset + theUniformBytes + theSlack > GXCore::kUniformRingSize - 2048 ||
        theCore.mPartRingOffset + thePartBytes > GXCore::kPartRingSize)
        theCore.Submit();
    struct Offsets { uint32_t mUniform; unsigned long mVertices, mIndices; };
    std::vector<Offsets> theOffsets(theCount);
    for (size_t i = 0; i < theCount; i++) {
        const GXCaster& c = s.mCasters[i];
        GXCasterUniform theUniform = {};
        Multiply(c.mWorldView, inBox.mToShadowMap, theUniform.mToShadowMap);
        theUniform.mCutOut[0] = c.mCutOutAlpha;
        theUniform.mCutOut[1] = c.mCutOut ? 1.0f : 0.0f;
        theOffsets[i].mUniform = Uniform(&theUniform, sizeof(theUniform));
        theOffsets[i].mVertices = theCore.Ring(theCore.mVertexRing, theCore.mVertexOffset, GXCore::kVertexRingSize,
                                               &s.mCasterVertices[c.mVertexOffset], c.mVertexCount * 36, 4);
        if (c.mIndexCount)
            theOffsets[i].mIndices = theCore.Ring(theCore.mIndexRing, theCore.mIndexOffset, GXCore::kIndexRingSize,
                                                  &s.mCasterIndices[c.mIndexOffset], c.mIndexCount * 2, 4);
    }
    // the parts: by view, then cut-out, then triangles; their instances in that order, a uniform a view and cut-out
    // (sorted as small keys, not through the casters themselves: a caster's record is large)
    struct Key {
        GXSurface* mCutOut;
        float mCutOutAlpha;
        unsigned long mView, mIndexOffset, mIndexCount;
        size_t mCaster;
        bool operator<(const Key& o) const
        {
            if (mView != o.mView)
                return mView < o.mView;
            if (mCutOut != o.mCutOut)
                return mCutOut < o.mCutOut;
            if (mCutOutAlpha != o.mCutOutAlpha)
                return mCutOutAlpha < o.mCutOutAlpha;
            if (mIndexOffset != o.mIndexOffset)
                return mIndexOffset < o.mIndexOffset;
            return mIndexCount < o.mIndexCount;
        }
    };
    static std::vector<Key> sKeys;
    sKeys.resize(thePartCount);
    for (size_t i = 0; i < thePartCount; i++) {
        const GXPartCaster& c = s.mPartCasters[i];
        Key theKey = {c.mCutOut, c.mCutOutAlpha, c.mView, c.mIndexOffset, c.mIndexCount, i};
        sKeys[i] = theKey;
    }
    std::sort(sKeys.begin(), sKeys.end());
    std::vector<size_t> theOrder(thePartCount);
    for (size_t i = 0; i < thePartCount; i++)
        theOrder[i] = sKeys[i].mCaster;
    std::vector<GXPartInstance> theInstances(thePartCount);
    std::vector<uint32_t> thePartUniforms(thePartCount);
    for (size_t i = 0; i < thePartCount; i++) {
        const GXPartCaster& c = s.mPartCasters[theOrder[i]];
        theInstances[i] = c.mInstance;
        const GXPartCaster* theBefore = i ? &s.mPartCasters[theOrder[i - 1]] : NULL;
        if (theBefore && theBefore->mCutOut == c.mCutOut && theBefore->mCutOutAlpha == c.mCutOutAlpha &&
            theBefore->mView == c.mView) {
            thePartUniforms[i] = thePartUniforms[i - 1];
            continue;
        }
        GXCasterUniform theUniform = {};
        Multiply(&s.mPartViews[c.mView * 16], inBox.mToShadowMap, theUniform.mToShadowMap);   // (world -> map)
        theUniform.mCutOut[0] = c.mCutOutAlpha;
        theUniform.mCutOut[1] = c.mCutOut ? 1.0f : 0.0f;
        thePartUniforms[i] = Uniform(&theUniform, sizeof(theUniform));
    }
    unsigned long theFirstInstance = 0;
    if (thePartCount)
        theFirstInstance = theCore.Ring(theCore.mPartRing, theCore.mPartRingOffset, GXCore::kPartRingSize,
                                        &theInstances[0], (unsigned long)(thePartCount * sizeof(GXPartInstance)),
                                        sizeof(GXPartInstance)) / sizeof(GXPartInstance);
    WGPURenderPassDepthStencilAttachment theZ = ZAttachment(s.mShadowMapView, WGPULoadOp_Clear);
    WGPURenderPassEncoder thePass = BeginPass(NULL, 0, &theZ);
    wgpuRenderPassEncoderSetPipeline(thePass, s.mCasterPipeline);
    unsigned long theSampler = GXSamplerKey(GXTADDRESS_WRAP, GXTFN_POINT, GXTFG_POINT, GXTFP_NONE);
    for (size_t i = 0; i < theCount; i++) {
        const GXCaster& c = s.mCasters[i];
        GXSurfaceData* theTexture = c.mCutOut ? c.mCutOut->mData->Top() : NULL;
        wgpuRenderPassEncoderSetBindGroup(thePass, 0, theCore.Group(theTexture, theSampler), 1,
                                          &theOffsets[i].mUniform);
        wgpuRenderPassEncoderSetVertexBuffer(thePass, 0, theCore.mVertexRing, theOffsets[i].mVertices,
                                             c.mVertexCount * 36);
        if (c.mIndexCount) {
            wgpuRenderPassEncoderSetIndexBuffer(thePass, theCore.mIndexRing, WGPUIndexFormat_Uint16,
                                                theOffsets[i].mIndices, (c.mIndexCount * 2 + 3) & ~3u);
            wgpuRenderPassEncoderDrawIndexed(thePass, c.mIndexCount, 1, 0, 0, 0);
        } else
            wgpuRenderPassEncoderDraw(thePass, c.mVertexCount, 1, 0, 0);
        if (theTexture)
            theTexture->mUsedSerial = theCore.mSerial;
    }
    if (thePartCount) {
        wgpuRenderPassEncoderSetPipeline(thePass, s.mPartCasterPipeline);
        wgpuRenderPassEncoderSetBindGroup(thePass, 1, theCore.mPartGroup, 0, NULL);
        wgpuRenderPassEncoderSetIndexBuffer(thePass, theCore.mPartIndices, WGPUIndexFormat_Uint16, 0,
                                            GXCore::kPartIndexSize);
        for (size_t i = 0; i < thePartCount;) {
            const GXPartCaster& c = s.mPartCasters[theOrder[i]];
            size_t theEnd = i + 1;
            while (theEnd < thePartCount && thePartUniforms[theEnd] == thePartUniforms[i] &&
                   s.mPartCasters[theOrder[theEnd]].mIndexOffset == c.mIndexOffset &&
                   s.mPartCasters[theOrder[theEnd]].mIndexCount == c.mIndexCount)
                theEnd++;
            GXSurfaceData* theTexture = c.mCutOut ? c.mCutOut->mData->Top() : NULL;
            wgpuRenderPassEncoderSetBindGroup(thePass, 0, theCore.Group(theTexture, theSampler), 1,
                                              &thePartUniforms[i]);
            wgpuRenderPassEncoderDrawIndexed(thePass, c.mIndexCount, (uint32_t)(theEnd - i), c.mIndexOffset / 2, 0,
                                             (uint32_t)(theFirstInstance + i));
            if (theTexture)
                theTexture->mUsedSerial = theCore.mSerial;
            i = theEnd;
        }
    }
    EndPass(thePass);
    return true;
}

// DIAGNOSTIC (opt-in): EE_GX_EFFECTS_LOG=<file> appends what every 300th scene had: its view, its casters and
// points, the sun, whether the shadows were drawn (their share, the map's size) and the occlusion. Shows why a view
// has no shadows, or poor ones.
static void LogScene(bool inShadows, bool inOcclusion)
{
    GXScene& s = sScene;
    static const char* sFile = getenv("EE_GX_EFFECTS_LOG");
    if (!sFile || s.mCount % 300)
        return;
    FILE* theFile = fopen(sFile, "a");
    if (!theFile)
        return;
    fprintf(theFile, "scene %lu: target %lux%lu, view %lu,%lu %lux%lu, %lu casters (%lu KB), %lu points, sun %s "
            "(%.2f %.2f %.2f), shadows %d (share %.2f, map %.1f wide, %.1f deep), occlusion %d\n", s.mCount,
            s.mWidth, s.mHeight, s.mViewport.dwX, s.mViewport.dwY, s.mViewport.dwWidth, s.mViewport.dwHeight,
            (unsigned long)s.mCasters.size(), (unsigned long)(s.mCasterVertices.size() / 1024),
            (unsigned long)(s.mPoints.size() / 3), s.mHasSun ? "yes" : "no", s.mSun[0], s.mSun[1], s.mSun[2],
            inShadows, s.mSunShare, s.mShadowTexel * kShadowMapSize, s.mShadowDepth, inOcclusion);
    fclose(theFile);
}

// The share of the sun shadows' strength now: none with the sun kDuskLow degrees over the horizon, all at kDuskHigh (a
// smooth step), the share moving toward that by at most all of it in kDuskSeconds; back to none when the light turns
// by more than 20 degrees at once (the game hands its light from the sun to the moon), so the moon's shadows come in
// where they fall instead of the sun's swinging round; none while there is no sun. At dusk the shadows fade out and at
// dawn in (Age of AI's dynamic shadows do the same), rather than appearing and going at once. Once a scene
static float SunShare()
{
    GXScene& s = sScene;
    static float sShare = 0.0f;
    static float sLight[3] = {};
    static uint64_t sLast = 0;
    float theTarget = 0.0f;
    if (s.mHasSun) {
        if (Dot(s.mSun, sLight) < kDuskTurn)
            sShare = 0.0f;
        memcpy(sLight, s.mSun, sizeof(sLight));
        float theHeight = asinf(std::min<float>(1.0f, -s.mSun[2])) * 57.29578f;   // (degrees)
        float t = std::min<float>(1.0f, std::max<float>(0.0f, (theHeight - kDuskLow) / (kDuskHigh - kDuskLow)));
        theTarget = t * t * (3.0f - 2.0f * t);
    }
    uint64_t theNow = PlatTimeMilliseconds64();
    float theStep = sLast ? (float)(theNow - sLast) / (kDuskSeconds * 1000.0f) : 1.0f;
    sLast = theNow;
    if (sShare < theTarget)
        sShare = std::min<float>(theTarget, sShare + theStep);
    else
        sShare = std::max<float>(theTarget, sShare - theStep);
    s.mSunShare = sShare;
    return sShare;
}

// the sun shadows and the ambient occlusion, multiplied into the target
// (inReceivers: the pass that darkens the receivers drawn since the world's, by the world's shadows)
static void Darken(GXSurfaceData* inTarget, bool inReceivers = false)
{
    GXScene& s = sScene;
    if (inReceivers) {
        if (!s.mHasShadows)
            return;
        GXDarkenUniform theShadows = s.mShadows;
        theShadows.mOcclusion[0] = 0.0f;
        theShadows.mOcclusion[3] = 1.0f;
        uint32_t theAt = Uniform(&theShadows, sizeof(theShadows));
        WGPURenderPassColorAttachment theColor = ColorAttachment(inTarget->mTargetView, WGPULoadOp_Load);
        WGPURenderPassEncoder theDarkening = BeginPass(&theColor, 1, NULL);
        DrawWholeTarget(theDarkening, s.mDarkenPipeline[s.mSamples > 1 ? 1 : 0], s.mDarkenGroup, &theAt);
        EndPass(theDarkening);
        return;
    }
    GXDarkenUniform theUniform = {};
    memcpy(theUniform.mProjection, s.mProjection, sizeof(s.mProjection));
    theUniform.mViewport[0] = (float)s.mViewport.dwX;
    theUniform.mViewport[1] = (float)s.mViewport.dwY;
    theUniform.mViewport[2] = (float)s.mViewport.dwWidth;
    theUniform.mViewport[3] = (float)s.mViewport.dwHeight;
    GXShadowBox theBox;
    float theShare = sEffects.mSunShadows ? SunShare() : 0.0f;
    bool theShadows = theShare > 0.0f && PlaceShadowMap(theBox) && DrawCasters(theBox);
    if (theShadows) {
        memcpy(theUniform.mToShadowMap, theBox.mToShadowMap, sizeof(theBox.mToShadowMap));
        memcpy(theUniform.mSun, theBox.mTowardsSun, sizeof(theBox.mTowardsSun));
        theUniform.mSun[3] = kShadowStrength * theShare;
        s.mShadowTexel = theBox.mTexel;
        s.mShadowDepth = theBox.mDepth;
        theUniform.mShadow[0] = 1.0f / kShadowMapSize;
        theUniform.mShadow[1] = theBox.mTexel * kShadowNormalOffset;
        theUniform.mShadow[2] = 0.03f / theBox.mDepth;
        theUniform.mShadow[3] = 1.0f;
    }
    s.mHasShadows = theShadows;   // (kept for the receivers: GXSceneShade)
    s.mShadows = theUniform;
    bool theOcclusion = sEffects.mAmbientOcclusion;
    if (theOcclusion) {
        theUniform.mOcclusion[0] = 1.0f;
        theUniform.mOcclusion[1] = kOcclusionStrength;
        theUniform.mOcclusion[2] = kOcclusionRadius;
    }
    LogScene(theShadows, theOcclusion);
    if (!theShadows && !theOcclusion)
        return;
    uint32_t theOffset = Uniform(&theUniform, sizeof(theUniform));
    int m = s.mSamples > 1 ? 1 : 0;
    if (theOcclusion) {
        WGPURenderPassColorAttachment theMap = ColorAttachment(s.mOcclusionView, WGPULoadOp_Clear);
        WGPURenderPassEncoder thePass = BeginPass(&theMap, 1, NULL);
        DrawWholeTarget(thePass, s.mOcclusionPipeline[m], s.mOcclusionGroup, &theOffset);
        EndPass(thePass);
    }
    WGPURenderPassColorAttachment thePicture = ColorAttachment(inTarget->mTargetView, WGPULoadOp_Load);
    WGPURenderPassEncoder thePass = BeginPass(&thePicture, 1, NULL);
    DrawWholeTarget(thePass, s.mDarkenPipeline[m], s.mDarkenGroup, &theOffset);
    EndPass(thePass);
}

// FXAA: the target copied, and drawn again from the copy
static void Smooth(GXSurfaceData* inTarget)
{
    GXScene& s = sScene;
    if (!s.mCopy) {
        s.mCopy = CreateTexture(s.mWidth, s.mHeight, WGPUTextureFormat_BGRA8Unorm, 1,
                                WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst, s.mCopyView);
        if (!s.mCopy)
            return;
        WGPUBindGroupEntry theEntries[3] = {TextureBinding(0, s.mCopyView), {}, TextureBinding(2, s.mDepthView)};
        theEntries[1].binding = 1;
        theEntries[1].sampler = s.mBlend;
        s.mSmoothGroup = CreateGroup(s.mSmoothLayout, theEntries, 3);
    }
    WGPUTexelCopyTextureInfo theFrom = {}, theTo = {};
    theFrom.texture = inTarget->mTexture;
    theTo.texture = s.mCopy;
    WGPUExtent3D theSize = {(uint32_t)s.mWidth, (uint32_t)s.mHeight, 1};
    wgpuCommandEncoderCopyTextureToTexture(Encoder(), &theFrom, &theTo, &theSize);
    WGPURenderPassColorAttachment thePicture = ColorAttachment(inTarget->mTargetView, WGPULoadOp_Load);
    WGPURenderPassEncoder thePass = BeginPass(&thePicture, 1, NULL);
    DrawWholeTarget(thePass, s.mSmoothPipeline, s.mSmoothGroup);
    EndPass(thePass);
}

// whether the open scene is the 3D view (GXScene's kSmallestViewPart)
static bool IsWholeView(GXSurfaceData* inTarget)
{
    GXScene& s = sScene;
    unsigned long long theView = (unsigned long long)s.mViewport.dwWidth * s.mViewport.dwHeight;
    return theView * kSmallestViewPart >= (unsigned long long)inTarget->mWidth * inTarget->mHeight;
}

// a multisampled scene's picture and Z again as its target's, after a pass on the target (the depth and the normal
// begin empty again: what they held is used)
static void CopyIn(GXSurfaceData* inTarget)
{
    GXScene& s = sScene;
    WGPURenderPassColorAttachment theColors[3] = {ColorAttachment(s.mPictureView, WGPULoadOp_Clear),
                                                  ColorAttachment(s.mDepthView, WGPULoadOp_Clear),
                                                  ColorAttachment(s.mNormalView, WGPULoadOp_Clear)};
    WGPURenderPassDepthStencilAttachment theZ = ZAttachment(s.mZView, WGPULoadOp_Clear);
    WGPURenderPassEncoder thePass = BeginPass(theColors, 3, &theZ);
    DrawWholeTarget(thePass, s.mCopyInPipeline, s.mCopyInGroup);
    EndPass(thePass);
}

// The one who draws the 3D view says where it is in it (GXEFFECT_SHADE). GXSHADE_WORLD: the world is drawn, and what
// comes next is laid over it (a health bar, a beam, the water); the shadows, the occlusion and the lights are the
// world's, so they darken and light it now, and what is drawn after it is drawn over the darkened picture, in the
// order it comes. GXSHADE_RECEIVERS: what was drawn since without writing Z while GXEFFECT_RECEIVER was on (the
// water) takes the world's shadows, each pixel by the draw's alpha. The scene goes on: a multisampled one is
// resolved for the pass and begun again from its target
void GXSceneShade(unsigned long inWhat)
{
    GXScene& s = sScene;
    GXSurfaceData* theTarget = s.mTarget;
    if (!theTarget || !(sEffects.mSunShadows || sEffects.mAmbientOcclusion || sEffects.mFireLight))
        return;
    bool theWorld = inWhat == GXSHADE_WORLD;
    if (theWorld ? s.mShaded : !s.mHasShadows)
        return;
    if (!IsWholeView(theTarget))
        return;
    GXGetCore().EndPass();
    if (s.mSamples > 1)
        CopyOut(theTarget);
    if (theWorld) {
        if (sEffects.mSunShadows || sEffects.mAmbientOcclusion)
            Darken(theTarget);
        else
            s.mHasShadows = false;   // (no shadows this frame: the receivers take none of a frame before)
        // what the frame before drew added to its picture after its world was lit lights this world
        s.mGlows.insert(s.mGlows.end(), s.mGlowsAfter.begin(), s.mGlowsAfter.end());
        s.mLines.insert(s.mLines.end(), s.mLinesAfter.begin(), s.mLinesAfter.end());
        s.mGlowsAfter.clear();
        s.mLinesAfter.clear();
        Lighten(theTarget);
        s.mGlows.clear();
        s.mLines.clear();
        s.mMerge = kLightMerge;
        s.mShaded = true;
    } else
        Darken(theTarget, true);
    if (s.mSamples > 1)
        CopyIn(theTarget);
    theTarget->mUsedSerial = theTarget->mDepth->mUsedSerial = GXGetCore().mSerial;
}

void GXSceneEnd()
{
    GXScene& s = sScene;
    GXSurfaceData* theTarget = s.mTarget;
    if (!theTarget)
        return;
    GXGetCore().EndPass();
    if (s.mSamples > 1)
        CopyOut(theTarget);
    if (s.mShaded) {
        // (its world is darkened and lit: GXSceneShade) what was drawn added to the picture since is the next
        // frame's light
        s.mGlowsAfter.swap(s.mGlows);
        s.mLinesAfter.swap(s.mLines);
    } else if (IsWholeView(theTarget)) {
        if (sEffects.mSunShadows || sEffects.mAmbientOcclusion)
            Darken(theTarget);
        Lighten(theTarget);
    }
    if (sEffects.mAntiAlias == GXAA_FXAA)
        Smooth(theTarget);
    theTarget->mUsedSerial = theTarget->mDepth->mUsedSerial = GXGetCore().mSerial;
    s.mTarget = NULL;
    s.mShaded = false;
    s.mCount++;
    ClearNotes();
}

void GXSceneEndFor(GXSurfaceData* inSurface)
{
    GXScene& s = sScene;
    if (s.mTarget && (inSurface == s.mTarget || inSurface == s.mTarget->mDepth))
        GXSceneEnd();
}

void GXSceneForget(GXSurfaceData* inSurface)
{
    GXScene& s = sScene;
    if (s.mTarget && (inSurface == s.mTarget || inSurface == s.mTarget->mDepth)) {
        GXGetCore().EndPass();   // going away mid-scene: what was drawn is dropped
        s.mTarget = NULL;
        ClearNotes();
    }
    if (inSurface == s.mOwner || inSurface == s.mOwnerZ)
        ReleaseResources();
}
