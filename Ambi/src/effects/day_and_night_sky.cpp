#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Day and night sky
// The real sky outside: the sun and moon where they are now (from the time and the weather
// location), twilight colours, stars at night. Amount = scenery (hills, city, sea, desert),
// flag = fast forward (a day in two minutes).
class DaySky : public Effect {
  float ff = 0;  // seconds fast-forwarded
  static float wrap180(float a) { a = fmodf(a + 180.f, 360.f); if (a < 0) a += 360.f; return a - 180.f; }
  // altitude / azimuth (degrees, azimuth from north through east) of something at RA / dec
  static void altAz(double d, float lat, float lon, float ra, float dec, float& alt, float& az) {
    const float R = 0.01745329f;
    float gmst = fmodf((float)(280.46061837 + 360.98564736629 * d), 360.f);
    float ha = (gmst + lon - ra) * R, la = lat * R, de = dec * R;
    float sa = sinf(la) * sinf(de) + cosf(la) * cosf(de) * cosf(ha);
    alt = asinf(clampf(sa, -1.f, 1.f)) / R;
    az = atan2f(-sinf(ha) * cosf(de), cosf(la) * sinf(de) - sinf(la) * cosf(de) * cosf(ha)) / R;
    if (az < 0) az += 360.f;
  }
  static void eclToEq(double d, float lonEcl, float latEcl, float& ra, float& dec) {
    const float R = 0.01745329f, e = (float)(23.439 - 0.0000004 * d) * R, l = lonEcl * R, b = latEcl * R;
    ra = atan2f(sinf(l) * cosf(e) - tanf(b) * sinf(e), cosf(l)) / R;
    dec = asinf(sinf(b) * cosf(e) + cosf(b) * sinf(e) * sinf(l)) / R;
  }
  struct Sky { float sunAlt, sunAz, moonAlt, moonAz, phase; bool waxing; };
  Sky sky(const Params& p) const {
    double t = p.epoch ? (double)p.epoch + p.secFrac + ff : 1767225600.0 + ff;  // no time: a demo day
    double d = t / 86400.0 - 10957.5;  // days since J2000
    float lat = p.lat, lon = p.lon;
    if (!(lat == lat)) { lon = p.tzMin / 4.f; lat = (p.tzMin >= 480 && p.tzMin <= 780) ? -34.f : 45.f; }  // a guess from the time zone
    Sky s;
    const float R = 0.01745329f;
    float g = (float)fmod(357.529 + 0.98560028 * d, 360.0), q = (float)fmod(280.459 + 0.98564736 * d, 360.0);
    float L = q + 1.915f * sinf(g * R) + 0.020f * sinf(2 * g * R);
    float ra, dec;
    eclToEq(d, L, 0, ra, dec);
    altAz(d, lat, lon, ra, dec, s.sunAlt, s.sunAz);
    float Lm = (float)fmod(218.316 + 13.176396 * d, 360.0), Mm = (float)fmod(134.963 + 13.064993 * d, 360.0), F = (float)fmod(93.272 + 13.229350 * d, 360.0);
    float lm = Lm + 6.289f * sinf(Mm * R), bm = 5.128f * sinf(F * R);
    eclToEq(d, lm, bm, ra, dec);
    altAz(d, lat, lon, ra, dec, s.moonAlt, s.moonAz);
    float el = wrap180(lm - L);
    s.phase = 0.5f * (1.f - cosf(el * R));
    s.waxing = el > 0;
    return s;
  }
  float hz() const { return H * (W >= H ? 0.72f : 0.74f); }
  // where something at alt / az appears (facing the equator)
  void place(float alt, float az, float lat, float& x, float& y) const {
    float centre = lat < 0 ? 0.f : 180.f;
    // 260 degrees of horizon across the screen, so summer sunrise and sunset are both in view
    float da = wrap180(az - centre);
    x = W * 0.5f + da / 130.f * W * 0.5f;
    y = hz() - alt / 85.f * hz() * 0.95f;
  }
  struct Pal { float sat, lift; Col tint; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {{1.f, 0.f, {1, 1, 1}}, {1.4f, 0.f, {1, 1, 1}}, {0.7f, 0.18f, {1, 1, 1}}, {0.0f, 0.f, {0.7f, 0.85f, 1.1f}}, {1.f, 0.f, {1.15f, 0.95f, 0.75f}}, {1.f, 0.f, {0.8f, 0.95f, 1.15f}}, {0.45f, 0.1f, {1, 1, 1}}, {0.f, 0.f, {1, 1, 1}}};
    return P[i % NUM_PALETTES];
  }
  static Col grade(Col c, const Pal& P) {
    float l = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
    Col o = {l + (c.r - l) * P.sat, l + (c.g - l) * P.sat, l + (c.b - l) * P.sat};
    o = mix(o, {255, 255, 255}, P.lift);
    return {o.r * P.tint.r, o.g * P.tint.g, o.b * P.tint.b};
  }
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; ff = 0; }
  void step(float dt, const Params& p) override {
    T += dt;
    if (p.flag || !p.epoch) ff += dt * 2.f * 720.f;  // a day in two minutes
    else ff = 0;
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& PG = pal(p.palette);
    const Sky s = sky(p);
    float lat = p.lat;
    if (!(lat == lat)) lat = (p.tzMin >= 480 && p.tzMin <= 780) ? -34.f : 45.f;
    const float h = s.sunAlt, horizon = hz();
    float sx, sy, mx, my;
    place(s.sunAlt, s.sunAz, lat, sx, sy);
    place(s.moonAlt, s.moonAz, lat, mx, my);
    // sky colours by the sun's height
    auto at = [&](const float* hs, const Col* cs, int n) {
      if (h <= hs[0]) return cs[0];
      for (int i = 0; i + 1 < n; i++) if (h <= hs[i + 1]) return mix(cs[i], cs[i + 1], (h - hs[i]) / (hs[i + 1] - hs[i]));
      return cs[n - 1];
    };
    static const float HS[6] = {-18, -10, -4, 2, 10, 25};
    static const Col ZEN[6] = {{2, 3, 10}, {8, 10, 35}, {25, 35, 90}, {50, 90, 170}, {50, 110, 210}, {40, 110, 230}};
    static const Col HOR[6] = {{4, 5, 14}, {40, 25, 60}, {200, 90, 60}, {255, 170, 90}, {160, 200, 235}, {150, 200, 245}};
    const Col zen = at(HS, ZEN, 6), hor = at(HS, HOR, 6);
    const float glowA = smoothstepf(-14.f, -2.f, h) * (1.f - smoothstepf(10.f, 30.f, h));
    const float starA = 1.f - smoothstepf(-12.f, -3.f, h);
    const float light = smoothstepf(-8.f, 12.f, h);  // on the land
    for (int y = 0; y < (int)horizon + 1 && y < H; y++)
      for (int x = 0; x < W; x++) {
        float t = clampf((horizon - y) / horizon, 0.f, 1.f);
        Col c = mix(hor, zen, powf(t, 0.6f));
        // warm glow around the sun near the horizon
        float dx = (x + 0.5f - sx) / W, dy = (y + 0.5f - fmaxf(sy, horizon * 0.7f)) / H;
        c = add(c, mul({255, 120, 50}, glowA * 0.5f * expf(-(dx * dx * 6.f + dy * dy * 12.f))));
        out[y * W + x] = toRGB(grade(c, PG));
      }
    // stars (they turn with the sky)
    if (starA > 0.01f) {
      double t = p.epoch ? (double)p.epoch + ff : ff;
      float rot = (float)fmod(t / 86164.0, 1.0) * W * 3.f;
      for (int i = 0; i < 70; i++) {
        float x = fmodf(hash1(i * 3) * W * 3.f + rot, W * 3.f);
        if (x >= W) continue;
        float y = hash1(i * 3 + 1) * horizon * 0.95f;
        float b = (0.3f + 0.7f * hash1(i * 3 + 2)) * starA * (0.75f + 0.25f * sinf(T * 3.f + i));
        blendPx(out, W, H, (int)x, (int)y, grade({220, 225, 255}, PG), b * (y < horizon - 3 ? 1.f : 0.4f));
      }
    }
    // moon: a disc lit on one side
    if (s.moonAlt > -2.f && mx > -4 && mx < W + 4) {
      const float r = fmaxf(2.5f, fminf(W, H) * 0.045f);
      const float k = 1.f - 2.f * s.phase;  // terminator position
      for (int y = (int)(my - r - 1); y <= (int)(my + r + 1); y++)
        for (int x = (int)(mx - r - 1); x <= (int)(mx + r + 1); x++) {
          if (y >= horizon) continue;
          float dx = (x + 0.5f - mx) / r, dy = (y + 0.5f - my) / r, d2 = dx * dx + dy * dy;
          if (d2 > 1.f) continue;
          float half = sqrtf(1.f - dy * dy), lx = s.waxing ? dx : -dx;  // southern sky mirrors it, close enough
          bool lit = lx > k * half;
          const float edgeA = clampf((1.f - d2) * 4.f, 0.f, 1.f);
          if (lit) blendPx(out, W, H, x, y, grade({235, 232, 215}, PG), edgeA * (1.f - light * 0.4f));
          else blendPx(out, W, H, x, y, grade({90, 95, 110}, PG), edgeA * 0.25f * (1.f - light));  // earthshine, at night only
        }
      dot(out, W, H, mx, my, r * 2.5f, grade({60, 60, 70}, PG), s.phase * (1.f - light) * 0.5f, true);
    }
    // sun
    if (s.sunAlt > -2.f) {
      const float r = fmaxf(2.5f, fminf(W, H) * 0.055f);
      Col sc = mix({255, 120, 40}, {255, 245, 210}, smoothstepf(0.f, 15.f, h));
      dot(out, W, H, sx, sy, r * 3.f, grade(mul(sc, 0.35f), PG), 1.f, true);
      for (int y = (int)(sy - r - 1); y <= (int)(sy + r + 1); y++)
        for (int x = (int)(sx - r - 1); x <= (int)(sx + r + 1); x++) {
          if (y >= horizon) continue;
          float d = sqrtf((x + 0.5f - sx) * (x + 0.5f - sx) + (y + 0.5f - sy) * (y + 0.5f - sy));
          float a = clampf(r - d + 0.5f, 0.f, 1.f);
          if (a > 0) blendPx(out, W, H, x, y, grade(sc, PG), a);
        }
    }
    // scenery
    const int scene = optIndex(p.amount, 4);
    const float night = 1.f - light;
    for (int x = 0; x < W; x++) {
      float u = (float)x / W;
      if (scene == 0) {  // hills, two layers
        float far = horizon - H * 0.06f - H * 0.08f * noise1(u * 3.f + 1.f);
        float nearT = horizon + H * 0.04f - H * 0.10f * noise1(u * 2.2f + 7.f);
        for (int y = (int)far; y < H; y++) {
          if (y < 0) continue;
          bool nearL = y >= nearT;
          Col day = nearL ? Col{50, 120, 40} : Col{80, 130, 110};
          Col c = mix(nearL ? Col{3, 6, 4} : Col{6, 9, 14}, day, light);
          if (!nearL) c = mix(c, hor, 0.35f);
          out[y * W + x] = toRGB(grade(c, PG));
        }
      } else if (scene == 1) {  // city
        int bw = 5 + (int)(hash1((x / 7) * 5) * 4);
        int bi = x / 7;
        float bh = H * (0.10f + 0.22f * hash1(bi * 13 + 2));
        float top = horizon + H * 0.12f - bh;
        for (int y = (int)top; y < H; y++) {
          if (y < 0) continue;
          Col c = mix({4, 5, 10}, {90, 95, 110}, light * 0.8f);
          // windows: lit at night, some go out late
          int wx = x % 7, wy = (int)(y - top);
          if (wx >= 1 && wx < bw - 1 && wx % 2 == 1 && wy % 3 == 1 && y < H - 2) {
            float r = hash2(x, y);
            bool on = r < 0.55f * night + 0.05f && !(p.hour >= 1 && p.hour < 6 && r > 0.15f);
            if (on) c = mix(c, {255, 210, 120}, 0.9f);
          }
          out[y * W + x] = toRGB(grade(c, PG));
        }
        for (int y = (int)(horizon + H * 0.12f); y < H; y++) out[y * W + x] = toRGB(grade(mix({3, 3, 5}, {50, 50, 55}, light), PG));
      } else if (scene == 2) {  // sea with a path of light
        for (int y = (int)horizon; y < H; y++) {
          float t = (y - horizon) / fmaxf(1.f, H - horizon);
          Col water = mix(mul(hor, 0.7f), mul(zen, 0.6f), t);
          // glitter under the sun (or moon)
          float gx = s.sunAlt > -1.f ? sx : mx, gb = s.sunAlt > -1.f ? 1.f : (s.moonAlt > 0 ? 0.5f * s.phase : 0.f);
          float spread = 2.f + t * W * 0.12f;
          float wave = noise2(x * 0.5f, y * 1.3f + T * 1.5f);
          float gl = expf(-(x - gx) * (x - gx) / (spread * spread)) * (wave > 0.55f ? 1.f : 0.25f) * gb;
          Col c = add(water, mul(s.sunAlt > -1.f ? Col{255, 210, 140} : Col{200, 210, 230}, gl * 0.8f));
          out[y * W + x] = toRGB(grade(c, PG));
        }
      } else {  // desert dunes
        float d1 = horizon + H * 0.02f - H * 0.06f * noise1(u * 2.f + 3.f);
        float d2 = horizon + H * 0.12f - H * 0.08f * noise1(u * 1.5f + 11.f);
        for (int y = (int)d1; y < H; y++) {
          if (y < 0) continue;
          bool front = y >= d2;
          Col day = front ? Col{220, 150, 80} : Col{200, 140, 90};
          Col c = mix(front ? Col{8, 5, 4} : Col{12, 8, 10}, day, light);
          if (front) c = mul(c, 0.85f + 0.15f * ((x + y) % 5 == 0));
          else c = mix(c, hor, 0.25f);
          out[y * W + x] = toRGB(grade(c, PG));
        }
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(daysky, fx::effect<fx::DaySky>("daysky", "Day and night sky")
    .group("clocks", 20)
    .amount(0)
    .fixedSpeed()
    .card(R"card(clock:1,noSpeed:1,tog2:'Fast forward (a day in 2 minutes)',cl:['Night','Sky','Sun'],amt:'Scenery',amtOpts:['Hills','City','Sea','Desert'],pals:[['Natural','#2a5ab4','#ffaa50'],['Vivid','#1450f0','#ff7820'],['Pastel','#8caad2','#ffd2aa'],['Moonlight','#283c5a','#c8dcff'],['Warm','#5a5a8c','#ffb45a'],['Cool','#1e5ac8','#c8dcff'],['Faded','#6e82a0','#e6c8aa'],['Black and white','#3c3c3c','#dcdcdc']])card"));
