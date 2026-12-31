// GX effects (include/gx/GX.h GXEFFECT): what GX draws besides Direct3D 7's picture. Per-pixel lighting is the
// fixed-function shader's (GXDevice.cpp). This file has the scene (GXInternal.h): the 3D view of a frame, drawn with
// each pixel's view-space depth and normal besides the picture, multisampled with antialiasing. When the scene ends
// the target is darkened by the sun shadows (shadow maps of the lit draws, cascaded by distance) and
// the ambient occlusion (the ground around what stands on it).
//
// The approach follows Empire Earth Re-Vision's Direct3D 11 renderer (MIT licence, Copyright (c) Muatasim2272). A
// draw tells what it is by its state: lit, it is a unit, a building or a tree; unlit, the ground or water. The game
// gives the ground and its objects different projections into one view space, so positions come from a target of
// view-space depths, not from the Z buffer. The sun shadows' light is the game's light of the hour (GXSetSunLight).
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
    return inEffect >= GXEFFECT_ANTIALIAS && inEffect <= GXEFFECT_WATERREFLECTIONS;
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
        if (inValue == GXSHADE_WORLD)
            GXDrawReflection();   // (the world is whole: the water's reflection is drawn of it, in the same break)
        return GX_OK;
    }
    if (inEffect == GXEFFECT_RECEIVER) {   // (the next draws')
        sEffects.mReceiver = inValue != 0;
        return GX_OK;
    }
    if (inEffect == GXEFFECT_CASTER) {   // (the next draws': the parts waiting are drawn first, above)
        sEffects.mCaster = inValue != 0;
        sEffects.mCasterShadows = inValue == 1;   // (2: into the water's reflection only)
        return GX_OK;
    }
    if (inEffect == GXEFFECT_DECAL) {   // (the next draws')
        sEffects.mDecal = inValue != 0;
        return GX_OK;
    }
    if (inEffect == GXEFFECT_TEXTUREFILTER) {   // (the next draws' too)
        sEffects.mTextureFilter = inValue != 0;
        GXLog("GX: effect %lu is %lu", inEffect, inValue);
        return GX_OK;
    }
    if (inEffect == GXEFFECT_WATERREFLECTIONS) {   // (the next frames': the scene's draws are drawn as they were)
        sEffects.mWaterReflections = inValue != 0;
        GXLog("GX: effect %lu is %lu", inEffect, inValue);
        return GX_OK;
    }
    GXEffects theEffects = sEffects;
    switch (inEffect) {
    case GXEFFECT_ANTIALIAS: theEffects.mAntiAlias = std::min<unsigned long>(inValue, GXAA_MSAA4); break;
    case GXEFFECT_AMBIENTOCCLUSION: theEffects.mAmbientOcclusion = inValue != 0; break;
    case GXEFFECT_PIXELLIGHTING: theEffects.mPixelLighting = inValue != 0; break;
    case GXEFFECT_SUNSHADOWS: theEffects.mSunShadows = std::min<unsigned long>(inValue, GXSUNSHADOWS_HIGH); break;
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
@group(1) @binding(0) var smp: sampler;
struct VOut { @builtin(position) pos: vec4f, @location(0) uv: vec2f };
@vertex fn vertex_main(@location(0) pos: vec3f, @location(1) uv: vec2f) -> VOut {
    return VOut(u.toShadowMap * vec4f(pos, 1.0), uv);
}
// a model's part (GXDevice::DrawPart): its vertices in the parts' pool, 9 words each, and its instance, whose
// transform is its world one (the uniform's then takes world space to the shadow map: the view's and the map's)
struct Part { world: mat4x4f, diffuse: vec4f, ambient: vec4f, frames: vec4u };
@group(2) @binding(0) var<storage, read> partVertices: array<u32>;
@group(2) @binding(1) var<storage, read> parts: array<Part>;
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
// the type of the scene's depth and normal: multisampled or not; SAMPLE_COUNT their samples (a pixel is what its first
// drew, but where its samples drew other things, an edge, the shadows are each sample's)
static const char* const kDarkenShader = R"WGSL(
struct Scene {
    toShadowMap: array<mat4x4f, 8>,   // view space -> each cascade's map (kMaxCascades)
    cascade: array<vec4f, 8>,         // each one's texel (uv); normal offset; depth bias; drawn (1) or not (0)
    box: array<vec4f, 8>,             // and its map's width, depth and texel in the world
    projection: vec4f,      // the 3D view's projection: _11 _22 _31 _32
    viewport: vec4f,        // and its viewport: x, y, width, height
    sun: vec4f,             // towards the sun in view space; its light's brightness
    light: vec4f,           // the ambient light's brightness; the part of the sun's share a shadow takes
    shadow: vec4f,          // shadows on; the part of a map's sides blended into the next cascade; the cascades; an
                            // object's depth bias in texels times its slope (kShadowSlopeBias)
    occlusion: vec4f,       // occlusion on; its strength; its radius; the receivers only (GXSHADE_RECEIVERS)
};
@group(0) @binding(0) var<uniform> u: Scene;
@group(0) @binding(1) var depths: SCENE;
@group(0) @binding(2) var normals: SCENE;
@group(0) @binding(3) var shadowMap: texture_depth_2d_array;
@group(0) @binding(4) var shadowCompare: sampler_comparison;
@group(0) @binding(5) var occlusionMap: texture_2d<f32>;

// what the scene drew at a pixel: its view-space depth (0: nothing) and normal, whether a lit draw (an object: a
// unit, a building, a tree) or an unlit one (the ground) drew it, and how much of the pixel a receiver's draw is
// (the water: its alpha; 0 for anything else)
struct Drawn { z: f32, normal: vec3f, object: bool, ground: bool, receiver: f32 };
fn drawn(ip: vec2i) -> Drawn {
    return drawn_sample(ip, 0);
}

// what one of a pixel's samples drew (multisampled: sample s of SAMPLE_COUNT; else s is 0)
fn drawn_sample(ip: vec2i, s: i32) -> Drawn {
    let z = textureLoad(depths, ip, s).x;
    let n = textureLoad(normals, ip, s);
    return Drawn(z, normalize(n.xyz * 2.0 - vec3f(1.0)), z > 0.0 && n.w >= 0.75, z > 0.0 && n.w < 0.75,
                 select(0.0, clamp(n.w / 0.49, 0.0, 1.0), z > 0.0 && n.w < 0.495));
}

// A pixel's turn in a 4x4 pattern (Bayer's): the spirals and discs a pixel samples with are turned by it, and a mean
// over any 4x4 block of pixels has each of the 16 turns once, so the pattern cancels out
fn pattern_turn(ip: vec2i) -> f32 {
    var bayer = array<f32, 16>(0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    return (bayer[u32(ip.x & 3) + u32(ip.y & 3) * 4u] + 0.5) * (6.2831853 / 16.0);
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
    let turn = pattern_turn(ip);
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

// A view-space point with normal N in cascade c's map: its place (uv), its depth less the bias, and how far inside
// the map it is, in parts of the map (below 0: outside it, or the cascade not drawn). Outside also when the point is
// beyond the map's depth, before or behind its box along the light: a map holds the casters of its own band of
// distance only, and a point of a farther band that lined up with a nearer box across the light came out lit, and
// flickered with that box from frame to frame. Only an object (a unit, a
// building, a tree) can shadow itself, as only objects are drawn into the maps: its point is moved out along its
// normal and its depth back, both by the cascade's texels and the more the more the sun grazes it. The ground's is
// taken as it is, so a shadow meets what casts it, with no gap at a foot and no lit ring around a unit. Inside means
// with all its taps inside (2 texels): past a map's side a tap reads the side's texels
fn in_cascade(c: u32, P: vec3f, N: vec3f, facing: f32, object: bool) -> vec4f {
    let k = u.cascade[c];
    var Q = P;
    var bias = 0.0;
    if (object) {
        let slope = min(sqrt(max(1.0 - facing * facing, 0.0)) / max(facing, 0.05), 10.0);   // (tan of the angle)
        Q = P + N * (k.y * (1.5 - facing));
        bias = k.z + u.box[c].z * u.shadow.w * slope / u.box[c].y;
    }
    let L = u.toShadowMap[c] * vec4f(Q, 1.0);
    let uv = vec2f(L.x * 0.5 + 0.5, 0.5 - L.y * 0.5);
    let inside = min(min(uv.x, uv.y), min(1.0 - uv.x, 1.0 - uv.y)) - 2.0 * k.x;   // (the taps reach 2 texels out)
    return vec4f(uv, min(L.z - bias, 1.0), select(-1.0, inside, k.w > 0.0 && L.z >= 0.0 && L.z <= 1.0));
}

// the share of the sun's light that reaches a place in cascade c's map: 16 compared taps (an edge a few texels wide)
fn taps(c: u32, at: vec4f) -> f32 {
    var lit = 0.0;
    for (var j = 0; j < 4; j = j + 1) {
        for (var i = 0; i < 4; i = i + 1) {
            lit = lit + textureSampleCompareLevel(shadowMap, shadowCompare,
                                                  at.xy + (vec2f(f32(i), f32(j)) - 1.5) * u.cascade[c].x, c, at.z);
        }
    }
    return lit / 16.0;
}

// What a view-space point with normal N keeps of its light in the sun's shadows (object: a unit's, a building's, a
// tree's): behind a caster it loses the sun's share of its light, the sun's light on it against the ambient light (the
// moon's shadows a part of it: kMoonShare), and keeps the ambient's. A surface turned away from the sun has no sun's
// light to lose; one it grazes, little: a shadow fades as it rounds a slope, where a fixed share of all the light made
// the slope's far side the brighter, cut off along its triangles' edges. From the first cascade (the sharpest) whose
// map has the point, blended into the next one's over the last part of its map
fn sunlight(P: vec3f, N: vec3f, object: bool) -> f32 {
    let facing = dot(N, u.sun.xyz);
    if (facing <= 0.0) { return 1.0; }
    let direct = u.sun.w * facing;
    let share = direct / max(u.light.x + direct, 1e-4) * u.light.y;
    let count = u32(u.shadow.z);
    for (var c = 0u; c < count; c = c + 1u) {
        let at = in_cascade(c, P, N, facing, object);
        if (at.w < 0.0) { continue; }
        var lit = taps(c, at);
        let own = clamp(at.w / u.shadow.y, 0.0, 1.0);
        if (own < 1.0 && c + 1u < count) {
            let next = in_cascade(c + 1u, P, N, facing, object);
            if (next.w >= 0.0) { lit = mix(taps(c + 1u, next), lit, own); }
        }
        return 1.0 - (1.0 - lit) * share;
    }
    return 1.0;
}

// whether a pixel's samples drew other things than its first (here): an edge, multisampled
fn is_edge(ip: vec2i, here: Drawn) -> bool {
    var edge = false;
    for (var i = 1; i < SAMPLE_COUNT; i = i + 1) {
        let there = drawn_sample(ip, i);
        edge = edge || there.object != here.object || abs(there.z - here.z) > here.z * 0.02;
    }
    return edge;
}

// The sun's light on a pixel (here: what its first sample drew): by that sample's, or where its samples drew other
// things (an edge, multisampled), the mean of each sample's, as the picture's colour there is the mean of theirs. By
// the first alone, a wall turned from the sun kept the ground in front of it unshadowed along its foot
fn pixel_light(p: vec2f, ip: vec2i, here: Drawn) -> f32 {
    var light = sunlight(view_position(p, here.z), here.normal, here.object);
    if (!is_edge(ip, here)) { return light; }
    for (var i = 1; i < SAMPLE_COUNT; i = i + 1) {
        let there = drawn_sample(ip, i);
        if (there.z > 0.0) {
            light = light + sunlight(view_position(p, there.z), there.normal, there.object);
        } else {
            light = light + 1.0;
        }
    }
    return light / f32(SAMPLE_COUNT);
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
    if (u.shadow.x > 0.0) { keep = pixel_light(pos.xy, ip, here); }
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

static const unsigned long kMaxCascades = 8;         // the sun shadows' maps at most (kDarkenShader's arrays)

struct GXCasterUniform {
    float mToShadowMap[16];
    float mCutOut[4];
};

struct GXDarkenUniform {
    float mToShadowMap[kMaxCascades][16];
    float mCascade[kMaxCascades][4];
    float mBox[kMaxCascades][4];
    float mProjection[4], mViewport[4], mSun[4], mLight[4], mShadow[4], mOcclusion[4];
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
static const float kCascadeSpread = 0.75f;           // the cascades' bands of distance: this much of the way from even
                                                     // lengths to growing ones (each the last's times the same)
static const float kCascadeOverlap = 0.1f;           // a band's map also fits what is this share of its length past it
static const float kCascadeBlend = 0.05f;            // the part of a map's sides blended into the next cascade's
// the sun shadows' levels (GXSUNSHADOWS_*): their cascades and each one's map's size
struct GXShadowLevel {
    unsigned long mCascades;
    unsigned long mMapSize;
};
static const GXShadowLevel kShadowLevels[GXSUNSHADOWS_HIGH] = {{4, 2048}, {8, 4096}};
static const float kLowestSun = 0.5235988f;          // 30 degrees: a lower sun would stretch every shadow
static const float kShadowCasterReach = 40.0f;       // how far towards the sun of what is seen a caster may stand
static const float kShadowDistance = 70.0f;          // what is farther than this past the nearest ground seen has no
                                                     // shadows (PlaceShadowMap)
static const float kFarthestPoint = 1000.0f;         // a point farther from the camera than this is not noted
static const float kShadowSlopeBias = 2.0f;          // an object's depth pushed back by this many texels times its
                                                     // slope to the sun (in_cascade)
static const float kShadowNormalOffset = 3.0f;       // a receiver's point moved out along its normal, in map texels
static const float kLightTurn = 0.94f;               // a light turned by more than 20 degrees at once is another light
static const float kMoonShare = 0.75f;               // the moon's shadows: this part of what its light gives them
static const float kOcclusionStrength = 0.6f;
static const float kOcclusionRadius = 1.0f;          // in world units (a citizen is about 1 tall)
static const size_t kMaxShadowPoints = 262144;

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
    WGPUTextureView mCascadeViews[kMaxCascades] = {};    // the shadow map's layers, a cascade each (drawn into)
    unsigned long mMapLevel = 0;                         // the GXSUNSHADOWS the shadow map is made for (ShadowMaps)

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
    // the camera: the view matrix of the draw with the largest viewport, the world's (the sun's light goes into view
    // space by it)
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
    // the last shadow maps' widths (0: a cascade not drawn), and the shadows' share (SunShare): LogScene
    float mCascadeWidths[kMaxCascades] = {};
    float mSunShare = 0.0f;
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
        GXGetCore().ReleaseGroup(ioGroup);
    ioGroup = NULL;
}

WGPUTexture GXCreateTexture(unsigned long inWidth, unsigned long inHeight, WGPUTextureFormat inFormat,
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
    return GXGetCore().CreateGroupChecked(theDescriptor);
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
// (Undefined: none), vertices from a buffer (NULL: none, the whole-target triangle)
static WGPURenderPipeline CreatePipeline(WGPUBindGroupLayout inGroupLayout, WGPUShaderModule inShader,
                                         const char* inFragment, const WGPUColorTargetState* inTargets,
                                         size_t inTargetCount, WGPUCompareFunction inZCompare, unsigned long inSamples,
                                         const WGPUVertexBufferLayout* inVertices = NULL, bool inParts = false)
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

// The shadow map for a level of the sun shadows (GXSUNSHADOWS_*): a layer a cascade, sampled as an array and drawn into
// one by one, made again when the level is another. A high level's that cannot be made (the video memory) is the
// standard's. True when it was made again
static bool ShadowMaps(unsigned long inLevel)
{
    GXScene& s = sScene;
    if (s.mMapLevel == inLevel)
        return false;
    for (unsigned long k = 0; k < kMaxCascades; k++)
        Release(s.mCascadeViews[k]);
    Release(s.mShadowMapView);
    Release(s.mShadowMap);
    s.mMapLevel = 0;
    const GXShadowLevel& theLevel = kShadowLevels[inLevel - 1];
    WGPUTextureDescriptor theMaps = {};
    theMaps.dimension = WGPUTextureDimension_2D;
    theMaps.size.width = theMaps.size.height = theLevel.mMapSize;
    theMaps.size.depthOrArrayLayers = theLevel.mCascades;
    theMaps.mipLevelCount = 1;
    theMaps.sampleCount = 1;
    theMaps.format = WGPUTextureFormat_Depth32Float;
    theMaps.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
    s.mShadowMap = wgpuDeviceCreateTexture(GXGetCore().mDevice, &theMaps);
    if (!s.mShadowMap) {
        GXLog("GX: the sun shadows' %lu maps of %lu texels could not be made", theLevel.mCascades,
              theLevel.mMapSize);
        return inLevel != GXSUNSHADOWS_STANDARD && ShadowMaps(GXSUNSHADOWS_STANDARD);
    }
    WGPUTextureViewDescriptor theLayers = {};
    theLayers.format = theMaps.format;
    theLayers.dimension = WGPUTextureViewDimension_2DArray;
    theLayers.mipLevelCount = 1;
    theLayers.arrayLayerCount = theLevel.mCascades;
    theLayers.aspect = WGPUTextureAspect_All;
    s.mShadowMapView = wgpuTextureCreateView(s.mShadowMap, &theLayers);
    theLayers.dimension = WGPUTextureViewDimension_2D;
    theLayers.arrayLayerCount = 1;
    for (unsigned long k = 0; k < theLevel.mCascades; k++) {
        theLayers.baseArrayLayer = k;
        s.mCascadeViews[k] = wgpuTextureCreateView(s.mShadowMap, &theLayers);
    }
    s.mMapLevel = inLevel;
    GXLog("GX: the sun shadows' maps: %lu of %lu texels", theLevel.mCascades, theLevel.mMapSize);
    return true;
}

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
    // (the casters' depth as it is, no bias: the darkening biases the surfaces that can shadow themselves, in_cascade)
    s.mCasterPipeline = CreatePipeline(NULL, theShader, "fragment_main", NULL, 0, WGPUCompareFunction_Less, 1,
                                       &theVertices, false);
    s.mPartCasterPipeline = CreatePipeline(NULL, theShader, "fragment_main", NULL, 0, WGPUCompareFunction_Less, 1,
                                           NULL, true);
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
        theEntries[3].texture.viewDimension = WGPUTextureViewDimension_2DArray;   // (a layer a cascade)
        theEntries[4].binding = 4;
        theEntries[4].visibility = WGPUShaderStage_Fragment;
        theEntries[4].sampler.type = WGPUSamplerBindingType_Comparison;
        theEntries[5] = TextureEntry(5, WGPUTextureSampleType_UnfilterableFloat, false);
        s.mDarkenLayout[m] = CreateLayout(theEntries, 6);
        std::string theSource = theWholeTarget + kDarkenShader;
        for (size_t p; (p = theSource.find("SCENE")) != std::string::npos;)
            theSource.replace(p, 5, m ? "texture_multisampled_2d<f32>" : "texture_2d<f32>");
        for (size_t p; (p = theSource.find("SAMPLE_COUNT")) != std::string::npos;)
            theSource.replace(p, 12, m ? "4" : "1");   // (GXAA_MSAA4's)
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
    if (!ShadowMaps(GXSUNSHADOWS_STANDARD))
        return false;
    s.mNoOcclusion = GXCreateTexture(1, 1, WGPUTextureFormat_R8Unorm, 1, WGPUTextureUsage_TextureBinding,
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

// the bindings of the occlusion and darkening passes, with the occlusion map the pass reads (the
// passes that draw them bind a texture of their own: GXScene::mNoOcclusion)
static WGPUBindGroup DarkenGroup(WGPUTextureView inOcclusion)
{
    GXScene& s = sScene;
    WGPUBindGroupEntry theEntries[6] = {};
    theEntries[0].binding = 0;
    theEntries[0].buffer = GXGetCore().mUniformRing;
    theEntries[0].size = sizeof(GXDarkenUniform);
    theEntries[1] = TextureBinding(1, s.mDepthView);
    theEntries[2] = TextureBinding(2, s.mNormalView);
    theEntries[3] = TextureBinding(3, s.mShadowMapView);
    theEntries[4].binding = 4;
    theEntries[4].sampler = s.mShadowCompare;
    theEntries[5] = TextureBinding(5, inOcclusion);
    return CreateGroup(s.mDarkenLayout[s.mSamples > 1 ? 1 : 0], theEntries, 6);
}

// Retry missing groups without reallocating the scene textures. MSAA must be able to copy in both
// directions before Open clears any attachments. Lighting and shadows can each skip a pass.
static bool SceneGroups()
{
    GXScene& s = sScene;
    bool theMultisampled = s.mSamples > 1;
    if (theMultisampled) {
        if (!s.mCopyInGroup) {
            WGPUBindGroupEntry theCopyIn[2] = {TextureBinding(0, s.mOwner->mView), TextureBinding(1, s.mOwnerZ->mView)};
            s.mCopyInGroup = CreateGroup(s.mCopyInLayout, theCopyIn, 2);
        }
        if (!s.mCopyInGroup)
            return false;
        if (!s.mCopyOutGroup) {
            WGPUBindGroupEntry theCopyOut = TextureBinding(0, s.mZView);
            s.mCopyOutGroup = CreateGroup(s.mCopyOutLayout, &theCopyOut, 1);
        }
        if (!s.mCopyOutGroup)
            return false;
    }
    if (!s.mOcclusionGroup && s.mShadowMapView && s.mShadowCompare)
        s.mOcclusionGroup = DarkenGroup(s.mNoOcclusionView);
    if (!s.mDarkenGroup && s.mShadowMapView && s.mShadowCompare)
        s.mDarkenGroup = DarkenGroup(s.mOcclusionView);
    if (!s.mLightenGroup) {
        WGPUBindGroupEntry theLighten[3] = {{}, TextureBinding(1, s.mDepthView), TextureBinding(2, s.mNormalView)};
        theLighten[0].binding = 0;
        theLighten[0].buffer = GXGetCore().mUniformRing;
        theLighten[0].size = sizeof(GXLightenUniform);
        s.mLightenGroup = CreateGroup(s.mLightenLayout[theMultisampled ? 1 : 0], theLighten, 3);
    }
    return true;
}

// the scene's textures for a target and a sample count, made again when they are another's
static bool Resources(GXSurfaceData* inTarget, unsigned long inSamples)
{
    GXScene& s = sScene;
    GXSurfaceData* theTargetZ = inTarget->mDepth;
    unsigned long theWidth = inTarget->mWidth, theHeight = inTarget->mHeight;
    if (s.mOwner == inTarget && s.mOwnerZ == theTargetZ && s.mWidth == theWidth && s.mHeight == theHeight &&
        s.mSamples == inSamples)
        return SceneGroups();
    ReleaseResources();
    if (!theWidth || !theHeight)
        return false;
    bool theMultisampled = inSamples > 1;
    WGPUTextureUsage theUsage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
    if (theMultisampled) {
        s.mPicture = GXCreateTexture(theWidth, theHeight, WGPUTextureFormat_BGRA8Unorm, inSamples,
                                     WGPUTextureUsage_RenderAttachment, s.mPictureView);
        s.mZ = GXCreateTexture(theWidth, theHeight, WGPUTextureFormat_Depth32Float, inSamples, theUsage, s.mZView);
    }
    s.mDepth = GXCreateTexture(theWidth, theHeight, kGXSceneDepthFormat, inSamples, theUsage, s.mDepthView);
    s.mNormal = GXCreateTexture(theWidth, theHeight, kGXSceneNormalFormat, inSamples, theUsage, s.mNormalView);
    s.mOcclusion = GXCreateTexture(theWidth, theHeight, WGPUTextureFormat_R8Unorm, 1, theUsage, s.mOcclusionView);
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
    GXLog("GX: scene textures %lux%lu, %lu sample%s", theWidth, theHeight, inSamples, theMultisampled ? "s" : "");
    return SceneGroups();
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

// a view-space point of what is drawn: inside the view (by its draw's projection), the shadow maps have to cover it
// (as far as PlaceShadowMap's kShadowDistance). inAround: a ground point before the camera but out of view is kept
// apart, for a view too close to the ground to hold any of its points
static void NotePoint(const float* inPoint, const float* inProjection, bool inAround = false)
{
    GXScene& s = sScene;
    float z = inPoint[2];
    if (z < 0.5f || z > kFarthestPoint || s.mPoints.size() >= kMaxShadowPoints * 3)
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

// the viewport, the projection and the camera of a draw into the scene: the largest viewport's
static void NoteView(const GXVIEWPORT& inViewport, const float* inProjection, const float* inView)
{
    GXScene& s = sScene;
    const GXVIEWPORT& v = inViewport;
    if ((unsigned long long)v.dwWidth * v.dwHeight >= (unsigned long long)s.mViewport.dwWidth * s.mViewport.dwHeight) {
        s.mViewport = v;
        s.mProjection[0] = inProjection[0];
        s.mProjection[1] = inProjection[5];
        s.mProjection[2] = inProjection[8];
        s.mProjection[3] = inProjection[9];
        memcpy(s.mCamera, inView, sizeof(s.mCamera));
    }
}

void GXSceneNotePart(const GXScenePart& inPart)
{
    GXScene& s = sScene;
    if (!s.mTarget)
        return;
    NoteView(*inPart.mViewport, inPart.mProjection, inPart.mView);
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
    NoteView(*inDraw.mViewport, inDraw.mProjection, inDraw.mView);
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
    if (!s.mLightenGroup || (s.mGlows.empty() && s.mLines.empty()))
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
    if (!s.mCopyOutGroup)
        return;
    WGPURenderPassColorAttachment thePicture = ColorAttachment(s.mPictureView, WGPULoadOp_Load);
    thePicture.resolveTarget = inTarget->mTargetView;
    thePicture.storeOp = WGPUStoreOp_Discard;
    EndPass(BeginPass(&thePicture, 1, NULL));
    WGPURenderPassDepthStencilAttachment theZ = ZAttachment(inTarget->mDepth->mTargetView, WGPULoadOp_Load);
    WGPURenderPassEncoder thePass = BeginPass(NULL, 0, &theZ);
    DrawWholeTarget(thePass, s.mCopyOutPipeline, s.mCopyOutGroup);
    EndPass(thePass);
}

// The shadow maps' places, a cascade each (the first the nearest to the camera): view space -> its map (an
// orthographic box along the sun's light around the points of what is seen in its band of distance), a texel's size
// in the world and the box's depth; and the direction towards the sun
struct GXCascade {
    bool mDrawn;   // (false: no point in its band)
    float mToShadowMap[16];
    float mTexel;
    float mDepth;
};
struct GXShadowBox {
    GXCascade mCascades[kMaxCascades];
    float mTowardsSun[3];
};

// A cascade's map around a box of points in the light's axes (inRight, inUp, inAlong, in view space). Sizes in steps
// (a quarter of the power of two under them), held in ioHeldSize while what is seen still fits and is not two steps
// smaller (Age of AI's dynamic shadows do the same): a size changed with every step of a moving camera moved every
// texel against the ground, the shadows flickering. A centre on a grid of texels fixed to the world (the camera's
// translation is the world's origin): the shadow's texels stay where they are while the camera scrolls, so its edges
// do not crawl
// (inMapSize: the map's texels a side)
static void FitCascade(const float inMin[3], const float inMax[3], const float inRight[3], const float inUp[3],
                       const float inAlong[3], const float* inCamera, unsigned long inMapSize, float ioHeldSize[2],
                       GXCascade& outCascade)
{
    float theSize[2], theCentre[2];
    for (int k = 0; k < 2; k++) {
        const float* theAxis = k ? inUp : inRight;
        float theSpan = inMax[k] - inMin[k] + 3.0f;   // (room for the ground's triangles that cross the sides)
        float theStep = std::max<float>(0.25f, exp2f(floorf(log2f(theSpan))) * 0.25f);
        float theNeeded = (ceilf(theSpan / theStep) + 1.0f) * theStep;
        if (theNeeded > ioHeldSize[k] || theNeeded < ioHeldSize[k] - 2.0f * theStep)
            ioHeldSize[k] = theNeeded;
        theSize[k] = ioHeldSize[k];
        float theTexel = theSize[k] / inMapSize, theOrigin = Dot(inCamera + 12, theAxis);
        theCentre[k] = theOrigin + floorf(((inMin[k] + inMax[k]) * 0.5f - theOrigin) / theTexel + 0.5f) * theTexel;
    }
    // casters may stand towards the sun of what is seen
    float theNear = inMin[2] - kShadowCasterReach, theDepth = inMax[2] + 2.0f - theNear;
    float theHalfWidth = theSize[0] * 0.5f, theHalfHeight = theSize[1] * 0.5f;
    const float theMatrix[16] = {
        inRight[0] / theHalfWidth, inUp[0] / theHalfHeight, inAlong[0] / theDepth, 0.0f,
        inRight[1] / theHalfWidth, inUp[1] / theHalfHeight, inAlong[1] / theDepth, 0.0f,
        inRight[2] / theHalfWidth, inUp[2] / theHalfHeight, inAlong[2] / theDepth, 0.0f,
        -theCentre[0] / theHalfWidth, -theCentre[1] / theHalfHeight, -theNear / theDepth, 1.0f};
    memcpy(outCascade.mToShadowMap, theMatrix, sizeof(theMatrix));
    outCascade.mTexel = std::max(theSize[0], theSize[1]) / inMapSize;
    outCascade.mDepth = theDepth;
}

// (inSun: the direction the light shines in, in world space: SunShare; inLevel: the shadows' level)
static bool PlaceShadowMap(GXShadowBox& outBox, const float inSun[3], const GXShadowLevel& inLevel)
{
    GXScene& s = sScene;
    // (the points in view; zoomed in so close that none of the ground's is, the ground drawn around the view)
    const std::vector<float>& thePoints = s.mPoints.empty() ? s.mAroundPoints : s.mPoints;
    if (thePoints.empty())
        return false;
    // the sun the map is laid along goes from the game's last sun to its new one evenly over the time between them: the
    // game moves its sun in steps, every few seconds (EEPhysics::UpdateWeather). Taken at once, the shadows jumped at
    // each step; glided to in a fraction of a second, the map turned against the ground in that fraction and every
    // shadow's edge twitched, still in between. A light turned by more than kLightTurn at once (the hand-over between
    // the sun and the moon, a scenario's new hour) is taken at once
    static float sShownSun[3] = {}, sFromSun[3] = {}, sToSun[3] = {};
    static uint64_t sStepAt = 0, sStepLength = 1;
    uint64_t theNow = PlatTimeMilliseconds64();
    if (inSun[0] != sToSun[0] || inSun[1] != sToSun[1] || inSun[2] != sToSun[2]) {
        bool theJump = !sStepAt || Dot(inSun, sShownSun) < kLightTurn;
        sStepLength = theJump ? 1 : std::min<uint64_t>(std::max<uint64_t>(theNow - sStepAt, 250), 5000);
        sStepAt = theNow;
        for (int k = 0; k < 3; k++) {
            sFromSun[k] = theJump ? inSun[k] : sShownSun[k];
            sToSun[k] = inSun[k];
        }
    }
    float theGone = std::min<float>(1.0f, (float)(theNow - sStepAt) / (float)sStepLength);
    for (int k = 0; k < 3; k++)
        sShownSun[k] = sFromSun[k] + (sToSun[k] - sFromSun[k]) * theGone;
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
    // the cascades' bands of distance from the camera, from the nearest point seen to the farthest, but no farther than
    // kShadowDistance past the nearest: a camera low over the ground (a cutscene's) sees to the horizon, and a map
    // stretched that far had no texels to spare; the limit is the nearest's, not the camera's own distance, as a camera
    // high above (Max Zoom) sees nothing within that, and its cascades were fitted to the ground out of view. Even
    // lengths and growing ones mixed (the "practical" split), so that the nearest, magnified most, has the sharpest map
    float theNearest = 1e30f, theFarthest = 0.0f;
    for (size_t i = 0; i + 2 < thePoints.size(); i += 3)
        theNearest = std::min(theNearest, thePoints[i + 2]);
    theNearest = std::max(theNearest, 0.5f);
    const float theLimit = theNearest + kShadowDistance;
    for (size_t i = 0; i + 2 < thePoints.size(); i += 3) {
        if (thePoints[i + 2] <= theLimit)
            theFarthest = std::max(theFarthest, thePoints[i + 2]);
    }
    theFarthest = std::max(theFarthest, theNearest);
    const unsigned long theCount = inLevel.mCascades;
    float theEnds[kMaxCascades + 1];
    for (unsigned long c = 0; c <= theCount; c++) {
        float t = (float)c / theCount;
        float theEven = theNearest + (theFarthest - theNearest) * t;
        float theGrowing = theNearest * powf(theFarthest / theNearest, t);
        theEnds[c] = theEven + (theGrowing - theEven) * kCascadeSpread;
    }
    // each band's points' box in the light's axes (a band's with what is kCascadeOverlap of its length past it, which
    // the next cascade blends in over)
    float theMin[kMaxCascades][3], theMax[kMaxCascades][3];
    bool theHas[kMaxCascades] = {};
    for (unsigned long c = 0; c < theCount; c++) {
        for (int k = 0; k < 3; k++) {
            theMin[c][k] = 1e30f;
            theMax[c][k] = -1e30f;
        }
    }
    for (size_t i = 0; i + 2 < thePoints.size(); i += 3) {
        const float* p = &thePoints[i];
        const float q[3] = {Dot(p, theRight), Dot(p, theUp), Dot(p, theAlong)};
        if (p[2] > theLimit)
            continue;
        for (unsigned long c = 0; c < theCount; c++) {
            float theOver = (theEnds[c + 1] - theEnds[c]) * kCascadeOverlap;
            if (p[2] < theEnds[c] - theOver || p[2] > theEnds[c + 1] + theOver)
                continue;
            theHas[c] = true;
            for (int k = 0; k < 3; k++) {
                theMin[c][k] = std::min(theMin[c][k], q[k]);
                theMax[c][k] = std::max(theMax[c][k], q[k]);
            }
        }
    }
    static float sHeldSizes[kMaxCascades][2] = {};
    for (unsigned long c = 0; c < kMaxCascades; c++) {
        outBox.mCascades[c].mDrawn = theHas[c];
        if (theHas[c])
            FitCascade(theMin[c], theMax[c], theRight, theUp, theAlong, theCamera, inLevel.mMapSize, sHeldSizes[c],
                       outBox.mCascades[c]);
    }
    for (int k = 0; k < 3; k++)
        outBox.mTowardsSun[k] = -theAlong[k];
    return true;
}

// the casters into the cascades' maps; false when there are none (or more than the rings take)
static bool DrawCasters(const GXShadowBox& inBox)
{
    GXScene& s = sScene;
    GXCore& theCore = GXGetCore();
    // what they draw with goes into the rings first, in one piece: a full ring submits, which would lose the offsets.
    // Their vertices go once; a uniform for each caster, and for each view and cut-out the parts draw with (at most
    // one a part), in each cascade
    size_t theCount = s.mCasters.size(), theSlack = theCount * 8 + 4096;
    size_t thePartCount = s.mPartCasters.size();
    size_t theVertexBytes = s.mCasterVertices.size(), theIndexBytes = s.mCasterIndices.size() * 2;
    size_t theMaps = 0;
    for (unsigned long k = 0; k < kMaxCascades; k++)
        theMaps += inBox.mCascades[k].mDrawn ? 1 : 0;
    size_t theUniformBytes = (theCount + thePartCount) * 256 * theMaps;
    size_t thePartBytes = (thePartCount + 1) * sizeof(GXPartInstance);
    if ((!theCount && !thePartCount) || theIndexBytes + theSlack > GXCore::kIndexRingSize ||
        theUniformBytes + theSlack > GXCore::kUniformRingSize - 2048 || thePartBytes > GXCore::kPartRingSize)
        return false;
    if (theCore.mVertexOffset + theVertexBytes + theSlack > GXCore::kVertexRingSize ||
        theCore.mIndexOffset + theIndexBytes + theSlack > GXCore::kIndexRingSize ||
        theCore.mUniformOffset + theUniformBytes + theSlack > GXCore::kUniformRingSize - 2048 ||
        theCore.mPartRingOffset + thePartBytes > GXCore::kPartRingSize)
        theCore.Submit();
    struct Offsets { unsigned long mVertices, mIndices; };
    std::vector<Offsets> theOffsets(theCount);
    for (size_t i = 0; i < theCount; i++) {
        const GXCaster& c = s.mCasters[i];
        theOffsets[i].mVertices = theCore.Ring(theCore.mVertexRing, theCore.mVertexOffset, GXCore::kVertexRingSize,
                                               &s.mCasterVertices[c.mVertexOffset], c.mVertexCount * 36, 4);
        if (c.mIndexCount)
            theOffsets[i].mIndices = theCore.Ring(theCore.mIndexRing, theCore.mIndexOffset, GXCore::kIndexRingSize,
                                                  &s.mCasterIndices[c.mIndexOffset], c.mIndexCount * 2, 4);
    }
    // the parts: by view, then cut-out, then triangles; their instances in that order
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
    std::vector<GXPartInstance> theInstances(thePartCount);
    for (size_t i = 0; i < thePartCount; i++) {
        theOrder[i] = sKeys[i].mCaster;
        theInstances[i] = s.mPartCasters[theOrder[i]].mInstance;
    }
    unsigned long theFirstInstance = 0;
    if (thePartCount)
        theFirstInstance = theCore.Ring(theCore.mPartRing, theCore.mPartRingOffset, GXCore::kPartRingSize,
                                        &theInstances[0], (unsigned long)(thePartCount * sizeof(GXPartInstance)),
                                        sizeof(GXPartInstance)) / sizeof(GXPartInstance);
    unsigned long theSampler = GXSamplerKey(GXTADDRESS_WRAP, GXTFN_POINT, GXTFG_POINT, GXTFP_NONE);
    std::vector<uint32_t> theUniforms(theCount), thePartUniforms(thePartCount);
    for (unsigned long k = 0; k < kMaxCascades; k++) {
        const GXCascade& theCascade = inBox.mCascades[k];
        if (!theCascade.mDrawn)
            continue;
        for (size_t i = 0; i < theCount; i++) {
            const GXCaster& c = s.mCasters[i];
            GXCasterUniform theUniform = {};
            Multiply(c.mWorldView, theCascade.mToShadowMap, theUniform.mToShadowMap);
            theUniform.mCutOut[0] = c.mCutOutAlpha;
            theUniform.mCutOut[1] = c.mCutOut ? 1.0f : 0.0f;
            theUniforms[i] = Uniform(&theUniform, sizeof(theUniform));
        }
        for (size_t i = 0; i < thePartCount; i++) {
            const GXPartCaster& c = s.mPartCasters[theOrder[i]];
            const GXPartCaster* theBefore = i ? &s.mPartCasters[theOrder[i - 1]] : NULL;
            if (theBefore && theBefore->mCutOut == c.mCutOut && theBefore->mCutOutAlpha == c.mCutOutAlpha &&
                theBefore->mView == c.mView) {
                thePartUniforms[i] = thePartUniforms[i - 1];
                continue;
            }
            GXCasterUniform theUniform = {};
            Multiply(&s.mPartViews[c.mView * 16], theCascade.mToShadowMap, theUniform.mToShadowMap);   // (world -> map)
            theUniform.mCutOut[0] = c.mCutOutAlpha;
            theUniform.mCutOut[1] = c.mCutOut ? 1.0f : 0.0f;
            thePartUniforms[i] = Uniform(&theUniform, sizeof(theUniform));
        }
        WGPURenderPassDepthStencilAttachment theZ = ZAttachment(s.mCascadeViews[k], WGPULoadOp_Clear);
        WGPURenderPassEncoder thePass = BeginPass(NULL, 0, &theZ);
        wgpuRenderPassEncoderSetPipeline(thePass, s.mCasterPipeline);
        for (size_t i = 0; i < theCount; i++) {
            const GXCaster& c = s.mCasters[i];
            GXSurfaceData* theTexture = c.mCutOut ? c.mCutOut->mData->Top() : NULL;
            GXGroups theGroups;
            if (!theCore.ResolveGroups(theTexture, theSampler, theGroups))
                continue;
            wgpuRenderPassEncoderSetBindGroup(thePass, 0, theGroups.mTexture, 1, &theUniforms[i]);
            wgpuRenderPassEncoderSetBindGroup(thePass, 1, theGroups.mSampler, 0, NULL);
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
        if (thePartCount && theCore.mPartGroup) {
            wgpuRenderPassEncoderSetPipeline(thePass, s.mPartCasterPipeline);
            wgpuRenderPassEncoderSetBindGroup(thePass, 2, theCore.mPartGroup, 0, NULL);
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
                GXGroups theGroups;
                if (!theCore.ResolveGroups(theTexture, theSampler, theGroups)) {
                    i = theEnd;
                    continue;
                }
                wgpuRenderPassEncoderSetBindGroup(thePass, 0, theGroups.mTexture, 1, &thePartUniforms[i]);
                wgpuRenderPassEncoderSetBindGroup(thePass, 1, theGroups.mSampler, 0, NULL);
                wgpuRenderPassEncoderDrawIndexed(thePass, c.mIndexCount, (uint32_t)(theEnd - i), c.mIndexOffset / 2,
                                                 0, (uint32_t)(theFirstInstance + i));
                if (theTexture)
                    theTexture->mUsedSerial = theCore.mSerial;
                i = theEnd;
            }
        }
        EndPass(thePass);
    }
    return true;
}

// ---- the sun shadows' light: the game's light of the hour (GXSetSunLight), the sun's by day and the moon's by night.
// Age of AI's dynamic shadows take it from the game's lighting too. Taken from the draws (the ground's first light),
// it went missing for stretches of the night and the shadows with it

static struct {
    float mAlong[3] = {};   // the direction it shines in, in world space
    float mBrightness = 0.0f;
    float mAmbient = 0.0f;   // the ambient light's
    bool mMoon = false;
    bool mGiven = false;
} sSunLight;

GXRESULT GXSetSunLight(float inX, float inY, float inZ, float inBrightness, float inAmbient, bool inMoon)
{
    GX_GUARD;
    float theAlong[3] = {inX, inY, inZ};
    if (!Normalize(theAlong))
        return GXERR_INVALIDPARAMS;
    memcpy(sSunLight.mAlong, theAlong, sizeof(theAlong));
    sSunLight.mBrightness = std::min<float>(1.0f, std::max<float>(0.0f, inBrightness));
    sSunLight.mAmbient = std::min<float>(1.0f, std::max<float>(0.0f, inAmbient));
    sSunLight.mMoon = inMoon;
    sSunLight.mGiven = true;
    return GX_OK;
}

// DIAGNOSTIC (opt-in): EE_GX_EFFECTS_LOG=<file> appends what every 300th scene had: its view, its casters and
// points, the light, whether the shadows were drawn (their share, the cascades' widths) and the occlusion. Shows why
// a view has no shadows, or poor ones.
static void LogScene(bool inShadows, bool inOcclusion)
{
    GXScene& s = sScene;
    static const char* sFile = getenv("EE_GX_EFFECTS_LOG");
    if (!sFile || s.mCount % 300)
        return;
    FILE* theFile = fopen(sFile, "a");
    if (!theFile)
        return;
    fprintf(theFile, "scene %lu: target %lux%lu, view %lu,%lu %lux%lu, %lu casters (%lu KB), %lu points, %s "
            "(%.2f %.2f %.2f), shadows %d (share %.2f, %lu maps %.1f to %.1f wide), occlusion %d\n", s.mCount,
            s.mWidth, s.mHeight, s.mViewport.dwX, s.mViewport.dwY, s.mViewport.dwWidth, s.mViewport.dwHeight,
            (unsigned long)s.mCasters.size(), (unsigned long)(s.mCasterVertices.size() / 1024),
            (unsigned long)(s.mPoints.size() / 3), !sSunLight.mGiven ? "no light" : sSunLight.mMoon ? "moon" : "sun",
            sSunLight.mAlong[0], sSunLight.mAlong[1], sSunLight.mAlong[2],
            inShadows, s.mSunShare, s.mMapLevel ? kShadowLevels[s.mMapLevel - 1].mCascades : 0, s.mCascadeWidths[0],
            s.mMapLevel ? s.mCascadeWidths[kShadowLevels[s.mMapLevel - 1].mCascades - 1] : 0.0f, inOcclusion);
    fclose(theFile);
}

// The sun's brightness now, and (outSun) the direction its shadows are cast along. The game's light goes out and back
// in where it hands over between the sun and the moon,
// so the shadows go and come with it; and as it lights the walls that face it from just under the horizon (the sun
// before it rises, the moon after it sets), it casts their shadows then too, along it no lower than kLowestSun
static float SunShare(float outSun[3])
{
    float theShare = 0.0f;
    if (sSunLight.mGiven) {
        memcpy(outSun, sSunLight.mAlong, sizeof(sSunLight.mAlong));
        theShare = sSunLight.mBrightness;
    }
    sScene.mSunShare = theShare;
    return theShare;
}

// the sun shadows and the ambient occlusion, multiplied into the target
// (inReceivers: the pass that darkens the receivers drawn since the world's, by the world's shadows)
static void Darken(GXSurfaceData* inTarget, bool inReceivers = false)
{
    GXScene& s = sScene;
    if (inReceivers) {
        if (!s.mHasShadows || !s.mDarkenGroup)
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
    // the maps of the shadows' level, and the bind groups that sample them, made again with them
    if (sEffects.mSunShadows && s.mMapLevel != sEffects.mSunShadows) {
        Release(s.mOcclusionGroup);
        Release(s.mDarkenGroup);
        if (ShadowMaps(sEffects.mSunShadows))
            SceneGroups();
    }
    if (!s.mDarkenGroup) {
        s.mHasShadows = false;
        return;
    }
    const GXShadowLevel& theLevel = kShadowLevels[(s.mMapLevel ? s.mMapLevel : GXSUNSHADOWS_STANDARD) - 1];
    GXShadowBox theBox;
    float theSun[3] = {};
    float theShare = sEffects.mSunShadows && s.mMapLevel ? SunShare(theSun) : 0.0f;
    bool theShadows = theShare > 0.0f && PlaceShadowMap(theBox, theSun, theLevel) && DrawCasters(theBox);
    if (theShadows) {
        for (unsigned long c = 0; c < theLevel.mCascades; c++) {
            const GXCascade& theCascade = theBox.mCascades[c];
            s.mCascadeWidths[c] = theCascade.mDrawn ? theCascade.mTexel * theLevel.mMapSize : 0.0f;
            if (!theCascade.mDrawn)
                continue;
            memcpy(theUniform.mToShadowMap[c], theCascade.mToShadowMap, sizeof(theCascade.mToShadowMap));
            theUniform.mCascade[c][0] = 1.0f / theLevel.mMapSize;
            theUniform.mCascade[c][1] = theCascade.mTexel * kShadowNormalOffset;
            theUniform.mCascade[c][2] = 0.03f / theCascade.mDepth;
            theUniform.mCascade[c][3] = 1.0f;
            theUniform.mBox[c][0] = theCascade.mTexel * theLevel.mMapSize;
            theUniform.mBox[c][1] = theCascade.mDepth;
            theUniform.mBox[c][2] = theCascade.mTexel;
        }
        memcpy(theUniform.mSun, theBox.mTowardsSun, sizeof(theBox.mTowardsSun));
        theUniform.mSun[3] = theShare;
        theUniform.mLight[0] = sSunLight.mAmbient;
        theUniform.mLight[1] = sSunLight.mMoon ? kMoonShare : 1.0f;
        theUniform.mShadow[0] = 1.0f;
        theUniform.mShadow[1] = kCascadeBlend;
        theUniform.mShadow[2] = (float)theLevel.mCascades;
        theUniform.mShadow[3] = kShadowSlopeBias;
    }
    s.mHasShadows = theShadows;   // (kept for the receivers: GXSceneShade)
    s.mShadows = theUniform;
    bool theOcclusion = sEffects.mAmbientOcclusion && s.mOcclusionGroup;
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
        s.mCopy = GXCreateTexture(s.mWidth, s.mHeight, WGPUTextureFormat_BGRA8Unorm, 1,
                                  WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst, s.mCopyView);
        if (!s.mCopy)
            return;
    }
    if (!s.mBlend)
        return;
    if (!s.mSmoothGroup) {
        WGPUBindGroupEntry theEntries[3] = {TextureBinding(0, s.mCopyView), {}, TextureBinding(2, s.mDepthView)};
        theEntries[1].binding = 1;
        theEntries[1].sampler = s.mBlend;
        s.mSmoothGroup = CreateGroup(s.mSmoothLayout, theEntries, 3);
        if (!s.mSmoothGroup)
            return;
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

// whether the open scene is the 3D view (kGXSmallestViewPart)
static bool IsWholeView(GXSurfaceData* inTarget)
{
    GXScene& s = sScene;
    unsigned long long theView = (unsigned long long)s.mViewport.dwWidth * s.mViewport.dwHeight;
    return theView * kGXSmallestViewPart >= (unsigned long long)inTarget->mWidth * inTarget->mHeight;
}

// a multisampled scene's picture and Z again as its target's, after a pass on the target (the depth and the normal
// begin empty again: what they held is used)
static void CopyIn(GXSurfaceData* inTarget)
{
    GXScene& s = sScene;
    if (!s.mCopyInGroup)
        return;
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
