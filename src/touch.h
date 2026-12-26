// Phone controls: two arrows for the left thumb, slower and faster for the right thumb, and a pause page
#pragma once
static bool touch = ON_PHONE, paused = false; // touch also works on the PC with --touch, the mouse is the finger
static float uiU(int W, int H) { return H > W ? W / 640.f : H / 720.f; } // size of one drawing unit; upright and sideways
struct Pads { float in = 0; bool up = false, down = false; float glow[4] = {}; } pads;
static Vector3 padAt(int i, int W, int H) { // middle and size: left, right, slower, faster
    float u = uiU(W, H); if (H > W) { static const float X[4] = { 84, 228, 412, 556 }; return { X[i] * u, H - 130 * u, 62 * u }; } static const float X[4] = { 126, 296, -296, -126 }; return { X[i] > 0 ? X[i] * u : W + X[i] * u, H - 118 * u, 74 * u };
}
static Rectangle pauseAt(int W, int H) { float u = uiU(W, H); return H > W ? Rectangle{ 20 * u, 128 * u, 76 * u, 76 * u } : Rectangle{ 44 * u, 22 * u, 76 * u, 76 * u }; }
static bool tapped(Rectangle r) { return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), r); }
static void readPads(float dt, int W, int H, bool on) {
    bool d[4] = {}; auto finger = [&](Vector2 p) { int b = -1; float best = 1.75f; for (int i = 0; i < 4; i++) { Vector3 c = padAt(i, W, H); float l = hypotf(p.x - c.x, p.y - c.y) / c.z; if (l < best) { best = l; b = i; } } if (b >= 0) d[b] = true; };
    if (on) { if (ON_PHONE) { for (int i = 0; i < GetTouchPointCount(); i++) finger(GetTouchPosition(i)); } else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) finger(GetMousePosition()); }
    pads.in = (float)d[1] - (float)d[0]; pads.down = d[2]; pads.up = d[3]; for (int i = 0; i < 4; i++) pads.glow[i] += ((d[i] ? 1.f : 0.f) - pads.glow[i]) * std::min(1.f, dt * 16);
}
static void drawPads(Font f, int W, int H, bool names) {
    float u = uiU(W, H); static const Color OR{ 255, 138, 44, 255 }; for (int i = 0; i < 4; i++) { Vector3 c = padAt(i, W, H); float g = pads.glow[i], r = c.z * (1 - .06f * g), a = r * .40f; Vector2 m{ c.x, c.y }; DrawCircleV(m, r, Fade(Color{ 10, 14, 22, 255 }, .34f)); if (g > .02f) DrawCircleV(m, r, Fade(OR, .50f * g)); DrawRing(m, r - 3 * u, r, 0, 360, 48, Fade(WHITE, .55f + .3f * g));
        float rot = i == 0 ? PI : i == 1 ? 0 : i == 2 ? PI / 2 : -PI / 2; auto q = [&](float x, float y) { return Vector2{ c.x + x * cosf(rot) - y * sinf(rot), c.y + x * sinf(rot) + y * cosf(rot) }; }; DrawTriangle(q(a, 0), q(-a * .55f, -a * .9f), q(-a * .55f, a * .9f), Fade(WHITE, .92f));
        if (names) { static const char* T[4] = { "left", "right", "slower", "faster" }; Vector2 z = MeasureTextEx(f, T[i], 24 * u, 0); DrawTextEx(f, T[i], { c.x - z.x / 2, c.y + c.z + 8 * u }, 24 * u, 0, Fade(WHITE, .9f)); } }
    Rectangle p = pauseAt(W, H); DrawRectangleRounded(p, .3f, 8, Fade(Color{ 10, 14, 22, 255 }, .40f)); for (int k = 0; k < 2; k++) DrawRectangleRec({ p.x + (24 + k * 18) * u, p.y + 22 * u, 10 * u, 32 * u }, Fade(WHITE, .9f));
}
static Rectangle boxAt(int W, int H) { float u = uiU(W, H); return H > W ? Rectangle{ (W - 500 * u) / 2, 220 * u, 500 * u, 440 * u } : Rectangle{ 64 * u, 120 * u, 500 * u, 440 * u }; } // where results and pause are written
static Rectangle boxKey(int i, int W, int H) { Rectangle b = boxAt(W, H); float u = uiU(W, H); return { b.x + (32 + i * 226) * u, b.y + 354 * u, 210 * u, 64 * u }; }
static void drawKey(Font f, const char* t, Rectangle r, float a, bool main) { float u = r.height / 64; DrawRectangleRounded(r, .3f, 8, main ? Fade(Color{ 255, 138, 44, 255 }, .85f * a) : Fade(WHITE, .20f * a)); Vector2 z = MeasureTextEx(f, t, 34 * u, 0); DrawTextEx(f, t, { r.x + (r.width - z.x) / 2, r.y + (r.height - z.y) / 2 }, 34 * u, 0, Fade(WHITE, a)); }
