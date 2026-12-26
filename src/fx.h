// Effects made from the finished picture and its depth: soft shade in corners, sunbeams and mist, motion blur
#pragma once
static bool highQ = !PHONE_GFX; static Matrix prevVP; static Vector4 blurBox[3][4]; static int nBox = 0; static V3 blurMid, blurUp{ 0, 1, 0 }; static float blurK = 0, roadY = 0; static Prog pFx, pFxBlur;
static const char* FX_FS = R"(
in vec2 vQ; out vec4 oC; uniform sampler2D uZ; uniform sampler2DArrayShadow uStat; uniform mat4 uInv, uStatM[2]; uniform vec2 uLay, uPx; uniform vec3 uCam, uSun, uSunC; uniform float uTime, uProj, uRoadY;
vec3 at(vec2 u) { u = (floor(u / uPx) + .5) * uPx; vec4 h = uInv * vec4(u * 2. - 1., textureLod(uZ, u, 0.).r * 2. - 1., 1.); return h.xyz / h.w; }
float h2(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float ns(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(h2(i), h2(i + vec2(1, 0)), f.x), mix(h2(i + vec2(0, 1)), h2(i + vec2(1, 1)), f.x), f.y); }
float lit(vec3 q) { for (int i = 0; i < 2; i++) { vec3 c = (uStatM[i] * vec4(q, 1)).xyz * .5 + .5; if (all(greaterThan(c, vec3(.004))) && all(lessThan(c, vec3(.996)))) return texture(uStat, vec4(c.xy, uLay[i], c.z - .0006)); } return 1.; }
void main() {
    vec2 u = vQ * .5 + .5; vec3 P = at(u), V = P - uCam; float d = length(V), ao = 1., rnd = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))); V /= d;
    if (d < 130.) {
        vec3 a = at(u + vec2(uPx.x, 0)) - P, b = P - at(u - vec2(uPx.x, 0)), c = at(u + vec2(0, uPx.y)) - P, e = P - at(u - vec2(0, uPx.y)); vec3 dx = dot(a, a) < dot(b, b) ? a : b, dy = dot(c, c) < dot(e, e) ? c : e, N = normalize(cross(dx, dy)); if (dot(N, V) > 0.) N = -N;
        float R = mix(.55, 2.2, smoothstep(6., 60., d)), px = min(R * uProj / d, .22), s = 0.; for (int i = 0; i < 9; i++) { float k = (float(i) + rnd) / 9., an = (float(i) * 2.399963 + rnd * 6.2831853); vec2 o = vec2(cos(an), sin(an)) * px * (k * k * .92 + .03); o.y *= uPx.y / uPx.x; vec3 v = at(u + o) - P; float l = dot(v, v); s += max(dot(v, N) - .006 * d * .35 - .008, 0.) / (l + .02 * R) * smoothstep(R * R * 1.6, R * R * .2, l); }
        ao = clamp(1. - s * 2. * R / 9. * 1.15, .12, 1.); ao = mix(ao, 1., smoothstep(80., 130., d));
    }
    float far = min(d, 150.), g = .72, mu = dot(V, uSun), ph = (1. - g * g) / pow(1. + g * g - 2. * g * mu, 1.5) * .0796 + .012, sum = 0., last = 0.; const int M = 10; for (int i = 0; i < M; i++) { float k = (float(i) + rnd) / float(M), t = far * k * k, w = far * 2. * k / float(M); vec3 q = uCam + V * t; float mist = exp(-max(q.y - uRoadY + 3., 0.) * .10) * (.55 + .9 * ns(q.xz * .05 + uTime * vec2(.10, .04))); sum += lit(q) * w * mist; }
    vec3 beam = uSunC * ph * sum * .0013; if (d > 150.) { float low = smoothstep(uRoadY + 5., uRoadY - 60., P.y); beam += uSunC * vec3(.9, 1., 1.15) * .0015 * low * (1. - exp(-(d - 150.) * .004)); } oC = vec4(beam, ao);
}
)";
static const char* FXB_FS = R"(
in vec2 vQ; out vec4 oC; uniform sampler2D uT, uZ; uniform vec2 uDir; float lin(vec2 u) { return .12 / max(1. - textureLod(uZ, u, 0.).r, 1e-6); }
void main() { vec2 u = vQ * .5 + .5; float z = lin(u), W = 0.; vec4 s = vec4(0); for (int i = -3; i < 4; i++) { vec2 q = u + uDir * float(i); float w = exp(-float(i * i) * .13) / (1. + 30. * abs(lin(q) - z) / z); s += textureLod(uT, q, 0.) * w; W += w; } oC = s / W; }
)";
static GLuint fxT[2] = {}, fxF[2] = {}; static int fxW = 0, fxH = 0;
static void fxSize(int w, int h) { w = std::max(1, w / 2); h = std::max(1, h / 2); if (fxW == w && fxH == h) return; if (fxW) { glDeleteTextures(2, fxT); glDeleteFramebuffers(2, fxF); } fxW = w; fxH = h; for (int i = 0; i < 2; i++) { glGenTextures(1, &fxT[i]); glBindTexture(GL_TEXTURE_2D, fxT[i]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, 0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glGenFramebuffers(1, &fxF[i]); glBindFramebuffer(GL_FRAMEBUFFER, fxF[i]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fxT[i], 0); } }
static void fxPass(float projY) {
    fxSize(scr.w, scr.h); glViewport(0, 0, fxW, fxH); pFx.use(); glBindFramebuffer(GL_FRAMEBUFFER, fxF[0]); tex(2, GL_TEXTURE_2D, scr.dt); glUniform1i(pFx["uZ"], 2); tex(3, GL_TEXTURE_2D_ARRAY, fr.stat); glUniform1i(pFx["uStat"], 3); um(pFx["uInv"], fr.inv); float a[32]; for (int i = 0; i < 2; i++) memcpy(a + i * 16, MatrixToFloatV(fr.statM[i]).v, 64); glUniformMatrix4fv(pFx["uStatM"], 2, GL_FALSE, a); glUniform2f(pFx["uLay"], (float)fr.layA, (float)fr.layB); glUniform2f(pFx["uPx"], 1.f / scr.w, 1.f / scr.h); glUniform3fv(pFx["uCam"], 1, &fr.cam.x); glUniform3fv(pFx["uSun"], 1, &fr.sun.x); glUniform3fv(pFx["uSunC"], 1, &fr.sunC.x); glUniform1f(pFx["uTime"], fr.time); glUniform1f(pFx["uProj"], projY * .5f * scr.h / scr.w); glUniform1f(pFx["uRoadY"], roadY); full();
    pFxBlur.use(); glUniform1i(pFxBlur["uT"], 0); glUniform1i(pFxBlur["uZ"], 2); for (int i = 0; i < 2; i++) { glBindFramebuffer(GL_FRAMEBUFFER, fxF[1 - i]); tex(0, GL_TEXTURE_2D, fxT[i]); glUniform2f(pFxBlur["uDir"], i ? 0 : 1.f / fxW, i ? 1.f / fxH : 0); full(); }
}
