#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Weather
// The current weather as a scene: sun or moon, clouds, rain, snow, fog or a thunderstorm, from
// Open-Meteo (fetched by the sketch while this effect is showing). Flag = show the temperature.
class Weather : public Effect {
  static const int MAXP = 160;
  struct P2 { float x, y, v, s; };
  P2 pt[MAXP];
  float flash = 0, nextBolt = 4.f;
  struct Pal { Col dayTop, dayBot, nightTop, nightBot, sun, cloud; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{40, 110, 210}, {130, 190, 240}, {2, 4, 16}, {10, 16, 40}, {255, 220, 90}, {235, 240, 250}},   // natural
        {{20, 80, 255}, {80, 200, 255}, {6, 0, 24}, {24, 6, 50}, {255, 170, 40}, {255, 255, 255}},     // vivid
        {{120, 150, 200}, {200, 210, 225}, {10, 10, 24}, {30, 28, 48}, {255, 230, 170}, {220, 220, 230}}, // soft
        {{60, 60, 64}, {140, 140, 146}, {4, 4, 6}, {20, 20, 24}, {250, 250, 250}, {200, 200, 205}},    // mono
        {{80, 110, 190}, {240, 190, 140}, {6, 2, 12}, {30, 12, 30}, {255, 180, 60}, {255, 240, 225}},   // warm
        {{10, 90, 170}, {120, 210, 230}, {0, 4, 14}, {0, 20, 34}, {255, 240, 180}, {220, 240, 250}},    // cool
        {{150, 170, 230}, {240, 200, 220}, {20, 14, 36}, {50, 30, 60}, {255, 220, 150}, {245, 240, 250}}, // pastel
        {{10, 30, 70}, {40, 70, 110}, {1, 2, 6}, {4, 6, 14}, {220, 180, 80}, {120, 125, 140}},          // dark
    };
    return P[i % NUM_PALETTES];
  }
  // kind of scene from the WMO code
  enum Kind { CLEAR, PARTLY, CLOUDY, FOG, DRIZZLE, RAIN, SNOW, STORM };
  static Kind kindOf(int c) {
    if (c == 0 || c == 1) return CLEAR;
    if (c == 2) return PARTLY;
    if (c == 3) return CLOUDY;
    if (c == 45 || c == 48) return FOG;
    if (c >= 51 && c <= 57) return DRIZZLE;
    if ((c >= 61 && c <= 67) || (c >= 80 && c <= 82)) return RAIN;
    if ((c >= 71 && c <= 77) || c == 85 || c == 86) return SNOW;
    if (c >= 95) return STORM;
    return CLOUDY;
  }
  // 3x5 digits for the temperature
  static const uint16_t* digits3x5() {
    static const uint16_t D[13] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF,
                                   0x01C0 /* - */, 0x0000, 0x4000 /* degree dot */};
    return D;
  }
  void text(RGB* out, const char* s, int x, int y, Col c) {
    for (; *s; s++) {
      int g = *s == '-' ? 10 : (*s == 'o' ? 12 : (*s >= '0' && *s <= '9' ? *s - '0' : 11));
      uint16_t b = digits3x5()[g];
      for (int r = 0; r < 5; r++)
        for (int k = 0; k < 3; k++)
          if ((b >> (14 - (r * 3 + k))) & 1) {
            for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++) blendPx(out, W, H, x + k + ox, y + r + oy, {0, 0, 0}, 0.35f);
          }
      for (int r = 0; r < 5; r++)
        for (int k = 0; k < 3; k++)
          if ((b >> (14 - (r * 3 + k))) & 1) blendPx(out, W, H, x + k, y + r, c, 1.f);
      x += (*s == 'o') ? 2 : 4;
    }
  }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    for (auto& q : pt) { q.x = rng.f() * W; q.y = rng.f() * H; q.v = 0.6f + rng.f() * 0.6f; q.s = rng.f(); }
  }
  void step(float dt, const Params& p) override {
    T += dt;
    const WeatherNow& w = weather;
    Kind k = w.valid ? kindOf(w.code) : CLOUDY;
    float wind = w.valid ? clampf(w.wind / 40.f, 0.f, 1.5f) : 0.2f;
    for (auto& q : pt) {
      if (k == SNOW) { q.y += H * 0.09f * q.v * dt; q.x += (fsin(T + q.s * 6.f) * 3.f + wind * 8.f) * dt; }
      else { q.y += H * 1.1f * q.v * dt; q.x += wind * H * 0.4f * dt; }
      if (q.y > H + 2) { q.y = -2; q.x = rng.f() * (W + 20) - 20; }
      if (q.x > W + 2) q.x -= W + 4;
    }
    flash *= expf(-dt * 8.f);
    if (k == STORM) { nextBolt -= dt; if (nextBolt < 0) { flash = 1.f; nextBolt = 2.f + rng.f() * 6.f; } }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const WeatherNow& w = weather;
    Kind k = w.valid ? kindOf(w.code) : CLOUDY;
    bool day = w.valid ? w.day : true;
    float cover = w.valid ? w.cloud / 100.f : 0.7f;
    if (k == CLOUDY || k == RAIN || k == SNOW || k == STORM || k == DRIZZLE) cover = fmaxf(cover, 0.8f);
    if (k == CLEAR) cover = fminf(cover, 0.25f);
    float grey = (k == RAIN || k == STORM) ? 0.55f : (k == DRIZZLE || k == SNOW ? 0.75f : 1.f);
    // sky
    for (int y = 0; y < H; y++) {
      Col sky = day ? mix(P.dayTop, P.dayBot, (float)y / H) : mix(P.nightTop, P.nightBot, (float)y / H);
      sky = mix(mul(sky, 0.6f), sky, grey);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(sky);
    }
    if (!day)  // stars where the sky is clear
      for (int i = 0; i < 60; i++) {
        int sx = (int)(hash1(i * 3 + 1) * W), sy = (int)(hash1(i * 3 + 2) * H * 0.7f);
        addPx(out, W, H, sx, sy, {200, 210, 240}, (0.3f + 0.5f * hash1(i)) * (1.f - cover) * (0.6f + 0.4f * fsin(T * 2.f + i)));
      }
    // sun or moon, upper left
    float sr = H * 0.13f, scx = W * 0.25f, scy = H * 0.28f;
    if (cover < 0.95f) {
      if (day) {
        for (int i = 0; i < 12; i++) {  // slowly turning rays
          float a = i * 0.5236f + T * 0.1f;
          softLine(out, W, H, scx + fcos(a) * sr * 1.3f, scy + fsin(a) * sr * 1.3f, scx + fcos(a) * sr * 1.8f, scy + fsin(a) * sr * 1.8f, P.sun, 0.6f * (1.f - cover));
        }
        dot(out, W, H, scx, scy, sr, P.sun, 1.f - cover * 0.6f, false);
      } else {
        dot(out, W, H, scx, scy, sr * 0.9f, {230, 230, 210}, 1.f - cover * 0.6f, false);
        dot(out, W, H, scx + sr * 0.45f, scy - sr * 0.25f, sr * 0.75f, mix(P.nightTop, P.nightBot, 0.3f), 1.f - cover * 0.6f, false);  // crescent
      }
    }
    // clouds drifting with the wind
    if (cover > 0.05f || k == FOG) {
      float wind = w.valid ? w.wind : 10.f;
      float drift = T * (0.05f + wind * 0.01f);
      Col cl = mul(P.cloud, day ? grey : 0.25f * grey + 0.1f);
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
          float yy = (float)y / H;
          float n2 = fbm2(x * 0.04f - drift, y * 0.09f, 2);
          float band = k == FOG ? 1.f : smoothstepf(0.75f, 0.1f, yy);  // clouds high up (fog everywhere)
          float a = clampf((n2 - (1.f - cover) * 0.6f - 0.15f) * 3.f, 0.f, 1.f) * band;
          if (k == FOG) a = clampf(0.35f + 0.5f * n2, 0.f, 0.85f);
          if (a > 0.01f) blendPx(out, W, H, x, y, mul(cl, 0.75f + 0.35f * n2), a);
        }
    }
    // rain / drizzle / snow
    if (k == RAIN || k == DRIZZLE || k == STORM || k == SNOW) {
      int n = k == DRIZZLE ? 50 : (k == SNOW ? 110 : MAXP);
      if (w.valid && k == RAIN) n = (int)clampf(40.f + w.precip * 40.f, 40.f, (float)MAXP);
      for (int i = 0; i < n; i++) {
        const P2& q = pt[i];
        if (k == SNOW) dot(out, W, H, q.x, q.y, 0.3f + 0.5f * q.s, {240, 245, 255}, 0.5f + 0.5f * q.s, false);
        else softLine(out, W, H, q.x, q.y, q.x - 0.8f, q.y - (k == DRIZZLE ? 1.5f : 3.f), {150, 170, 210}, 0.5f);
      }
    }
    if (flash > 0.02f) for (int i = 0; i < W * H; i++) { RGB& o = out[i]; Col c = {(float)o.r, (float)o.g, (float)o.b}; o = toRGB(add(c, mul({200, 210, 255}, flash * 0.6f))); }
    // temperature (flag), bottom right
    if (p.flag) {
      char buf[8];
      if (w.valid) snprintf(buf, sizeof(buf), "%do", (int)lroundf(w.temp)); else snprintf(buf, sizeof(buf), "--");
      int len = 0; for (const char* c = buf; *c; c++) len += *c == 'o' ? 2 : 4;
      text(out, buf, W - len - 2, H - 7, {255, 255, 255});
    }
  }
};

}  // namespace fx

FX_REGISTER(weatherFx, fx::effect<fx::Weather>("weatherFx", "Weather")
    .group("internet", 10)
    .flag(1)
    .psram()
    .needsInternet()
    .card(R"card(net:1,noSpeed:0,tog2:'Show temperature',cl:['Sky','Clouds','Sun and highlights'],amt:'(not used)',hideAmt:1,pals:[['Natural','#286ed2','#ffdc5a'],['Vivid','#1450ff','#ffaa28'],['Soft','#7896c8','#ffe6aa'],['Mono','#3c3c40','#fafafa'],['Warm','#506ebe','#f0be8c'],['Cool','#0a5aaa','#78d2e6'],['Pastel','#96aae6','#f0c8dc'],['Dark','#0a1e46','#dcb450']])card"));
