#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Orrery
// The planets round the Sun where they really are today. Amount = which planets (all eight, the inner
// four, the outer four), amount2 = view (from above, or tilted), amount3 = time (real time, or fast
// forward: a day, a week or a month a second), flag = orbits, flag2 = the date, flag3 = the Moon.
// Positions: each planet's mean longitude and perihelion from the J2000 orbital elements, moved on at its
// mean rate, then the equation of the centre to first order (2e sin M) for its elliptical orbit. That puts
// them within a degree or two of where they are (closer than the panel can show). Orbits are drawn evenly
// spaced, not to scale: to scale, Mercury would sit inside a pixel of the Sun.
class Orrery : public Effect {
  double offset = 0;  // seconds added to the real time by fast forward
  struct Planet { float L0, rate, peri, e, size; Col c; };
  static const Planet& planet(int i) {
    static const Planet P[8] = {
        {252.25f, 4.09233445f, 77.46f, 0.2056f, 0.8f, {170, 160, 150}},    // Mercury
        {181.98f, 1.60213034f, 131.60f, 0.0068f, 1.1f, {240, 210, 150}},   // Venus
        {100.46f, 0.98560910f, 102.94f, 0.0167f, 1.2f, {60, 130, 255}},    // Earth
        {355.43f, 0.52402068f, 336.04f, 0.0934f, 1.0f, {230, 90, 40}},     // Mars
        {34.35f, 0.08308529f, 14.75f, 0.0484f, 2.2f, {220, 180, 130}},     // Jupiter
        {50.08f, 0.03344414f, 92.43f, 0.0539f, 1.9f, {230, 210, 150}},     // Saturn
        {314.06f, 0.01172834f, 170.96f, 0.0473f, 1.5f, {150, 220, 230}},   // Uranus
        {304.35f, 0.00598103f, 44.97f, 0.0086f, 1.5f, {70, 110, 255}},     // Neptune
    };
    return P[i];
  }
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {  // sun, orbits, background
        {{255, 210, 80}, {50, 55, 70}, {0, 0, 4}},      // space
        {{255, 160, 40}, {70, 45, 20}, {6, 2, 0}},      // brass (an old orrery)
        {{255, 230, 120}, {20, 60, 90}, {0, 6, 16}},    // deep blue
        {{255, 255, 255}, {60, 60, 60}, {0, 0, 0}},     // mono
        {{255, 80, 200}, {60, 20, 90}, {6, 0, 12}},     // neon
        {{255, 200, 60}, {30, 70, 40}, {0, 6, 2}},      // green
        {{255, 120, 60}, {80, 30, 30}, {8, 0, 0}},      // red
        {{255, 240, 200}, {90, 90, 110}, {14, 14, 22}}, // slate
    };
    return P[i % NUM_PALETTES];
  }
  // heliocentric longitude, radians, d days after J2000
  static float longitude(const Planet& p, double d) {
    const double L = fmod(p.L0 + p.rate * d, 360.0);
    const float M = (float)((L - p.peri) * 0.017453293);
    return (float)(L * 0.017453293) + 2.f * p.e * sinf(M);
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override { W = w; H = h; T = 0; offset = 0; }
  void step(float dt, const Params& p) override {
    T += dt;
    static const float FF[4] = {0, 86400.f, 7 * 86400.f, 30 * 86400.f};
    const float f = FF[optIndex(p.amount3, 4)];
    if (f > 0) offset += (double)p.realDt * f;
    else offset = 0;  // back to real time
  }
  void draw(RGB* out, const Params& p) override {
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    for (int i = 0; i < W * H; i++) out[i] = toRGB(C[2]);
    const double now = (p.epoch ? (double)p.epoch + p.secFrac : 946728000.0) + offset;
    const double d = (now - 946728000.0) / 86400.0;  // days since J2000 (1 January 2000, 12:00 UTC)
    const int which = optIndex(p.amount, 3);
    const int first = which == 2 ? 4 : 0, last = which == 1 ? 3 : 7, n = last - first + 1;
    const bool tilt = optIndex(p.amount2, 2) == 1;
    const float cx = W * 0.5f, cy = H * 0.5f;
    // the outermost orbit fills the panel: from above a circle, tilted an ellipse as wide as the panel
    const float ry = H * 0.5f - 2.f, rx = tilt ? W * 0.5f - 2.f : ry;
    const float sun = 1.6f + (which == 1 ? 1.2f : 0.f);
    const float r0 = sun + 3.f;  // first orbit
    auto radius = [&](int i) { return r0 + (1.f - r0 / ry) * ry * (i - first + 1) / n; };
    const float sy = tilt ? 0.42f * rx / ry : 1.f;  // vertical squash of the tilted view
    if (p.flag)  // orbits
      for (int i = first; i <= last; i++) {
        const float r = radius(i) / ry;
        const int steps = (int)(6.2832f * rx * r) + 8;
        for (int k = 0; k < steps; k++) {
          const float a = k * 6.2832f / steps;
          const float x = cx + fcos(a) * rx * r, y = cy - fsin(a) * ry * r * sy;
          blendPx(out, W, H, (int)x, (int)y, C[1], 0.8f);
        }
      }
    // the Sun, with a glow
    dot(out, W, H, cx, cy, sun * 2.6f, mul(C[0], 0.25f), 1.f, true);
    dot(out, W, H, cx, cy, sun, C[0], 1.f, true);
    // the planets: behind the Sun first, so nearer ones cover it in the tilted view
    for (int pass = 0; pass < 2; pass++)
      for (int i = first; i <= last; i++) {
        const Planet& pl = planet(i);
        const float lon = longitude(pl, d), r = radius(i) / ry;
        const float s = fsin(lon), c = fcos(lon);
        if (tilt && ((s > 0) != (pass == 0))) continue;  // far side (top) first
        if (!tilt && pass) continue;
        const float x = cx + c * rx * r, y = cy - s * ry * r * sy;
        const float sz = pl.size * (W < H ? W : H) / 64.f;
        if (i == 5) {  // Saturn's rings
          softLine(out, W, H, x - sz * 2.2f, y + sz * 0.5f, x + sz * 2.2f, y - sz * 0.5f, {200, 180, 130}, 0.6f);
        }
        shadedBall(out, W, H, x, y, sz + 0.3f, pl.c);
        if (i == 2 && p.flag3) {  // the Moon: a synodic month of 29.53 days, round the Earth
          const float ma = lon + (float)(fmod(d, 29.530589) / 29.530589 * 6.2832) + 3.1416f;
          const float mr = sz + 2.2f;
          blendPx(out, W, H, (int)(x + fcos(ma) * mr), (int)(y - fsin(ma) * mr * (tilt ? 0.6f : 1.f)), {200, 200, 200}, 1.f);
        }
      }
    if (p.flag2) {  // the date (UTC + time zone), top left
      const int64_t loc = (int64_t)now + (int64_t)p.tzMin * 60;
      int64_t z = loc / 86400 + 719468;  // days to a civil date (H. Hinnant's algorithm)
      const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
      const unsigned doe = (unsigned)(z - era * 146097);
      const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
      const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
      const unsigned dd = doy - (153 * mp + 2) / 5 + 1, mm = mp < 10 ? mp + 3 : mp - 9;
      const int yy = (int)(yoe + era * 400 + (mm <= 2));
      char s[32];
      snprintf(s, sizeof s, "%04d-%02u-%02u", yy % 10000, mm, dd);
      tinyText(out, W, H, 1, 1, s, {150, 150, 160}, 0.9f);
    }
  }
};

}  // namespace fx

FX_REGISTER(orrery, fx::effect<fx::Orrery>("orrery", "Orrery")
    .group("clocks", 70)
    .fixedSpeed()
    .amount(0)
    .amount2(100)
    .amount3(0)
    .flag(1)
    .flag3(1)
    .card(R"card(clock:1,noSpeed:1,tog2:'Orbits',tog3:'Date',tog4:'Moon',cc:['Sun','Orbits','Background'],cl:['Sun','Orbits','Background'],amt:'Planets',amtOpts:['All eight','The inner four','The outer four'],amt2:'View',amt2Opts:['From above','Tilted'],amt3:'Time',amt3Opts:['Real time','A day a second','A week a second','A month a second'],pals:[['Space','#323746','#ffd250'],['Brass','#462d14','#ffa028'],['Deep blue','#143c5a','#ffe678'],['Mono','#3c3c3c','#ffffff'],['Neon','#3c145a','#ff50c8'],['Green','#1e4628','#ffc83c'],['Red','#501e1e','#ff783c'],['Slate','#5a5a6e','#fff0c8']])card"));
