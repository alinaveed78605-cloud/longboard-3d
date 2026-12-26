// The rider: bones, body pose and inverse kinematics (feet stay on the board)
#pragma once
#include "gfx.h"
struct Bone { std::string name; int par; V3 a, b; }; static std::vector<Bone> bones; static std::map<std::string, int> bi;
static Model3 riderM, boardM, truckM, wheelM; static Vector4 boneM[156]; static float soleY = 0;
static void loadRider() {
    FILE* f = fopen((DATA + "rider.rig").c_str(), "rb"); int n = 0; if (f && fread(&n, 4, 1, f) == 1) for (int i = 0; i < n; i++) { char nm[25] = {}; Bone b; float v[6]; if (fread(nm, 1, 24, f) != 24 || fread(&b.par, 4, 1, f) != 1 || fread(v, 4, 6, f) != 6) break; b.name = nm; b.a = { v[0], v[1], v[2] }; b.b = { v[3], v[4], v[5] }; bi[nm] = i; bones.push_back(b); } if (f) fclose(f);
    riderM = loadModel("rider.lbm"); boardM = loadModel("board.lbm"); truckM = loadModel("truck.lbm"); wheelM = loadModel("wheel.lbm"); soleY = riderM.lo.y;
}
static Qt frameTurn(V3 d0, V3 p0, V3 d1, V3 p1) { auto B = [](V3 d, V3 p) { V3 y = norm3(d), x = norm3(cross3(p, y)), z = cross3(x, y); return basisq(x, y, z); }; return mulq(B(d1, p1), QuaternionInvert(B(d0, p0))); } // turns bone d0 (bending to p0) into d1 (bending to p1)
static std::vector<Qt> R; static std::vector<V3> P; // turn and place of every bone now
static void follow(int i) { const Bone& b = bones[i]; P[i] = P[b.par] + rotq(R[b.par], b.a - bones[b.par].a); }
static void limb(int a, int b, int e, V3 goal, V3 pole, V3 pole0) { // two bones reach a goal and bend toward the pole
    V3 a0 = bones[a].a, b0 = bones[b].a, e0 = bones[e].a; float l1 = Vector3Distance(a0, b0), l2 = Vector3Distance(b0, e0); V3 v = goal - P[a]; float d = Clamp(Vector3Length(v), .05f, (l1 + l2) * .998f); v = norm3(v); V3 q = norm3(pole - v * dot3(pole, v)); float ca = Clamp((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d), -1, 1), sa = sqrtf(1 - ca * ca); V3 k = P[a] + (v * ca + q * sa) * l1, g = P[a] + v * d; V3 v0 = norm3(e0 - a0); if (dot3(pole0, pole0) < .01f) pole0 = norm3((b0 - a0) - v0 * dot3(b0 - a0, v0));
    R[a] = frameTurn(b0 - a0, pole0, k - P[a], q); P[b] = k; R[b] = frameTurn(e0 - b0, pole0, g - k, q); P[e] = g;
}
static void fingers(float t) { for (int i = 0; i < (int)bones.size(); i++) { const Bone& b = bones[i]; if (b.par < 0) continue; if (b.name.find("_0") != std::string::npos && b.name.find("spine") == std::string::npos && b.name != "neck_01") { follow(i); bool L = b.name.back() == 'l'; int hand = bi[L ? "hand_l" : "hand_r"]; V3 fd = norm3(bones[i].b - bones[i].a), ax = norm3(cross3(fd, norm3(cross3(norm3(bones[bi[L ? "index_01_l" : "index_01_r"]].a - bones[bi[L ? "pinky_01_l" : "pinky_01_r"]].a), fd)))); if (!L) ax = ax * -1.f; bool th = b.name[0] == 't'; float cu = th ? .12f : .34f + .34f * t; R[i] = mulq(R[b.par == hand ? hand : b.par], axisq(ax, L ? -cu : cu)); } } }
static void bake(const Xf& to) { for (int i = 0; i < (int)bones.size() && i < 52; i++) { Xf w = to * Xf{ P[i], R[i] }; Matrix m = mat({ w.p - rotq(w.q, bones[i].a), w.q }); boneM[i * 3] = { m.m0, m.m4, m.m8, m.m12 }; boneM[i * 3 + 1] = { m.m1, m.m5, m.m9, m.m13 }; boneM[i * 3 + 2] = { m.m2, m.m6, m.m10, m.m14 }; } }
struct Stance { float crouch = .35f, tuck = 0, lean = 0, look = 0, brake = 0, t = 0, lag = 0, twist = 0, sway = 0, dip = 0; }; // lag: chest follows the hips late, sway: arms trail behind, dip: knees give way
// board space: middle of the deck top, -z ahead, +x right. The rider stands sideways, left foot in front
static void poseRider(const Xf& board, const Stance& s, float bump) {
    int n = (int)bones.size(); if (!n) return; R.assign(n, Qt{ 0, 0, 0, 1 }); P.assign(n, V3{}); const float D = PI / 180; float t = s.tuck, c = s.crouch;
    auto B = [&](const char* k) { return bi[k]; }; auto M = [&](float a, float b, float tk) { return mixf(mixf(a, b, c), tk, t); };
    float br = sinf(s.t * 1.7f) * .006f, h = M(.90f, .74f, .565f) + br + bump - s.dip; Qt side = rotZ(-s.lean * .55f);
    int pel = B("pelvis"); P[pel] = rotq(side, V3{ M(-.05f, -.13f, -.155f) + s.lean * .07f, h, M(-.01f, -.02f, -.03f) + s.brake * .05f }); R[pel] = mulq(side, mulq(rotY((M(104, 112, 122) - s.twist * 7) * D), rotX((M(8, 26, 44) + s.dip * 70) * D)));
    Qt up2 = rotZ(-s.lag * .42f);
    const char* sp[3] = { "spine_01", "spine_02", "spine_03" }; for (int k = 0; k < 3; k++) { int i = B(sp[k]); follow(i); float f = (k + 1) / 3.f; R[i] = mulq(up2, mulq(rotY((M(104, 112, 122) - s.twist * 7 + f * (M(24, 30, 40) - s.twist * 16)) * D), rotX((M(8, 26, 44) + f * M(4, 12, 36)) * D))); }
    int ch = B("spine_03"), ne = B("neck_01"), he = B("head"); float hy = (178 + s.look * 25 - s.twist * 12) * D; follow(ne); R[ne] = mulq(rotY((M(150, 156, 170) - s.twist * 14) * D), rotX(M(12, 26, 42) * D)); follow(he); R[he] = mulq(mulq(rotZ(-s.lean * .2f), rotY(hy)), rotX(M(4, 8, 6) * D));
    for (int sd = 0; sd < 2; sd++) { bool L = sd == 0; auto N = [&](const char* k) { return B(TextFormat("%s_%c", k, L ? 'l' : 'r')); }; float yaw = (L ? mixf(122, 134, t) : mixf(98, 108, t)) * D; V3 dir{ sinf(yaw), 0, cosf(yaw) }; int th = N("thigh"), ca = N("calf"), fo = N("foot"), ba = N("ball"); follow(th); float ay = bones[fo].a.y - soleY + .004f; V3 goal = V3{ 0, ay, L ? -.255f : .245f } - dir * .055f; bool heel = !L && t > .05f; float hl = heel ? t * 24 * D : 0; if (heel) { goal.y += sinf(hl) * .13f; goal = goal + dir * (.13f * (1 - cosf(hl))); }
        V3 kp = norm3(V3{ sinf(yaw + (L ? .12f : -.05f)), .25f, cosf(yaw + (L ? .12f : -.05f)) } + V3{ 0, 0, L ? 0 : -.55f * t }); limb(th, ca, fo, goal, kp, { 0, 0, 1 }); R[fo] = mulq(rotY(yaw), rotX(hl)); follow(ba); R[ba] = rotY(yaw); }
    for (int sd = 0; sd < 2; sd++) { bool L = sd == 0; auto N = [&](const char* k) { return B(TextFormat("%s_%c", k, L ? 'l' : 'r')); }; int cl = N("clavicle"), ua = N("upperarm"), la = N("lowerarm"), ha = N("hand"); follow(cl); R[cl] = R[ch]; follow(ua); float w = sinf(s.t * 1.3f + sd * 2) * .015f; V3 cruise = L ? V3{ .34f, .84f + w - s.lag * .30f, -.50f } : V3{ -.06f, .93f - w + s.lag * .30f, .60f }, low = P[ua] + (L ? V3{ .33f, -.36f, -.22f } : V3{ -.10f, -.36f, .32f }); cruise = mix3(low, cruise, Clamp(.35f + .5f * c + fabsf(s.lag) * .7f, 0, 1.1f)); cruise = cruise + V3{ -s.sway * .07f, fabsf(s.sway) * .03f + (L ? -1.f : 1.f) * s.sway * .05f, s.sway * .04f };
        V3 back = P[pel] + rotq(R[pel], V3{ L ? .25f : -.25f, -.05f - s.sway * (L ? .02f : -.02f), -.16f }); V3 goal = mix3(cruise, back, sstep(0, 1, t)), pole = rotq(R[ch], V3{ L ? .75f : -.75f, .1f, -.8f }); limb(ua, la, ha, goal, pole, { 0, 0, 0 }); R[ha] = R[la]; }
    fingers(t); bake(board);
}
