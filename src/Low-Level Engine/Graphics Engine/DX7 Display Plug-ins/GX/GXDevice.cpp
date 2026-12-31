// GX 3D device (include/gx/GX.h): Direct3D 7's fixed-function pipeline, as far as the renderer uses it, on one WGSL
// shader. Vertices are the renderer's single format (position, normal, ARGB diffuse, one texture coordinate);
// transforms use Direct3D's row-vector convention (v * World * View * Projection) and its pixel centres (integer
// coordinates: half a pixel left/up of WebGPU's). Lighting: Direct3D 7's equation in view space (global ambient,
// emissive, up to 8 point/directional lights with attenuation and range, Blinn specular with a non-local viewer),
// material colours from the material or the vertex colour. Vertex fog (linear in view-space z), one texture stage
// (select/modulate of texture and diffuse), specular add, colour key (texels whose key was baked into alpha 0),
// alpha test, blending and z by pipeline state. Not emulated: wireframe/point fill, dithering, antialiasing (the
// render state: GXEFFECT_ANTIALIAS multisamples the scene instead). The effects (GXEffects.cpp) add per-pixel
// lighting, the same equation in the fragment shader, and the scene's fragment entry point, which also writes the
// pixel's view-space depth and normal.
#include <math.h>
#include "platform/PlatConfig.h"
#include "platform/PlatTime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>

#include "GXInternal.h"

extern const char* const kGXFixedFunctionShader = R"WGSL(
struct Light { diffuse: vec4f, specular: vec4f, ambient: vec4f, position: vec4f, direction: vec4f, atten: vec4f,
               kind: vec4u };
struct FF {
    wvp: mat4x4f, wv: mat4x4f,
    matDiffuse: vec4f, matAmbient: vec4f, matSpecular: vec4f, matEmissive: vec4f,
    ambient: vec4f, fogColor: vec4f,
    fog: vec4f,      // start, end, enabled, specular power
    pixel: vec4f,    // 1 / viewport width, 1 / viewport height, alpha reference (0..255), mip bias
    uvLimit: vec4f,  // the lowest u and v and the highest u and v a sample may be taken at
    tone: vec4f,     // the texture's saturation (1 as it is), 1 for a round picture
    roundUV: vec4f,  // a round picture's ellipse: the lowest u and v and the highest u and v it lies in
    mode: vec4u,     // lighting, diffuse from vertex, ambient from vertex, specular
    stage: vec4u,    // colour op, colour arg 1, colour arg 2, alpha op
    stage2: vec4u,   // alpha arg 1, alpha arg 2, alpha function (0 = no test), colour key
    fx: vec4u,       // per-pixel lighting, a receiver (GXEFFECT_RECEIVER), on the ground (GXEFFECT_DECAL), and
                     // drawn into the water's reflection, 1 for a blended draw (its alpha kept)
    lights: array<Light, 8>,
    ground: vec4f,           // GXGROUNDSTATE: the mode (0 none, 1 terrain, 2 water, 3 fog), the ripple's time,
                             // water, seabed
    groundAmbient: vec4f,    // the ambient light, and 1 when all of the map is seen
    groundDir: array<vec4f, 8>,   // towards each directional light (w: 1 for a light given)
    groundColor: array<vec4f, 8>,
    mirror: vec4f,           // drawn into the water's reflection: world z of the view-space point p, dot(p, 1, mirror)
    reflected: vec4f,        // the viewport's top left, in pixels (where the water reads its reflection from)
};
@group(0) @binding(0) var<uniform> u: FF;
@group(0) @binding(1) var tex: texture_2d<f32>;
@group(1) @binding(0) var smp: sampler;
@group(0) @binding(3) var groundVisibility: texture_2d<f32>;   // a tile's fog of war: 0, 0.5 explored, 1 in sight

struct VIn { @location(0) pos: vec3f, @location(1) nrm: vec3f, @location(2) bgra: vec4f, @location(3) uv: vec2f };
struct VOut {
    @builtin(position) pos: vec4f,
    @location(0) INTERP diffuse: vec4f,
    @location(1) INTERP specular: vec4f,
    @location(2) uv: vec2f,
    @location(3) fog: f32,
    @location(4) vpos: vec3f,   // in view space, for per-pixel lighting and the scene: the position,
    @location(5) vnrm: vec3f,   // the normal (not normalized)
    @location(6) vcol: vec4f,   // and the vertex colour
    @location(7) @interpolate(flat) mdiff: vec4f,   // the material's diffuse and ambient colours (a part's own)
    @location(8) @interpolate(flat) mamb: vec4f,
};

// a model's part (GXDevice::DrawPart): its vertices in the pool, 9 words each (position, normal, the ARGB dword, u v),
// and its instance: its world transform, material colours, and the first vertices of the frames it blends (frames.z:
// the fraction of the second, a float's bits)
struct Part { world: mat4x4f, diffuse: vec4f, ambient: vec4f, frames: vec4u };
@group(2) @binding(0) var<storage, read> partVertices: array<u32>;
@group(2) @binding(1) var<storage, read> parts: array<Part>;

// the water's reflection (GXDevice.cpp, "the water's reflection"): the world over the water's level mirrored about it,
// a premultiplied picture of half the view's size each way, and its sampler (the water's pipelines' group 1)
@group(1) @binding(2) var reflection: texture_2d<f32>;
@group(1) @binding(3) var reflectionSampler: sampler;

// Direct3D 7's lighting of the point P with the normal N and the vertex colour col, all in view space, seen along E
// (the direction towards the viewer), of the material's diffuse and ambient colours matD and matA: the diffuse and
// specular colours, and the directional lights' highlight, a narrow specular of the light's own colour that per-pixel
// lighting adds
struct Lit { diffuse: vec4f, specular: vec4f, highlight: vec3f };
fn light(P: vec3f, N: vec3f, E: vec3f, col: vec4f, matD: vec4f, matA: vec4f) -> Lit {
    let md = select(matD, col, u.mode.y != 0u);
    let ma = select(matA, col, u.mode.z != 0u);
    var acc = u.matEmissive.rgb + ma.rgb * u.ambient.rgb;
    var sacc = vec3f(0.0);
    var hacc = vec3f(0.0);
    for (var i = 0u; i < 8u; i = i + 1u) {
        let L = u.lights[i];
        if (L.kind.y == 0u) { continue; }
        var dir = -L.direction.xyz;
        var att = 1.0;
        if (L.kind.x != 3u) {
            let d = L.position.xyz - P;
            let dist = length(d);
            if (dist > L.atten.w) { continue; }
            dir = d / max(dist, 1e-6);
            att = 1.0 / max(L.atten.x + L.atten.y * dist + L.atten.z * dist * dist, 1e-6);
        }
        let ndl = dot(N, dir);
        acc = acc + att * (ma.rgb * L.ambient.rgb + md.rgb * L.diffuse.rgb * max(ndl, 0.0));
        if (ndl > 0.0) {
            let ndh = max(dot(N, normalize(dir + E)), 0.0);
            if (u.mode.w != 0u) { sacc = sacc + att * u.matSpecular.rgb * L.specular.rgb * pow(ndh, u.fog.w); }
            if (L.kind.x == 3u) { hacc = hacc + L.diffuse.rgb * pow(ndh, 24.0) * min(ndl * 4.0, 1.0); }
        }
    }
    return Lit(vec4f(clamp(acc, vec3f(0.0), vec3f(1.0)), md.a), vec4f(clamp(sacc, vec3f(0.0), vec3f(1.0)), 0.0), hacc);
}

// a tile's share of its point's light under the fog of war: an eighth explored, a quarter in sight (a tile off the
// map, or past the texture, unexplored)
fn tileSeen(x: i32, y: i32) -> f32 {
    if (x < 0 || y < 0 || x >= i32(textureDimensions(groundVisibility).x) ||
        y >= i32(textureDimensions(groundVisibility).y)) { return 0.0; }
    let t = textureLoad(groundVisibility, vec2i(x, y), 0).r;
    return select(select(0.0, 0.125, t > 0.25), 0.25, t > 0.75);
}

// the vertex at pos with the normal nrm (both transformed by the uniform's world view), its colour col and texture
// coordinate uv, lit with the material's colours matD and matA, fogged
fn transformed(pos: vec3f, nrm: vec3f, col: vec4f, uv: vec2f, matD: vec4f, matA: vec4f) -> VOut {
    var o: VOut;
    var clip = u.wvp * vec4f(pos, 1.0);
    clip.x = clip.x + u.pixel.x * clip.w;   // Direct3D 7 pixel centres: half a pixel right and down
    clip.y = clip.y - u.pixel.y * clip.w;
    o.pos = clip;
    o.uv = uv;
    let P = (u.wv * vec4f(pos, 1.0)).xyz;
    o.vpos = P;
    o.vnrm = (u.wv * vec4f(nrm, 0.0)).xyz;
    o.vcol = col;
    o.mdiff = matD;
    o.mamb = matA;
    o.diffuse = col;
    o.specular = vec4f(0.0);
    if (u.mode.x != 0u) {
        let lit = light(P, normalize(o.vnrm), vec3f(0.0, 0.0, -1.0), col, matD, matA);   // (a non-local viewer)
        o.diffuse = lit.diffuse;
        o.specular = lit.specular;
    }
    o.fog = 1.0;
    if (u.fog.z != 0.0) {
        o.fog = clamp((u.fog.y - P.z) / max(u.fog.y - u.fog.x, 1e-6), 0.0, 1.0);
    }
    return o;
}

// a vertex of the renderer's (GXVERTEX_STD_COLOR)
fn standard(v: VIn) -> VOut {
    // the ground (GXGROUNDSTATE): the water at its level and the seabed rippled, sin(x * y + time) at the point
    var pos = v.pos;
    let ground = u32(u.ground.x);
    if (ground != 0u) {
        let wave = sin(v.pos.x * v.pos.y + u.ground.y);
        if (ground == 2u) {
            pos.z = select((wave - 1.0) * u.ground.z * 0.5, wave * u.ground.z, v.pos.z < 0.0);
        } else if (v.pos.z < -0.5) {
            pos.z = v.pos.z - wave * u.ground.w;
        }
    }
    let col = v.bgra.zyxw;   // the ARGB dword's bytes are B, G, R, A
    var o = transformed(pos, v.nrm, col, v.uv, u.matDiffuse, u.matAmbient);
    if (ground != 0u) {
        // the ground's light: the ambient and each directional light against the world normal, the sum clamped, times
        // the vertex's colour; then its fog of war
        var lit = u.groundAmbient.rgb;
        for (var i = 0u; i < 8u; i = i + 1u) {
            if (u.groundDir[i].w == 0.0) { continue; }
            lit = lit + u.groundColor[i].rgb * max(dot(v.nrm, u.groundDir[i].xyz), 0.0);
        }
        var seen = 1.0;
        if (u.groundAmbient.w == 0.0) {
            let x = i32(floor(v.pos.x + 0.5));   // (the point a vertex off the grid rounds to: a cliff face's end)
            let y = i32(floor(v.pos.y + 0.5));
            seen = tileSeen(x - 1, y) + tileSeen(x, y) + tileSeen(x - 1, y - 1) + tileSeen(x, y - 1);
        }
        o.diffuse = vec4f(clamp(lit, vec3f(0.0), vec3f(1.0)) * col.rgb * seen, col.a);
        if (ground == 3u) {
            o.diffuse = vec4f(0.0, 0.0, 0.0, 1.0 - seen);
        }
    }
    return o;
}

@vertex fn vertex_main(v: VIn) -> VOut {
    return standard(v);
}

// the water (GXGROUND_WATER) showing its reflection: its vertex, and the map's point under it with the water's depth
// there (a water vertex's height is the ground's under it)
struct WaterOut {
    @builtin(position) pos: vec4f,
    @location(0) INTERP diffuse: vec4f,
    @location(1) INTERP specular: vec4f,
    @location(2) uv: vec2f,
    @location(3) fog: f32,
    @location(4) vpos: vec3f,
    @location(5) vnrm: vec3f,
    @location(6) vcol: vec4f,
    @location(7) @interpolate(flat) mdiff: vec4f,
    @location(8) @interpolate(flat) mamb: vec4f,
    @location(9) water: vec3f,
};
@vertex fn vertex_water(v: VIn) -> WaterOut {
    let o = standard(v);
    return WaterOut(o.pos, o.diffuse, o.specular, o.uv, o.fog, o.vpos, o.vnrm, o.vcol, o.mdiff, o.mamb,
                    vec3f(v.pos.xy, -v.pos.z));
}

fn partWord(at: u32) -> f32 { return bitcast<f32>(partVertices[at]); }

// a part's vertex (the uniform's world transform is the identity: the part's own is the instance's): the index's
// vertex of the two frames, blended
@vertex fn vertex_part(@builtin(vertex_index) index: u32, @builtin(instance_index) instance: u32) -> VOut {
    let p = parts[instance];
    let a = (p.frames.x + index) * 9u;
    let b = (p.frames.y + index) * 9u;
    let f = bitcast<f32>(p.frames.z);
    let pos = mix(vec3f(partWord(a), partWord(a + 1u), partWord(a + 2u)),
                  vec3f(partWord(b), partWord(b + 1u), partWord(b + 2u)), f);
    let nrm = mix(vec3f(partWord(a + 3u), partWord(a + 4u), partWord(a + 5u)),
                  vec3f(partWord(b + 3u), partWord(b + 4u), partWord(b + 5u)), f);
    let col = unpack4x8unorm(partVertices[a + 6u]).zyxw;
    let uv = vec2f(partWord(a + 7u), partWord(a + 8u));
    return transformed((p.world * vec4f(pos, 1.0)).xyz, (p.world * vec4f(nrm, 0.0)).xyz, col, uv, p.diffuse, p.ambient);
}

fn arg(a: u32, t: vec4f, d: vec4f) -> vec4f {
    if (a == 2u) { return t; }
    return d;   // diffuse; stage 0's current is the diffuse colour
}

fn op(o: u32, a1: vec4f, a2: vec4f) -> vec4f {
    if (o == 2u) { return a1; }
    if (o == 3u) { return a2; }
    if (o == 4u) { return a1 * a2; }
    return a2;
}

fn passes(f: u32, a: f32, r: f32) -> bool {
    switch f {
        case 1u: { return false; }
        case 2u: { return a < r; }
        case 3u: { return a == r; }
        case 4u: { return a <= r; }
        case 5u: { return a > r; }
        case 6u: { return a != r; }
        case 7u: { return a >= r; }
        default: { return true; }
    }
}

// the pixel's colour before the fog: the stage's texture and the diffuse colour, the specular added, the alpha test
fn unfogged(i: VOut) -> vec4f {
    var t = textureSampleBias(tex, smp, clamp(i.uv, u.uvLimit.xy, u.uvLimit.zw), u.pixel.w);
    // a round picture: its ellipse kept, its edge smoothed over a pixel
    let ellipse = length((i.uv - (u.roundUV.xy + u.roundUV.zw) * 0.5) / max((u.roundUV.zw - u.roundUV.xy) * 0.5,
                                                                         vec2f(1e-6)));
    let edge = max(fwidth(ellipse), 1e-6);
    if (u.tone.x != 1.0) {
        t = vec4f(mix(vec3f(dot(t.rgb, vec3f(0.3, 0.59, 0.11))), t.rgb, u.tone.x), t.a);
    }
    if (u.tone.y != 0.0) {
        t.a = t.a * clamp((1.0 - ellipse) / edge + 0.5, 0.0, 1.0);
    }
    var diffuse = i.diffuse;
    var specular = i.specular.rgb;   // (black unless the specular state is on)
    if (u.fx.x != 0u && u.mode.x != 0u && dot(i.vnrm, i.vnrm) > 1e-12) {
        // per-pixel lighting: the vertices' equation at the pixel, with a local viewer and a fraction of the highlight
        let lit = light(i.vpos, normalize(i.vnrm), normalize(-i.vpos), i.vcol, i.mdiff, i.mamb);
        diffuse = lit.diffuse;
        specular = lit.specular.rgb + lit.highlight * 0.12;
    }
    var c = diffuse;
    if (u.stage.x != 1u) {
        let rgb = op(u.stage.x, arg(u.stage.y, t, diffuse), arg(u.stage.z, t, diffuse)).rgb;
        var a = diffuse.a;
        if (u.stage.w != 1u) {
            a = op(u.stage.w, arg(u.stage2.x, t, diffuse), arg(u.stage2.y, t, diffuse)).a;
        }
        c = vec4f(rgb, a);
        if (u.stage2.w != 0u && t.a == 0.0) { discard; }
    }
    if (u.stage2.z != 0u && !passes(u.stage2.z, round(c.a * 255.0), u.pixel.z)) { discard; }
    return vec4f(min(c.rgb + specular, vec3f(1.0)), c.a);
}

// the pixel's colour: unfogged()'s, fogged
fn shade(i: VOut) -> vec4f {
    let c = unfogged(i);
    return vec4f(mix(u.fogColor.rgb, c.rgb, i.fog), c.a);
}

@fragment fn fragment_main(i: VOut) -> @location(0) vec4f {
    return shade(i);
}

// A draw into the scene (GXEffects.cpp) also writes the pixel's view-space depth, and its normal with what drew it in
// the alpha: 1 a lit draw (a unit, a building, a tree), 0.5 an unlit one (the ground), and under 0.5 a receiver
// (GXEFFECT_RECEIVER: the water), 0.49 times its alpha.
// A lit draw gives its vertices' normal as it lights with it, both of a face's sides alike (turned towards the viewer,
// a field's crop, its cards seen nearly end-on, turned on one side of a line across the screen and not on the
// other); an unlit one its triangle's, facing the viewer. What lies on the ground (GXEFFECT_DECAL: a field and its
// waving crop) is the ground's kind and faces up, as the ground under it
struct SceneOut { @location(0) color: vec4f, @location(1) depth: f32, @location(2) normal: vec4f };
// what a draw of the colour c writes into the scene, its triangle's normal (the view-space position's derivatives'
// cross product) given: taken before the colour, as shade()'s discards would leave the derivatives out of uniform
// control flow
fn scene(i: VOut, c: vec4f, triangle: vec3f) -> SceneOut {
    let lit = u.mode.x != 0u;
    let own = lit && dot(i.vnrm, i.vnrm) > 1e-12;
    var N = triangle;
    if (own) { N = i.vnrm; }
    if (dot(N, N) < 1e-30) { N = vec3f(0.0, 0.0, -1.0); }
    N = normalize(N);
    if (!own && dot(N, i.vpos) > 0.0) { N = -N; }
    var kind = select(0.5, 1.0, lit);
    if (u.fx.y != 0u) { kind = clamp(c.a, 0.0, 1.0) * 0.49; }
    if (u.fx.z != 0u) {
        N = normalize((u.wv * vec4f(0.0, 0.0, 1.0, 0.0)).xyz);
        kind = 0.5;
    }
    return SceneOut(c, i.vpos.z, vec4f(N * 0.5 + vec3f(0.5), kind));
}

@fragment fn fragment_scene(i: VOut) -> SceneOut {
    let N = cross(dpdx(i.vpos), dpdy(i.vpos));
    return scene(i, shade(i), N);
}

// A draw into the water's reflection (GXDevice.cpp): what lies over the water's level, its projection mirrored about
// it. The picture is premultiplied, its alpha how much of a pixel the mirrored world covers, and the fog fades it (the
// water it lies on is fogged already): a draw that is not blended gives its colour before the fog times its fog, and
// covers that much; a blended one (fx.w) gives its colour before the fog, which blends as the draw blends, and covers
// its alpha times its fog. (What is under the level is left out after unfogged(), whose derivatives stay in uniform
// control flow)
@fragment fn fragment_reflection(i: VOut) -> @location(0) vec4f {
    let c = unfogged(i);
    if (dot(vec4f(i.vpos, 1.0), u.mirror) < 0.0) { discard; }
    let blended = u.fx.w != 0u;
    let a = select(1.0, c.a, blended) * i.fog;
    return vec4f(select(c.rgb * a, c.rgb, blended), a);
}

// The water's reflection as the water shows it: as strong as kReflectionStrength from kReflectionDepth tiles of depth,
// fading to none at the shore, moved by the water's waves as far as kRippleMove tiles at a middling slope of theirs,
// and on the screen at most kMostRippleMove of the view's height (a phone's and a 4K screen's alike)
const kReflectionStrength = 0.35;
const kReflectionDepth = 0.4;
const kRippleMove = 0.06;
const kMiddlingSlope = 0.5;
const kMostRippleMove = 48.0 / 1080.0;
const kWaveSlope = 0.3;   // each wave's steepest slope

// the slope at the map's point w, at the time t, of one of the water's waves: a sine across the map in the direction
// dir, tiles long, moving at speed (radians a unit of the ripple's time)
fn waveTilt(w: vec2f, t: f32, dir: vec2f, tiles: f32, speed: f32) -> vec2f {
    return dir * (kWaveSlope * cos(dot(dir, w) * (6.2831853 / tiles) + t * speed));
}

// The water's waves, GX's own: the ripple the game gives the water moves its vertices, sin(x * y + time), whose slope
// grows with the map's coordinates, and lies flat across each tile. Four gentle waves across the map, their time the
// ripple's (they stop while the game is paused, as it does): the slope of their sum
fn waveSlope(w: vec2f, t: f32) -> vec2f {
    return waveTilt(w, t, vec2f(0.8, 0.6), 3.1, 1.0) + waveTilt(w, t, vec2f(-0.6, 0.8), 2.3, 1.3) +
           waveTilt(w, t, vec2f(0.28, -0.96), 1.7, 1.7) + waveTilt(w, t, vec2f(-0.96, -0.28), 4.3, 0.8);
}

// the water's colour c with its reflection laid over it. water: the map's point under the pixel and the depth there;
// dx, dy: the point's derivatives across the screen, which turn the waves' move on the map into one on the screen
fn reflected(i: VOut, water: vec3f, c: vec4f, dx: vec2f, dy: vec2f) -> vec4f {
    let drift = waveSlope(water.xy, u.ground.y) * (kRippleMove / kMiddlingSlope);
    var shift = vec2f(0.0);   // (none where the surface is seen edge on)
    let d = dx.x * dy.y - dy.x * dx.y;
    if (abs(d) > 1e-12) {
        shift = vec2f(dy.y * drift.x - dy.x * drift.y, dx.x * drift.y - dx.y * drift.x) / d;
    }
    let most = kMostRippleMove / u.pixel.y;
    let far = length(shift);
    if (far > most) { shift = shift * (most / far); }
    // (the picture carries the water's own half-pixel shift: the view's pixel lands on the same point of the scene)
    let uv = (i.pos.xy - u.reflected.xy + shift) * u.pixel.xy;
    let r = textureSampleLevel(reflection, reflectionSampler, uv, 0.0);
    let k = kReflectionStrength * smoothstep(0.0, 1.0, water.z / kReflectionDepth);
    return vec4f(c.rgb * (1.0 - k * r.a) + k * r.rgb, mix(c.a, 1.0, k * r.a));
}

@fragment fn fragment_water(i: VOut, @location(9) water: vec3f) -> @location(0) vec4f {
    let dx = dpdx(water.xy);
    let dy = dpdy(water.xy);
    return reflected(i, water, shade(i), dx, dy);
}

@fragment fn fragment_water_scene(i: VOut, @location(9) water: vec3f) -> SceneOut {
    let N = cross(dpdx(i.vpos), dpdy(i.vpos));
    let dx = dpdx(water.xy);
    let dy = dpdy(water.xy);
    return scene(i, reflected(i, water, shade(i), dx, dy), N);
}
)WGSL";

struct GXLightUniform {
    float mDiffuse[4], mSpecular[4], mAmbient[4], mPosition[4], mDirection[4], mAttenuation[4];
    uint32_t mKind[4];
};
struct GXFixedFunctionUniform {
    float mWVP[16], mWV[16];
    float mMaterialDiffuse[4], mMaterialAmbient[4], mMaterialSpecular[4], mMaterialEmissive[4];
    float mAmbient[4], mFogColor[4], mFog[4], mPixel[4], mSample[4], mTone[4], mRound[4];
    uint32_t mMode[4], mStage[4], mStage2[4], mEffects[4];
    GXLightUniform mLights[8];
    float mGround[4], mGroundAmbient[4], mGroundDirection[8][4], mGroundColor[8][4];   // GXGROUNDSTATE
    float mMirror[4], mReflected[4];   // the water's reflection
};

struct GXDeviceData {
    unsigned long mReferences = 1;
    GXSurface* mTarget = NULL;
    GXVIEWPORT mViewport = {};
    GXMATRIX mTransform[4] = {};          // [GXTS_WORLD..GXTS_PROJECTION]
    unsigned long mRenderState[GXRS_COUNT] = {};
    unsigned long mStageState[2][GXTSS_COUNT] = {};
    GXSurface* mTexture[2] = {NULL, NULL};
    GXMATERIAL mMaterial = {};
    GXLIGHT mLights[8] = {};
    bool mLightOn[8] = {};
    GXGROUNDSTATE mGround = {};
    bool mUniformDirty = true;
    unsigned long mUniformOffset = 0;
    unsigned long long mUniformSerial = 0;
    bool mUniformPixelLighting = false;   // the effect's switch when the uniform was built
    bool mUniformReceiver = false;        // and GXEFFECT_RECEIVER
    bool mUniformDecal = false;           // and GXEFFECT_DECAL
    // counts the changes of its state that the parts (DrawPart) draw with: all but the world transform and the
    // material (GXPartBatch)
    unsigned long long mPartSerial = 0;
    // the water's reflection's copy of the uniform (GXReflection::mUniforms; ~0: none since the state changed) and the
    // frame it was taken in (ReflectionFrame)
    unsigned long mMirrorUniform = ~0ul;
    unsigned long long mMirrorFrame = 0;
};
static void PartStateChanges(GXDeviceData* d);

// the device's state changed: its uniform is built again for its next draw, and the water's reflection takes a copy
// again
static void UniformChanges(GXDeviceData* d)
{
    d->mUniformDirty = true;
    d->mMirrorUniform = ~0ul;
}

static void Identity(GXMATRIX& outMatrix)
{
    memset(&outMatrix, 0, sizeof(outMatrix));
    outMatrix._11 = outMatrix._22 = outMatrix._33 = outMatrix._44 = 1.0f;
}

// row-vector product: a then b
static void Multiply(const GXMATRIX& a, const GXMATRIX& b, float* out)
{
    const float* A = &a._11;
    const float* B = &b._11;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            out[r * 4 + c] = A[r * 4 + 0] * B[0 * 4 + c] + A[r * 4 + 1] * B[1 * 4 + c] + A[r * 4 + 2] * B[2 * 4 + c] +
                             A[r * 4 + 3] * B[3 * 4 + c];
}

static float AsFloat(unsigned long inValue)
{
    float theValue;
    uint32_t theBits = (uint32_t)inValue;
    memcpy(&theValue, &theBits, 4);
    return theValue;
}

static unsigned long AsBits(float inValue)
{
    uint32_t theBits;
    memcpy(&theBits, &inValue, 4);
    return theBits;
}

static void Color(unsigned long inARGB, float* out)
{
    out[0] = ((inARGB >> 16) & 0xff) / 255.0f;
    out[1] = ((inARGB >> 8) & 0xff) / 255.0f;
    out[2] = (inARGB & 0xff) / 255.0f;
    out[3] = ((inARGB >> 24) & 0xff) / 255.0f;
}

static void Copy(const GXCOLORVALUE& inColor, float* out)
{
    out[0] = inColor.r;
    out[1] = inColor.g;
    out[2] = inColor.b;
    out[3] = inColor.a;
}

GXDevice::GXDevice() : mData(new GXDeviceData)
{
    GXDeviceData* d = this->mData;
    for (int i = 1; i <= 3; i++)
        Identity(d->mTransform[i]);
    // Direct3D 7's defaults for the states the renderer does not set itself
    d->mRenderState[GXRS_ZENABLE] = 1;
    d->mRenderState[GXRS_ZWRITEENABLE] = 1;
    d->mRenderState[GXRS_ZFUNC] = GXCMP_LESSEQUAL;
    d->mRenderState[GXRS_FILLMODE] = GXFILL_SOLID;
    d->mRenderState[GXRS_SHADEMODE] = GXSHADE_GOURAUD;
    d->mRenderState[GXRS_SRCBLEND] = GXBLEND_ONE;
    d->mRenderState[GXRS_DESTBLEND] = GXBLEND_ZERO;
    d->mRenderState[GXRS_CULLMODE] = GXCULL_CCW;
    d->mRenderState[GXRS_ALPHAFUNC] = GXCMP_ALWAYS;
    d->mRenderState[GXRS_LIGHTING] = 1;
    d->mRenderState[GXRS_COLORVERTEX] = 1;
    d->mRenderState[GXRS_DIFFUSEMATERIALSOURCE] = GXMCS_COLOR1;
    d->mRenderState[GXRS_AMBIENTMATERIALSOURCE] = GXMCS_MATERIAL;
    d->mRenderState[GXRS_FOGEND] = 0x3f800000;   // 1.0f
    for (int s = 0; s < 2; s++) {
        d->mStageState[s][GXTSS_COLOROP] = s ? GXTOP_DISABLE : GXTOP_MODULATE;
        d->mStageState[s][GXTSS_ALPHAOP] = s ? GXTOP_DISABLE : GXTOP_SELECTARG1;
        d->mStageState[s][GXTSS_COLORARG1] = GXTA_TEXTURE;
        d->mStageState[s][GXTSS_COLORARG2] = GXTA_CURRENT;
        d->mStageState[s][GXTSS_ALPHAARG1] = GXTA_TEXTURE;
        d->mStageState[s][GXTSS_ALPHAARG2] = GXTA_CURRENT;
        d->mStageState[s][GXTSS_ADDRESS] = GXTADDRESS_WRAP;
        d->mStageState[s][GXTSS_MAGFILTER] = GXTFG_POINT;
        d->mStageState[s][GXTSS_MINFILTER] = GXTFN_POINT;
        d->mStageState[s][GXTSS_MIPFILTER] = GXTFP_NONE;
        d->mStageState[s][GXTSS_SAMPLEMINU] = d->mStageState[s][GXTSS_SAMPLEMINV] = AsBits(-1e30f);   // no limit
        d->mStageState[s][GXTSS_SAMPLEMAXU] = d->mStageState[s][GXTSS_SAMPLEMAXV] = AsBits(1e30f);
        d->mStageState[s][GXTSS_SATURATION] = AsBits(1.0f);
        d->mStageState[s][GXTSS_ROUND] = AsBits(0.0f);
        d->mStageState[s][GXTSS_ROUNDMINU] = d->mStageState[s][GXTSS_ROUNDMINV] = AsBits(0.0f);
        d->mStageState[s][GXTSS_ROUNDMAXU] = d->mStageState[s][GXTSS_ROUNDMAXV] = AsBits(1.0f);
    }
}

GXDevice::~GXDevice()
{
    for (int i = 0; i < 2; i++)
        if (this->mData->mTexture[i])
            this->mData->mTexture[i]->Release();
    if (this->mData->mTarget)
        this->mData->mTarget->Release();
    delete this->mData;
}

GXRESULT GXDirectDraw::CreateDevice(GXIID inKind, GXSurface* inTarget, GXDevice** outDevice)
{
    GX_GUARD;
    *outDevice = NULL;
    if (!inTarget)
        return GXERR_INVALIDPARAMS;
    GXDevice* theDevice = new GXDevice;
    theDevice->SetRenderTarget(inTarget, 0);
    GXVIEWPORT theViewport = {0, 0, inTarget->mData->mWidth, inTarget->mData->mHeight, 0.0f, 1.0f};
    theDevice->SetViewport(&theViewport);
    *outDevice = theDevice;
    return GX_OK;
}

unsigned long GXDevice::AddRef()
{
    GX_GUARD;
    return ++this->mData->mReferences;
}

unsigned long GXDevice::Release()
{
    GX_GUARD;
    unsigned long theCount = --this->mData->mReferences;
    if (!theCount) {
        PartStateChanges(this->mData);   // (its parts waiting are drawn first)
        delete this;
    }
    return theCount;
}

GXRESULT GXDevice::GetCaps(GXDEVICEDESC* outCaps)
{
    outCaps->dwDevCaps = GXDEVCAPS_HWRASTERIZATION | GXDEVCAPS_HWTRANSFORMANDLIGHT | GXDEVCAPS_FLOATTLVERTEX;
    outCaps->dwDeviceRenderBitDepth = GXBD_16 | GXBD_32;
    return GX_OK;
}

GXRESULT GXDevice::EnumTextureFormats(GXENUMPIXELFORMATSCALLBACK inCallback, void* inContext)
{
    static const GXPIXELFORMAT kFormats[] = {
        {sizeof(GXPIXELFORMAT), GXPF_RGB | GXPF_ALPHAPIXELS, 0, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000},
        {sizeof(GXPIXELFORMAT), GXPF_RGB | GXPF_ALPHAPIXELS, 0, 16, 0x0f00, 0x00f0, 0x000f, 0xf000},
        {sizeof(GXPIXELFORMAT), GXPF_RGB | GXPF_ALPHAPIXELS, 0, 16, 0x7c00, 0x03e0, 0x001f, 0x8000},
        {sizeof(GXPIXELFORMAT), GXPF_RGB, 0, 16, 0xf800, 0x07e0, 0x001f, 0},
    };
    for (size_t i = 0; i < sizeof(kFormats) / sizeof(kFormats[0]); i++) {
        GXPIXELFORMAT theFormat = kFormats[i];
        if (inCallback(&theFormat, inContext) == GXENUMRET_CANCEL)
            break;
    }
    return GX_OK;
}

// TEST ONLY (tools/harness timeshim --no-render): EE_GX_NULL3D=<ms> skips the device's draws and clears, except for
// one whole scene every <ms> real milliseconds (0: never), so accelerated games do not wait for the rasterizer.
static long sNull3DKeyMs = -2;   // -2 not read yet, -1 off
static bool sDrawScene = true;
static unsigned long long sNextKeyScene;

// DIAGNOSTIC (opt-in): EE_GX_STATS=<n> logs a summary of the 3D draws every <n> scenes: draws and primitives by
// topology, lit/textured/blended draws, and the vertices after the world-view-projection transform (in front of the
// camera, inside the clip volume) with their colour range. Shows whether a blank 3D view is "nothing drawn", "drawn
// off screen" or "drawn black". EE_GX_STATS="<n> counts" logs the counts only: the vertices are not looked at, so
// the draws cost what they cost without the statistics
struct GXDrawStats {
    unsigned long mScenes = 0, mDraws[3] = {}, mPrimitives[3] = {}, mLit = 0, mTextured = 0, mBlended = 0;
    unsigned long mParts = 0;                // the models' parts drawn (DrawPart)
    unsigned long mPartDraws = 0;            // and the draws they took
    unsigned long mPasses = 0;               // GXCore::mPassesBegun when the statistics began
    unsigned long mVertices = 0, mInFront = 0, mInside = 0, mClears = 0, mFogged = 0, mZ = 0, mFogColor = 0, mAmbient = 0;
    float mFogStart = 0.0f, mFogEnd = 0.0f;   // of the last fogged draw
    unsigned long mFogZone[3] = {};          // fogged vertices: view z before the fog start, inside the fog, past the end
    unsigned char mMin[4] = {255, 255, 255, 255}, mMax[4] = {};
    float mMinClip[3] = {3e38f, 3e38f, 3e38f}, mMaxClip[3] = {-3e38f, -3e38f, -3e38f};
};
static long sStatsEvery = -2;
static bool sStatsVertices = false;
static GXDrawStats sStats;

static bool StatsOn()
{
    if (sStatsEvery == -2) {
        const char* theValue = getenv("EE_GX_STATS");
        sStatsEvery = theValue ? std::max(1L, strtol(theValue, NULL, 10)) : -1;
        sStatsVertices = theValue && !strstr(theValue, "counts");
    }
    return sStatsEvery > 0;
}

static void StatsScene()
{
    if (!StatsOn() || ++sStats.mScenes < (unsigned long)sStatsEvery)
        return;
    GXDrawStats& s = sStats;
    GXLog("GX stats: %lu scenes, %lu clears; draws points %lu lines %lu triangles %lu (primitives %lu/%lu/%lu); lit %lu "
          "textured %lu blended %lu fogged %lu z %lu; parts %lu in %lu draws; passes %lu", s.mScenes, s.mClears,
          s.mDraws[0], s.mDraws[1], s.mDraws[2], s.mPrimitives[0], s.mPrimitives[1], s.mPrimitives[2], s.mLit,
          s.mTextured, s.mBlended, s.mFogged, s.mZ, s.mParts, s.mPartDraws, GXGetCore().mPassesBegun - s.mPasses);
    GXLog("GX stats: vertices %lu, in front %lu, inside %lu; clip x %g..%g y %g..%g w %g..%g", s.mVertices, s.mInFront,
          s.mInside, s.mMinClip[0], s.mMaxClip[0], s.mMinClip[1], s.mMaxClip[1], s.mMinClip[2], s.mMaxClip[2]);
    GXLog("GX stats: BGRA min %u,%u,%u,%u max %u,%u,%u,%u; fog %g..%g colour %08lx (view z before/in/past %lu/%lu/%lu); "
          "ambient %08lx", s.mMin[0], s.mMin[1], s.mMin[2], s.mMin[3], s.mMax[0], s.mMax[1], s.mMax[2], s.mMax[3],
          s.mFogStart, s.mFogEnd, s.mFogColor, s.mFogZone[0], s.mFogZone[1], s.mFogZone[2], s.mAmbient);
    sStats = GXDrawStats();
    sStats.mPasses = GXGetCore().mPassesBegun;
}

GXRESULT GXDevice::BeginScene()
{
    GX_GUARD;
    StatsScene();
    if (sNull3DKeyMs == -2) {
        const char* theValue = getenv("EE_GX_NULL3D");
        sNull3DKeyMs = theValue ? strtol(theValue, NULL, 10) : -1;
        if (theValue)
            GXLog("GX: null 3D device, one scene every %ld ms", sNull3DKeyMs);
    }
    if (sNull3DKeyMs >= 0) {
        unsigned long long theNow = PlatTimeMilliseconds64();
        sDrawScene = sNull3DKeyMs > 0 && theNow >= sNextKeyScene;
        if (sDrawScene)
            sNextKeyScene = theNow + (unsigned long long)sNull3DKeyMs;
    }
    return GX_OK;
}

GXRESULT GXDevice::EndScene()
{
    return GX_OK;
}

GXRESULT GXDevice::SetRenderTarget(GXSurface* inTarget, unsigned long inFlags)
{
    GX_GUARD;
    if (!inTarget)
        return GXERR_INVALIDPARAMS;
    if (this->mData->mTarget != inTarget)
        PartStateChanges(this->mData);
    inTarget->AddRef();
    if (this->mData->mTarget)
        this->mData->mTarget->Release();
    this->mData->mTarget = inTarget;
    inTarget->mData->mIsRenderTarget = true;
    return GX_OK;
}

GXRESULT GXDevice::SetViewport(GXVIEWPORT* inViewport)
{
    GX_GUARD;
    if (memcmp(&this->mData->mViewport, inViewport, sizeof(*inViewport)))
        PartStateChanges(this->mData);
    this->mData->mViewport = *inViewport;
    UniformChanges(this->mData);
    return GX_OK;
}

GXRESULT GXDevice::GetViewport(GXVIEWPORT* outViewport)
{
    GX_GUARD;
    *outViewport = this->mData->mViewport;
    return GX_OK;
}

GXRESULT GXDevice::Clear(unsigned long inCount, GXRECT* inRects, unsigned long inFlags, unsigned long inColor, float inZ,
                         unsigned long inStencil)
{
    GX_GUARD;
    if (!this->mData->mTarget)
        return GXERR_GENERIC;
    if (!sDrawScene)
        return GX_OK;
    if (StatsOn())
        sStats.mClears++;
    GXSurfaceData* theTarget = this->mData->mTarget->mData;
    const GXVIEWPORT& v = this->mData->mViewport;
    float theColor[4];
    Color(inColor, theColor);
    for (unsigned long i = 0; i < (inRects ? inCount : 1); i++) {
        RECT theRect = {(long)v.dwX, (long)v.dwY, (long)(v.dwX + v.dwWidth), (long)(v.dwY + v.dwHeight)};
        if (inRects) {
            theRect.left = std::max(theRect.left, (LONG)inRects[i].x1);
            theRect.top = std::max(theRect.top, (LONG)inRects[i].y1);
            theRect.right = std::min(theRect.right, (LONG)inRects[i].x2);
            theRect.bottom = std::min(theRect.bottom, (LONG)inRects[i].y2);
        }
        theRect.right = std::min(theRect.right, (LONG)theTarget->mWidth);
        theRect.bottom = std::min(theRect.bottom, (LONG)theTarget->mHeight);
        if (theRect.right <= theRect.left || theRect.bottom <= theRect.top)
            continue;
        if (inFlags & GXCLEAR_TARGET)
            GXBlit(theTarget, theRect, NULL, NULL, kGXBlitFill, theColor, 0.0f, false);
        if (inFlags & GXCLEAR_ZBUFFER)
            GXBlit(theTarget, theRect, NULL, NULL, kGXBlitDepth, theColor, inZ, false);
    }
    return GX_OK;
}

GXRESULT GXDevice::SetTransform(GXTRANSFORMSTATETYPE inState, GXMATRIX* inMatrix)
{
    GX_GUARD;
    if (inState < GXTS_WORLD || inState > GXTS_PROJECTION)
        return GXERR_INVALIDPARAMS;
    if (inState != GXTS_WORLD && memcmp(&this->mData->mTransform[inState], inMatrix, sizeof(*inMatrix)))
        PartStateChanges(this->mData);   // (a part has its own world transform)
    this->mData->mTransform[inState] = *inMatrix;
    UniformChanges(this->mData);
    return GX_OK;
}

GXRESULT GXDevice::GetTransform(GXTRANSFORMSTATETYPE inState, GXMATRIX* outMatrix)
{
    GX_GUARD;
    if (inState < GXTS_WORLD || inState > GXTS_PROJECTION)
        return GXERR_INVALIDPARAMS;
    *outMatrix = this->mData->mTransform[inState];
    return GX_OK;
}

GXRESULT GXDevice::SetRenderState(GXRENDERSTATETYPE inState, unsigned long inValue)
{
    GX_GUARD;
    if ((unsigned)inState >= GXRS_COUNT)
        return GXERR_INVALIDPARAMS;
    if (this->mData->mRenderState[inState] != inValue) {
        if (inState != GXRS_CLIPPING)   // (no part of the picture)
            PartStateChanges(this->mData);
        this->mData->mRenderState[inState] = inValue;
        UniformChanges(this->mData);
    }
    return GX_OK;
}

GXRESULT GXDevice::GetRenderState(GXRENDERSTATETYPE inState, unsigned long* outValue)
{
    GX_GUARD;
    if ((unsigned)inState >= GXRS_COUNT)
        return GXERR_INVALIDPARAMS;
    *outValue = this->mData->mRenderState[inState];
    return GX_OK;
}

GXRESULT GXDevice::SetTextureStageState(unsigned long inStage, GXTEXTURESTAGESTATETYPE inState, unsigned long inValue)
{
    GX_GUARD;
    if (inStage > 1 || (unsigned)inState >= GXTSS_COUNT)
        return GXERR_INVALIDPARAMS;
    if (this->mData->mStageState[inStage][inState] != inValue)
        PartStateChanges(this->mData);
    this->mData->mStageState[inStage][inState] = inValue;
    UniformChanges(this->mData);
    return GX_OK;
}

GXRESULT GXDevice::SetTexture(unsigned long inStage, GXSurface* inTexture)
{
    GX_GUARD;
    if (inStage > 1)
        return GXERR_INVALIDPARAMS;
    if (inStage != 0 && this->mData->mTexture[inStage] != inTexture)
        PartStateChanges(this->mData);   // (a part draws with the stage's texture it came with)
    if (inTexture)
        inTexture->AddRef();
    if (this->mData->mTexture[inStage])
        this->mData->mTexture[inStage]->Release();
    this->mData->mTexture[inStage] = inTexture;
    UniformChanges(this->mData);
    return GX_OK;
}

GXRESULT GXDevice::SetMaterial(GXMATERIAL* inMaterial)
{
    GX_GUARD;
    this->mData->mMaterial = *inMaterial;
    UniformChanges(this->mData);
    return GX_OK;
}

GXRESULT GXDevice::SetLight(unsigned long inIndex, GXLIGHT* inLight)
{
    GX_GUARD;
    if (inIndex >= 8)
        return GXERR_INVALIDPARAMS;
    if (memcmp(&this->mData->mLights[inIndex], inLight, sizeof(*inLight)))
        PartStateChanges(this->mData);
    this->mData->mLights[inIndex] = *inLight;
    UniformChanges(this->mData);
    return GX_OK;
}

GXRESULT GXDevice::GetLight(unsigned long inIndex, GXLIGHT* outLight)
{
    GX_GUARD;
    if (inIndex >= 8)
        return GXERR_INVALIDPARAMS;
    *outLight = this->mData->mLights[inIndex];
    return GX_OK;
}

GXRESULT GXDevice::LightEnable(unsigned long inIndex, BOOL inEnable)
{
    GX_GUARD;
    if (inIndex >= 8)
        return GXERR_INVALIDPARAMS;
    if (this->mData->mLightOn[inIndex] != (inEnable != FALSE))
        PartStateChanges(this->mData);
    this->mData->mLightOn[inIndex] = inEnable != FALSE;
    UniformChanges(this->mData);
    return GX_OK;
}

GXRESULT GXDevice::ValidateDevice(unsigned long* outPasses)
{
    *outPasses = 1;
    return GX_OK;
}

static WGPUBlendFactor BlendFactor(unsigned long inBlend, bool inTargetAlpha)
{
    switch (inBlend) {
    case GXBLEND_ZERO: return WGPUBlendFactor_Zero;
    case GXBLEND_ONE: return WGPUBlendFactor_One;
    case GXBLEND_SRCCOLOR: return WGPUBlendFactor_Src;
    case GXBLEND_INVSRCCOLOR: return WGPUBlendFactor_OneMinusSrc;
    case GXBLEND_SRCALPHA: return WGPUBlendFactor_SrcAlpha;
    case GXBLEND_INVSRCALPHA: return WGPUBlendFactor_OneMinusSrcAlpha;
    case GXBLEND_DESTALPHA: return inTargetAlpha ? WGPUBlendFactor_DstAlpha : WGPUBlendFactor_One;
    case GXBLEND_INVDESTALPHA: return inTargetAlpha ? WGPUBlendFactor_OneMinusDstAlpha : WGPUBlendFactor_Zero;
    case GXBLEND_DESTCOLOR: return WGPUBlendFactor_Dst;
    case GXBLEND_INVDESTCOLOR: return WGPUBlendFactor_OneMinusDst;
    case GXBLEND_SRCALPHASAT: return WGPUBlendFactor_SrcAlphaSaturated;
    default: return WGPUBlendFactor_One;
    }
}

static WGPUCompareFunction Compare(unsigned long inFunction)
{
    switch (inFunction) {
    case GXCMP_NEVER: return WGPUCompareFunction_Never;
    case GXCMP_LESS: return WGPUCompareFunction_Less;
    case GXCMP_EQUAL: return WGPUCompareFunction_Equal;
    case GXCMP_LESSEQUAL: return WGPUCompareFunction_LessEqual;
    case GXCMP_GREATER: return WGPUCompareFunction_Greater;
    case GXCMP_NOTEQUAL: return WGPUCompareFunction_NotEqual;
    case GXCMP_GREATEREQUAL: return WGPUCompareFunction_GreaterEqual;
    default: return WGPUCompareFunction_Always;
    }
}

static WGPUStringView Name(const char* inText)
{
    WGPUStringView theView;
    theView.data = inText;
    theView.length = WGPU_STRLEN;
    return theView;
}

// pipeline key: topology 2 | cull 2 | blend 1 | src 4 | dst 4 | depth 1 | zfunc 4 | zwrite 1 | flat 1 | target alpha 1
// | scene 1 | multisampled 1 (the scene's draws: GXEffects.cpp) | receiver 1 | a model's parts 1 (vertex_part) | the
// water showing its reflection 1 (vertex_water) | into the water's reflection 1 (fragment_reflection)
static const unsigned long kKeyScene = 1ul << 21, kKeyMultisampled = 1ul << 22, kKeyReceiver = 1ul << 23;
static const unsigned long kKeyParts = 1ul << 24, kKeyWater = 1ul << 25, kKeyReflection = 1ul << 26;
// the pipeline of a key, made (Direct3D 12 compiles its shaders for it: about a tenth of a second)
static WGPURenderPipeline CreatePipeline(unsigned long inKey)
{
    GXCore& theCore = GXGetCore();
    unsigned long theTopology = inKey & 3, theCull = (inKey >> 2) & 3;
    bool theBlend = (inKey >> 4) & 1;
    unsigned long theSource = (inKey >> 5) & 15, theDestination = (inKey >> 9) & 15;
    bool theDepth = (inKey >> 13) & 1;
    unsigned long theZFunction = (inKey >> 14) & 15;
    bool theZWrite = (inKey >> 18) & 1, theFlat = (inKey >> 19) & 1, theTargetAlpha = (inKey >> 20) & 1;
    bool theScene = (inKey & kKeyScene) != 0, theMultisampled = (inKey & kKeyMultisampled) != 0;
    bool theWater = (inKey & kKeyWater) != 0, theReflection = (inKey & kKeyReflection) != 0;

    WGPUVertexAttribute theAttributes[4] = {};
    theAttributes[0].format = WGPUVertexFormat_Float32x3;
    theAttributes[0].offset = 0;
    theAttributes[0].shaderLocation = 0;
    theAttributes[1].format = WGPUVertexFormat_Float32x3;
    theAttributes[1].offset = 12;
    theAttributes[1].shaderLocation = 1;
    theAttributes[2].format = WGPUVertexFormat_Unorm8x4;   // the ARGB dword: B, G, R, A in memory (swizzled)
    theAttributes[2].offset = 24;
    theAttributes[2].shaderLocation = 2;
    theAttributes[3].format = WGPUVertexFormat_Float32x2;
    theAttributes[3].offset = 28;
    theAttributes[3].shaderLocation = 3;
    WGPUVertexBufferLayout theBuffer = {};
    theBuffer.stepMode = WGPUVertexStepMode_Vertex;
    theBuffer.arrayStride = 36;
    theBuffer.attributeCount = 4;
    theBuffer.attributes = theAttributes;

    WGPUBlendState theBlendState = {};
    if (theBlend) {
        WGPUBlendFactor theSrc = BlendFactor(theSource, theTargetAlpha);
        WGPUBlendFactor theDst = BlendFactor(theDestination, theTargetAlpha);
        if (theSource == GXBLEND_BOTHSRCALPHA) {
            theSrc = WGPUBlendFactor_SrcAlpha;
            theDst = WGPUBlendFactor_OneMinusSrcAlpha;
        } else if (theSource == GXBLEND_BOTHINVSRCALPHA) {
            theSrc = WGPUBlendFactor_OneMinusSrcAlpha;
            theDst = WGPUBlendFactor_SrcAlpha;
        }
        theBlendState.color.operation = theBlendState.alpha.operation = WGPUBlendOperation_Add;
        theBlendState.color.srcFactor = theBlendState.alpha.srcFactor = theSrc;
        theBlendState.color.dstFactor = theBlendState.alpha.dstFactor = theDst;
        if (theSrc == WGPUBlendFactor_SrcAlphaSaturated)
            theBlendState.alpha.srcFactor = WGPUBlendFactor_One;   // not allowed on the alpha channel
        if (theReflection) {   // (the reflection's alpha is how much the mirrored world covers: it adds up as "over")
            theBlendState.alpha.srcFactor = WGPUBlendFactor_One;
            theBlendState.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
        }
    }
    // the picture and, in the scene, the depth and normal, which the draws that write z write (blended or not: the
    // game blends its ground and its models)
    WGPUColorTargetState theTargets[3] = {};
    theTargets[0].format = WGPUTextureFormat_BGRA8Unorm;
    theTargets[0].blend = theBlend ? &theBlendState : NULL;
    theTargets[0].writeMask = WGPUColorWriteMask_All;
    theTargets[1].format = kGXSceneDepthFormat;
    theTargets[2].format = kGXSceneNormalFormat;
    // (a receiver writes no z and is still what the pixel shows: the water)
    theTargets[1].writeMask = theTargets[2].writeMask =
        theZWrite || (inKey & kKeyReceiver) ? WGPUColorWriteMask_All : WGPUColorWriteMask_None;
    WGPUFragmentState theFragment = {};
    theFragment.module = theCore.mShader[theFlat ? 1 : 0];
    theFragment.entryPoint = Name(theReflection ? "fragment_reflection" :
                                  theWater ? (theScene ? "fragment_water_scene" : "fragment_water") :
                                  theScene ? "fragment_scene" : "fragment_main");
    theFragment.targetCount = theScene ? 3 : 1;
    theFragment.targets = theTargets;
    WGPUDepthStencilState theDepthState = {};
    theDepthState.format = WGPUTextureFormat_Depth32Float;
    theDepthState.depthWriteEnabled = theZWrite ? WGPUOptionalBool_True : WGPUOptionalBool_False;
    theDepthState.depthCompare = theZFunction ? Compare(theZFunction) : WGPUCompareFunction_Always;
    theDepthState.stencilFront.compare = theDepthState.stencilBack.compare = WGPUCompareFunction_Always;
    theDepthState.stencilFront.failOp = theDepthState.stencilBack.failOp = WGPUStencilOperation_Keep;
    theDepthState.stencilFront.depthFailOp = theDepthState.stencilBack.depthFailOp = WGPUStencilOperation_Keep;
    theDepthState.stencilFront.passOp = theDepthState.stencilBack.passOp = WGPUStencilOperation_Keep;
    WGPURenderPipelineDescriptor theDescriptor = {};
    bool theParts = (inKey & kKeyParts) != 0;   // (its vertices from the parts' pool: no vertex buffer)
    theDescriptor.layout = theParts ? theCore.mPartPipelineLayout :
                           theWater ? theCore.mWaterPipelineLayout : theCore.mPipelineLayout;
    theDescriptor.vertex.module = theCore.mShader[theFlat ? 1 : 0];
    theDescriptor.vertex.entryPoint = Name(theParts ? "vertex_part" : theWater ? "vertex_water" : "vertex_main");
    theDescriptor.vertex.bufferCount = theParts ? 0 : 1;
    theDescriptor.vertex.buffers = theParts ? NULL : &theBuffer;
    theDescriptor.primitive.topology = theTopology == 0 ? WGPUPrimitiveTopology_PointList :
                                       theTopology == 1 ? WGPUPrimitiveTopology_LineList :
                                       WGPUPrimitiveTopology_TriangleList;
    // Direct3D culls by screen winding: CCW culls counter-clockwise triangles, CW clockwise ones
    theDescriptor.primitive.frontFace = WGPUFrontFace_CCW;
    theDescriptor.primitive.cullMode = theCull == 2 ? WGPUCullMode_Front : theCull == 1 ? WGPUCullMode_Back :
                                       WGPUCullMode_None;
    theDescriptor.depthStencil = theDepth ? &theDepthState : NULL;
    theDescriptor.multisample.count = theMultisampled ? 4 : 1;
    theDescriptor.multisample.mask = 0xffffffff;
    theDescriptor.fragment = &theFragment;
    return wgpuDeviceCreateRenderPipeline(theCore.mDevice, &theDescriptor);
}

// The pipelines made before they are first drawn with (GXWarmPipelines): one made at a draw stops that frame
// (CreatePipeline), a hitch the first time a game draws a thing it has not drawn yet (a unit's kind of blending, the
// selection, an effect). The keys are the ones the game has drawn with on this machine, kept in gx-pipelines.txt
// beside the configuration (a key a line, in hexadecimal; any it lacks are added at their first draw), and these,
// a game's usual ones, for a first run
static const unsigned long kUsualPipelines[] = {0xcb2, 0xcb1, 0x2cb2, 0x2cb1, 0x612cb2, 0x612452, 0x60a002, 0xe12cb2,
                                                0x1612002, 0x1612cb2, 0x1652cb2, 0x1652cb6, 0x160acb2, 0x652cb2};

static std::string PipelinesPath()
{
    char thePath[1024];
    if (PlatConfigGetPath(thePath, sizeof(thePath)) == 0)
        return std::string();
    std::string theFile(thePath);
    size_t theSlash = theFile.find_last_of("/\\");
    return (theSlash == std::string::npos ? std::string() : theFile.substr(0, theSlash + 1)) + "gx-pipelines.txt";
}

// the pipelines' map, between the draws and GXWarmPipelines' thread; it guards sListedPipelines too
static std::mutex sPipelinesLock;
// the keys gx-pipelines.txt and kUsualPipelines list (a draw adds a key to the file only once)
static std::set<unsigned long> sListedPipelines;

static WGPURenderPipeline Pipeline(unsigned long inKey)
{
    GXCore& theCore = GXGetCore();
    {
        std::lock_guard<std::mutex> theGuard(sPipelinesLock);
        std::map<unsigned long, WGPURenderPipeline>::iterator theFound = theCore.mPipelines.find(inKey);
        if (theFound != theCore.mPipelines.end())
            return theFound->second;
    }
    WGPURenderPipeline thePipeline = CreatePipeline(inKey);
    {
        std::lock_guard<std::mutex> theGuard(sPipelinesLock);
        std::map<unsigned long, WGPURenderPipeline>::iterator theFound = theCore.mPipelines.find(inKey);
        if (theFound != theCore.mPipelines.end()) {   // (the warming thread made it meanwhile)
            wgpuRenderPipelineRelease(thePipeline);
            return theFound->second;
        }
        theCore.mPipelines[inKey] = thePipeline;
        if (!sListedPipelines.insert(inKey).second)
            return thePipeline;
    }
    std::string thePath = PipelinesPath();   // (made before the next run's first frame)
    if (!thePath.empty())
        if (FILE* theFile = fopen(thePath.c_str(), "a")) {
            fprintf(theFile, "%lx\n", inKey);
            fclose(theFile);
        }
    GXLog("GX: pipeline %lx made at a draw", inKey);
    return thePipeline;
}

// Makes the kept and usual pipelines on a thread of its own, the device's other work going on: the ones a draw has
// not made by then (the map's lock held only to look and to keep)
void GXWarmPipelines()
{
    std::vector<unsigned long> theKeys(kUsualPipelines,
                                       kUsualPipelines + sizeof(kUsualPipelines) / sizeof(kUsualPipelines[0]));
    std::string thePath = PipelinesPath();
    if (!thePath.empty())
        if (FILE* theFile = fopen(thePath.c_str(), "r")) {
            unsigned long theKey;
            while (fscanf(theFile, "%lx", &theKey) == 1)
                if (std::find(theKeys.begin(), theKeys.end(), theKey) == theKeys.end())
                    theKeys.push_back(theKey);
            fclose(theFile);
        }
    {
        std::lock_guard<std::mutex> theGuard(sPipelinesLock);
        sListedPipelines.insert(theKeys.begin(), theKeys.end());
    }
    std::thread([theKeys]() {
        GXCore& theCore = GXGetCore();
        unsigned long theMade = 0;
        uint64_t theStart = PlatTimeMilliseconds64();
        for (unsigned long theKey : theKeys) {
            {
                std::lock_guard<std::mutex> theGuard(sPipelinesLock);
                if (theCore.mPipelines.find(theKey) != theCore.mPipelines.end())
                    continue;
            }
            WGPURenderPipeline thePipeline = CreatePipeline(theKey);
            std::lock_guard<std::mutex> theGuard(sPipelinesLock);
            if (theCore.mPipelines.find(theKey) != theCore.mPipelines.end())
                wgpuRenderPipelineRelease(thePipeline);
            else {
                theCore.mPipelines[theKey] = thePipeline;
                theMade++;
            }
        }
        GXLog("GX: %lu pipelines made ahead in %.0f ms", theMade, (double)(PlatTimeMilliseconds64() - theStart));
    }).detach();
}

// fx's first three (FF): the effects a draw with the device's state is drawn with
static void DrawEffects(GXDeviceData* d, uint32_t* outEffects)
{
    const unsigned long* rs = d->mRenderState;
    outEffects[0] = GXGetEffects().mPixelLighting && rs[GXRS_SHADEMODE] != GXSHADE_FLAT ? 1 : 0;
    outEffects[1] = GXGetEffects().mReceiver && !rs[GXRS_ZWRITEENABLE] ? 1 : 0;
    outEffects[2] = GXGetEffects().mDecal ? 1 : 0;
}

static void BuildUniform(GXDeviceData* d, GXSurfaceData* inTexture, GXFixedFunctionUniform& u)
{
    memset(&u, 0, sizeof(u));
    const unsigned long* rs = d->mRenderState;
    float theWV[16];
    Multiply(d->mTransform[GXTS_WORLD], d->mTransform[GXTS_VIEW], theWV);
    GXMATRIX theWVMatrix;
    memcpy(&theWVMatrix, theWV, sizeof(theWV));
    Multiply(theWVMatrix, d->mTransform[GXTS_PROJECTION], u.mWVP);
    memcpy(u.mWV, theWV, sizeof(theWV));
    Copy(d->mMaterial.dcvDiffuse, u.mMaterialDiffuse);
    Copy(d->mMaterial.dcvAmbient, u.mMaterialAmbient);
    Copy(d->mMaterial.dcvSpecular, u.mMaterialSpecular);
    Copy(d->mMaterial.dcvEmissive, u.mMaterialEmissive);
    Color(rs[GXRS_AMBIENT], u.mAmbient);
    Color(rs[GXRS_FOGCOLOR], u.mFogColor);
    u.mFog[0] = AsFloat(rs[GXRS_FOGSTART]);
    u.mFog[1] = AsFloat(rs[GXRS_FOGEND]);
    u.mFog[2] = rs[GXRS_FOGENABLE] && rs[GXRS_FOGVERTEXMODE] == GXFOG_LINEAR ? 1.0f : 0.0f;
    u.mFog[3] = d->mMaterial.dvPower;
    u.mPixel[0] = d->mViewport.dwWidth ? 1.0f / d->mViewport.dwWidth : 0.0f;
    u.mPixel[1] = d->mViewport.dwHeight ? 1.0f / d->mViewport.dwHeight : 0.0f;
    u.mPixel[2] = (float)(rs[GXRS_ALPHAREF] & 0xff);
    u.mPixel[3] = std::max((float)-16.0f, std::min(15.99f, AsFloat(d->mStageState[0][GXTSS_MIPMAPLODBIAS])));
    u.mSample[0] = AsFloat(d->mStageState[0][GXTSS_SAMPLEMINU]);
    u.mSample[1] = AsFloat(d->mStageState[0][GXTSS_SAMPLEMINV]);
    u.mSample[2] = AsFloat(d->mStageState[0][GXTSS_SAMPLEMAXU]);
    u.mSample[3] = AsFloat(d->mStageState[0][GXTSS_SAMPLEMAXV]);
    u.mTone[0] = AsFloat(d->mStageState[0][GXTSS_SATURATION]);
    u.mTone[1] = AsFloat(d->mStageState[0][GXTSS_ROUND]);
    for (int i = 0; i < 4; i++)
        u.mRound[i] = AsFloat(d->mStageState[0][GXTSS_ROUNDMINU + i]);
    bool theColorVertex = rs[GXRS_COLORVERTEX] != 0;
    u.mMode[0] = rs[GXRS_LIGHTING] ? 1 : 0;
    u.mMode[1] = theColorVertex && rs[GXRS_DIFFUSEMATERIALSOURCE] == GXMCS_COLOR1;
    u.mMode[2] = theColorVertex && rs[GXRS_AMBIENTMATERIALSOURCE] == GXMCS_COLOR1;
    u.mMode[3] = rs[GXRS_LIGHTING] && rs[GXRS_SPECULARENABLE];
    const unsigned long* s = d->mStageState[0];
    u.mStage[0] = s[GXTSS_COLOROP];
    u.mStage[1] = s[GXTSS_COLORARG1];
    u.mStage[2] = s[GXTSS_COLORARG2];
    u.mStage[3] = s[GXTSS_ALPHAOP];
    u.mStage2[0] = s[GXTSS_ALPHAARG1];
    u.mStage2[1] = s[GXTSS_ALPHAARG2];
    u.mStage2[2] = rs[GXRS_ALPHATESTENABLE] ? (rs[GXRS_ALPHAFUNC] ? rs[GXRS_ALPHAFUNC] : GXCMP_ALWAYS) : 0;
    u.mStage2[3] = rs[GXRS_COLORKEYENABLE] && inTexture && inTexture->Top()->mHasKey ? 1 : 0;
    DrawEffects(d, u.mEffects);
    const GXMATRIX& V = d->mTransform[GXTS_VIEW];
    for (int i = 0; i < 8; i++) {
        const GXLIGHT& L = d->mLights[i];
        GXLightUniform& o = u.mLights[i];
        Copy(L.dcvDiffuse, o.mDiffuse);
        Copy(L.dcvSpecular, o.mSpecular);
        Copy(L.dcvAmbient, o.mAmbient);
        // to view space: positions as points, directions as vectors (row vectors times View)
        const GXVECTOR& p = L.dvPosition;
        o.mPosition[0] = p.x * V._11 + p.y * V._21 + p.z * V._31 + V._41;
        o.mPosition[1] = p.x * V._12 + p.y * V._22 + p.z * V._32 + V._42;
        o.mPosition[2] = p.x * V._13 + p.y * V._23 + p.z * V._33 + V._43;
        const GXVECTOR& n = L.dvDirection;
        float theX = n.x * V._11 + n.y * V._21 + n.z * V._31;
        float theY = n.x * V._12 + n.y * V._22 + n.z * V._32;
        float theZ = n.x * V._13 + n.y * V._23 + n.z * V._33;
        float theLength = sqrtf(theX * theX + theY * theY + theZ * theZ);
        if (theLength > 0.0f) {
            theX /= theLength;
            theY /= theLength;
            theZ /= theLength;
        }
        o.mDirection[0] = theX;
        o.mDirection[1] = theY;
        o.mDirection[2] = theZ;
        o.mAttenuation[0] = L.dvAttenuation0;
        o.mAttenuation[1] = L.dvAttenuation1;
        o.mAttenuation[2] = L.dvAttenuation2;
        o.mAttenuation[3] = L.dvRange > 0.0f ? L.dvRange : 3.4e38f;
        o.mKind[0] = L.dltType;
        o.mKind[1] = d->mLightOn[i] ? 1 : 0;
    }
    const GXGROUNDSTATE& g = d->mGround;
    u.mGround[0] = (float)g.dwMode;
    u.mGround[1] = g.dvWaveTime;
    u.mGround[2] = g.dvWaveWater;
    u.mGround[3] = g.dvWaveSeabed;
    for (int i = 0; i < 3; i++)
        u.mGroundAmbient[i] = g.dvAmbient[i];
    u.mGroundAmbient[3] = g.bAllVisible ? 1.0f : 0.0f;
    for (unsigned long i = 0; i < 8 && i < g.dwLightCount; i++) {
        for (int k = 0; k < 3; k++) {
            u.mGroundDirection[i][k] = g.dvLightDirection[i][k];
            u.mGroundColor[i][k] = g.dvLightColor[i][k];
        }
        u.mGroundDirection[i][3] = 1.0f;
    }
    u.mReflected[0] = (float)d->mViewport.dwX;
    u.mReflected[1] = (float)d->mViewport.dwY;
}

// a draw's statistics (inVertices: the inCount drawn, 36 bytes each)
static void DrawStats(GXDeviceData* d, GXPRIMITIVETYPE inType, const unsigned char* inVertices, unsigned long inCount,
                      const unsigned short* inIndices, unsigned long inIndexCount, bool inTextured)
{
    if (!StatsOn())
        return;
    GXDrawStats& s = sStats;
    unsigned long theTopology = inType == GXPT_POINTLIST ? 0 : inType == GXPT_LINELIST ? 1 : 2;
    unsigned long theElements = inIndices ? inIndexCount : inCount;
    s.mDraws[theTopology]++;
    s.mPrimitives[theTopology] += theTopology == 0 ? theElements : theTopology == 1 ? theElements / 2 : theElements / 3;
    s.mLit += d->mRenderState[GXRS_LIGHTING] ? 1 : 0;
    s.mTextured += inTextured ? 1 : 0;
    s.mBlended += d->mRenderState[GXRS_ALPHABLENDENABLE] ? 1 : 0;
    s.mZ += d->mRenderState[GXRS_ZENABLE] ? 1 : 0;
    s.mAmbient = d->mRenderState[GXRS_AMBIENT];
    if (d->mRenderState[GXRS_FOGENABLE]) {
        s.mFogged++;
        s.mFogStart = AsFloat(d->mRenderState[GXRS_FOGSTART]);
        s.mFogEnd = AsFloat(d->mRenderState[GXRS_FOGEND]);
        s.mFogColor = d->mRenderState[GXRS_FOGCOLOR];
    }
    if (!sStatsVertices)
        return;
    float theWV[16], theWVP[16];
    Multiply(d->mTransform[GXTS_WORLD], d->mTransform[GXTS_VIEW], theWV);
    GXMATRIX theWVMatrix;
    memcpy(&theWVMatrix, theWV, sizeof(theWV));
    Multiply(theWVMatrix, d->mTransform[GXTS_PROJECTION], theWVP);
    for (unsigned long i = 0; i < inCount; i++) {
        const unsigned char* v = inVertices + (size_t)i * 36;
        float p[3];
        memcpy(p, v, sizeof(p));
        float c[4];
        for (int k = 0; k < 4; k++)
            c[k] = p[0] * theWVP[k] + p[1] * theWVP[4 + k] + p[2] * theWVP[8 + k] + theWVP[12 + k];
        s.mVertices++;
        if (d->mRenderState[GXRS_FOGENABLE]) {
            float z = p[0] * theWV[2] + p[1] * theWV[6] + p[2] * theWV[10] + theWV[14];
            s.mFogZone[z < s.mFogStart ? 0 : z <= s.mFogEnd ? 1 : 2]++;
        }
        if (c[3] > 0.0f) {
            s.mInFront++;
            if (fabsf(c[0]) <= c[3] && fabsf(c[1]) <= c[3] && c[2] >= 0.0f && c[2] <= c[3])
                s.mInside++;
        }
        const float theClip[3] = {c[3] != 0.0f ? c[0] / c[3] : 0.0f, c[3] != 0.0f ? c[1] / c[3] : 0.0f, c[3]};
        for (int k = 0; k < 3; k++) {
            s.mMinClip[k] = std::min(s.mMinClip[k], theClip[k]);
            s.mMaxClip[k] = std::max(s.mMaxClip[k], theClip[k]);
        }
        for (int k = 0; k < 4; k++) {
            s.mMin[k] = std::min(s.mMin[k], v[24 + k]);
            s.mMax[k] = std::max(s.mMax[k], v[24 + k]);
        }
    }
}

// the texture that stage 0 samples (NULL: none, or the stage is off)
static GXSurfaceData* StageTexture(GXDeviceData* d)
{
    return d->mTexture[0] && d->mStageState[0][GXTSS_COLOROP] != GXTOP_DISABLE ? d->mTexture[0]->mData : NULL;
}

// the cut-out of a draw with the device's state: the texture whose alpha the alpha test passes the greater of (the
// trees' leaves), or NULL
static GXSurface* CutOut(GXDeviceData* d, GXSurfaceData* inTexture, float& outAlpha)
{
    const unsigned long* rs = d->mRenderState;
    outAlpha = (rs[GXRS_ALPHAREF] & 0xff) / 255.0f;
    if (inTexture && rs[GXRS_ALPHATESTENABLE] &&
        (rs[GXRS_ALPHAFUNC] == GXCMP_GREATER || rs[GXRS_ALPHAFUNC] == GXCMP_GREATEREQUAL))
        return d->mTexture[0];
    return NULL;
}

// tells the open scene (GXEffects.cpp) of a draw of triangles that writes z
static void NoteSceneDraw(GXDeviceData* d, const unsigned char* inVertices, unsigned long inCount,
                          const unsigned short* inIndices, unsigned long inIndexCount, GXSurfaceData* inTexture)
{
    float theWorldView[16];
    Multiply(d->mTransform[GXTS_WORLD], d->mTransform[GXTS_VIEW], theWorldView);
    GXSceneDraw theDraw = {};
    theDraw.mWorldView = theWorldView;
    theDraw.mView = &d->mTransform[GXTS_VIEW]._11;
    theDraw.mProjection = &d->mTransform[GXTS_PROJECTION]._11;
    theDraw.mViewport = &d->mViewport;
    theDraw.mVertices = inVertices;
    theDraw.mVertexCount = inCount;
    theDraw.mIndices = inIndices;
    theDraw.mIndexCount = inIndexCount;
    theDraw.mLit = d->mRenderState[GXRS_LIGHTING] != 0;
    theDraw.mGround = d->mGround.dwMode == GXGROUND_TERRAIN || d->mGround.dwMode == GXGROUND_WATER;
    theDraw.mCutOut = CutOut(d, inTexture, theDraw.mCutOutAlpha);
    GXSceneNote(theDraw);
}

// tells the open scene of a draw of triangles that is added to the picture: a light, of the colour the draw gives
// its texels (lit: the ambient light's, which is how the game dims a fire in the fog; unlit: its vertices')
static void NoteSceneGlow(GXDeviceData* d, const unsigned char* inVertices, unsigned long inCount,
                          GXSurfaceData* inTexture)
{
    const unsigned long* rs = d->mRenderState;
    GXSceneGlow theGlow = {};
    theGlow.mWorld = &d->mTransform[GXTS_WORLD]._11;
    theGlow.mView = &d->mTransform[GXTS_VIEW]._11;
    theGlow.mVertices = inVertices;
    theGlow.mVertexCount = inCount;
    theGlow.mTexture = inTexture ? inTexture->Top() : NULL;
    if (rs[GXRS_LIGHTING]) {
        float theAmbient[4];
        Color(rs[GXRS_AMBIENT], theAmbient);
        const GXMATERIAL& m = d->mMaterial;
        theGlow.mColor[0] = std::min<float>(1.0f, theAmbient[0] * m.dcvAmbient.r + m.dcvEmissive.r);
        theGlow.mColor[1] = std::min<float>(1.0f, theAmbient[1] * m.dcvAmbient.g + m.dcvEmissive.g);
        theGlow.mColor[2] = std::min<float>(1.0f, theAmbient[2] * m.dcvAmbient.b + m.dcvEmissive.b);
    } else {
        unsigned long theSum[3] = {};
        for (unsigned long i = 0; i < inCount; i++) {
            const unsigned char* theDiffuse = inVertices + (size_t)i * 36 + 24;   // B, G, R, A
            theSum[0] += theDiffuse[2];
            theSum[1] += theDiffuse[1];
            theSum[2] += theDiffuse[0];
        }
        for (int k = 0; k < 3; k++)
            theGlow.mColor[k] = theSum[k] / (255.0f * inCount);
    }
    GXSceneNoteGlow(theGlow);
}

// the pipeline key of a draw of inTopology (0 points, 1 lines, 2 triangles) with the device's state
static unsigned long DrawKey(GXDeviceData* d, unsigned long inTopology, GXSurfaceData* inTarget, GXSurfaceData* inDepth,
                             bool inScene)
{
    const unsigned long* rs = d->mRenderState;
    unsigned long theCull =
        inTopology == 2 ? (rs[GXRS_CULLMODE] == GXCULL_CW ? 1 : rs[GXRS_CULLMODE] == GXCULL_CCW ? 2 : 0) : 0;
    bool theBlend = rs[GXRS_ALPHABLENDENABLE] != 0;
    bool theZ = inDepth && rs[GXRS_ZENABLE];
    return inTopology | (theCull << 2) | ((theBlend ? 1u : 0u) << 4) |
           (theBlend ? ((rs[GXRS_SRCBLEND] & 15) << 5) | ((rs[GXRS_DESTBLEND] & 15) << 9) : 0) |
           ((inDepth ? 1u : 0u) << 13) | ((theZ ? (rs[GXRS_ZFUNC] & 15) : 0) << 14) |
           ((theZ && rs[GXRS_ZWRITEENABLE] ? 1u : 0u) << 18) |
           ((rs[GXRS_SHADEMODE] == GXSHADE_FLAT ? 1u : 0u) << 19) |
           ((inTarget->mFormat.mMask[3] ? 1u : 0u) << 20) |
           (inScene ? kKeyScene : 0) | (inScene && GXSceneSamples() > 1 ? kKeyMultisampled : 0) |
           (inScene && GXGetEffects().mReceiver && !rs[GXRS_ZWRITEENABLE] ? kKeyReceiver : 0);
}

// opens the pass of a draw into inTarget and sets its pipeline and viewport; false when the viewport leaves nothing
// to draw
static bool BeginDraw(GXDeviceData* d, GXSurfaceData* inTarget, GXSurfaceData* inDepth, unsigned long inKey)
{
    GXCore& theCore = GXGetCore();
    WGPURenderPipeline thePipeline = Pipeline(inKey);
    theCore.BeginPass(inTarget, inDepth);
    if (thePipeline != theCore.mPassPipeline) {
        wgpuRenderPassEncoderSetPipeline(theCore.mPass, thePipeline);
        theCore.mPassPipeline = thePipeline;
    }
    const GXVIEWPORT& v = d->mViewport;
    float theX = (float)std::min(v.dwX, inTarget->mWidth), theY = (float)std::min(v.dwY, inTarget->mHeight);
    float theW = (float)std::min(v.dwWidth, inTarget->mWidth - (unsigned long)theX);
    float theH = (float)std::min(v.dwHeight, inTarget->mHeight - (unsigned long)theY);
    if (theW <= 0.0f || theH <= 0.0f)
        return false;
    float theMinZ = std::max(0.0f, std::min(1.0f, v.dvMinZ)), theMaxZ = std::max(theMinZ, std::min(1.0f, v.dvMaxZ));
    theCore.SetViewport(theX, theY, theW, theH, theMinZ, theMaxZ);
    theCore.SetScissor(0, 0, inTarget->mWidth, inTarget->mHeight);
    inTarget->mUsedSerial = theCore.mSerial;
    return true;
}

// the sampler (GXSamplerKey) the stage samples its texture (NULL: none) with
static unsigned long StageSampler(GXDeviceData* d, GXSurfaceData* inTexture)
{
    const unsigned long* s = d->mStageState[0];
    // (the texture filter switched off: the nearest texel of the nearest mip level, whatever the stage asks for)
    bool theFilter = GXGetEffects().mTextureFilter;
    unsigned long theMip = inTexture && inTexture->Top()->mMipLevels > 1 ? s[GXTSS_MIPFILTER] : GXTFP_NONE;
    if (!theFilter && theMip == GXTFP_LINEAR)
        theMip = GXTFP_POINT;
    return GXSamplerKey(s[GXTSS_ADDRESS], theFilter ? s[GXTSS_MINFILTER] : GXTFN_POINT,
                        theFilter ? s[GXTSS_MAGFILTER] : GXTFG_POINT, theMip);
}

static WGPUBindGroup WaterGroup(unsigned long);

// Resolve both groups before binding either. The water group also depends on the current picture.
static bool BindTexture(GXDeviceData* d, GXSurfaceData* inTexture, uint32_t inUniformOffset, bool inWater = false)
{
    GXCore& theCore = GXGetCore();
    const unsigned long key = StageSampler(d, inTexture);
    GXGroups groups;
    if (!theCore.ResolveGroups(inTexture, key, groups))
        return false;
    if (inWater) {
        groups.mSampler = WaterGroup(key);
        if (!groups.mSampler)
            return false;
    }
    theCore.SetGroup(0, groups.mTexture, inUniformOffset, true);
    theCore.SetGroup(1, groups.mSampler, 0, false);
    if (inTexture)
        inTexture->Top()->mUsedSerial = theCore.mSerial;
    return true;
}

// the device's uniform, built again when its state changed (or the effects it reads did)
static uint32_t DrawUniform(GXDeviceData* d, GXSurfaceData* inTexture)
{
    GXCore& theCore = GXGetCore();
    if (d->mUniformDirty || d->mUniformSerial != theCore.mSerial ||
        d->mUniformPixelLighting != GXGetEffects().mPixelLighting ||
        d->mUniformReceiver != GXGetEffects().mReceiver || d->mUniformDecal != GXGetEffects().mDecal) {
        GXFixedFunctionUniform theUniform;
        BuildUniform(d, inTexture, theUniform);
        d->mUniformOffset = theCore.Ring(theCore.mUniformRing, theCore.mUniformOffset, GXCore::kUniformRingSize - 2048,
                                         &theUniform, sizeof(theUniform), 256);
        d->mUniformSerial = theCore.mSerial;
        d->mUniformDirty = false;
        d->mUniformPixelLighting = GXGetEffects().mPixelLighting;
        d->mUniformReceiver = GXGetEffects().mReceiver;
        d->mUniformDecal = GXGetEffects().mDecal;
    }
    return d->mUniformOffset;
}

// ---- the water's reflection (GXEFFECT_WATERREFLECTIONS)
//
// The world over the water's level, mirrored about it into a picture of half the view's size each way, which the
// water shows (fragment_water). The level is world z = 0: the water's vertices are drawn rippled about it
// (vertex_main). While the switch is on and the frame before drew water into its 3D view, the frame's draws into that
// view that the water mirrors are recorded: the terrain (GXGROUND_TERRAIN) and what is lit and writes Z (a unit, a
// building, a tree; not what lies on the ground, GXEFFECT_DECAL), drawn or only cast out of the view
// (GXEFFECT_CASTER). The record is drawn into the picture (GXDrawReflection) when the world is drawn (GXSHADE_WORLD),
// at a water draw into a view that says nothing, and before the parts' pools are emptied: each draw with its own
// pipeline and state, its winding turned, and the mirror's projection in its own's place. The mirror takes a
// view-space point to the world through the ground's view V, turns its z about the level and takes it back: V^-1 F V,
// F = diag(1, 1, -1, 1), exact for any affine view; what lies under the level is left out (fragment_reflection). The
// record lasts the frame (GXSurfaceData::Present) and holds the textures and the vertex buffers it draws with until
// then.

// a uniform the recorded draws were drawn with (fx.w: 1 for a blended draw), the projection in it, and its mirrored
// copy: the encoder it was written for (GXCore::mSerial; 0: none) and its offset in the uniform ring
struct GXMirrorUniform {
    GXFixedFunctionUniform mUniform;
    GXMATRIX mProjection;
    unsigned long long mSerial;
    uint32_t mOffset;
};

// A draw recorded: its pipeline outside the scene (DrawKey), its uniform, its viewport's depth range, its texture's
// top level (NULL: none) and its sampler, and what it draws: an optimized vertex buffer's vertices (mBuffer), vertices
// copied (GXReflection::mVertices), or models' parts (mParts: their instances copied, GXReflection::mInstances, and
// their triangles in the parts' index pool); with its indices copied (GXReflection::mIndices) or none
struct GXMirrored {
    unsigned long mKey;
    unsigned long mUniform;              // GXReflection::mUniforms'
    float mMinZ, mMaxZ;
    GXSurfaceData* mTexture;
    unsigned long mSamplerKey;
    WGPUBuffer mBuffer;
    bool mParts;
    unsigned long mFirst, mCount;        // the vertices (the buffer's or mVertices'), or the instances
    unsigned long mIndexFirst;           // into mIndices, or, for parts, bytes into the index pool
    unsigned long mIndexCount;           // 0: the vertices are a list
};

struct GXReflection {
    // the record (the vectors keep their room from frame to frame)
    std::vector<GXMirrorUniform> mUniforms;
    std::vector<GXMirrored> mDraws;
    std::vector<unsigned char> mVertices;           // 36 bytes each
    std::vector<unsigned short> mIndices;
    std::vector<GXPartInstance> mInstances;
    std::vector<GXSurface*> mHeld;                  // the textures it holds, a reference each
    std::vector<WGPUBuffer> mBuffers;               // and the vertex buffers
    size_t mDrawn = 0;                              // the draws drawn into the picture
    // the frame: whether the one before drew water into its 3D view (then this one records) and whether it does;
    // the view recorded (the first recorded draw's viewport and target); the ground's view's mirror and V^-1's third
    // column (world z of a view-space point); whether the camera is over the level; and whether the picture was
    // cleared in it (mPictured: GXCore::mFramesShown + 1)
    bool mWaterBefore = false, mWater = false;
    GXSurfaceData* mViewTarget = NULL;              // NULL: no view yet
    GXVIEWPORT mView = {};
    bool mHasMirror = false, mOverWater = false;
    GXMATRIX mMirror = {};
    float mLevel[4] = {};
    unsigned long long mPictured = 0;
    // the picture, made for the view's size, and the water's group with it
    unsigned long mWidth = 0, mHeight = 0;
    WGPUTexture mPicture = NULL, mZ = NULL;
    WGPUTextureView mPictureView = NULL, mZView = NULL;
    WGPUBindGroup mWaterGroups[256] = {};
    bool mFailed = false;                           // the picture could not be made: the water is drawn plain
};
static GXReflection sReflection;

// the bytes of vertices a frame copies for the reflection at most (its draws of copied vertices after them are not
// mirrored), as the shadows' casters are kept (GXEffects.cpp)
static const size_t kMostMirroredVertices = GXCore::kVertexRingSize / 4;
static const size_t kMostMirroredInstances = GXCore::kPartRingSize / 4;   // (and parts' instances)

// the stamp of what the frame's record holds (GXSurfaceData::mMirrorFrame, GXDeviceData::mMirrorFrame,
// GXReflection::mPictured)
static unsigned long long ReflectionFrame()
{
    return GXGetCore().mFramesShown + 1;
}

// the inverse of an affine transform (row vectors: its last column 0, 0, 0, 1); false when it has none
static bool InvertAffine(const GXMATRIX& inMatrix, GXMATRIX& outInverse)
{
    const float* m = &inMatrix._11;
    float* o = &outInverse._11;
    // the linear part's inverse, its adjugate over its determinant; then the translation taken back through it
    const float theAdjugate[9] = {m[5] * m[10] - m[6] * m[9], m[2] * m[9] - m[1] * m[10], m[1] * m[6] - m[2] * m[5],
                                  m[6] * m[8] - m[4] * m[10], m[0] * m[10] - m[2] * m[8], m[2] * m[4] - m[0] * m[6],
                                  m[4] * m[9] - m[5] * m[8], m[1] * m[8] - m[0] * m[9], m[0] * m[5] - m[1] * m[4]};
    float theDeterminant = m[0] * theAdjugate[0] + m[1] * theAdjugate[3] + m[2] * theAdjugate[6];
    if (theDeterminant == 0.0f)
        return false;
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++)
            o[r * 4 + c] = theAdjugate[r * 3 + c] / theDeterminant;
        o[r * 4 + 3] = 0.0f;
    }
    for (int c = 0; c < 3; c++)
        o[12 + c] = -(m[12] * o[c] + m[13] * o[4 + c] + m[14] * o[8 + c]);
    o[15] = 1.0f;
    return true;
}

// the mirror of the ground's view inView (a ground draw's world transform is the identity): V^-1 F V; and V^-1's third
// column, world z of a view-space point, whose last is the camera's height
static void TakeMirror(const GXMATRIX& inView)
{
    GXReflection& r = sReflection;
    GXMATRIX theInverse;
    if (!InvertAffine(inView, theInverse))
        return;
    GXMATRIX theTurned = inView;   // F V: V's third row turned
    theTurned._31 = -theTurned._31;
    theTurned._32 = -theTurned._32;
    theTurned._33 = -theTurned._33;
    theTurned._34 = -theTurned._34;
    Multiply(theInverse, theTurned, &r.mMirror._11);
    const float theLevel[4] = {theInverse._13, theInverse._23, theInverse._33, theInverse._43};
    memcpy(r.mLevel, theLevel, sizeof(theLevel));
    r.mOverWater = theInverse._43 > 0.0f;
    r.mHasMirror = true;
}

// whether a draw of inTopology (2: triangles) into inTarget with inDepth (NULL: none) goes into the 3D view the
// reflection records: in perspective, testing Z, with the view's viewport (the first recorded draw's; until there is
// one, any as large as the scene's 3D view)
static bool IsReflectedView(GXDeviceData* d, GXSurfaceData* inTarget, GXSurfaceData* inDepth, unsigned long inTopology)
{
    GXReflection& r = sReflection;
    const GXVIEWPORT& v = d->mViewport;
    if (inTopology != 2 || !inDepth || !d->mRenderState[GXRS_ZENABLE] || d->mTransform[GXTS_PROJECTION]._34 == 0.0f)
        return false;
    if (!r.mViewTarget)
        return (unsigned long long)v.dwWidth * v.dwHeight * kGXSmallestViewPart >=
               (unsigned long long)inTarget->mWidth * inTarget->mHeight;
    return inTarget == r.mViewTarget && v.dwX == r.mView.dwX && v.dwY == r.mView.dwY && v.dwWidth == r.mView.dwWidth &&
           v.dwHeight == r.mView.dwHeight;
}

// whether the reflection records a draw of inTopology with the device's state into inTarget: the terrain, or what is
// lit and writes Z (not what lies on the ground, nor a receiver), into the frame's 3D view
static bool Records(GXDeviceData* d, GXSurfaceData* inTarget, GXSurfaceData* inDepth, unsigned long inTopology)
{
    const GXEffects& e = GXGetEffects();
    const unsigned long* rs = d->mRenderState;
    bool theObject = d->mGround.dwMode == GXGROUND_NONE && rs[GXRS_LIGHTING] && rs[GXRS_ZWRITEENABLE] && !e.mDecal &&
                     !e.mReceiver;
    return e.mWaterReflections && sReflection.mWaterBefore && (theObject || d->mGround.dwMode == GXGROUND_TERRAIN) &&
           IsReflectedView(d, inTarget, inDepth, inTopology);
}

// a draw recorded into inTarget: the frame's view is its viewport if it has none yet, and the mirror is its view's if
// it is the frame's first ground draw
static void TakeView(GXDeviceData* d, GXSurfaceData* inTarget)
{
    GXReflection& r = sReflection;
    if (!r.mViewTarget) {
        r.mViewTarget = inTarget;
        r.mView = d->mViewport;
    }
    if (!r.mHasMirror && (d->mGround.dwMode == GXGROUND_TERRAIN || d->mGround.dwMode == GXGROUND_WATER))
        TakeMirror(d->mTransform[GXTS_VIEW]);
}

// inTexture's top level (NULL: none), held until the frame is shown
static GXSurfaceData* HoldTexture(GXSurfaceData* inTexture)
{
    if (!inTexture)
        return NULL;
    GXSurfaceData* theTop = inTexture->Top();
    if (theTop->mMirrorFrame != ReflectionFrame()) {
        theTop->mMirrorFrame = ReflectionFrame();
        theTop->mOwner->AddRef();
        sReflection.mHeld.push_back(theTop->mOwner);
    }
    return theTop;
}

// inBuffer, held until the frame is shown (the terrain's layers: a handful a frame)
static WGPUBuffer HoldBuffer(WGPUBuffer inBuffer)
{
    std::vector<WGPUBuffer>& theHeld = sReflection.mBuffers;
    if (std::find(theHeld.begin(), theHeld.end(), inBuffer) == theHeld.end()) {
        wgpuBufferAddRef(inBuffer);
        theHeld.push_back(inBuffer);
    }
    return inBuffer;
}

// a uniform kept in the record: inUniform, built with the device's state
static unsigned long KeepUniform(GXDeviceData* d, const GXFixedFunctionUniform& inUniform)
{
    GXReflection& r = sReflection;
    r.mUniforms.resize(r.mUniforms.size() + 1);
    GXMirrorUniform& theKept = r.mUniforms.back();
    theKept.mUniform = inUniform;
    theKept.mUniform.mEffects[3] = d->mRenderState[GXRS_ALPHABLENDENABLE] ? 1 : 0;
    theKept.mProjection = d->mTransform[GXTS_PROJECTION];
    theKept.mSerial = 0;
    theKept.mOffset = 0;
    return (unsigned long)(r.mUniforms.size() - 1);
}

// the record's copy of the device's uniform for a draw with inTexture: the one kept since its state last changed (and
// the effects it reads did not), or a new one
static unsigned long MirrorUniform(GXDeviceData* d, GXSurfaceData* inTexture)
{
    GXReflection& r = sReflection;
    uint32_t theEffects[3];
    DrawEffects(d, theEffects);
    if (d->mMirrorUniform != ~0ul && d->mMirrorFrame == ReflectionFrame() &&
        !memcmp(r.mUniforms[d->mMirrorUniform].mUniform.mEffects, theEffects, sizeof(theEffects)))
        return d->mMirrorUniform;
    GXFixedFunctionUniform theUniform;
    BuildUniform(d, inTexture, theUniform);
    d->mMirrorUniform = KeepUniform(d, theUniform);
    d->mMirrorFrame = ReflectionFrame();
    return d->mMirrorUniform;
}

// a draw recorded with the device's state (what it draws is the caller's to give)
static GXMirrored& RecordDraw(GXDeviceData* d, unsigned long inKey, unsigned long inUniform, GXSurfaceData* inTexture)
{
    GXReflection& r = sReflection;
    const GXVIEWPORT& v = d->mViewport;
    GXMirrored theDraw = {};
    theDraw.mKey = inKey;
    theDraw.mUniform = inUniform;
    theDraw.mMinZ = std::max(0.0f, std::min(1.0f, v.dvMinZ));
    theDraw.mMaxZ = std::max(theDraw.mMinZ, std::min(1.0f, v.dvMaxZ));
    theDraw.mTexture = HoldTexture(inTexture);
    theDraw.mSamplerKey = StageSampler(d, inTexture);
    r.mDraws.push_back(theDraw);
    return r.mDraws.back();
}

// The reflection's part in a draw (Draw), drawn or only cast (GXEFFECT_CASTER): a water draw into the 3D view marks the
// frame and has what the record holds drawn into the picture; a draw the water mirrors is recorded. Returns whether
// the draw is the water's, showing the reflection (kKeyWater)
static bool MirrorDraw(GXDeviceData* d, GXSurfaceData* inTarget, GXSurfaceData* inDepth, unsigned long inTopology,
                       const unsigned char* inVertices, WGPUBuffer inGPUBuffer, unsigned long inGPUOffset,
                       unsigned long inCount, const unsigned short* inIndices, unsigned long inIndexCount,
                       GXSurfaceData* inTexture)
{
    GXReflection& r = sReflection;
    if (!GXGetEffects().mWaterReflections)
        return false;
    if (d->mGround.dwMode == GXGROUND_WATER) {
        if (GXGetEffects().mCaster || !IsReflectedView(d, inTarget, inDepth, inTopology))
            return false;
        r.mWater = true;
        if (!r.mWaterBefore)
            return false;
        if (!r.mHasMirror)
            TakeMirror(d->mTransform[GXTS_VIEW]);
        GXDrawReflection();
        return r.mViewTarget && r.mPictured == ReflectionFrame() && r.mPictureView;
    }
    size_t theBytes = (size_t)inCount * 36;
    if (!Records(d, inTarget, inDepth, inTopology) ||
        (!inGPUBuffer && r.mVertices.size() + theBytes > kMostMirroredVertices))
        return false;
    TakeView(d, inTarget);
    GXMirrored& theDraw = RecordDraw(d, DrawKey(d, inTopology, inTarget, inDepth, false), MirrorUniform(d, inTexture),
                                     inTexture);
    theDraw.mCount = inCount;
    if (inGPUBuffer) {
        theDraw.mBuffer = HoldBuffer(inGPUBuffer);
        theDraw.mFirst = inGPUOffset / 36;
    } else {
        theDraw.mFirst = (unsigned long)(r.mVertices.size() / 36);
        r.mVertices.insert(r.mVertices.end(), inVertices, inVertices + theBytes);
    }
    if (inIndices) {
        theDraw.mIndexFirst = (unsigned long)r.mIndices.size();
        theDraw.mIndexCount = inIndexCount;
        r.mIndices.insert(r.mIndices.end(), inIndices, inIndices + inIndexCount);
    }
    return false;
}

// A picture can outlive a failed allocation. Retry the missing group on a later frame even at the same size.
static WGPUBindGroup WaterGroup(unsigned long inKey)
{
    GXReflection& r = sReflection;
    if (!r.mPictureView || inKey >= 256)
        return NULL;
    WGPUBindGroup& group = r.mWaterGroups[inKey];
    if (group)
        return group;

    GXCore& core = GXGetCore();
    WGPUBindGroupEntry entries[3] = {};
    entries[0].binding = 0;
    entries[0].sampler = core.Sampler(inKey);
    entries[1].binding = 2;
    entries[1].textureView = r.mPictureView;
    entries[2].binding = 3;
    entries[2].sampler = core.Sampler(GXSamplerKey(GXTADDRESS_CLAMP, GXTFN_LINEAR, GXTFG_LINEAR, GXTFP_NONE));
    if (!entries[0].sampler || !entries[2].sampler)
        return NULL;
    WGPUBindGroupDescriptor desc = {};
    desc.layout = core.mWaterLayout;
    desc.entryCount = 3;
    desc.entries = entries;
    group = core.CreateGroupChecked(desc);
    return group;
}

static void ReleaseWaterGroups()
{
    for (auto& group : sReflection.mWaterGroups) {
        if (group)
            GXGetCore().ReleaseGroup(group);
        group = NULL;
    }
}

static void ReleasePicture()
{
    GXReflection& r = sReflection;
    ReleaseWaterGroups();
    if (r.mPictureView)
        wgpuTextureViewRelease(r.mPictureView);
    if (r.mZView)
        wgpuTextureViewRelease(r.mZView);
    if (r.mPicture)
        wgpuTextureRelease(r.mPicture);   // (not destroyed: recorded commands may still use it)
    if (r.mZ)
        wgpuTextureRelease(r.mZ);
    r.mPictureView = r.mZView = NULL;
    r.mPicture = r.mZ = NULL;
    r.mWidth = r.mHeight = 0;
}

// the picture for the view, half its size each way (made again when that changes).
// False when it cannot be made: the water is drawn plain until the switch is turned off and on again
static bool ReflectionPicture()
{
    GXReflection& r = sReflection;
    unsigned long theWidth = (r.mView.dwWidth + 1) / 2, theHeight = (r.mView.dwHeight + 1) / 2;
    if (r.mFailed || (r.mPicture && r.mWidth == theWidth && r.mHeight == theHeight))
        return !r.mFailed;
    ReleasePicture();
    r.mPicture = GXCreateTexture(theWidth, theHeight, WGPUTextureFormat_BGRA8Unorm, 1,
                                 WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding, r.mPictureView);
    r.mZ = GXCreateTexture(theWidth, theHeight, WGPUTextureFormat_Depth32Float, 1, WGPUTextureUsage_RenderAttachment,
                           r.mZView);
    if (!r.mPictureView || !r.mZView) {
        ReleasePicture();
        r.mFailed = true;
        GXLog("GX: no %lux%lu picture for the water's reflection: the water is drawn without it", theWidth, theHeight);
        return false;
    }
    r.mWidth = theWidth;
    r.mHeight = theHeight;
    GXLog("GX: the water's reflection %lux%lu", theWidth, theHeight);
    return true;
}

// a recorded draw's pipeline into the reflection: its winding turned by the mirror (Direct3D's culling of CW and CCW
// triangles swapped), and no alpha in the target (the picture's alpha is coverage)
static unsigned long ReflectionKey(unsigned long inKey)
{
    unsigned long theCull = (inKey >> 2) & 3;
    theCull = theCull == 1 ? 2 : theCull == 2 ? 1 : theCull;
    return (inKey & ~((3ul << 2) | (1ul << 20))) | (theCull << 2) | kKeyReflection;
}

// the mirrored copy of a recorded uniform in the uniform ring, written once an encoder: the mirror's projection then
// its own, and the level that what is under it is left out by
static uint32_t MirroredUniform(GXMirrorUniform& ioUniform)
{
    GXCore& theCore = GXGetCore();
    if (ioUniform.mSerial == theCore.mSerial)
        return ioUniform.mOffset;
    GXReflection& r = sReflection;
    GXFixedFunctionUniform theUniform = ioUniform.mUniform;
    GXMATRIX theWorldView, theMirrored;
    memcpy(&theWorldView, theUniform.mWV, sizeof(theWorldView));
    Multiply(theWorldView, r.mMirror, &theMirrored._11);
    Multiply(theMirrored, ioUniform.mProjection, theUniform.mWVP);
    memcpy(theUniform.mMirror, r.mLevel, sizeof(r.mLevel));
    ioUniform.mOffset = (uint32_t)theCore.Ring(theCore.mUniformRing, theCore.mUniformOffset,
                                               GXCore::kUniformRingSize - 2048, &theUniform, sizeof(theUniform), 256);
    ioUniform.mSerial = theCore.mSerial;
    return ioUniform.mOffset;
}

// whether the rings have room for a recorded draw (a ring that is full submits, which would end the reflection's pass)
static bool HasRoom(const GXMirrored& inDraw)
{
    GXCore& theCore = GXGetCore();
    unsigned long theVertexBytes = inDraw.mBuffer || inDraw.mParts ? 0 : inDraw.mCount * 36;
    unsigned long theIndexBytes = inDraw.mParts ? 0 : inDraw.mIndexCount * 2;
    unsigned long theInstanceBytes = inDraw.mParts ? inDraw.mCount * (unsigned long)sizeof(GXPartInstance) : 0;
    return theCore.mVertexOffset + theVertexBytes + 64 <= GXCore::kVertexRingSize &&
           theCore.mIndexOffset + theIndexBytes + 64 <= GXCore::kIndexRingSize &&
           theCore.mUniformOffset + 4096 <= GXCore::kUniformRingSize - 2048 &&
           theCore.mPartRingOffset + theInstanceBytes + sizeof(GXPartInstance) <= GXCore::kPartRingSize;
}

void GXDrawReflection()
{
    GXReflection& r = sReflection;
    GXCore& theCore = GXGetCore();
    if (r.mDrawn == r.mDraws.size() || !r.mHasMirror || !r.mOverWater || !ReflectionPicture())
        return;
    // the picture is cleared at the frame's first drawing of it, and loaded at the others (what they draw is only
    // what was recorded since: it lies behind or before what is there by its Z)
    theCore.EndPass();
    bool theClear = r.mPictured != ReflectionFrame();
    for (; r.mDrawn < r.mDraws.size(); r.mDrawn++) {
        const GXMirrored m = r.mDraws[r.mDrawn];   // (a copy: the parts' flush as a pass ends may record more)
        if (!HasRoom(m)) {
            theCore.Submit();   // (ends the pass)
            if (!HasRoom(m))
                continue;   // (more than the rings hold)
        }
        GXGroups groups;
        if (!theCore.ResolveGroups(m.mTexture, m.mSamplerKey, groups))
            continue;
        if (!theCore.mPass) {
            theCore.BeginOwnPass(r.mPictureView, r.mZView, theClear);
            r.mPictured = ReflectionFrame();
            theClear = false;
        }
        uint32_t theUniform = MirroredUniform(r.mUniforms[m.mUniform]);
        WGPURenderPipeline thePipeline = Pipeline(ReflectionKey(m.mKey));
        if (thePipeline != theCore.mPassPipeline) {
            wgpuRenderPassEncoderSetPipeline(theCore.mPass, thePipeline);
            theCore.mPassPipeline = thePipeline;
        }
        theCore.SetViewport(0.0f, 0.0f, (float)r.mWidth, (float)r.mHeight, m.mMinZ, m.mMaxZ);
        theCore.SetScissor(0, 0, r.mWidth, r.mHeight);
        theCore.SetGroup(0, groups.mTexture, theUniform, true);
        theCore.SetGroup(1, groups.mSampler, 0, false);
        if (m.mTexture)
            m.mTexture->mUsedSerial = theCore.mSerial;
        if (m.mParts) {
            unsigned long theRing = theCore.Ring(theCore.mPartRing, theCore.mPartRingOffset, GXCore::kPartRingSize,
                                                 &r.mInstances[m.mFirst], m.mCount * sizeof(GXPartInstance),
                                                 sizeof(GXPartInstance));
            theCore.SetGroup(2, theCore.mPartGroup, 0, false);
            theCore.SetIndexBuffer(theCore.mPartIndices, 0, GXCore::kPartIndexSize);
            wgpuRenderPassEncoderDrawIndexed(theCore.mPass, m.mIndexCount, m.mCount, m.mIndexFirst / 2, 0,
                                             (uint32_t)(theRing / sizeof(GXPartInstance)));
            continue;
        }
        uint32_t theFirst = m.mFirst;
        if (!m.mBuffer)
            theFirst = (uint32_t)(theCore.Ring(theCore.mVertexRing, theCore.mVertexOffset, GXCore::kVertexRingSize,
                                               &r.mVertices[(size_t)m.mFirst * 36], m.mCount * 36, 36) / 36);
        theCore.SetVertexBuffer(m.mBuffer ? m.mBuffer : theCore.mVertexRing);
        if (m.mIndexCount) {
            unsigned long theIndices = theCore.Ring(theCore.mIndexRing, theCore.mIndexOffset, GXCore::kIndexRingSize,
                                                    &r.mIndices[m.mIndexFirst], m.mIndexCount * 2, 4);
            theCore.SetIndexBuffer(theCore.mIndexRing, 0, GXCore::kIndexRingSize);
            wgpuRenderPassEncoderDrawIndexed(theCore.mPass, m.mIndexCount, 1, (uint32_t)(theIndices / 2),
                                             (int32_t)theFirst, 0);
        } else
            wgpuRenderPassEncoderDraw(theCore.mPass, m.mCount, 1, theFirst, 0);
    }
    theCore.EndPass();
}

static bool IsParts(const GXMirrored& inDraw)
{
    return inDraw.mParts;
}

// the parts' pools are emptied (EmptyPartPools): the record is drawn while its parts' instances still point at their
// runs, and those it could not draw are dropped
static void ReflectionPoolsEmptied()
{
    GXReflection& r = sReflection;
    GXDrawReflection();
    r.mDraws.erase(std::remove_if(r.mDraws.begin() + r.mDrawn, r.mDraws.end(), IsParts), r.mDraws.end());
    r.mInstances.clear();
}

void GXReflectionFrameShown()
{
    GXReflection& r = sReflection;
    GXCore& theCore = GXGetCore();
    for (size_t i = 0; i < r.mBuffers.size(); i++)
        theCore.ReleaseBuffer(r.mBuffers[i]);
    static std::vector<GXSurface*> sHeld;   // (released last: a release may delete a surface)
    sHeld.swap(r.mHeld);
    r.mUniforms.clear();
    r.mDraws.clear();
    r.mVertices.clear();
    r.mIndices.clear();
    r.mInstances.clear();
    r.mBuffers.clear();
    r.mDrawn = 0;
    r.mWaterBefore = r.mWater;
    r.mWater = false;
    r.mViewTarget = NULL;
    r.mHasMirror = r.mOverWater = false;
    if (!GXGetEffects().mWaterReflections) {
        ReleasePicture();
        r.mFailed = false;
    }
    for (size_t i = 0; i < sHeld.size(); i++)
        sHeld[i]->Release();
    sHeld.clear();
}

// a draw of inCount vertices (36 bytes each, the first drawn at inVertices; inGPUBuffer: an optimized buffer that
// holds them from inGPUOffset, else NULL), as a list or by inIndices
static GXRESULT Draw(GXDeviceData* d, GXPRIMITIVETYPE inType, const unsigned char* inVertices, WGPUBuffer inGPUBuffer,
                     unsigned long inGPUOffset, unsigned long inCount, const unsigned short* inIndices,
                     unsigned long inIndexCount)
{
    GXCore& theCore = GXGetCore();
    GXFlushParts();   // (drawn before it)
    if (!sDrawScene)
        return GX_OK;
    if (inIndices && !inIndexCount)
        return GX_OK;
    GXSurfaceData* theTarget = d->mTarget->mData;
    GXSurfaceData* theTexture = StageTexture(d);
    if (theTexture) {
        GXSceneEndFor(theTexture->Top());   // (the open scene's target as a texture: it is whole once the scene ends)
        theTexture->ForGPURead();
    }
    theTarget->ForGPUWrite();
    if (!theTarget->CreateTexture())
        return GXERR_GENERIC;
    GXSurfaceData* theDepth = theTarget->mDepth;
    if (theDepth && !theDepth->CreateTexture())
        theDepth = NULL;
    // the scene (GXEffects.cpp) takes the perspective draws, and those laid over them that test Z and write none;
    // before the rings are written: ending one writes them
    const unsigned long* rs = d->mRenderState;
    bool theScene = GXSceneTakes(theTarget, theDepth && d->mTransform[GXTS_PROJECTION]._34 != 0.0f,
                                 theDepth && rs[GXRS_ZENABLE] && !rs[GXRS_ZWRITEENABLE]);

    unsigned long theTopology = inType == GXPT_POINTLIST ? 0 : inType == GXPT_LINELIST ? 1 : 2;
    bool theBlend = rs[GXRS_ALPHABLENDENABLE] != 0;
    bool theZ = theDepth && rs[GXRS_ZENABLE];
    // (what the shadows go by; not what lies on the ground, GXEFFECT_DECAL)
    bool theCaster = theScene && theTopology == 2 && theZ && rs[GXRS_ZWRITEENABLE] && !GXGetEffects().mDecal;
    // (before the rings: the water's draw has the reflection drawn first, which may submit)
    bool theWater = MirrorDraw(d, theTarget, theDepth, theTopology, inVertices, inGPUBuffer, inGPUOffset, inCount,
                               inIndices, inIndexCount, theTexture);
    if (GXGetEffects().mCaster) {   // (GXEFFECT_CASTER: noted for the shadows and the reflection, not drawn)
        if (theCaster && GXGetEffects().mCasterShadows)
            NoteSceneDraw(d, inVertices, inCount, inIndices, inIndexCount, theTexture);
        return GX_OK;
    }

    // room in the rings first (a full ring submits, which closes the pass)
    unsigned long theVertexBytes = inCount * 36;
    unsigned long theIndexBytes = inIndices ? ((inIndexCount * 2 + 3) & ~3u) : 0;
    if ((!inGPUBuffer && theCore.mVertexOffset + theVertexBytes + 64 > GXCore::kVertexRingSize) ||
        theCore.mIndexOffset + theIndexBytes + 64 > GXCore::kIndexRingSize ||
        theCore.mUniformOffset + 4096 > GXCore::kUniformRingSize - 2048)
        theCore.Submit();
    uint32_t theUniform = DrawUniform(d, theTexture);
    // (the ring's vertices start on a vertex of it: the ring is bound whole, and a draw names its first vertex)
    unsigned long theVertexOffset = inGPUOffset;
    if (!inGPUBuffer)
        theVertexOffset = theCore.Ring(theCore.mVertexRing, theCore.mVertexOffset, GXCore::kVertexRingSize, inVertices,
                                       theVertexBytes, 36);
    unsigned long theIndexOffset = 0;
    if (inIndices)
        theIndexOffset = theCore.Ring(theCore.mIndexRing, theCore.mIndexOffset, GXCore::kIndexRingSize, inIndices,
                                      inIndexCount * 2, 4);

    if (theCaster)
        NoteSceneDraw(d, inVertices, inCount, inIndices, inIndexCount, theTexture);
    if (theScene && theTopology == 2 && theBlend && rs[GXRS_SRCBLEND] == GXBLEND_ONE &&
        rs[GXRS_DESTBLEND] == GXBLEND_ONE && GXGetEffects().mFireLight && GXGetEffects().mLightSource)
        NoteSceneGlow(d, inVertices, inCount, theTexture);

    if (!BeginDraw(d, theTarget, theDepth, DrawKey(d, theTopology, theTarget, theDepth, theScene) |
                                           (theWater ? kKeyWater : 0)))
        return GX_OK;
    if (!BindTexture(d, theTexture, theUniform, theWater))
        return GX_OK;
    DrawStats(d, inType, inVertices, inCount, inIndices, inIndexCount, theTexture != NULL);
    // the vertex buffer and the index ring bound whole, once a pass: the draw names where its vertices and indices
    // start
    theCore.SetVertexBuffer(inGPUBuffer ? inGPUBuffer : theCore.mVertexRing);
    uint32_t theFirstVertex = (uint32_t)(theVertexOffset / 36);
    if (inIndices) {
        theCore.SetIndexBuffer(theCore.mIndexRing, 0, GXCore::kIndexRingSize);
        wgpuRenderPassEncoderDrawIndexed(theCore.mPass, inIndexCount, 1, (uint32_t)(theIndexOffset / 2),
                                         (int32_t)theFirstVertex, 0);
    } else
        wgpuRenderPassEncoderDraw(theCore.mPass, inCount, 1, theFirstVertex, 0);
    return GX_OK;
}

// a draw from a vertex buffer: checked, then drawn
static GXRESULT DrawBuffer(GXDeviceData* d, GXPRIMITIVETYPE inType, GXVertexBuffer* inBuffer, unsigned long inStart,
                           unsigned long inCount, const unsigned short* inIndices, unsigned long inIndexCount)
{
    if (!d->mTarget || !inBuffer || !inCount || inBuffer->mStride != 36 || inStart + inCount > inBuffer->mCount)
        return inCount ? GXERR_INVALIDPARAMS : GX_OK;
    return Draw(d, inType, inBuffer->mVertices + (size_t)inStart * 36, inBuffer->mGPUBuffer, inStart * 36, inCount,
                inIndices, inIndexCount);
}

GXRESULT GXDevice::DrawPrimitiveVB(GXPRIMITIVETYPE inType, GXVertexBuffer* inBuffer, unsigned long inStart,
                                   unsigned long inCount, unsigned long inFlags)
{
    GX_GUARD;
    return DrawBuffer(this->mData, inType, inBuffer, inStart, inCount, NULL, 0);
}

GXRESULT GXDevice::DrawIndexedPrimitiveVB(GXPRIMITIVETYPE inType, GXVertexBuffer* inBuffer, unsigned long inStart,
                                          unsigned long inCount, unsigned short* inIndices, unsigned long inIndexCount,
                                          unsigned long inFlags)
{
    GX_GUARD;
    return DrawBuffer(this->mData, inType, inBuffer, inStart, inCount, inIndices, inIndexCount);
}

// ---- the models' parts (GXDevice::DrawPart)

// Where a part's vertices or indices came from (the address, the count, the format) and where their copy is: the
// offset in its pool and, to see a change by, the first and the last of them as they were
static const unsigned long kPartIndices = ~0ul;   // (the format of a run of indices)
static const uint32_t kPartWhite = 0xffffffffu;    // the diffuse colour of a GXVERTEX part's vertices
struct GXPartSource {
    const void* mAddress;
    unsigned long mCount;
    unsigned long mFormat;
    bool operator==(const GXPartSource& inOther) const
    {
        return mAddress == inOther.mAddress && mCount == inOther.mCount && mFormat == inOther.mFormat;
    }
};
struct GXPartSourceHash {
    size_t operator()(const GXPartSource& inSource) const
    {
        return std::hash<const void*>()(inSource.mAddress) ^ ((size_t)inSource.mCount * 0x9e3779b9u) ^ inSource.mFormat;
    }
};
struct GXPartRun {
    unsigned long mOffset;
    unsigned char mFirst[36], mLast[36];
};
static std::unordered_map<GXPartSource, GXPartRun, GXPartSourceHash> sPartRuns;
static unsigned long sPartPoolsEmptied = 0;   // (how many times: a run found before it is gone)
// the runs found lately, a slot an address: most of a frame's runs are found here, without the map (its nodes stay
// where they are until the pools are emptied, which empties these too)
struct GXPartRecent {
    GXPartSource mSource;
    GXPartRun* mRun;
};
static const size_t kPartRecent = 4096;
static GXPartRecent sPartRecent[kPartRecent];

// The parts drawn since the last went to the GPU: of one device, while its state but the world transform, the
// material's diffuse and ambient colours and the stage's texture stays as it was when the first came
static const size_t kMostParts = 8192;   // (more go in the next draw)
// a part's texture (NULL: none) and triangles (bytes into the index pool, and how many): parts alike are one draw
struct GXPartGroup {
    GXSurface* mTexture;
    unsigned long mIndexOffset, mIndexCount;
    bool operator==(const GXPartGroup& o) const
    {
        return mTexture == o.mTexture && mIndexOffset == o.mIndexOffset && mIndexCount == o.mIndexCount;
    }
};
struct GXPartBatch {
    GXDeviceData* mDevice = NULL;          // NULL: none waits
    unsigned long long mSerial = 0;        // the device's GXDeviceData::mPartSerial when the first came
    GXMATERIAL mMaterial = {};             // the device's material then (its specular, emissive and power)
    GXSurfaceData* mTarget = NULL;
    GXSurfaceData* mDepth = NULL;
    bool mScene = false;                   // the draws go into the scene (GXEffects.cpp)
    bool mMirrored = false;                // the water's reflection records them (and those only cast: mCastOnly)
    bool mCastOnly = false;                // they are only cast (GXEFFECT_CASTER): into the reflection, not drawn
    std::vector<GXPartInstance> mInstances;
    std::vector<GXPartGroup> mGroups;      // each one's texture and triangles
    std::vector<GXSurface*> mTextures;     // the textures they draw with, held (a reference each) until drawn
    GXSurface* mLastTexture = NULL;        // the last one's
    bool mFlushing = false;
};
static GXPartBatch sPartBatch;

// the device's state changes in a way the parts waiting do not draw with: they go first
static void PartStateChanges(GXDeviceData* d)
{
    if (sPartBatch.mDevice == d)
        GXFlushParts();
    d->mPartSerial++;
}

// empties the parts' pools (when one is full): what waits is drawn and what was added is written first
static void EmptyPartPools()
{
    GXCore& theCore = GXGetCore();
    GXFlushParts();
    ReflectionPoolsEmptied();
    theCore.Submit();
    theCore.mPartVertexOffset = theCore.mPartIndexOffset = 0;
    theCore.mPartVertexWritten = theCore.mPartIndexWritten = 0;
    sPartRuns.clear();
    memset(sPartRecent, 0, sizeof(sPartRecent));
    sPartPoolsEmptied++;
    GXSceneForgetParts();
}

// the offset in its pool of a run of a part's vertices (inFormat a GXPARTFORMAT) or indices (kPartIndices), copied
// there first when it is not, or has changed since; ~0 when the run is larger than a pool takes
static unsigned long PartRun(const void* inAddress, unsigned long inCount, unsigned long inFormat)
{
    GXCore& theCore = GXGetCore();
    bool theIndices = inFormat == kPartIndices;
    unsigned long theSize = theIndices ? 2 : inFormat == GXPART_VERTEX ? 32 : 36;
    const unsigned char* theFirst = (const unsigned char*)inAddress;
    const unsigned char* theLast = theFirst + (size_t)(inCount - 1) * theSize;
    GXPartSource theSource = {inAddress, inCount, inFormat};
    GXPartRecent& theRecent = sPartRecent[(((uintptr_t)inAddress >> 4) ^ (inCount * 31u) ^ inFormat) % kPartRecent];
    GXPartRun* theRun = theRecent.mRun && theRecent.mSource == theSource ? theRecent.mRun : NULL;
    if (!theRun) {
        std::unordered_map<GXPartSource, GXPartRun, GXPartSourceHash>::iterator theFound = sPartRuns.find(theSource);
        if (theFound != sPartRuns.end())
            theRun = &theFound->second;
    }
    if (theRun && !memcmp(theRun->mFirst, theFirst, theSize) && !memcmp(theRun->mLast, theLast, theSize)) {
        theRecent.mSource = theSource;
        theRecent.mRun = theRun;
        return theRun->mOffset;
    }
    unsigned long theBytes = theIndices ? (inCount * 2 + 3) & ~3u : inCount * 36;
    unsigned long thePool = theIndices ? GXCore::kPartIndexSize : GXCore::kPartVertexSize;
    if (theBytes > thePool / 4)
        return ~0ul;
    if ((theIndices ? theCore.mPartIndexOffset : theCore.mPartVertexOffset) + theBytes > thePool)
        EmptyPartPools();
    unsigned long& theOffset = theIndices ? theCore.mPartIndexOffset : theCore.mPartVertexOffset;
    std::vector<unsigned char>& theData = theIndices ? theCore.mPartIndexData : theCore.mPartVertexData;
    size_t theAt = theData.size();
    theData.resize(theAt + theBytes);
    unsigned char* theTo = &theData[theAt];
    if (inFormat != GXPART_VERTEX) {
        memcpy(theTo, inAddress, (size_t)inCount * theSize);
        if (theIndices && (inCount & 1))
            memset(theTo + inCount * 2, 0, 2);
    } else {
        // GXVERTEX: the renderer's vertex, white
        for (unsigned long i = 0; i < inCount; i++, theTo += 36) {
            memcpy(theTo, theFirst + (size_t)i * 32, 24);
            memcpy(theTo + 24, &kPartWhite, 4);
            memcpy(theTo + 28, theFirst + (size_t)i * 32 + 24, 8);
        }
    }
    GXPartRun& theNew = sPartRuns[theSource];
    theNew.mOffset = theOffset;
    memcpy(theNew.mFirst, theFirst, theSize);
    memcpy(theNew.mLast, theLast, theSize);
    theOffset += theBytes;
    theRecent.mSource = theSource;
    theRecent.mRun = &theNew;
    return theNew.mOffset;
}

// a part drawn as the renderer drew it, its vertices blended on the CPU (what lights the scene by its vertices)
static GXRESULT DrawPartVertices(GXDeviceData* d, const GXPART* inPart)
{
    static std::vector<unsigned char> sVertices;
    unsigned long theSize = inPart->dwFormat == GXPART_VERTEX ? 32 : 36;
    sVertices.resize((size_t)inPart->dwVertexCount * 36);
    for (unsigned long i = 0; i < inPart->dwVertexCount; i++) {
        const unsigned char* a = (const unsigned char*)inPart->lpVertices + (size_t)i * theSize;
        const unsigned char* b =
            inPart->lpNextVertices ? (const unsigned char*)inPart->lpNextVertices + (size_t)i * theSize : a;
        unsigned char* theTo = &sVertices[(size_t)i * 36];
        float p[6], q[6];
        memcpy(p, a, 24);
        memcpy(q, b, 24);
        for (int k = 0; k < 6; k++)
            p[k] = p[k] * (1.0f - inPart->dvFraction) + q[k] * inPart->dvFraction;
        memcpy(theTo, p, 24);
        memcpy(theTo + 24, theSize == 36 ? a + 24 : (const unsigned char*)&kPartWhite, 4);
        memcpy(theTo + 28, a + theSize - 8, 8);
    }
    GXMATRIX theWorld = d->mTransform[GXTS_WORLD];
    GXMATERIAL theMaterial = d->mMaterial;
    d->mTransform[GXTS_WORLD] = inPart->matWorld;
    d->mMaterial.dcvDiffuse = inPart->dcvDiffuse;
    d->mMaterial.dcvAmbient = inPart->dcvAmbient;
    UniformChanges(d);
    GXRESULT theResult = Draw(d, GXPT_TRIANGLELIST, &sVertices[0], NULL, 0, inPart->dwVertexCount, inPart->lpIndices,
                              inPart->dwIndexCount);
    d->mTransform[GXTS_WORLD] = theWorld;
    d->mMaterial = theMaterial;
    UniformChanges(d);
    return theResult;
}

// whether two materials light alike but for their diffuse and ambient colours (a part's own)
static bool SameMaterial(const GXMATERIAL& a, const GXMATERIAL& b)
{
    return !memcmp(&a.dcvSpecular, &b.dcvSpecular, sizeof(a.dcvSpecular)) &&
           !memcmp(&a.dcvEmissive, &b.dcvEmissive, sizeof(a.dcvEmissive)) && a.dvPower == b.dvPower;
}

GXRESULT GXDevice::DrawPart(const GXPART* inPart)
{
    GX_GUARD;
    GXDeviceData* d = this->mData;
    if (!sDrawScene)
        return GX_OK;
    if (!d->mTarget || !inPart || !inPart->lpVertices || !inPart->lpIndices)
        return GXERR_INVALIDPARAMS;
    if (!inPart->dwVertexCount || inPart->dwIndexCount < 3)
        return GX_OK;
    // added to the picture as a light of the scene's (GXEFFECT_FIRELIGHT): its light is its vertices'
    const unsigned long* rs = d->mRenderState;
    if (rs[GXRS_ALPHABLENDENABLE] && rs[GXRS_SRCBLEND] == GXBLEND_ONE && rs[GXRS_DESTBLEND] == GXBLEND_ONE &&
        GXGetEffects().mFireLight && GXGetEffects().mLightSource)
        return DrawPartVertices(d, inPart);

    GXPartBatch& b = sPartBatch;
    if (b.mDevice != d || b.mSerial != d->mPartSerial || !SameMaterial(b.mMaterial, d->mMaterial) ||
        b.mInstances.size() >= kMostParts) {
        GXFlushParts();
        // what Draw does first, once for the parts that follow
        GXSurfaceData* theTarget = d->mTarget->mData;
        theTarget->ForGPUWrite();
        if (!theTarget->CreateTexture())
            return GXERR_GENERIC;
        GXSurfaceData* theDepth = theTarget->mDepth;
        if (theDepth && !theDepth->CreateTexture())
            theDepth = NULL;
        b.mScene = GXSceneTakes(theTarget, theDepth && d->mTransform[GXTS_PROJECTION]._34 != 0.0f,
                                theDepth && rs[GXRS_ZENABLE] && !rs[GXRS_ZWRITEENABLE]);
        b.mMirrored = Records(d, theTarget, theDepth, 2);
        b.mCastOnly = GXGetEffects().mCaster;
        b.mDevice = d;
        b.mSerial = d->mPartSerial;
        b.mMaterial = d->mMaterial;
        b.mTarget = theTarget;
        b.mDepth = theDepth;
        b.mLastTexture = NULL;
    }
    // (only cast into the water's reflection, which does not record it: nothing takes it, and its runs are not copied)
    if (b.mCastOnly && !b.mMirrored && !GXGetEffects().mCasterShadows)
        return GX_OK;
    // its texture, held until it is drawn (what Draw does first with it; a caster only, GXEFFECT_CASTER, is not drawn
    // and kept only for the water's reflection)
    bool theKept = !b.mCastOnly || b.mMirrored;
    GXSurface* theTexture = StageTexture(d) ? d->mTexture[0] : NULL;
    if (theTexture != b.mLastTexture && theTexture) {
        GXSceneEndFor(theTexture->mData->Top());
        if (b.mDevice != d)   // (the texture was the scene's target: the scene ended, and with it the parts waiting)
            return this->DrawPart(inPart);
        theTexture->mData->ForGPURead();   // (a caster's cut-out is read by the shadows' draw)
        if (theKept) {
            theTexture->AddRef();
            b.mTextures.push_back(theTexture);
        }
    }
    if (theKept)
        b.mLastTexture = theTexture;

    // its runs in the pools (all three again when a pool was emptied for one of them)
    unsigned long theFirst = 0, theNext = 0, theIndices = 0;
    for (int theTry = 0; theTry < 2; theTry++) {
        unsigned long theEmptied = sPartPoolsEmptied;
        theFirst = PartRun(inPart->lpVertices, inPart->dwVertexCount, inPart->dwFormat);
        theNext = inPart->lpNextVertices ? PartRun(inPart->lpNextVertices, inPart->dwVertexCount, inPart->dwFormat)
                                         : theFirst;
        theIndices = PartRun(inPart->lpIndices, inPart->dwIndexCount, kPartIndices);
        if (theEmptied == sPartPoolsEmptied)
            break;
    }
    if (theFirst == ~0ul || theNext == ~0ul || theIndices == ~0ul)
        return DrawPartVertices(d, inPart);
    if (b.mDevice != d)   // (emptying a pool drew the parts that waited: these begin anew)
        return this->DrawPart(inPart);

    GXPartInstance theInstance;
    memcpy(theInstance.mWorld, &inPart->matWorld._11, sizeof(theInstance.mWorld));
    Copy(inPart->dcvDiffuse, theInstance.mDiffuse);
    Copy(inPart->dcvAmbient, theInstance.mAmbient);
    theInstance.mFirst = theFirst / 36;
    theInstance.mNext = theNext / 36;
    theInstance.mFraction = inPart->lpNextVertices ? inPart->dvFraction : 0.0f;
    theInstance.mUnused = 0;
    if (theKept) {
        b.mInstances.push_back(theInstance);
        GXPartGroup theGroup = {theTexture, theIndices, inPart->dwIndexCount};
        b.mGroups.push_back(theGroup);
    }
    // what the shadows go by (not what lies on the ground, GXEFFECT_DECAL; nor a caster into the reflection only)
    if (b.mScene && b.mDepth && rs[GXRS_ZENABLE] && rs[GXRS_ZWRITEENABLE] && !GXGetEffects().mDecal &&
        (!b.mCastOnly || GXGetEffects().mCasterShadows)) {
        GXScenePart thePart = {};
        thePart.mView = &d->mTransform[GXTS_VIEW]._11;
        thePart.mProjection = &d->mTransform[GXTS_PROJECTION]._11;
        thePart.mViewport = &d->mViewport;
        thePart.mInstance = theInstance;
        thePart.mIndexOffset = theIndices;
        thePart.mIndexCount = inPart->dwIndexCount;
        thePart.mLit = rs[GXRS_LIGHTING] != 0;
        thePart.mCutOut = CutOut(d, theTexture ? theTexture->mData : NULL, thePart.mCutOutAlpha);
        GXSceneNotePart(thePart);
    }
    return GX_OK;
}

static void DrawParts(GXPartBatch& b);

void GXFlushParts()
{
    GXPartBatch& b = sPartBatch;
    if (b.mFlushing || !b.mDevice)
        return;
    b.mFlushing = true;
    if (!b.mInstances.empty())
        DrawParts(b);
    b.mInstances.clear();
    b.mGroups.clear();
    b.mDevice = NULL;
    b.mLastTexture = NULL;
    std::vector<GXSurface*> theTextures;
    theTextures.swap(b.mTextures);
    b.mFlushing = false;
    for (size_t i = 0; i < theTextures.size(); i++)   // last: a release may delete the surface
        theTextures[i]->Release();
}

// the parts waiting (GXFlushParts) recorded for the water's reflection (GXReflection), in inOrder (inSorted their
// instances so), each run of them alike a draw: with the device's state as they draw with it, and inUniforms[keyed]
// (where inBuilt)
static void MirrorParts(const GXPartBatch& b, const GXFixedFunctionUniform* inUniforms, const bool* inBuilt,
                        const std::vector<unsigned long>& inOrder, const std::vector<GXPartInstance>& inSorted)
{
    GXReflection& r = sReflection;
    GXDeviceData* d = b.mDevice;
    size_t theCount = inOrder.size();
    if ((r.mInstances.size() + theCount) * sizeof(GXPartInstance) > kMostMirroredInstances)
        return;
    TakeView(d, b.mTarget);
    unsigned long theKey = DrawKey(d, 2, b.mTarget, b.mDepth, false) | kKeyParts;
    unsigned long theUniform[2] = {~0ul, ~0ul};   // [keyed]
    for (int k = 0; k < 2; k++)
        if (inBuilt[k])
            theUniform[k] = KeepUniform(d, inUniforms[k]);
    for (size_t i = 0; i < theCount;) {
        const GXPartGroup& theGroup = b.mGroups[inOrder[i]];
        size_t theEnd = i + 1;
        while (theEnd < theCount && b.mGroups[inOrder[theEnd]] == theGroup)
            theEnd++;
        GXSurfaceData* theTexture = theGroup.mTexture ? theGroup.mTexture->mData : NULL;
        GXMirrored& theDraw = RecordDraw(d, theKey, theUniform[theTexture && theTexture->Top()->mHasKey], theTexture);
        theDraw.mParts = true;
        theDraw.mFirst = (unsigned long)r.mInstances.size();
        theDraw.mCount = (unsigned long)(theEnd - i);
        theDraw.mIndexFirst = theGroup.mIndexOffset;
        theDraw.mIndexCount = theGroup.mIndexCount;
        r.mInstances.insert(r.mInstances.end(), inSorted.begin() + i, inSorted.begin() + theEnd);
        i = theEnd;
    }
}

// the parts waiting (GXFlushParts), drawn
static void DrawParts(GXPartBatch& b)
{
    GXCore& theCore = GXGetCore();
    GXDeviceData* d = b.mDevice;
    size_t theCount = b.mInstances.size();
    // the parts alike together, one draw each. Blended ones that write no Z only with their neighbours: their order
    // shows. (The game blends its models whole, to fade them: those that write Z are put in order by it, all but the
    // soft edges where two overlap)
    static std::vector<unsigned long> sOrder;
    sOrder.resize(theCount);
    for (size_t i = 0; i < theCount; i++)
        sOrder[i] = (unsigned long)i;
    const unsigned long* rs = d->mRenderState;
    if (!rs[GXRS_ALPHABLENDENABLE] || (rs[GXRS_ZENABLE] && rs[GXRS_ZWRITEENABLE])) {
        // (gathered in one pass, not sorted: a table of the groups by texture and triangles, the parts of each in a
        // chain in their order, and the groups in the order their first parts came)
        struct Group {
            GXPartGroup mGroup;
            unsigned long mFirst, mLast;   // the chain's ends (parts)
            bool mUsed;
        };
        static std::vector<Group> sTable;
        static std::vector<unsigned long> sNext, sGroups;
        size_t theSize = 64;
        while (theSize < theCount * 2)
            theSize *= 2;
        sTable.assign(theSize, Group());
        sNext.assign(theCount, ~0ul);
        sGroups.clear();
        for (size_t i = 0; i < theCount; i++) {
            const GXPartGroup& theGroup = b.mGroups[i];
            size_t theSlot = ((uintptr_t)theGroup.mTexture >> 4) * 0x9e3779b9u ^ theGroup.mIndexOffset * 31u ^
                             theGroup.mIndexCount;
            for (theSlot &= theSize - 1; sTable[theSlot].mUsed && !(sTable[theSlot].mGroup == theGroup);
                 theSlot = (theSlot + 1) & (theSize - 1))
                ;
            Group& theEntry = sTable[theSlot];
            if (!theEntry.mUsed) {
                theEntry.mGroup = theGroup;
                theEntry.mFirst = theEntry.mLast = (unsigned long)i;
                theEntry.mUsed = true;
                sGroups.push_back((unsigned long)theSlot);
            } else {
                sNext[theEntry.mLast] = (unsigned long)i;
                theEntry.mLast = (unsigned long)i;
            }
        }
        size_t theAt = 0;
        for (size_t g = 0; g < sGroups.size(); g++)
            for (unsigned long p = sTable[sGroups[g]].mFirst; p != ~0ul; p = sNext[p])
                sOrder[theAt++] = p;
    }
    static std::vector<GXPartInstance> sSorted;
    sSorted.resize(theCount);
    for (size_t i = 0; i < theCount; i++)
        sSorted[i] = b.mInstances[sOrder[i]];

    // the uniforms: the device's, with the identity for the world transform (each part's is its own) and the
    // material the parts came with; one for the textures with a colour key, one for the others (GXRS_COLORKEYENABLE)
    GXMATRIX theWorld = d->mTransform[GXTS_WORLD];
    GXMATERIAL theMaterial = d->mMaterial;
    Identity(d->mTransform[GXTS_WORLD]);
    d->mMaterial = b.mMaterial;
    GXFixedFunctionUniform theUniforms[2];   // [keyed]
    bool theBuilt[2] = {false, false};
    for (size_t i = 0; i < theCount && !(theBuilt[0] && theBuilt[1]); i++) {
        GXSurface* theTexture = b.mGroups[i].mTexture;
        bool theKeyed = theTexture && theTexture->mData->Top()->mHasKey;
        if (!theBuilt[theKeyed])
            BuildUniform(d, theTexture ? theTexture->mData : NULL, theUniforms[theKeyed]);
        theBuilt[theKeyed] = true;
    }
    if (b.mMirrored)
        MirrorParts(b, theUniforms, theBuilt, sOrder, sSorted);
    if (b.mCastOnly) {   // (only cast, into the reflection: not drawn)
        d->mTransform[GXTS_WORLD] = theWorld;
        d->mMaterial = theMaterial;
        return;
    }
    // room in the rings (a full ring submits, which closes the pass)
    unsigned long theBytes = (unsigned long)(theCount * sizeof(GXPartInstance));
    if (theCore.mPartRingOffset + theBytes + sizeof(GXPartInstance) > GXCore::kPartRingSize ||
        theCore.mUniformOffset + 4096 > GXCore::kUniformRingSize - 2048)
        theCore.Submit();
    uint32_t theUniformOffset[2] = {~0u, ~0u};
    for (int k = 0; k < 2; k++)
        if (theBuilt[k])
            theUniformOffset[k] = (uint32_t)theCore.Ring(theCore.mUniformRing, theCore.mUniformOffset,
                                                         GXCore::kUniformRingSize - 2048, &theUniforms[k],
                                                         sizeof(theUniforms[k]), 256);
    d->mTransform[GXTS_WORLD] = theWorld;
    d->mMaterial = theMaterial;
    unsigned long theRing = theCore.Ring(theCore.mPartRing, theCore.mPartRingOffset, GXCore::kPartRingSize, &sSorted[0],
                                         theBytes, sizeof(GXPartInstance));
    unsigned long theFirstInstance = theRing / sizeof(GXPartInstance);

    if (theCore.mPartGroup && BeginDraw(d, b.mTarget, b.mDepth, DrawKey(d, 2, b.mTarget, b.mDepth, b.mScene) | kKeyParts)) {
        theCore.SetGroup(2, theCore.mPartGroup, 0, false);
        theCore.SetIndexBuffer(theCore.mPartIndices, 0, GXCore::kPartIndexSize);
        for (size_t i = 0; i < theCount;) {
            const GXPartGroup& theGroup = b.mGroups[sOrder[i]];
            size_t theEnd = i + 1;
            while (theEnd < theCount && b.mGroups[sOrder[theEnd]] == theGroup)
                theEnd++;
            GXSurfaceData* theTexture = theGroup.mTexture ? theGroup.mTexture->mData : NULL;
            if (!BindTexture(d, theTexture, theUniformOffset[theTexture && theTexture->Top()->mHasKey])) {
                i = theEnd;
                continue;
            }
            wgpuRenderPassEncoderDrawIndexed(theCore.mPass, theGroup.mIndexCount, (uint32_t)(theEnd - i),
                                             theGroup.mIndexOffset / 2, 0, (uint32_t)(theFirstInstance + i));
            if (StatsOn()) {
                GXDrawStats& s = sStats;
                s.mDraws[2]++;
                s.mPrimitives[2] += theGroup.mIndexCount / 3 * (unsigned long)(theEnd - i);
                s.mParts += (unsigned long)(theEnd - i);
                s.mPartDraws++;
                s.mLit += rs[GXRS_LIGHTING] ? 1 : 0;
                s.mTextured += theGroup.mTexture ? 1 : 0;
                s.mBlended += rs[GXRS_ALPHABLENDENABLE] ? 1 : 0;
                s.mZ += rs[GXRS_ZENABLE] ? 1 : 0;
            }
            i = theEnd;
        }
    }
}

GXRESULT GXDevice::SetGroundState(const GXGROUNDSTATE* inState)
{
    GX_GUARD;
    if (!inState)
        return GXERR_INVALIDPARAMS;
    if (memcmp(&this->mData->mGround, inState, sizeof(*inState)) != 0) {
        PartStateChanges(this->mData);
        this->mData->mGround = *inState;
        UniformChanges(this->mData);
    }
    return GX_OK;
}

GXRESULT GXDevice::SetGroundVisibility(const unsigned char* inValues, unsigned long inWidth, unsigned long inHeight,
                                       unsigned long inFirstRow, unsigned long inRowCount)
{
    GX_GUARD;
    static unsigned long sWidth = 0, sHeight = 0;   // what was given before: a smaller map's leaves the rest unexplored
    GXCore& theCore = GXGetCore();
    unsigned long theWidth = std::min<unsigned long>(inWidth, GXGROUND_VISIBILITY_SIZE);
    unsigned long theHeight = std::min<unsigned long>(inHeight, GXGROUND_VISIBILITY_SIZE);
    WGPUTexelCopyTextureInfo theTo = {};
    theTo.texture = theCore.mGroundVisibility;
    theTo.aspect = WGPUTextureAspect_All;
    if (sWidth && sHeight && (theWidth < sWidth || theHeight < sHeight)) {
        // Clear only after earlier rows have been submitted or replayed.
        if (!theCore.mGroundCopies.empty())
            theCore.Submit();
        std::vector<unsigned char> theZeros((size_t)sWidth * sHeight, 0);
        WGPUTexelCopyBufferLayout theZeroLayout = {};
        theZeroLayout.bytesPerRow = sWidth;
        theZeroLayout.rowsPerImage = sHeight;
        WGPUExtent3D theZeroSize = {sWidth, sHeight, 1};
        wgpuQueueWriteTexture(theCore.mQueue, &theTo, &theZeros[0], theZeros.size(), &theZeroLayout, &theZeroSize);
    }
    sWidth = theWidth;
    sHeight = theHeight;
    if (inFirstRow >= theHeight)
        return GX_OK;
    unsigned long theRows = std::min(inRowCount, theHeight - inFirstRow);
    if (!inValues || !theWidth || !theRows)
        return GX_OK;
    // the rows go into the vertex ring (written with it, before the commands: GXCore::Submit) at the pitch a copy
    // takes, and a copy takes them into the texture in the command stream, before the draws that follow (a queue
    // write of the texture has wgpu make a staging buffer at each change)
    static std::vector<unsigned char> sRows;
    unsigned long thePitch = (theWidth + 255) & ~255u;
    unsigned long theBytes = thePitch * theRows;
    if (theBytes + 512 > GXCore::kVertexRingSize)
        return GXERR_INVALIDPARAMS;
    sRows.resize(theBytes);
    for (unsigned long y = 0; y < theRows; y++)
        memcpy(&sRows[(size_t)y * thePitch], inValues + (size_t)inWidth * (inFirstRow + y), theWidth);
    // Ending the pass can flush parts and submit, resetting the ring.
    // Reserve these rows only after that possible reset.
    theCore.EndPass();
    if (theCore.mVertexOffset + theBytes + 512 > GXCore::kVertexRingSize)
        theCore.Submit();
    unsigned long theOffset = theCore.Ring(theCore.mVertexRing, theCore.mVertexOffset, GXCore::kVertexRingSize,
                                           &sRows[0], theBytes, 512);
    if (!theCore.mEncoder)
        theCore.mEncoder = wgpuDeviceCreateCommandEncoder(theCore.mDevice, NULL);
    WGPUTexelCopyBufferInfo theFrom = {};
    theFrom.buffer = theCore.mVertexRing;
    theFrom.layout.offset = theOffset;
    theFrom.layout.bytesPerRow = thePitch;
    theFrom.layout.rowsPerImage = theRows;
    theTo.origin.y = inFirstRow;
    WGPUExtent3D theSize = {theWidth, theRows, 1};
    wgpuCommandEncoderCopyBufferToTexture(theCore.mEncoder, &theFrom, &theTo, &theSize);
    // If Finish reports a broken pass, recover these rows from the still-live ring.
    theCore.mGroundCopies.push_back({theOffset, thePitch, theWidth, theRows, inFirstRow});
    return GX_OK;
}
