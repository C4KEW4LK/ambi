#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Sunrise alarm
// A wake-up light: dark through the night, then over the minutes before the wake-up time the panel
// brightens from a deep red glow through orange to full daylight, a sun rising up from the bottom edge,
// and stays lit for a while afterwards. Amount = hour, amount2 = minute, amount3 = how long the sunrise
// takes, amount4 = how long it stays lit, flag = weekdays only, flag2 = show the time while dark (dim red),
// flag3 = preview (a sunrise in one minute, over and over).
// It only works while this effect is showing, so leave the panel on it overnight. Its brightness is the
// panel's: set that high for a bright morning.
class SunriseAlarm : public Effect {
  float preview = 0;  // seconds into the preview
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {  // dawn, sunrise, daylight
        {{150, 10, 0}, {255, 110, 20}, {255, 215, 160}},   // classic
        {{150, 10, 0}, {255, 120, 30}, {235, 240, 255}},   // to cool daylight
        {{120, 10, 0}, {255, 80, 5}, {255, 160, 60}},      // candlelight (stays warm)
        {{140, 0, 60}, {255, 120, 90}, {255, 220, 200}},   // pink dawn
        {{20, 0, 80}, {255, 100, 120}, {255, 235, 215}},   // violet dawn
        {{160, 40, 0}, {255, 170, 30}, {255, 235, 170}},   // golden
        {{0, 20, 90}, {200, 160, 200}, {245, 248, 255}},   // arctic: blue hour to white
        {{100, 0, 0}, {220, 40, 0}, {255, 120, 40}},       // red (gentle: never bright white)
    };
    return P[i % NUM_PALETTES];
  }
  // the sky's colour at progress q (0 dark .. 1 full daylight)
  static Col sky(const Col* C, float q) {
    q = clampf(q, 0.f, 1.f);
    if (q < 0.3f) return mul(C[0], q / 0.3f * (q / 0.3f));  // a slow start out of the dark
    if (q < 0.65f) return mix(C[0], C[1], (q - 0.3f) / 0.35f);
    return mix(C[1], C[2], (q - 0.65f) / 0.35f);
  }
  // 5 x 7 digits, dim, centred low on the panel
  void showTime(RGB* out, const char* s, Col c) {
    const int n = (int)strlen(s), sc = H >= 48 ? 2 : 1;
    const int w = n * 6 * sc - sc, x0 = (W - w) / 2, y0 = (H - 7 * sc) / 2;
    for (int i = 0; i < n; i++) char57(out, W, H, x0 + i * 6 * sc, y0, s[i], sc, c, 1.f);
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override { W = w; H = h; T = 0; preview = 0; }
  void step(float dt, const Params& p) override {
    T += dt;
    if (p.flag3) { preview += p.realDt; if (preview > 75.f) preview = 0; }
    else preview = 0;
  }
  // progress now: 0 dark, rising to 1 at the wake-up time, 1 while it stays lit, then back to 0
  float progress(const Params& p) const {
    if (p.flag3) return clampf(preview / 60.f, 0.f, 1.f);  // a minute's sunrise, held for 15 seconds
    if (p.epoch == 0) return 0;
    static const int LEN[6] = {10, 15, 20, 30, 45, 60};
    static const int STAY[5] = {15, 30, 60, 120, 240};
    const int wake = optIndex(p.amount, 24) * 3600 + optIndex(p.amount2, 12) * 300;
    const float len = LEN[optIndex(p.amount3, 6)] * 60.f, stay = STAY[optIndex(p.amount4, 5)] * 60.f;
    const float now = p.hour * 3600.f + p.minute * 60.f + p.second + p.secFrac;
    float d = now - wake;  // seconds since the wake-up time, the nearest one
    int wday = p.wday;
    if (d > 43200.f) { d -= 86400.f; wday = (wday + 1) % 7; }  // it is tomorrow's
    else if (d < -43200.f) { d += 86400.f; wday = (wday + 6) % 7; }  // it was yesterday's
    if (p.flag && (wday == 0 || wday == 6)) return 0;  // weekdays only
    if (d < -len || d > stay) return 0;
    if (d < 0) return (d + len) / len;
    if (d > stay - 60.f) return 0.3f + 0.7f * (stay - d) / 60.f;  // the last minute: fade back down
    return 1.f;
  }
  void draw(RGB* out, const Params& p) override {
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const float q = progress(p);
    if (q <= 0.f) {
      memset(out, 0, sizeof(RGB) * W * H);
      if (!p.flag2) return;
      char s[16];
      if (p.epoch == 0) strcpy(s, "--:--");
      else snprintf(s, sizeof s, "%02d:%02d", p.h24 ? p.hour : (p.hour + 11) % 12 + 1, p.minute);
      showTime(out, s, {40, 2, 0});
      return;
    }
    // the sky: the horizon (bottom) a little ahead of the top
    const Col top = sky(C, q * 0.85f), bottom = sky(C, q * 1.15f);
    // the sun: rising from below the bottom edge to a third of the way up
    const float m = (float)(W < H ? W : H);
    const float sr = m * 0.2f, sx = W * 0.5f, sy = H + sr - q * (H * 0.66f + sr);
    const Col sun = mix(C[1], {255, 250, 235}, q);
    const float glowR = sr * 3.f, ig = 1.f / glowR;
    for (int y = 0; y < H; y++) {
      const Col row = mix(top, bottom, (float)y / (H > 1 ? H - 1 : 1));
      const float dy = y + 0.5f - sy;
      for (int x = 0; x < W; x++) {
        const float dx = x + 0.5f - sx, d = sqrtf(dx * dx + dy * dy);
        Col c = row;
        if (d < glowR) c = add(c, mul(sun, 0.35f * q * (1.f - d * ig) * (1.f - d * ig)));  // its glow
        if (d < sr + 1.f) c = mix(c, sun, clampf(sr + 0.5f - d, 0.f, 1.f) * fminf(1.f, q * 3.f));
        out[y * W + x] = toRGB(c);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(sunrise_alarm, fx::effect<fx::SunriseAlarm>("sunrisealarm", "Sunrise alarm")
    .group("clocks", 95)
    .fixedSpeed()
    .amount(30)   // 7:00
    .amount2(0)
    .amount3(60)  // 30 minutes
    .amount4(50)  // stays lit an hour
    .flag2(1)
    .card(R"card(clock:1,noSpeed:1,tog2:'Weekdays only',tog3:'Show the time while dark',tog4:'Preview (a sunrise in one minute)',cc:['Dawn','Sunrise','Daylight'],cl:['Dawn','Sunrise','Daylight'],amt:'Wake-up hour',amtOpts:['0:00','1:00','2:00','3:00','4:00','5:00','6:00','7:00','8:00','9:00','10:00','11:00','12:00','13:00','14:00','15:00','16:00','17:00','18:00','19:00','20:00','21:00','22:00','23:00'],amt2:'Minutes past',amt2Opts:['00','05','10','15','20','25','30','35','40','45','50','55'],amt3:'Sunrise takes',amt3Opts:['10 minutes','15 minutes','20 minutes','30 minutes','45 minutes','1 hour'],amt4:'Then stays lit',amt4Opts:['15 minutes','30 minutes','1 hour','2 hours','4 hours'],pals:[['Classic','#960a00','#ffd7a0'],['Cool daylight','#ff781e','#ebf0ff'],['Candlelight','#ff5005','#ffa03c'],['Pink dawn','#8c003c','#ffdcc8'],['Violet dawn','#140050','#ff6478'],['Golden','#ffaa1e','#ffebaa'],['Arctic','#00145a','#f5f8ff'],['Red','#640000','#ff7828']])card"));
