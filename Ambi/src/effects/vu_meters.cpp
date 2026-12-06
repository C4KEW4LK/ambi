#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- VU meters
// A pair of moving-needle meters, one for each microphone, with the swing (and slight overshoot)
// of a real meter and a red peak light. Amount = sensitivity, flag = peak lights.
class VUMeters : public Effect {
  float pos[2] = {0, 0}, vel[2] = {0, 0}, peakT[2] = {0, 0};
  struct Pal { Col face, ink, red, needle, glow, bg; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{170, 150, 105}, {30, 24, 16}, {200, 20, 10}, {15, 12, 10}, {255, 200, 120}, {6, 4, 2}},   // vintage
        {{110, 60, 10}, {255, 220, 150}, {255, 60, 20}, {255, 240, 210}, {255, 140, 30}, {4, 2, 0}},  // amber backlit
        {{16, 18, 22}, {190, 195, 205}, {255, 60, 40}, {255, 140, 0}, {60, 70, 90}, {2, 2, 3}},       // modern dark
        {{20, 50, 110}, {200, 230, 255}, {255, 80, 80}, {255, 255, 255}, {80, 150, 255}, {1, 2, 6}},  // blue backlit
        {{20, 70, 30}, {200, 255, 200}, {255, 80, 60}, {255, 255, 255}, {80, 255, 120}, {0, 3, 1}},     // green backlit
        {{200, 190, 160}, {40, 34, 26}, {180, 20, 20}, {20, 16, 12}, {255, 235, 190}, {8, 6, 4}},       // cream
        {{90, 10, 10}, {255, 200, 190}, {255, 230, 120}, {255, 255, 255}, {255, 60, 40}, {3, 0, 0}},    // red backlit
        {{40, 10, 70}, {230, 200, 255}, {255, 80, 150}, {255, 255, 255}, {170, 80, 255}, {2, 0, 4}},    // violet backlit
    };
    return P[i % NUM_PALETTES];
  }
  // a VU scale is even in voltage: position of a dB mark from -20 (left) to +3 (right)
  static float dbPos(float db) { const float lo = powf(10.f, -1.f), hi = powf(10.f, 0.15f); return (powf(10.f, db / 20.f) - lo) / (hi - lo); }
  void meter(RGB* out, float x0, float y0, float w, float h, float v, bool peak, const Pal& P) const {
    // face
    for (int y = (int)y0; y < (int)(y0 + h); y++)
      for (int x = (int)x0; x < (int)(x0 + w); x++) {
        float ex = fminf(x - x0, x0 + w - 1 - x), ey = fminf(y - y0, y0 + h - 1 - y);
        if (ex + ey < 2.f) continue;  // rounded corners
        float gl = 1.f - 0.35f * fabsf((x + 0.5f - x0) / w - 0.5f) * 2.f - 0.2f * (y - y0) / h;
        blendPx(out, W, H, x, y, mul(P.face, gl), 1.f);
      }
    const float px = x0 + w * 0.5f, py = y0 + h * 1.05f, R = fminf(h * 0.85f, w * 0.62f);
    const float a0 = -2.25f, a1 = -0.89f;  // arc from about -51 to +51 degrees around straight up
    auto at = [&](float t, float r, float& x, float& y) { float a = lerpf(a0, a1, t); x = px + cosf(a) * r; y = py + sinf(a) * r; };
    // scale arc, red from 0 dB, ticks
    for (int i = 0; i <= 60; i++) {
      float t = i / 60.f, x, y; at(t, R, x, y);
      blendPx(out, W, H, (int)x, (int)y, t >= dbPos(0) ? P.red : P.ink, 0.9f);
    }
    static const float MARKS[] = {-20, -10, -7, -5, -3, -1, 0, 1, 2, 3};
    for (float m : MARKS) {
      float t = dbPos(m), xa, ya, xb, yb; at(t, R, xa, ya); at(t, R + (m == 0 || m == -20 ? 3.f : 2.f), xb, yb);
      blendLine(out, W, H, xa, ya, xb, yb, m >= 0 ? P.red : P.ink, 0.9f);
    }
    tinyText(out, W, H, (int)(px - 3), (int)(y0 + h * 0.55f), "VU", P.ink, 0.7f);
    // needle
    float nx, ny; at(clampf(v, -0.03f, 1.05f), R + 1.f, nx, ny);
    float bx = px + (nx - px) * 0.38f, by = py + (ny - py) * 0.38f;  // the pivot hides below the face
    blendLine(out, W, H, bx, by, nx, ny, P.needle, 1.f);
    if (peak) dot(out, W, H, x0 + w - 4.f, y0 + 4.f, 1.3f, P.red, 1.f, false);
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params& p) override {
    T += dt;
    const AudioFrame* A = heard(p);
    for (int k = 0; k < 2; k++) {
      float lv = A ? (k ? A->levelR : A->levelL) : 0.f;
      // level (30 dB of range) to dB on the scale, sensitivity moves it up or down
      float db = -24.f + lv * 30.f + (p.amount - 0.5f) * 16.f;
      float target = lv > 0.01f ? clampf(dbPos(db), 0.f, 1.06f) : 0.f;
      // needle: a damped spring, about 300 ms to settle, a little overshoot
      const float w0 = 14.f, z = 0.75f;
      float acc = w0 * w0 * (target - pos[k]) - 2.f * z * w0 * vel[k];
      float h = dt * 2.f;  // real time
      vel[k] += acc * h; pos[k] += vel[k] * h;
      if (pos[k] < -0.03f) { pos[k] = -0.03f; vel[k] = 0; }
      if (db > 2.f) peakT[k] = 0.5f; else peakT[k] -= h;
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (W >= H) {
      float w = W * 0.5f - 3.f, h = H - 6.f;
      meter(out, 2.f, 3.f, w, h, pos[0], p.flag && peakT[0] > 0, P);
      meter(out, W * 0.5f + 1.f, 3.f, w, h, pos[1], p.flag && peakT[1] > 0, P);
    } else {
      float w = W - 4.f, h = H * 0.5f - 4.f;
      meter(out, 2.f, 2.f, w, h, pos[0], p.flag && peakT[0] > 0, P);
      meter(out, 2.f, H * 0.5f + 2.f, w, h, pos[1], p.flag && peakT[1] > 0, P);
    }
    if (!heard(p)) noMic(out, W, H, p);
  }
};

}  // namespace fx

FX_REGISTER(vumeters, fx::effect<fx::VUMeters>("vumeters", "VU meters")
    .group("sound", 60)
    .flag(1)
    .fixedSpeed()
    .card(R"card(sound:1,noSpeed:1,tog2:'Peak lights',cl:['Background','Scale','Face'],amt:'Sensitivity',pals:[['Vintage','#1e1810','#aa9669'],['Amber backlit','#6e3c0a','#ffdc96'],['Modern dark','#101216','#bec3cd'],['Blue backlit','#14326e','#c8e6ff'],['Green backlit','#14461e','#c8ffc8'],['Cream','#28221a','#c8bea0'],['Red backlit','#5a0a0a','#ffc8be'],['Violet backlit','#280a46','#e6c8ff']])card"));
