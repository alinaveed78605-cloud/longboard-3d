// Small life: birds over the valley and dust from the wheels
#pragma once
struct Bird { float a, r, h, sp, ph, w; }; static std::vector<Bird> birds; static GLuint birdVao = 0;
static void drawBirds(const Matrix& vp, float s) { // each bird: a body and two wings that beat, then glide
    if (birds.empty()) { for (int i = 0; i < 9; i++) birds.push_back({ rnd(0, .5f) + (i / 5) * 2.4f, rnd(24, 34), rnd(-2, 4) + (i / 5) * 7, rnd(.24f, .28f), rnd(0, 6), rnd(.42f, .58f) });
        std::vector<float> v; std::vector<unsigned> ix; auto tri = [&](V3 a, V3 b, V3 c) { V3 n = norm3(cross3(b - a, c - a)); if (n.y < 0) n = n * -1; for (V3 q : { a, b, c }) { ix.push_back((unsigned)v.size() / 8); v.insert(v.end(), { q.x, q.y, q.z, n.x, n.y, n.z, .5f, .5f }); } };
        tri({ 0, .02f, -.42f }, { .07f, 0, 0 }, { -.07f, 0, 0 }); tri({ .07f, 0, 0 }, { 0, .01f, .34f }, { -.07f, 0, 0 }); tri({ 0, .01f, .2f }, { .10f, 0, .46f }, { -.10f, 0, .46f }); tri({ .03f, 0, -.17f }, { .45f, .05f, -.22f }, { .03f, 0, .12f }); tri({ .45f, .05f, -.22f }, { .45f, .04f, .06f }, { .03f, 0, .12f }); tri({ .45f, .05f, -.22f }, { 1.f, .02f, .06f }, { .45f, .04f, .06f }); birdVao = vaoOf(v.data(), v.size() * 4, 32, ix, 0); }
    static Mat m = material("glove"); begin(pObj, vp); setMat(pObj, m); glUniform4f(pObj["uTintC"], .9f, .8f, .7f, 1); glBindVertexArray(birdVao); RoadPt r = road(s + 60, -42); V3 mid{ r.p.x, r.y + 13, r.p.z };
    for (auto& b : birds) { float a = b.a + fr.time * b.sp, gl = sstep(-.2f, .5f, sinf(fr.time * .5f + b.ph)), f = sinf(fr.time * 9 + b.ph) * .55f * gl + .12f; V3 p = mid + V3{ cosf(a) * b.r, b.h + sinf(fr.time * .4f + b.ph) * 1.5f, sinf(a) * b.r }; Matrix B = MatrixMultiply(MatrixMultiply(MatrixRotateZ(.35f), MatrixRotateY(-a + PI)), MatrixTranslate(p.x, p.y, p.z)); if (!seen(fr.pl, p, 2)) continue;
        um(pObj["uM"], MatrixMultiply(MatrixScale(b.w, b.w, b.w), B)); glDrawElements(GL_TRIANGLES, 9, GL_UNSIGNED_INT, 0); for (int k = 0; k < 2; k++) { um(pObj["uM"], MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(k ? -b.w : b.w, b.w, b.w), MatrixRotateZ(k ? -f : f)), MatrixIdentity()), B)); glDrawElements(GL_TRIANGLES, 9, GL_UNSIGNED_INT, (void*)36); } }
}
struct Puff { V3 p, v; float life, len, size, seed, k; }; static std::vector<Puff> puffs; static float puffDebt = 0; static GLuint puffVao = 0, puffBuf = 0; static Prog pPuff;
static const char* PUFF_VS = R"(
layout(location=0) in vec3 aP; layout(location=1) in vec4 aQ; uniform mat4 uVP; out vec4 vQ; void main() { vQ = aQ; gl_Position = uVP * vec4(aP, 1); }
)";
static const char* PUFF_FS = R"(
in vec4 vQ; out vec4 oC; uniform vec3 uSunC, uAmb; float h2(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); } float ns(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(h2(i), h2(i + vec2(1, 0)), f.x), mix(h2(i + vec2(0, 1)), h2(i + vec2(1, 1)), f.x), f.y); }
void main() { float r = length(vQ.xy), n = ns(vQ.xy * 2.2 + vQ.w) * .6 + ns(vQ.xy * 5. + vQ.w * 3.) * .4, a = smoothstep(1., .1, r + (n - .5) * .9) * vQ.z; if (a < .004) discard; oC = vec4(vec3(.36, .30, .23) * (uAmb + uSunC * .16 * (.7 + .6 * n)), a); }
)";
static void stepPuffs(float dt, float s, float d, float v, bool riding, bool brake) {
    float off = sstep(RW - .55f, RW - .1f, fabsf(d)), k = riding ? std::max(off, brake ? .45f : .05f) * sstep(3, 11, v) : 0; puffDebt += dt * 46 * k; RoadPt r = road(s, d);
    while (puffDebt > 1) { puffDebt -= 1; if (puffs.size() > 160) break; V3 p = r.p + r.f * rnd(-.5f, -.2f) + r.r * rnd(-.14f, .14f) + V3{ 0, .04f, 0 }; puffs.push_back({ p, r.f * (v * rnd(.10f, .35f)) + r.r * rnd(-.5f, .5f) + V3{ 0, rnd(.15f, .7f), 0 }, 0, rnd(.6f, 1.3f), rnd(.07f, .16f), rnd(0, 90), .16f + .30f * off }); }
    for (size_t i = 0; i < puffs.size(); i++) { Puff& p = puffs[i]; p.life += dt; if (p.life > p.len) { puffs[i] = puffs.back(); puffs.pop_back(); i--; continue; } p.v = p.v * std::max(0.f, 1 - 2.2f * dt) + (r.f * -1.6f + r.r * wind.side) * (wind.k * 2 * dt); p.p = p.p + p.v * dt; p.size += dt * .55f; }
}
static void burstPuffs(V3 p, int n) { for (int i = 0; i < n; i++) puffs.push_back({ p + V3{ rnd(-.3f, .3f), rnd(0, .15f), rnd(-.3f, .3f) }, { rnd(-1.6f, 1.6f), rnd(.2f, 1.2f), rnd(-1.6f, 1.6f) }, 0, rnd(.7f, 1.6f), rnd(.12f, .25f), rnd(0, 90), .30f }); }
static void drawPuffs(const Matrix& vp) {
    if (puffs.empty()) return; if (!puffVao) { pPuff = program("", PUFF_VS, PUFF_FS); glGenVertexArrays(1, &puffVao); glGenBuffers(1, &puffBuf); glBindVertexArray(puffVao); glBindBuffer(GL_ARRAY_BUFFER, puffBuf); glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 28, (void*)0); glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 28, (void*)12); }
    static std::vector<float> v; v.clear(); for (auto& p : puffs) { V3 z = norm3(fr.cam - p.p), x = norm3(cross3({ 0, 1, 0 }, z)), y = cross3(z, x); float t = p.life / p.len, a = p.k * sstep(0, .12f, t) * (1 - t) * (1 - t); static const float Q[6][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, -1 }, { 1, 1 }, { -1, 1 } }; for (auto& q : Q) { V3 w = p.p + (x * q[0] + y * q[1]) * p.size; v.insert(v.end(), { w.x, w.y, w.z, q[0], q[1], a, p.seed }); } }
    pPuff.use(); um(pPuff["uVP"], vp); glUniform3fv(pPuff["uSunC"], 1, &fr.sunC.x); V3 am = fr.sh[0] * .28f; glUniform3fv(pPuff["uAmb"], 1, &am.x); glBindVertexArray(puffVao); glBindBuffer(GL_ARRAY_BUFFER, puffBuf); glBufferData(GL_ARRAY_BUFFER, v.size() * 4, v.data(), GL_STREAM_DRAW); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); glDrawArrays(GL_TRIANGLES, 0, (int)v.size() / 7); glDepthMask(GL_TRUE); glDisable(GL_BLEND); glBindVertexArray(0);
}
