// Graphics for the longboard game: real light (PBR), sky light from a photo (IBL), shadows, fog, bloom.
// World: metres, x right, y up, -z ahead at the start of the road.
#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#if defined(__ANDROID__) || defined(ES_TEST) // phone graphics (OpenGL ES 3); -DES_TEST runs the same shaders on a PC
#define PHONE_GFX 1
#define GLSL_HEAD "#version 300 es\nprecision highp float; precision highp int; precision highp sampler2D; precision highp sampler2DArray; precision highp sampler2DArrayShadow;\n#define PHONE\n"
#else
#define PHONE_GFX 0
#define GLSL_HEAD "#version 330\n"
#endif
#ifdef __ANDROID__
#include <GLES3/gl31.h>
#define ON_PHONE 1
#else
#include "glad.h"
#define ON_PHONE 0
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <thread>
#include <atomic>

typedef Vector3 V3; typedef Quaternion Qt;
static inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 cross3(V3 a, V3 b) { return Vector3CrossProduct(a, b); }
static inline V3 norm3(V3 a) { float l = sqrtf(dot3(a, a)); return l > 1e-8f ? a * (1 / l) : V3{ 0, 1, 0 }; }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static inline V3 mix3(V3 a, V3 b, float t) { return a + (b - a) * t; }
static inline float sstep(float a, float b, float x) { x = Clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
static inline V3 rotq(Qt q, V3 v) { V3 u{ q.x, q.y, q.z }, t = cross3(u, v) * 2.f; return v + t * q.w + cross3(u, t); }
static inline Qt mulq(Qt a, Qt b) { return QuaternionMultiply(a, b); } // b first, then a
static inline Qt axisq(V3 a, float r) { return QuaternionFromAxisAngle(a, r); }
static inline Qt rotX(float r) { return axisq({ 1, 0, 0 }, r); }
static inline Qt rotY(float r) { return axisq({ 0, 1, 0 }, r); }
static inline Qt rotZ(float r) { return axisq({ 0, 0, 1 }, r); }
static inline int icl(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
struct Xf { V3 p{ 0, 0, 0 }; Qt q{ 0, 0, 0, 1 }; }; // a place and a turn
static inline Xf operator*(const Xf& a, const Xf& b) { return { a.p + rotq(a.q, b.p), mulq(a.q, b.q) }; }
static inline V3 at(const Xf& a, V3 v) { return a.p + rotq(a.q, v); }
static Matrix mat(const Xf& a) { V3 x = rotq(a.q, { 1, 0, 0 }), y = rotq(a.q, { 0, 1, 0 }), z = rotq(a.q, { 0, 0, 1 }); return { x.x, y.x, z.x, a.p.x, x.y, y.y, z.y, a.p.y, x.z, y.z, z.z, a.p.z, 0, 0, 0, 1 }; }
static Qt basisq(V3 x, V3 y, V3 z) { return QuaternionFromMatrix({ x.x, y.x, z.x, 0, x.y, y.y, z.y, 0, x.z, y.z, z.z, 0, 0, 0, 0, 1 }); }

// ---------- procedural noise ----------
static float hash1(int x, int y) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffffff) / 16777216.f; }
static float vnoise(float x, float y) { int i = (int)floorf(x), j = (int)floorf(y); float f = x - i, g = y - j; f = f * f * (3 - 2 * f); g = g * g * (3 - 2 * g); return mixf(mixf(hash1(i, j), hash1(i + 1, j), f), mixf(hash1(i, j + 1), hash1(i + 1, j + 1), f), g) * 2 - 1; }
static float fbm(float x, float y, int n) { float s = 0, a = .5f; for (int i = 0; i < n; i++) { s += a * vnoise(x, y); float t = x * 1.6f - y * 1.2f; y = x * 1.2f + y * 1.6f; x = t; a *= .5f; } return s; }

// ---------- shaders ----------
static const char* VS_SRC = R"(
layout(location=0) in vec3 aP; layout(location=1) in vec3 aN; layout(location=2) in vec2 aUV; layout(location=3) in uvec4 aB; layout(location=4) in vec4 aW; layout(location=5) in vec4 aI0; layout(location=6) in vec4 aI1;
uniform mat4 uVP, uM; uniform vec4 uBone[156]; uniform vec3 uCam; uniform float uTime; uniform vec4 uWheel; uniform float uSpin, uGust, uCloth; uniform vec2 uFade;
out vec3 vP, vN; out vec2 vUV; out vec4 vC; out float vTint, vFade; out vec3 vO;
vec3 ry(vec3 v, float a) { float c = cos(a), s = sin(a); return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z); }
void main() {
    vec3 p = aP, n = aN; vUV = aUV; vC = vec4(0); vTint = 1.; vFade = 1.; vO = aP;
#ifdef SKIN
    if (uCloth > 0.) { float up = smoothstep(.80, .98, p.y), lee = .30 + .70 * smoothstep(.10, -.16, p.x), k = uCloth * lee * mix(.55 * smoothstep(.06, .2, p.y) * smoothstep(.75, .5, p.y), smoothstep(1.52, 1.36, p.y) , up); vec2 a = vec2(p.y * 23. + p.x * 9. + p.z * 7. + uTime * 17., p.y * 37. - p.x * 21. + uTime * 29.); float f = sin(a.x) * .62 + sin(a.y) * .38; vec2 g = cos(a) * vec2(.62, .38); p += n * k * (.011 + .013 * f); n = normalize(n - k * .013 * vec3(g.x * 9. - g.y * 21., g.x * 23. + g.y * 37., g.x * 7.)); } // the wind pulls on shirt and trousers
    vec4 r0 = vec4(0), r1 = r0, r2 = r0; for (int i = 0; i < 4; i++) { int b = int(aB[i]) * 3; r0 += uBone[b] * aW[i]; r1 += uBone[b + 1] * aW[i]; r2 += uBone[b + 2] * aW[i]; }
    vec4 h = vec4(p, 1); p = vec3(dot(r0, h), dot(r1, h), dot(r2, h)); n = vec3(dot(r0.xyz, n), dot(r1.xyz, n), dot(r2.xyz, n));
#endif
#ifdef WHEEL
    { vec2 c = p.z > 0. ? uWheel.xy : uWheel.wz; float s = sin(uSpin), k = cos(uSpin); vec2 q = p.yz - c; p.yz = c + vec2(k * q.x - s * q.y, s * q.x + k * q.y); n.yz = vec2(k * n.y - s * n.z, s * n.y + k * n.z); }
#endif
#ifdef INST
    float dc = distance(aI0.xyz, uCam); vTint = aI1.y;
#ifdef BILL
    vec3 d = uCam - aI0.xyz; d.y = 0.; d = normalize(d); vec3 rt = vec3(d.z, 0, -d.x); float H = aI0.w; float a = (atan(d.x, d.z) - aI1.x) / 6.2831853; float k = floor(fract(a + .125) * 4.);
    float py = mix(.022, .968, aP.y); p = aI0.xyz + rt * aP.x * H * .54 + vec3(0, (py * 1.08 - .04) * H, 0); n = normalize(rt * aP.x * 1.5 + d * .7 + vec3(0, .45, 0)) * mix(.55, 1., aP.y); vUV = vec2((k + aP.x + .5) * .25, 1. - (aI1.z + py) * .25); vFade = smoothstep(uFade.x, uFade.y, dc);
#else
#ifdef GRASS
    float g = 1. - smoothstep(uFade.x, uFade.y, dc); p = ry(vec3(p.x, p.y * g, p.z), aI1.x) * aI0.w; float w = aP.y * aP.y * .10; p += vec3(sin(uTime * 1.9 + aI0.x * .7 + aI0.z * .4), 0, cos(uTime * 1.5 + aI0.z * .6)) * w * (1. + uGust); p += uGust * vec3(.25, -.10, .55) * aP.y * aP.y * aI0.w * .42 * (.75 + .25 * sin(uTime * 9. + aI0.x * 1.3 + aI0.z)); p += aI0.xyz; n = vec3(0, mix(.5, 1., aP.y), 0); vUV = vec2(mod(aI1.z, 2.) + aUV.x, floor(aI1.z * .5) + aUV.y) * .5;
#else
#ifndef LEAF
    if (aI1.z > .5) { p.xy = -p.xy; n.xy = -n.xy; } // upside down, so the same rock looks new
#endif
    p = ry(p, aI1.x) * aI0.w; n = ry(n, aI1.x);
#ifdef LEAF
    p.xz += sin(uTime * 1.3 + aI0.xz + p.y * .4) * .0009 * p.y * p.y * .35 * (1. + 3. * uGust); p.x += uGust * sin(uTime * 5. + aI0.x + p.y * 1.7) * .02 * min(p.y, 6.) * .35;
#endif
    p += aI0.xyz; if (uFade.y > 0.) vFade = 1. - smoothstep(uFade.x, uFade.y, dc);
#endif
#endif
    vP = p; vN = n;
#else
    vP = (uM * vec4(p, 1)).xyz; vN = mat3(uM) * n;
#endif
#if defined(TERRAIN) || defined(ROAD) || defined(CLIFF)
    vC = aW;
#endif
#ifdef CLIFF
    vO = aI0.xyz; vTint = aI0.w;
#endif
    gl_Position = uVP * vec4(vP, 1);
}
)";
static const char* FS_SRC = R"(
in vec3 vP, vN; in vec2 vUV; in vec4 vC; in float vTint, vFade; in vec3 vO; out vec4 oC;
uniform sampler2D uAlb, uNrm, uSpec; uniform sampler2DArray uGA, uGN; uniform sampler2DArrayShadow uStat, uDyn;
uniform mat4 uStatM[2], uDynM[4]; uniform vec3 uPaint, uCarS; uniform float uBrake, uCar, uNDyn, uSee, uSkin; uniform vec2 uLay; uniform vec3 uCam, uSun, uSunC, uSH[9]; uniform float uRot, uTime, uMetal, uRough, uCoat; uniform vec4 uTintC, uOcc[4]; uniform vec4 uOccD[4]; uniform float uFar; uniform sampler2D uHgt; uniform vec3 uMid; uniform float uCloth; uniform sampler2D uMet; uniform vec2 uWay; uniform float uIn;
float h2(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float ns(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(h2(i), h2(i + vec2(1, 0)), f.x), mix(h2(i + vec2(0, 1)), h2(i + vec2(1, 1)), f.x), f.y); }
vec3 sh(vec3 n) { return max(vec3(.01), uSH[0] * .282095 + uSH[1] * .488603 * n.y + uSH[2] * .488603 * n.z + uSH[3] * .488603 * n.x + uSH[4] * 1.092548 * n.x * n.y + uSH[5] * 1.092548 * n.y * n.z + uSH[6] * .315392 * (3. * n.z * n.z - 1.) + uSH[7] * 1.092548 * n.x * n.z + uSH[8] * .546274 * (n.x * n.x - n.y * n.y)); }
vec3 turn(vec3 d) { float c = cos(uRot), s = sin(uRot); return vec3(c * d.x - s * d.z, d.y, s * d.x + c * d.z); }
vec3 env(vec3 d, float r) { d = turn(d); vec2 uv = vec2(atan(d.x, -d.z) / 6.2831853, .5 - asin(clamp(d.y, -1., 1.)) / 3.14159265); float v = clamp(uv.y * 64., .5, 63.5) / 64.; float k = r < .08 ? 0. : r < .22 ? (r - .08) / .14 : r < .38 ? 1. + (r - .22) / .16 : r < .55 ? 2. + (r - .38) / .17 : r < .75 ? 3. + (r - .55) / .2 : 4. + (r - .75) / .25; k = clamp(k, 0., 5.); float a = min(floor(k), 4.); return mix(textureLod(uSpec, vec2(uv.x, (a + v) / 6.), 0.).rgb, textureLod(uSpec, vec2(uv.x, (a + 1. + v) / 6.), 0.).rgb, k - a); }
#ifdef CAR
// what a shiny car mirrors: the sky, but also the road under it, the cliff on one side and the trees on the other
vec3 around(vec3 R, float r) { vec3 c = env(R, r); vec2 h = normalize(R.xz + 1e-5); float side = dot(h, vec2(-uWay.y, uWay.x)), al = atan(h.x, h.y); vec2 q = vec2(al * 9., 0.) + vP.xz * .06; float tr = ns(q) * .6 + ns(q * 3.7) * .4, cl = smoothstep(-.05, .35, side), top = mix(.05 + .22 * tr * tr, .42 + .30 * tr, cl), bl = .03 + r * .5; float m = 1. - smoothstep(top - bl, top + bl, R.y); vec3 rock = vec3(.20, .165, .13) * (.55 + .8 * ns(vec2(al * 22., R.y * 14.) + vP.xz * .1)), wood = vec3(.028, .036, .018); vec3 lit = mix(wood, rock, cl) * (sh(vec3(h.x, .5, h.y)) + uSunC * .16); c = mix(c, lit, m * .92); vec3 rd = vec3(.085, .083, .085) * (sh(vec3(0, 1, 0)) + uSunC * .22); return mix(c, rd, smoothstep(.02 + bl * .5, -.05 - bl * .5, R.y)); }
#endif
vec3 bump(vec3 N, vec2 uv, vec2 t, float k) { vec3 dx = dFdx(vP), dy = dFdy(vP); vec2 ux = dFdx(uv), uy = dFdy(uv); vec3 a = cross(dy, N), b = cross(N, dx); vec3 T = a * ux.x + b * uy.x, B = a * ux.y + b * uy.y; float m = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-20)); t = (t * 2. - 1.) * k; return normalize(N + (T * t.x - B * t.y) * m); }
#ifdef PHONE
float shadow(vec3 p, vec3 N) {
    float s = 1.; vec3 q = p + N * .13;
    for (int i = 0; i < 2; i++) { vec3 c = (uStatM[i] * vec4(q, 1)).xyz * .5 + .5; if (all(greaterThan(c.xy, vec2(.004))) && all(lessThan(c.xy, vec2(.996)))) { float r = .45 / 1536., z = c.z - .0009; s = .5 * (texture(uStat, vec4(c.xy + vec2(-r, r * .5), uLay[i], z)) + texture(uStat, vec4(c.xy + vec2(r, -r * .5), uLay[i], z))); break; } }
    q = p + N * .014; for (int i = 0; i < int(uNDyn); i++) { vec3 c = (uDynM[i] * vec4(q, 1)).xyz * .5 + .5; if (all(greaterThan(c, vec3(.004))) && all(lessThan(c, vec3(.996)))) { float r = .8 / 1024., z = c.z - .0014; s = min(s, .5 * (texture(uDyn, vec4(c.xy + vec2(-r, r * .5), float(i), z)) + texture(uDyn, vec4(c.xy + vec2(r, -r * .5), float(i), z)))); } }
    return s;
}
float cloud(vec3 p) { vec2 q = (p.xz - uSun.xz / uSun.y * (p.y - 60.) + uTime * vec2(6., 2.5)) / 170.; float n = ns(q) * .68 + ns(q * 2.6 + 5.) * .32; return mix(.38, 1., smoothstep(.30, .46, n)); }
#define TX3(a, b) vec4(0)
#define CLW vec3(1., 1., -9.)
#else
#define TX3(a, b) texture(a, b)
#define CLW vec3(1.)
float shadow(vec3 p, vec3 N) {
    float s = 1.; vec3 q = p + N * .09;
    for (int i = 0; i < 2; i++) { vec3 c = (uStatM[i] * vec4(q, 1)).xyz * .5 + .5; if (all(greaterThan(c.xy, vec2(.004))) && all(lessThan(c.xy, vec2(.996)))) { float r = .55 / 2048., z = c.z - .0006; s = .25 * (texture(uStat, vec4(c.xy + vec2(-r, -r * .4), uLay[i], z)) + texture(uStat, vec4(c.xy + vec2(r * .4, -r), uLay[i], z)) + texture(uStat, vec4(c.xy + vec2(r, r * .4), uLay[i], z)) + texture(uStat, vec4(c.xy + vec2(-r * .4, r), uLay[i], z))); break; } }
    q = p + N * .012; for (int i = 0; i < int(uNDyn); i++) { vec3 c = (uDynM[i] * vec4(q, 1)).xyz * .5 + .5; if (all(greaterThan(c, vec3(.004))) && all(lessThan(c, vec3(.996)))) { float r = 1.1 / 1024., z = c.z - .0012; s = min(s, .25 * (texture(uDyn, vec4(c.xy + vec2(-r, -r * .4), i, z)) + texture(uDyn, vec4(c.xy + vec2(r * .4, -r), i, z)) + texture(uDyn, vec4(c.xy + vec2(r, r * .4), i, z)) + texture(uDyn, vec4(c.xy + vec2(-r * .4, r), i, z)))); } }
    return s;
}
float cloud(vec3 p) { vec2 q = (p.xz - uSun.xz / uSun.y * (p.y - 60.) + uTime * vec2(6., 2.5)) / 170.; float n = ns(q) * .58 + ns(q * 2.2 + 5.) * .27 + ns(q * 5.3) * .15; return mix(.38, 1., smoothstep(.30, .46, n)); } // shadows of the clouds move over road and mountains
#endif
float fold(vec3 q) { float up = smoothstep(.90, .96, q.y), sw = uTime * uCloth * 1.6; vec2 w = vec2(ns(q.xy * 5. + q.z * 4.), ns(q.zy * 5. + 4.)) - .5; vec2 a = up > .5 ? vec2((q.x * .8 + q.z) * 4. + q.y * 3. + w.x * 2.2, q.y * 12. - abs(q.x) * 15. + w.y * 3.2 + sw) : vec2((q.x + q.z) * 4. + w.x * 2., q.y * 13. + q.z * 9. + w.y * 3.); float r = ns(a), s = ns(a * vec2(1.7, 1.9) + 7.); r = r * r * (3. - 2. * r); return r * .016 + s * .006; }
// parallax occlusion: looks along the view ray into the height picture, so cracks and stones get real depth. du, dv: how the picture lies on the ground
vec2 deep(vec2 uv, vec3 du, vec3 dv, vec3 V, vec3 N, int ch, float depth, out float hh) {
    float nv = max(dot(N, V), .10); vec3 sl = -(V - N * dot(N, V)) / nv * depth; vec2 tot = vec2(dot(du, sl), dot(dv, sl)); vec2 gx = dFdx(uv), gy = dFdy(uv); int n = int(mix(18., 7., clamp(nv * 1.6, 0., 1.))); float st = 1. / float(n), d = 0., h = textureGrad(uHgt, uv, gx, gy)[ch], ph = h, pd = 0.; vec2 u = uv;
    for (int i = 0; i < n && 1. - h > d; i++) { ph = h; pd = d; d += st; u = uv + tot * d; h = textureGrad(uHgt, u, gx, gy)[ch]; } float a = (1. - h) - d, b = (1. - ph) - pd, t = b / max(b - a, 1e-4); d = mix(pd, d, clamp(t, 0., 1.)); u = uv + tot * d; hh = 1. - d; return u;
}
float dig(vec2 u, vec3 du, vec3 dv, vec3 N, int ch, float depth, float hh) { vec3 L = uSun; float nl = max(dot(N, L), .12); vec3 sl = (L - N * dot(N, L)) / nl * depth; vec2 tot = vec2(dot(du, sl), dot(dv, sl)); float s = 0.; for (int i = 1; i < 6; i++) { float k = float(i) / 5. * (1. - hh); s = max(s, textureLod(uHgt, u + tot * k, 1.)[ch] - hh - k); } return 1. - clamp(s * 5., 0., .85); }
vec3 fog(vec3 c, vec3 p) { vec3 v = p - uCam; float d = length(v); v /= d; 
#ifdef PHONE
    float gl = pow(max(dot(v, uSun), 0.), 5.), dn = .00042 + .00035 * gl; // the PC has real mist and sunbeams; the phone gets thicker air towards the sun
#else
    float dn = .00030;
#endif
    float f = 1. - exp(-d * dn * (1. + .6 * smoothstep(20., -60., p.y - uCam.y + 58.))); vec3 fc = env(normalize(vec3(v.x, max(v.y, .03) + .05, v.z)), .5) * .80; fc += uSunC * .05 * pow(max(dot(v, uSun), 0.), 6.); fc *= min(1., .40 / max(dot(fc, vec3(.3, .6, .1)), .01)); /* the air may not outshine the mountains */ return mix(c, fc, f * .58); }
void main() {
#ifdef DEPTH
#ifdef LEAF
    if (texture(uAlb, vUV).a < .4) discard;
#endif
    oC = vec4(1);
#else
    vec3 V = normalize(uCam - vP); float ao = clamp(length(vN), .05, 1.); vec3 N = normalize(vN); float alpha = 1., leaf = 0., spK = 1., metal = uMetal, rough, shK = 1.; vec3 alb;
#ifdef TERRAIN
    float n1 = ns(vP.xz * .9) * .6 + ns(vP.xz * 3.7) * .4; vec4 w = vC; w.r += (n1 - .5) * .9 * step(.02, w.r) ; w.g += (.5 - n1) * .9 * step(.02, w.g); w.a += (n1 - .5) * .8 * step(.02, w.a); w.b *= 1.6; w = pow(max(w, 0.), vec4(2.5)); w /= max(w.r + w.g + w.b + w.a, 1e-4);
    vec2 pz = vP.xz; float dg = 1.;
#ifndef PHONE
    { float near = (1. - smoothstep(10., 24., distance(vP, uCam))) * step(.6, N.y); if (near > .01 && w.a + w.r > .1) { int ch = w.a > w.r ? 1 : 2; float sc = ch == 1 ? .52 : .36, hh, dp = (ch == 1 ? .075 : .06) * near * smoothstep(.45, .75, max(w.a, w.r)); vec3 du = vec3(sc, 0, 0), dv = vec3(0, 0, sc); vec2 q = deep(pz * sc, du, dv, V, N, ch, dp, hh); dg = mix(1., dig(q, du, dv, N, ch, dp, hh) * mix(.4, 1., smoothstep(0., .6, hh)), near); pz = q / sc; } }
#endif
    vec2 u0 = pz * .36, u1 = pz * .30, u3 = pz * .52, ua = vP.zy * .24, ub = vP.xy * .24; vec3 t = vec3(0); alb = vec3(0); vec3 n = vec3(0); float an = smoothstep(.35, .65, abs(N.x) / (abs(N.x) + abs(N.z) + 1e-4));
    vec2 x0 = dFdx(vP.xz), y0 = dFdy(vP.xz), xa = dFdx(vP.zy), ya = dFdy(vP.zy), xb = dFdx(vP.xy), yb = dFdy(vP.xy);
    if (w.r > .02) { alb += w.r * textureGrad(uGA, vec3(u0, 0), x0 * .36, y0 * .36).rgb * vec3(.40, .60, .27); t += w.r * textureGrad(uGN, vec3(u0, 0), x0 * .36, y0 * .36).rgb; }
    if (w.g > .02) { alb += w.g * textureGrad(uGA, vec3(u1, 1), x0 * .30, y0 * .30).rgb * vec3(.40, .43, .33); t += w.g * textureGrad(uGN, vec3(u1, 1), x0 * .30, y0 * .30).rgb; }
    if (w.a > .02) { alb += w.a * .78 * textureGrad(uGA, vec3(u3, 3), x0 * .52, y0 * .52).rgb; t += w.a * textureGrad(uGN, vec3(u3, 3), x0 * .52, y0 * .52).rgb; }
    if (w.b > .02) { alb += w.b * mix(textureGrad(uGA, vec3(ub, 2), xb * .24, yb * .24).rgb, textureGrad(uGA, vec3(ua, 2), xa * .24, ya * .24).rgb, an) * .9; alb *= mix(vec3(1), vec3(.80, .80, .84), w.b); vec3 rn = mix(textureGrad(uGN, vec3(ub, 2), xb * .24, yb * .24).rgb, textureGrad(uGN, vec3(ua, 2), xa * .24, ya * .24).rgb, an); vec3 sd = normalize(vec3(-N.z, 0, N.x) + 1e-4), uw = cross(N, sd); N = normalize(N + (sd * (rn.x * 2. - 1.) + vec3(0, 1, 0) * (rn.y * 2. - 1.)) * 1.5 * w.b); t += w.b * vec3(.5, .5, rn.z); }
    alb *= .72 + .5 * ns(vP.xz * .11 + 7.); N = bump(N, u0, t.xy, 1.35); rough = t.z; spK = .35; shK *= dg; ao *= mix(1., dg, .5);
    float far = smoothstep(60., 260., distance(vP, uCam)); alb = mix(alb, vec3(.030, .045, .016), far * (1. - w.b) * .75);
#elif defined(CLIFF)
    vec2 p = vUV, uq = vec2(p.x, -p.y), ua = uq / 8.14, ub = uq / 5.75 + vec2(.31, -.47), uc = vec2(-uq.x, uq.y) / 11.3 + vec2(.13, -.71); vec3 ha = texture(uGN, vec3(ua, 0)).rgb, hb = texture(uGN, vec3(ub, 1)).rgb, hc = TX3(uGN, vec3(uc, 0)).rgb; hc.x = 1. - hc.x;
    vec3 w = vC.rgb * CLW + .35 * vec3(ha.b, hb.b, hc.b); w = max(w - max(w.r, max(w.g, w.b)) + .16, 0.); w /= w.r + w.g + w.b; alb = w.r * texture(uGA, vec3(ua, 0)).rgb + w.g * texture(uGA, vec3(ub, 1)).rgb + w.b * TX3(uGA, vec3(uc, 0)).rgb; vec3 t = w.r * ha + w.g * hb + w.b * hc; vec2 us = vec2(vO.x, -p.y) / 7. + .21, ut = vec2(p.x, vO.x) / 5.75 + .6, sx = dFdx(us), sy = dFdy(us), tx = dFdx(ut), ty = dFdy(ut); vec3 pw = pow(vec3(vTint, vO.y, vO.z), vec3(3.)) * vec3(1.2, 1., 1.); pw /= pw.x + pw.y + pw.z; pw = max(pw - .12, 0.); pw /= pw.x + pw.y + pw.z; alb *= pw.x; t = mix(vec3(.5, .5, t.z), t, pw.x);
    if (pw.y > .01) { vec3 a3 = textureGrad(uGN, vec3(us, 0), sx, sy).rgb; alb += pw.y * textureGrad(uGA, vec3(us, 0), sx, sy).rgb; t += pw.y * vec3(a3.xy - .5, a3.z - t.z); } if (pw.z > .01) { vec3 a3 = textureGrad(uGN, vec3(ut, 1), tx, ty).rgb; alb += pw.z * textureGrad(uGA, vec3(ut, 1), tx, ty).rgb; t += pw.z * vec3(a3.xy - .5, a3.z - t.z); } float dc = distance(vP, uCam), nr = 1. - smoothstep(10., 30., dc);
    vec2 sd = abs(N.x) > abs(N.z) ? vP.zy : vP.xy, ud = N.y > .7 ? vP.xz : sd; if (nr > .01) { vec3 d1 = texture(uGA, vec3(ud * .8, 2)).rgb, d2 = texture(uGN, vec3(ud * .8, 2)).rgb; alb *= mix(vec3(1), clamp(d1 / .17, .55, 1.6), .55 * nr); t.xy += (d2.xy - .5) * .8 * nr; }
    float b1 = ns(p * vec2(.10, .16) + 3.), b2 = ns(vec2(p.x * .05 + p.y * .02, p.y * .75 + p.x * .10)), g0 = dot(alb, vec3(.33)); alb = mix(alb, vec3(g0) * vec3(1.02, .98, .93), .30 + .35 * b1); alb *= (.62 + .42 * b1) * (.84 + .30 * b2) * vec3(.70, .685, .69);
    float str = smoothstep(.52, .80, ns(vec2(p.x * 1.4, p.y * .13)) * .75 + .25 * ns(vec2(p.x * 5., p.y * .3))) * smoothstep(.2, .6, 1. - N.y); alb *= 1. - .5 * str * smoothstep(.35, .65, ns(p * vec2(.07, .05) + 60.)); // dark lines where water runs down
    vec3 Ng = N; N = bump(N, uq, t.xy, 1.25); float up = Ng.y * .7 + N.y * .5 + (t.z - .5) * -.25 + (ns(vP.xz * 1.7) - .5) * .35; vec3 gr = mix(vec3(.036, .052, .014), vec3(.080, .078, .030), ns(vP.xz * 3.1)); alb = mix(alb, gr * (.6 + .8 * g0 / .3), smoothstep(.62, .86, up) * .85); alb = mix(alb, vec3(.085, .095, .045) * (.6 + g0), smoothstep(.62, .78, ns(vP.xz * .9 + vP.y * .8) * .6 + ns(p * 4.3) * .4) * .35 * smoothstep(-.1, .4, up)); // grass and moss where earth can lie
    alb = mix(alb, vec3(.20, .165, .12), smoothstep(1.5, .3, p.y) * .45); ao *= mix(.65, 1., smoothstep(.10, .50, t.z)); rough = .86 + .1 * b2; spK = .5; if (dc > 40.) ao = mix(ao, max(ao, .5), .3);
#elif defined(MOUNT)
    vec2 mu = (vP.xz - uMid.xz) / 7200. + .5; vec3 ma = pow(texture(uAlb, mu).rgb, vec3(1. / 2.2)), mn = texture(uNrm, mu).rgb; N.xz = mn.xy * 2. - 1.; N.y = sqrt(max(.02, 1. - dot(N.xz, N.xz))); N = normalize(N); float dm = distance(vP, uCam), st = 1. - N.y, n1 = ns(vP.xz * .02) * .5 + ns(vP.xz * .07) * .3 + ns(vP.xz * .23) * .2;
    float rk = smoothstep(.30, .52, st + (n1 - .5) * .34 + (ma.b - .50) * .30 - ma.r * .10), gu = smoothstep(.45, .85, ma.r) * (1. - rk); vec2 ts = abs(N.x) > abs(N.z) ? vP.zy : vP.xy; vec3 r1 = texture(uGA, vec3(ts / 95., 2)).rgb, r2 = texture(uGA, vec3(ts.yx / 31. + .3, 2)).rgb; float la = ns(vec2(vP.y * .09 + n1 * 3., vP.x * .004)); vec3 rock = (r1 * .65 + r2 * .35) * (.75 + .5 * la) * vec3(.72, .77, .82);
#ifdef PHONE
    vec2 cv = vec2(0); float tn = 1. - smoothstep(900., 2200., dm), crown = smoothstep(.30, .75, ns(vP.xz / 4.6));
#else
    vec2 c0 = vP.xz / 8.5, ci = floor(c0); float cr = 9.; vec2 cv = vec2(0); for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { vec2 g = ci + vec2(x, y), o = g + .5 + (vec2(h2(g), h2(g + 17.)) - .5) * .8 - c0; float l = dot(o, o); if (l < cr) { cr = l; cv = o; } } float tn = 1. - smoothstep(900., 2200., dm), crown = smoothstep(.75, .0, cr); // tops of trees
#endif
    vec3 forest = mix(vec3(.016, .030, .011), vec3(.036, .052, .016), n1) * mix(1., .45 + 1.0 * crown, tn), mead = mix(vec3(.060, .078, .026), vec3(.095, .092, .040), ns(vP.xz * .013)); float fo = smoothstep(.36, .50, n1 * .6 + ns(vP.xz * .0062 + 3.) * .45 + st * .5 - ma.b * .25); vec3 veg = mix(mead, forest, fo); veg = mix(veg, vec3(.11, .10, .075), gu * .5); alb = mix(veg, rock, rk); rough = .95; spK = 0.; ao = mix(.35, 1., ma.g) * mix(1., .55 + .45 * crown, tn * fo * (1. - rk)); N = normalize(N + vec3(-cv.x, .0, -cv.y) * .9 * tn * fo * (1. - rk) + rk * .55 * vec3(r2.r - .22, r1.g - .22, r2.b - .2) * 1.6);
#elif defined(ROAD)
    float d = vUV.x, s = vUV.y, ad = abs(d); float rd = distance(vP, uCam), near = 1. - smoothstep(9., 22., rd), dg = 1.; float e = ns(vec2(s * 1.7, d > 0. ? 3. : 9.)) * .6 + ns(vec2(s * 7., d > 0. ? 5. : 1.)) * .4; if (ad > 3.36 + e * .26) discard;
#ifndef PHONE
    if (near > .01) { vec3 px = dFdx(vP), py = dFdy(vP), a = cross(py, N), b = cross(N, px); float dt = dot(px, a); vec2 gx = dFdx(vUV), gy = dFdy(vUV); vec3 du = (a * gx.x + b * gy.x) / dt * .27, dv = (a * gx.y + b * gy.y) / dt * .27; float hh, dp = .030 * near; vec2 q = deep(vUV * .27, du, dv, V, N, 0, dp, hh); dg = mix(1., dig(q, du, dv, N, 0, dp, hh) * mix(.45, 1., smoothstep(.05, .6, hh)), near); d = q.x / .27; s = q.y / .27; ad = abs(d); }
#endif
    vec2 uv = vec2(d, s) * .27; alb = texture(uAlb, uv).rgb; vec3 t = texture(uNrm, uv).rgb; { vec2 v2 = vec2(-uv.y, uv.x) * .93 + .37; float k = smoothstep(.42, .58, ns(vec2(s * .11, d * .35 + 4.))); vec3 a2 = texture(uAlb, v2).rgb, t2 = texture(uNrm, v2).rgb; alb = mix(alb, a2, k); t = mix(t, vec3(t2.y, 1. - t2.x, t2.z), k); } float g0 = dot(alb, vec3(.33)); float big = ns(vec2(d * .5, s * .13)) * .6 + ns(vec2(d * 1.4, s * .5) + 9.) * .4; alb *= vec3(.80, .80, .83) * (.72 + .5 * big); rough = t.z;
    float tk = exp(-pow((ad - .85) / .30, 2.)) + exp(-pow((ad - 2.45) / .30, 2.)); alb *= 1. - .16 * tk; rough = mix(rough, .62, .45 * tk); alb = mix(alb, vec3(.20, .165, .12), smoothstep(3.0, 3.5, ad + e * .35) * .75);
    float pat = smoothstep(.62, .66, ns(vec2(floor(d / 1.75) * 3.1, floor(s / 7.) * 1.7) * 5.3)) * step(.5, h2(vec2(floor(s / 7.), floor(d / 1.75)))); alb *= 1. - .33 * pat; 
    float wr = smoothstep(.16, .42, g0 * .9 + ns(vec2(d, s) * 6.) * .22 + ns(vec2(d, s * .4)) * .10); float fw = max(fwidth(d), .004); float yl = 1. - smoothstep(.05 - fw * .5, .05 + fw * .5, abs(ad - .115)), wl = 1. - smoothstep(.06 - fw * .5, .06 + fw * .5, abs(ad - 3.08)); alb = mix(alb, vec3(.62, .36, .045) * (.55 + g0 * 1.6), yl * wr * .88); alb = mix(alb, vec3(.62, .61, .57) * (.55 + g0 * 1.6), wl * wr * .85); rough = mix(rough, .55, max(yl, wl) * wr);
    for (int i = 0; i < 2; i++) { float L = 57. + float(i) * 26., k = floor(s / L), a = fract(s / L) * L, r = h2(vec2(k, float(i) + 3.)), len = 7. + 13. * h2(vec2(k, 8.)); if (r > .45) { float m = (r - .7) * 9. + sin(a / len * 2.4) * (r - .65) * 5., w = smoothstep(0., 1.5, a) * smoothstep(len, len * .6, a), g = min(abs(d - m), abs(d - m - (i == 0 ? 1.45 : .19))); alb *= 1. - .5 * w * smoothstep(i == 0 ? .11 : .035, .02, g) * (.55 + .45 * ns(vec2(d * 40., s * 1.5))); } } // skid marks of cars and boards
    for (int i = 0; i < 2; i++) { float q = s - (i == 0 ? 82. : 3070.); if (abs(q) < .5 && ad < 3.02) alb = mix(alb, mod(floor(d / .25) + floor(q / .25), 2.) > .5 ? vec3(.60) : vec3(.025), .88 * wr); }
    N = bump(N, uv, t.xy, 1.35); shK *= dg; ao *= mix(1., dg, .45);
#else
    vec4 a = texture(uAlb, vUV); vec3 t = texture(uNrm, vUV).rgb; alb = a.rgb * uTintC.rgb; rough = clamp(t.z * uRough, .04, 1.);
#ifdef LEAF
    vec2 sz = vec2(textureSize(uAlb, 0)); vec2 ux = dFdx(vUV) * sz, uy = dFdy(vUV) * sz; float mip = max(0., .5 * log2(max(dot(ux, ux), dot(uy, uy)))); alpha = clamp(a.a * (1. + mip * .22), 0., 1.); alpha = clamp((alpha - .45) / max(fwidth(alpha), .08) + .5, 0., 1.); if (alpha < .05) discard;
#ifdef HAIR
    N = normalize(N + V * .1); if (!gl_FrontFacing && dot(N, V) < 0.) N = -N; rough = .5; alb *= .9;
#else
    leaf = 1.; alb *= vTint * mix(vec3(1), vec3(1.12, 1.0, .72), fract(vTint * 7.3) * .5); if (!gl_FrontFacing && dot(N, V) < 0.) N = mix(N, -N, .5); N = normalize(N + V * .15); metal = 0.; rough = max(rough, .6);
#endif
#else
#ifdef CAR
    vec3 emi = vec3(0); float coat = 0., low = 1. - smoothstep(.15, .75, vO.y); ao *= mix(1., .35, (1. - smoothstep(.12, .42, vO.y)) * (.5 - .5 * N.y)); float dust = clamp(low * (.35 + .5 * ns(vO.zy * vec2(3., 9.)) + .3 * ns(vO.zx * 14.)), 0., 1.) * .55 + .10 * smoothstep(.5, .9, ns(vO.xz * 2.3));
    if (uCar < .5) { float pm = smoothstep(.3, .7, t.x); vec3 pc = uPaint * a.rgb / .2140; float far = smoothstep(4., 14., distance(vP, uCam)); vec3 fl = vec3(h2(floor(vO.zy * 900.)), h2(floor(vO.xz * 900.) + 3.), h2(floor(vO.xy * 900.) + 7.)) - .5; alb = mix(a.rgb, pc, pm); N = normalize(N + fl * .10 * pm * (1. - far)); metal = .45 * pm; rough = mix(max(t.z, .35), .42, pm); coat = mix(.25 * (1. - smoothstep(.2, .5, t.z)), 1., pm); alb = mix(alb, vec3(.20, .165, .12), dust * .6); coat *= 1. - dust * .8; metal *= 1. - dust; }
    else if (uCar < 1.5) { float top = smoothstep(.0, .5, vO.y - uCarS.y * .62); alb = mix(vec3(.012, .013, .014), vec3(.022, .028, .028), top); rough = .08; coat = 1.; metal = 0.; }
    else if (uCar < 3.5) { if (!gl_FrontFacing) N = -N; N = bump(N, vUV, t.xy, 1.); metal = texture(uMet, vUV).r; float lum = max(alb.r, max(alb.g, alb.b)); alb = pow(alb, vec3(1.22)) * .66; if (uIn < -.5) { metal = max(metal, .85 * smoothstep(.16, .34, lum)); rough = max(rough, .28); alb = min(alb, vec3(.42)); } rough = clamp(rough, .12, 1.); coat = (1. - smoothstep(.14, .34, rough)) * (1. - metal) * smoothstep(.02, .10, lum) * (1. - max(uIn, 0.)); float dd = dust * (1. - max(uIn, 0.)) * (.35 + .65 * N.y * N.y); alb = mix(alb, vec3(.17, .145, .11), dd * .55); metal *= 1. - dd; rough = mix(rough, .9, dd); if (uIn > .5) { ao *= .55; metal *= .3; } alb = max(alb, vec3(.012)); }
    else if (uCar < 4.5) { if (!gl_FrontFacing) N = -N; float far = smoothstep(3., 11., distance(vP, uCam)); vec3 fl = vec3(h2(floor(vO.zy * 1100.)), h2(floor(vO.xz * 1100.) + 3.), h2(floor(vO.xy * 1100.) + 7.)) - .5; float gleam = step(.10, max(uPaint.r, max(uPaint.g, uPaint.b))); alb = uPaint * .82; N = normalize(N + fl * .13 * (1. - far) * gleam); metal = .55 * gleam; rough = .36; float dd = dust * .7; coat = 1. - dd * .8; alb = mix(alb, vec3(.19, .16, .12), dd * .55); metal *= 1. - dd; rough = mix(rough, .8, dd); }
    else if (uCar < 5.5 || uCar > 6.5) { if (dot(N, V) < 0.) N = -N; alb = vec3(.010, .013, .012); rough = .05; coat = 1.; metal = 0.; ao = 1.; }
    else { if (uCar > 5.5 && dot(N, V) < 0.) N = -N; float rr = smoothstep(.12, .35, a.r - max(a.g, a.b) * 1.3), br = max(a.r, max(a.g, a.b)); bool back = vO.z > 0.; coat = .8; rough = .15; float am = smoothstep(.1, .3, a.r - a.b * 1.6) * (1. - rr); if (back) emi = vec3(1., .03, .015) * rr * (.9 + 3.4 * uBrake) * (.3 + br); else emi = vec3(1., .90, .74) * smoothstep(.30, .85, br) * (1. - am) * 4.2 * pow(max(dot(normalize(vN), V), 0.), .7); }
#else
    N = bump(N, vUV, t.xy, 1.);
#ifdef SKIN
    if (uCloth > 0.) { vec3 qx = dFdx(vO), qy = dFdy(vO), px = dFdx(vP), py = dFdy(vP), ca = cross(py, N), cb = cross(N, px); float e = 1.2, h0 = fold(vO), hx = fold(vO + qx * e) - h0, hy = fold(vO + qy * e) - h0, dt = dot(px, ca), fade = 1. - smoothstep(.012, .035, length(qx) + length(qy)); vec3 g = (ca * hx + cb * hy) / (e * (abs(dt) < 1e-12 ? 1e-12 : dt)); g *= min(1., .8 / max(length(g), 1e-4)); N = normalize(N - g * fade); ao *= mix(1., mix(.72, 1., smoothstep(.0, .010, h0)), fade); } // folds in shirt and trousers
#endif
#endif
#ifdef INST
    alb *= vTint; float ms = smoothstep(.55, .85, N.y + (ns(vP.xz * 2.) - .5) * .5); alb = mix(alb, vec3(.055, .075, .022), ms * .55 * uCoat);
#endif
#endif
#endif
#if defined(INST) && !defined(GRASS)
    if (vFade < .996) { float dn = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))); 
#ifdef BILL
        if (vFade < 1. - dn) discard;
#else
        if (vFade < dn) discard;
#endif
    }
#endif
    float s0 = 1.;
#ifdef MOUNT
    s0 = mn.z;
#endif
#ifndef MOUNT
    float dist = distance(vP, uCam); if (dist < 170.) s0 = shadow(vP, normalize(vN)); 
#ifdef BILL
    s0 = mix(s0, .8, smoothstep(40., 120., dist)); s0 = min(s0, mix(.45, 1., smoothstep(.1, .8, ao)));
#endif
#endif
#if defined(ROAD) || defined(TERRAIN)
    for (int i = 0; i < int(uNDyn); i++) { vec3 r = vP - uOcc[i].xyz; vec2 f = uOccD[i].xy; vec2 q = vec2(dot(r.xz, vec2(f.y, -f.x)), dot(r.xz, f)); q = max(abs(q) - uOccD[i].zw, 0.); ao *= 1. - uOcc[i].w * exp(-dot(q, q) * (i == 0 ? 55. : 7.)); }
#endif
    s0 *= cloud(vP) * shK;
    vec3 L = uSun, H = normalize(L + V); float nl = dot(N, L), nv = max(dot(N, V), .02), nh = max(dot(N, H), 0.), vh = max(dot(V, H), 0.); vec3 F0 = mix(vec3(.04), alb, metal), df = alb * (1. - metal); float a1 = rough * rough, a2 = a1 * a1, q = nh * nh * (a2 - 1.) + 1.; float D = a2 / (q * q), nl0 = max(nl, 0.), G = .5 / max(mix(2. * nl0 * nv, nl0 + nv, a1), 1e-3); vec3 F = F0 + (1. - F0) * pow(1. - vh, 5.);
    vec3 c = (df * (1. - F) * nl0 + min(D * G, 60.) * mix(F, F0 * .6, leaf) * nl0 * spK) * uSunC * s0;
#ifdef SKIN
    if (uSkin > .5) { vec3 wr = vec3(.42, .16, .09), sc = max((vec3(nl) + wr) / (1. + wr), 0.); sc *= sc * .35 + .65; c += df * (sc - nl0) * uSunC * mix(s0, 1., .12) * vec3(1., .72, .60); } // light spreads a little under the skin
#endif
    if (leaf > 0.) c += alb * vec3(1.15, 1.25, .45) * uSunC * s0 * (.22 * max(-nl, 0.) + .10 + .55 * pow(max(dot(-V, L), 0.), 5.)) * ao; // light that comes through the leaves
    c += df * sh(N) * ao; vec3 R = reflect(-V, N); vec4 r4 = rough * vec4(-1, -.0275, -.572, .022) + vec4(1, .0425, 1.04, -.04); float a4 = min(r4.x * r4.x, exp2(-9.28 * nv)) * r4.x + r4.y; vec2 AB = vec2(-1.04, 1.04) * a4 + r4.zw; float so = clamp(pow(nv + ao, exp2(-16. * rough - 1.)) - 1. + ao, 0., 1.); 
#ifdef CAR
    c += around(R, rough) * (F0 * AB.x + AB.y) * so;
#else
    c += env(R, rough) * (F0 * AB.x + AB.y) * so * (1. - .8 * leaf);
#endif
#ifndef LEAF
#ifdef CAR
    { float f0 = .04 + .96 * pow(1. - nv, 5.); vec3 Nn = normalize(vN); f0 *= coat; if (dot(Nn, V) < 0.) Nn = -Nn; vec3 q3 = (vec3(ns(vO.zy * 21.), ns(vO.xz * 21.), ns(vO.xy * 21.)) - .5) * .006 * step(3.5, uCar); Nn = normalize(Nn + q3); c = c * (1. - f0) + around(reflect(-V, Nn), .05) * f0 * mix(.45, 1., ao); float n2 = max(dot(Nn, H), 0.); c += uSunC * s0 * f0 * min(pow(n2, 1400.) * 140., 60.) + emi; }
#endif
    if (uCoat > 0. && metal < 2.) {
#if !defined(INST) && !defined(CAR)
        float fr = .04 + .96 * pow(1. - nv, 5.); vec3 Nn = normalize(vN); c = c * (1. - fr * uCoat) + env(reflect(-V, Nn), .06) * fr * uCoat; float n2 = max(dot(Nn, H), 0.); c += uSunC * s0 * fr * uCoat * min(pow(n2, 900.) * 90., 40.);
#endif
    }
#endif
    #ifdef CAR
    if (uCar > 4.5 && uCar < 5.5) { float fz = pow(1. - abs(dot(normalize(vN), V)), 4.); alpha = clamp(uSee + .55 * fz + dot(c, vec3(.35)), 0., .97); } else if (uCar > 6.5) alpha = clamp(.06 + .5 * pow(1. - abs(dot(normalize(vN), V)), 3.) + dot(c, vec3(.3)), 0., .9); else if (uCar > 5.5) alpha = clamp(max(texture(uAlb, vUV).a, .30) + dot(c, vec3(.4)), 0., 1.); else if (uSee > .5) alpha = clamp(.24 + .7 * pow(1. - max(dot(normalize(vN), V), 0.), 4.) + dot(c, vec3(.3)), 0., .92); // clear windscreen
#endif
    c = fog(c, vP); oC = vec4(min(c, vec3(9.)), alpha);
#endif
}
)";
static const char* SKY_FS = R"(
in vec2 vQ; out vec4 oC; uniform sampler2D uSky; uniform mat4 uInv; uniform vec3 uCam, uSun, uSunC; uniform float uRot;
void main() { vec4 h = uInv * vec4(vQ, 1, 1); vec3 v = normalize(h.xyz / h.w - uCam), d = v; float c = cos(uRot), s = sin(uRot); d = vec3(c * d.x - s * d.z, d.y, s * d.x + c * d.z); float u = atan(d.x, -d.z) / 6.2831853, y = (.5 - asin(clamp(d.y, -.03, 1.)) / 3.14159265) * 1024. / 528.; vec3 k = textureLod(uSky, vec2(u, min(y, .998)), 0.).rgb; float g = max(dot(v, uSun), 0.); k += uSunC * (.05 * pow(g, 24.) + .22 * pow(g, 300.)); oC = vec4(min(k, vec3(9.)), 1); }
)";
static const char* QUAD_VS = "out vec2 vQ; void main() { vQ = vec2(gl_VertexID == 1 ? 3. : -1., gl_VertexID == 2 ? 3. : -1.); gl_Position = vec4(vQ, 1, 1); }\n";
static const char* DOWN_FS = R"(
in vec2 vQ; out vec4 oC; uniform sampler2D uT; uniform float uCut; void main() { vec2 u = vQ * .5 + .5, p = 1. / vec2(textureSize(uT, 0)); vec3 c = vec3(0); for (int i = 0; i < 4; i++) { vec2 o = vec2(i & 1, i >> 1) * 2. - 1.; c += texture(uT, u + o * p).rgb; } c *= .25; float l = max(c.r, max(c.g, c.b)); c *= uCut > 0. ? max(l - uCut, 0.) / max(l, 1e-4) : 1.; oC = vec4(c, 1); }
)";
static const char* UP_FS = R"(
in vec2 vQ; out vec4 oC; uniform sampler2D uT; void main() { vec2 u = vQ * .5 + .5, p = 1.2 / vec2(textureSize(uT, 0)); vec3 c = texture(uT, u).rgb * .25; for (int i = 0; i < 4; i++) { vec2 o = vec2(i & 1, i >> 1) * 2. - 1.; c += texture(uT, u + o * p).rgb * .1875; } oC = vec4(c * .75, 1); }
)";
static const char* POST_FS = R"(
in vec2 vQ; out vec4 oC; uniform sampler2D uT, uB; uniform float uExp, uTime, uFast, uHigh, uBlur; uniform sampler2D uZ, uFx; uniform mat4 uInv, uPrev; uniform vec3 uMid, uCam, uUp; uniform vec4 uBox[12]; uniform int uNBox; uniform vec4 uRid;
vec3 aces(vec3 v) { v = mat3(.59719, .07600, .02840, .35458, .90834, .13383, .04823, .01566, .83777) * v; vec3 a = v * (v + .0245786) - .000090537, b = v * (.983729 * v + .4329510) + .238081; return clamp(mat3(1.60475, -.10208, -.00327, -.53108, 1.10813, -.07276, -.07367, -.00605, 1.07602) * (a / b), 0., 1.); }
vec3 world(vec2 u) { vec4 h = uInv * vec4(u * 2. - 1., textureLod(uZ, u, 0.).r * 2. - 1., 1.); return h.xyz / h.w; }
float self(vec3 p) { vec3 q = p - uMid; float y = dot(q, uUp); return smoothstep(1.35, 1.1, length(q - uUp * y)) * smoothstep(-.892, -.872, y); } // the rider moves with the camera and stays sharp
void main() { vec2 u = vQ * .5 + .5; vec2 p1 = 1. / vec2(textureSize(uT, 0)); vec3 c = texture(uT, u).rgb; float r2 = dot(vQ, vQ);
    if (uHigh > .5) {
        vec3 P = world(u), Q = P; for (int i = 0; i < uNBox; i++) { vec3 q = P - uBox[i * 4].xyz; vec3 l = vec3(dot(q, uBox[i * 4 + 1].xyz), q.y, dot(q, uBox[i * 4 + 2].xyz)); if (abs(l.x) < uBox[i * 4 + 1].w && abs(l.z) < uBox[i * 4 + 2].w && l.y > .06 && l.y < 2.6) Q = P - uBox[i * 4 + 3].xyz; }
        float me = self(P); vec4 h = uPrev * vec4(Q, 1.); vec2 v = (u - (h.xy / h.w * .5 + .5)) * uBlur * (1. - me); float l = length(v); if (l > .016) v *= .016 / l; vec4 s = vec4(c, 1.); if (l > .0006) { float j = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))) - .5; for (int i = 0; i < 6; i++) { vec2 q = u + v * ((float(i) + .5 + j) / 6. - .5); vec2 rq = (q - uRid.xy) / uRid.zw; float k = dot(rq, rq) < 1. ? 1. - self(world(q)) : 1.; s += vec4(textureLod(uT, q, 0.).rgb, 1.) * k; } } else s.rgb = c + max(vec3(-.25 * c), min(.25 * c, (c * 4. - texture(uT, u + vec2(p1.x, 0)).rgb - texture(uT, u - vec2(p1.x, 0)).rgb - texture(uT, u + vec2(0, p1.y)).rgb - texture(uT, u - vec2(0, p1.y)).rgb) * .22)); c = s.rgb / s.a;
        vec4 f = texture(uFx, u); float ao = mix(f.a, 1., clamp(dot(c, vec3(.33)) * .30, 0., .55)); c = c * mix(vec3(ao), vec3(1), c / (c + .8) * .25) + f.rgb;
    } else if (uFast > .01) { vec2 d = (u - vec2(.5, .52)) * uFast * .014 * smoothstep(.45, 1.8, r2); for (int i = 1; i < 5; i++) c += texture(uT, u - d * float(i)).rgb; c *= .2; } // simple speed blur
    c += texture(uB, u).rgb * .42; c = aces(c * uExp * 1.62); c = pow(c, vec3(1. / 2.2)); float l = dot(c, vec3(.3, .59, .11)), gr = max(c.g - max(c.r, c.b), 0.); c = mix(c, vec3(l) * vec3(1.06, 1., .80), gr * 1.6); c = mix(vec3(l), c, .97); c = mix(c, c * c * (3. - 2. * c), .36); // film colours: calmer greens, cool shade, warm light
    c = mix(c, c * vec3(.90, .98, 1.10), (1. - smoothstep(0., .45, l)) * .55); c = mix(c, c * vec3(1.05, 1., .92), smoothstep(.35, .9, l) * .8); c *= 1. - .13 * r2 * r2 * .5; c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233)) + uTime) * 43758.5453) - .5) * .014; oC = vec4(c, 1); }
)";
struct Prog { GLuint id = 0; std::map<std::string, GLint> loc; GLint operator[](const char* n) { auto i = loc.find(n); if (i != loc.end()) return i->second; return loc[n] = glGetUniformLocation(id, n); } void use() { glUseProgram(id); } };
static Prog program(const char* defs, const char* vs, const char* fs) {
    Prog p; p.id = glCreateProgram(); const char* src[2] = { vs, fs }; for (int k = 0; k < 2; k++) { GLuint s = glCreateShader(k ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER); std::string t = std::string(GLSL_HEAD) + defs + src[k]; const char* c = t.c_str(); glShaderSource(s, 1, &c, 0); glCompileShader(s); GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok); if (!ok) { char b[1500]; glGetShaderInfoLog(s, 1500, 0, b); TraceLog(LOG_ERROR, "GAME: shader %s: %s", defs, b); } glAttachShader(p.id, s); }
    glLinkProgram(p.id); GLint ok; glGetProgramiv(p.id, GL_LINK_STATUS, &ok); if (!ok) { char b[1500]; glGetProgramInfoLog(p.id, 1500, 0, b); TraceLog(LOG_ERROR, "GAME: link %s: %s", defs, b); }
    glUseProgram(p.id); const char* names[] = { "uAlb", "uNrm", "uSpec", "uStat", "uDyn", "uGA", "uGN", "uHgt", "uSky", "uT", "uB", "uMet" }; const int unit[] = { 0, 1, 2, 3, 4, 5, 6, 7, 0, 0, 1, 8 }; for (int i = 0; i < 12; i++) if (p[names[i]] >= 0) glUniform1i(p[names[i]], unit[i]); return p;
}

// ---------- pictures and models ----------
static std::string DATA; static float maxAniso = PHONE_GFX ? 4 : 8;
static std::map<std::string, Image> readAhead; // pictures already read by several threads at once
static void readPictures(const std::vector<std::string>& f) { std::vector<Image> im(f.size()); std::atomic<int> nx{ 0 }; std::vector<std::thread> th; int n = std::max(2, std::min(12, (int)std::thread::hardware_concurrency())); for (int k = 0; k < n; k++) th.emplace_back([&] { for (int i; (i = nx++) < (int)f.size();) { im[i] = LoadImage((DATA + f[i]).c_str()); if (im[i].data) ImageFormat(&im[i], PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); } }); for (auto& t : th) t.join(); for (size_t i = 0; i < f.size(); i++) if (im[i].data) readAhead[f[i]] = im[i]; }
static Image takePicture(const std::string& f) { auto it = readAhead.find(f); if (it == readAhead.end()) return LoadImage((DATA + f).c_str()); Image i = it->second; readAhead.erase(it); return i; }
static GLuint picture(const std::string& f, bool colour, bool clampIt = false) {
    static std::map<std::string, GLuint> cache; auto it = cache.find(f); if (it != cache.end()) return it->second;
    Image i = takePicture(f); if (!i.data) { TraceLog(LOG_WARNING, "GAME: missing picture %s", f.c_str()); i = GenImageColor(2, 2, colour ? MAGENTA : Color{ 128, 128, 180, 255 }); }
    ImageFormat(&i, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, colour ? GL_SRGB8_ALPHA8 : GL_RGBA8, i.width, i.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, i.data); glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameterf(GL_TEXTURE_2D, 0x84FE, maxAniso);
    if (clampIt) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); } UnloadImage(i); return cache[f] = t;
}
static GLuint pictures(std::vector<std::string> f, bool colour, int size) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_ARRAY, t); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, colour ? GL_SRGB8_ALPHA8 : GL_RGBA8, size, size, (int)f.size(), 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    for (size_t k = 0; k < f.size(); k++) { Image i = takePicture(f[k]); if (!i.data) { TraceLog(LOG_WARNING, "GAME: missing picture %s", f[k].c_str()); i = GenImageColor(size, size, MAGENTA); } ImageFormat(&i, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); if (i.width != size) ImageResize(&i, size, size); glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, (int)k, size, size, 1, GL_RGBA, GL_UNSIGNED_BYTE, i.data); UnloadImage(i); }
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, 4); return t;
}
static GLuint hdrPicture(const char* f, int w, int h) { std::vector<unsigned> b(w * h); FILE* q = fopen((DATA + f).c_str(), "rb"); if (!q || fread(b.data(), 4, b.size(), q) != b.size()) TraceLog(LOG_WARNING, "GAME: missing %s", f); if (q) fclose(q); GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB9_E5, w, h, 0, GL_RGB, GL_UNSIGNED_INT_5_9_9_9_REV, b.data()); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); return t; }
struct Mat { GLuint alb = 0, nrm = 0, met = 0; float metal = 0, rough = 1, coat = 0; int car = 0; bool leaf = false, skin = false, cloth = false, wheel = false, inside = false; Color tint = WHITE; };
struct Sub { GLuint vao = 0; int n = 0; Mat m; std::string name; };
struct Model3 { std::vector<Sub> s; V3 lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f }; };
static GLuint vaoOf(const void* v, size_t vb, int stride, const std::vector<unsigned>& ix, int kind) { // kind 0: point, normal, uv  1: with bones  2: with 4 weights as bytes
    GLuint a, b[2]; glGenVertexArrays(1, &a); glBindVertexArray(a); glGenBuffers(2, b); glBindBuffer(GL_ARRAY_BUFFER, b[0]); glBufferData(GL_ARRAY_BUFFER, vb, v, GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b[1]); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 4, ix.data(), GL_STATIC_DRAW);
    const int sz[3] = { 3, 3, 2 }; size_t o = 0; for (int i = 0; i < 3; i++) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, sz[i], GL_FLOAT, GL_FALSE, stride, (void*)o); o += sz[i] * 4; }
    if (kind == 1) { glEnableVertexAttribArray(3); glVertexAttribIPointer(3, 4, GL_UNSIGNED_BYTE, stride, (void*)o); o += 4; } if (kind) { glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, (void*)o); } glBindVertexArray(0); return a;
}
static Mat material(const std::string& n) {
    Mat m; if (n.size() > 1 && n[0] == 'c' && (n == "cp" || n == "cg" || n == "ch" || n[2] == '_')) { char k = n[1]; m.car = k == 'p' ? 4 : k == 'g' ? 5 : k == 'h' ? 7 : k == 'l' ? 6 : 3; m.wheel = k == 'w'; m.inside = k == 'i'; if (k == 'p' || k == 'g' || k == 'h') return m; std::string t = n.substr(3); m.alb = picture(t + (k == 'l' ? ".png" : ".jpg"), true); m.nrm = picture(t + "_n.jpg", false); m.met = picture(t + "_m.jpg", false); return m; } // parts of the detailed cars
    bool leaf = n.find("_hair") != std::string::npos || n == "firbranch" || n == "fern" || n == "leaf" || n == "grass" || n == "firfar"; m.leaf = leaf; m.alb = picture(n + (leaf ? ".png" : ".jpg"), true, leaf); m.nrm = leaf && (n == "grass" || n == "firfar") ? 0 : picture(n + "_n.jpg", false, leaf);
    auto has = [&](const char* t) { return n.find(t) != std::string::npos; }; if (n == "metal") m.metal = 1; if (n == "helmet") m.coat = .7f; if (has("_glass")) m.car = 1; if (has("_lamp")) m.car = 2; if (has("_wheel")) m.wheel = true; if (n == "deckwood") m.coat = .5f; if (n.size() > 3 && n[0] == 'p' && has("_skin")) m.tint = Color{ 214, 200, 192, 255 }; if (n == "skin" || has("_skin")) m.skin = true; if (n == "suit" || has("_suit")) m.cloth = true; if (n == "leaf") m.tint = Color{ 178, 138, 104, 255 }; if (n == "skin") m.tint = Color{ 212, 196, 188, 255 }; if (n == "shoe") m.tint = Color{ 205, 205, 208, 255 }; if (n == "helmet") m.tint = Color{ 225, 225, 225, 255 }; if (n == "mountainside") m.tint = Color{ 218, 216, 218, 255 }; return m;
}
static Model3 loadModel(const std::string& f) {
    Model3 m; FILE* q = fopen((DATA + f).c_str(), "rb"); char id[4]; unsigned h[2]; if (!q || fread(id, 1, 4, q) != 4 || memcmp(id, "LBM1", 4) || fread(h, 4, 2, q) != 2) { TraceLog(LOG_WARNING, "GAME: missing model %s", f.c_str()); if (q) fclose(q); return m; }
    for (unsigned k = 0; k < h[0]; k++) { char nm[33] = {}; unsigned c[2]; if (fread(nm, 1, 32, q) != 32 || fread(c, 4, 2, q) != 2) break; bool skin = h[1]; std::vector<float> v(c[0] * 8); std::vector<unsigned char> w(skin ? c[0] * 8 : 0); std::vector<unsigned> ix(c[1]); size_t r = fread(v.data(), 4, v.size(), q); if (skin) r += fread(w.data(), 1, w.size(), q); r += fread(ix.data(), 4, ix.size(), q); if (r != v.size() + w.size() + ix.size()) TraceLog(LOG_WARNING, "GAME: broken model %s", f.c_str());
        for (unsigned i = 0; i < c[0]; i++) { V3 p{ v[i * 8], v[i * 8 + 1], v[i * 8 + 2] }; m.lo = Vector3Min(m.lo, p); m.hi = Vector3Max(m.hi, p); } Sub s; s.n = c[1]; s.name = nm; s.m = material(nm);
        if (skin) { std::vector<unsigned char> b(c[0] * 40); for (unsigned i = 0; i < c[0]; i++) { memcpy(&b[i * 40], &v[i * 8], 32); memcpy(&b[i * 40 + 32], &w[i * 4], 4); memcpy(&b[i * 40 + 36], &w[c[0] * 4 + i * 4], 4); } s.vao = vaoOf(b.data(), b.size(), 40, ix, 1); } else s.vao = vaoOf(v.data(), v.size() * 4, 32, ix, 0); m.s.push_back(s); }
    fclose(q); return m;
}

// ---------- the frame ----------
struct Frame { V3 cam, sun, sunC; Matrix vp, inv; float rot = 0, time = 0, gust = 0, flap = 0; V3 sh[9]; int layA = 0, layB = 1; Matrix statM[2], dynM[4]; int nDyn = 1; Vector4 occ[4], occD[4]; GLuint spec = 0, sky = 0, stat = 0, dyn = 0, ga = 0, gn = 0; Vector4 pl[6]; };
static Frame fr;
static inline void um(GLint l, const Matrix& m) { glUniformMatrix4fv(l, 1, GL_FALSE, MatrixToFloatV(m).v); }
static void planes(const Matrix& m, Vector4* p) { float r[4][4] = { { m.m0, m.m4, m.m8, m.m12 }, { m.m1, m.m5, m.m9, m.m13 }, { m.m2, m.m6, m.m10, m.m14 }, { m.m3, m.m7, m.m11, m.m15 } }; for (int i = 0; i < 6; i++) { int a = i / 2; float s = i & 1 ? -1 : 1; Vector4 q{ r[3][0] + s * r[a][0], r[3][1] + s * r[a][1], r[3][2] + s * r[a][2], r[3][3] + s * r[a][3] }; float l = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z); p[i] = { q.x * l, q.y * l, q.z * l, q.w * l }; } }
static bool seen(const Vector4* p, V3 c, float r) { for (int i = 0; i < 6; i++) if (p[i].x * c.x + p[i].y * c.y + p[i].z * c.z + p[i].w < -r) return false; return true; }
static void tex(int u, GLenum t, GLuint id) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(t, id); }
static void begin(Prog& p, const Matrix& vp) { // everything that stays the same during one pass
    p.use(); um(p["uVP"], vp); glUniform3fv(p["uCam"], 1, &fr.cam.x); glUniform1f(p["uTime"], fr.time); glUniform1f(p["uGust"], fr.gust); glUniform3fv(p["uSun"], 1, &fr.sun.x); glUniform3fv(p["uSunC"], 1, &fr.sunC.x); glUniform3fv(p["uSH"], 9, &fr.sh[0].x); glUniform1f(p["uRot"], fr.rot); glUniform2f(p["uLay"], (float)fr.layA, (float)fr.layB);
    float a[64]; for (int i = 0; i < 2; i++) memcpy(a + i * 16, MatrixToFloatV(fr.statM[i]).v, 64); glUniformMatrix4fv(p["uStatM"], 2, GL_FALSE, a); for (int i = 0; i < 4; i++) memcpy(a + i * 16, MatrixToFloatV(fr.dynM[i]).v, 64); glUniform1f(p["uNDyn"], (float)fr.nDyn); glUniformMatrix4fv(p["uDynM"], 4, GL_FALSE, a);
    glUniform4fv(p["uOcc"], 4, &fr.occ[0].x); glUniform4fv(p["uOccD"], 4, &fr.occD[0].x); glUniform1f(p["uMetal"], 0); glUniform1f(p["uRough"], 1); glUniform1f(p["uCoat"], 0); glUniform4f(p["uTintC"], 1, 1, 1, 1); glUniform2f(p["uFade"], 0, 0); um(p["uM"], MatrixIdentity());
}
static GLuint flatN = 0;
static void setMat(Prog& p, const Mat& m) { tex(0, GL_TEXTURE_2D, m.alb); tex(1, GL_TEXTURE_2D, m.nrm ? m.nrm : flatN); if (m.car > 2) tex(8, GL_TEXTURE_2D, m.met); glUniform1f(p["uMetal"], m.metal); glUniform1f(p["uRough"], m.rough); glUniform1f(p["uCoat"], m.coat); glUniform1f(p["uSkin"], m.skin); glUniform1f(p["uCloth"], m.cloth ? std::max(fr.flap, .002f) : 0); auto l = [](unsigned char c) { return powf(c / 255.f, 2.2f); }; glUniform4f(p["uTintC"], l(m.tint.r), l(m.tint.g), l(m.tint.b), 1); }
static Matrix lightView(V3 c, float r, float back, float front) { V3 e = c + fr.sun * back; return MatrixMultiply(MatrixLookAt(e, c, { 0, 1, 0 }), MatrixOrtho(-r, r, -r, r, .1, back + front)); }
static GLuint depthArray(int size, int n) { GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_ARRAY, t); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, size, size, n, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, 0); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL); return t; }
static GLuint shadowFbo = 0;
static void shadowBegin(GLuint t, int layer, int size) { if (!shadowFbo) glGenFramebuffers(1, &shadowFbo); glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo); glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, t, 0, layer); { GLenum none = GL_NONE; glDrawBuffers(1, &none); } glReadBuffer(GL_NONE); glViewport(0, 0, size, size); glDepthMask(GL_TRUE); glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.5f, 2.f); glDisable(GL_CULL_FACE); }
static GLenum hdrFmt = GL_R11F_G11F_B10F; // colours brighter than white; chosen again on phones that cannot draw into it
struct Screen { int w = 0, h = 0, aa = PHONE_GFX ? 2 : 4; GLuint ms = 0, rc = 0, rd = 0, fb = 0, col = 0, dt = 0, bf[4] = {}, bt[4] = {}; int bw[4], bh[4]; } scr;
static GLuint colourTex(int w, int h) { GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, hdrFmt, w, h, 0, hdrFmt == GL_R11F_G11F_B10F ? GL_RGB : GL_RGBA, hdrFmt == GL_RGBA8 ? GL_UNSIGNED_BYTE : hdrFmt == GL_RGBA16F ? GL_HALF_FLOAT : GL_FLOAT, 0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); return t; }
static void pickFormat() { // some phones cannot use every kind of picture as a target: take the first that works
    for (GLenum f : { (GLenum)GL_R11F_G11F_B10F, (GLenum)GL_RGBA16F, (GLenum)GL_RGBA8 }) { hdrFmt = f; while (glGetError() != GL_NO_ERROR) {} GLuint fb[2], rb, t = colourTex(16, 16); glGenFramebuffers(2, fb); glBindFramebuffer(GL_FRAMEBUFFER, fb[0]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; glGenRenderbuffers(1, &rb); glBindRenderbuffer(GL_RENDERBUFFER, rb); glRenderbufferStorageMultisample(GL_RENDERBUFFER, scr.aa, f, 16, 16); glBindFramebuffer(GL_FRAMEBUFFER, fb[1]); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb); ok = ok && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && glGetError() == GL_NO_ERROR; glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(2, fb); glDeleteRenderbuffers(1, &rb); glDeleteTextures(1, &t); if (ok) break; }
    TraceLog(LOG_WARNING, "GAME: picture format %x", hdrFmt);
}
static void screenSize(int w, int h) {
    if (scr.w == w && scr.h == h) return; if (scr.w) { glDeleteFramebuffers(1, &scr.ms); glDeleteFramebuffers(1, &scr.fb); glDeleteFramebuffers(4, scr.bf); glDeleteTextures(1, &scr.col); glDeleteTextures(1, &scr.dt); glDeleteTextures(4, scr.bt); glDeleteRenderbuffers(1, &scr.rc); glDeleteRenderbuffers(1, &scr.rd); } scr.w = w; scr.h = h;
    glGenFramebuffers(1, &scr.ms); glGenRenderbuffers(1, &scr.rc); glGenRenderbuffers(1, &scr.rd); glBindRenderbuffer(GL_RENDERBUFFER, scr.rc); glRenderbufferStorageMultisample(GL_RENDERBUFFER, scr.aa, hdrFmt, w, h); glBindRenderbuffer(GL_RENDERBUFFER, scr.rd); glRenderbufferStorageMultisample(GL_RENDERBUFFER, scr.aa, GL_DEPTH_COMPONENT24, w, h); glBindFramebuffer(GL_FRAMEBUFFER, scr.ms); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, scr.rc); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, scr.rd); if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) TraceLog(LOG_ERROR, "GAME: frame buffer problem");
    auto one = [](GLuint& f, GLuint t) { glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); }; scr.col = colourTex(w, h); one(scr.fb, scr.col); glGenTextures(1, &scr.dt); glBindTexture(GL_TEXTURE_2D, scr.dt); glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, 0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, scr.dt, 0); for (int i = 0; i < 4; i++) { scr.bw[i] = std::max(1, w >> (i + 1)); scr.bh[i] = std::max(1, h >> (i + 1)); scr.bt[i] = colourTex(scr.bw[i], scr.bh[i]); one(scr.bf[i], scr.bt[i]); }
}
static GLuint emptyVao = 0; static Prog pSky, pDown, pUp, pPost;
static void full() { glBindVertexArray(emptyVao); glDrawArrays(GL_TRIANGLES, 0, 3); }
#include "fx.h"
static Vector4 mul4(const Matrix& m, V3 p) { return { m.m0 * p.x + m.m4 * p.y + m.m8 * p.z + m.m12, m.m1 * p.x + m.m5 * p.y + m.m9 * p.z + m.m13, m.m2 * p.x + m.m6 * p.y + m.m10 * p.z + m.m14, m.m3 * p.x + m.m7 * p.y + m.m11 * p.z + m.m15 }; }
static void drawSky() { glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); pSky.use(); um(pSky["uInv"], fr.inv); glUniform3fv(pSky["uCam"], 1, &fr.cam.x); glUniform3fv(pSky["uSun"], 1, &fr.sun.x); glUniform3fv(pSky["uSunC"], 1, &fr.sunC.x); glUniform1f(pSky["uRot"], fr.rot); tex(0, GL_TEXTURE_2D, fr.sky); full(); glDepthMask(GL_TRUE); }
static void finish(int W, int H, float exposure, float fast, float projY) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, scr.ms); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, scr.fb); glBlitFramebuffer(0, 0, scr.w, scr.h, 0, 0, scr.w, scr.h, GL_COLOR_BUFFER_BIT | (highQ ? GL_DEPTH_BUFFER_BIT : 0), GL_NEAREST);
#if ON_PHONE
    { const GLenum gone[2] = { GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT }; glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, gone); } // saves phone memory traffic
#endif
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDepthMask(GL_FALSE);
    pDown.use(); for (int i = 0; i < 4; i++) { glBindFramebuffer(GL_FRAMEBUFFER, scr.bf[i]); glViewport(0, 0, scr.bw[i], scr.bh[i]); glUniform1f(pDown["uCut"], i ? 0 : 1.6f); tex(0, GL_TEXTURE_2D, i ? scr.bt[i - 1] : scr.col); full(); }
    pUp.use(); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); for (int i = 2; i >= 0; i--) { glBindFramebuffer(GL_FRAMEBUFFER, scr.bf[i]); glViewport(0, 0, scr.bw[i], scr.bh[i]); tex(0, GL_TEXTURE_2D, scr.bt[i + 1]); full(); } glDisable(GL_BLEND);
    if (highQ) fxPass(projY); glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, W, H); pPost.use(); glUniform1f(pPost["uHigh"], highQ); glUniform1i(pPost["uZ"], 2); glUniform1i(pPost["uFx"], 5); tex(2, GL_TEXTURE_2D, scr.dt); tex(5, GL_TEXTURE_2D, fxT[0]); um(pPost["uInv"], fr.inv); um(pPost["uPrev"], prevVP); glUniform3fv(pPost["uMid"], 1, &blurMid.x); glUniform3fv(pPost["uUp"], 1, &blurUp.x); glUniform1f(pPost["uBlur"], blurK); { Vector4 h = mul4(fr.vp, blurMid); float w = std::max(.3f, h.w), ry = 1.5f * projY / w * .5f; glUniform4f(pPost["uRid"], h.x / w * .5f + .5f, h.y / w * .5f + .5f, ry * H / W * 1.1f, ry); } glUniform4fv(pPost["uBox"], 12, &blurBox[0][0].x); glUniform1i(pPost["uNBox"], nBox); glUniform3fv(pPost["uCam"], 1, &fr.cam.x); glUniform1f(pPost["uExp"], exposure); glUniform1f(pPost["uTime"], fmodf(fr.time, 10)); glUniform1f(pPost["uFast"], fast); tex(1, GL_TEXTURE_2D, scr.bt[0]); tex(0, GL_TEXTURE_2D, scr.col); full();
    glBindVertexArray(0); glUseProgram(0); for (int i = 8; i >= 0; i--) { tex(i, GL_TEXTURE_2D, 0); tex(i, GL_TEXTURE_2D_ARRAY, 0); } glActiveTexture(GL_TEXTURE0); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_TRUE); glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}
