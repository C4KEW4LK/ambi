#include "../fx.h"
#include "planets.h"

namespace fx {

// ---------------------------------------------------------------- World map
// The whole world (flat, as a 2:1 map), lit as it is now: day where the sun is up, night with city
// lights where it is down, a soft band of twilight between, and the sun (and moon) over the places
// they are overhead. Worked out from the clock, so it needs no internet. Uses the globe's NASA maps.
// Amount = centre on (your location, Greenwich, the Pacific), amount2 = time (now, or a day a minute),
// flag = city lights, flag2 = sun and moon, flag3 = mark your location.
class WorldMap : public Effect {
  RGB* day = nullptr;       // the map at this size and centre, by day
  uint8_t* lights = nullptr;
  float* sinLat = nullptr;  // per row
  float* cosLat = nullptr;
  float* cosCol = nullptr;  // per column, this frame: cos(longitude - the sun's longitude)
  float lon0 = 1e9f, degPx = 1, latTop = 90;
  int look = -1;             // the palette the map was built with  // the map as drawn: centre longitude, degrees a pixel, top
  double lapse = 0;          // seconds added by the time-lapse
  float blink = 0;

  static Col tex(const uint16_t* m, float u, float v) {  // bilinear, u wraps
    u -= floorf(u / MAP_W) * MAP_W; v = clampf(v, 0.f, MAP_H - 1.001f);
    const int x0 = (int)u, y0 = (int)v, x1 = (x0 + 1) % MAP_W;
    const float fx = u - x0, fy = v - y0;
    auto c = [&](int x, int y) { const uint16_t p = m[y * MAP_W + x]; return Col{((p >> 11) & 31) * 8.226f, ((p >> 5) & 63) * 4.048f, (p & 31) * 8.226f}; };
    return mix(mix(c(x0, y0), c(x1, y0), fx), mix(c(x0, y0 + 1), c(x1, y0 + 1), fx), fy);
  }
  static float texL(const uint8_t* m, float u, float v) {
    u -= floorf(u / MAP_W) * MAP_W; v = clampf(v, 0.f, MAP_H - 1.001f);
    const int x0 = (int)u, y0 = (int)v, x1 = (x0 + 1) % MAP_W;
    const float fx = u - x0, fy = v - y0;
    return lerpf(lerpf(m[y0 * MAP_W + x0], m[y0 * MAP_W + x1], fx), lerpf(m[(y0 + 1) * MAP_W + x0], m[(y0 + 1) * MAP_W + x1], fx), fy);
  }
  // the map at this size, centred on longitude c: fills the height (or the width, if that needs more)
  void build(float c, int pal) {
    lon0 = c; look = pal;
    const float k = fminf((float)MAP_W / W, (float)MAP_H / H);  // map texels a pixel
    degPx = k * 360.f / MAP_W;
    latTop = H * degPx * 0.5f;
    for (int y = 0; y < H; y++) {
      const float lat = latTop - (y + 0.5f) * degPx;
      sinLat[y] = sinf(lat * 0.0174533f); cosLat[y] = cosf(lat * 0.0174533f);
      const float v = (90.f - lat) / 180.f * MAP_H - 0.5f;
      for (int x = 0; x < W; x++) {
        const float lon = c + (x + 0.5f - W * 0.5f) * degPx;
        const float u = (lon + 180.f) / 360.f * MAP_W - 0.5f;
        Col d = grade(tex(MAP_EARTH, u, v), pal);
        day[y * W + x] = {(uint8_t)clampf(d.r, 0, 255), (uint8_t)clampf(d.g, 0, 255), (uint8_t)clampf(d.b, 0, 255)};
        lights[y * W + x] = (uint8_t)(powf(texL(MAP_LIGHTS, u, v) / 255.f, 0.7f) * 255.f);
      }
    }
  }
  // the palettes: the map recoloured (always night and always day keep it natural)
  static Col grade(Col c, int pal) {
    const float l = c.r * 0.3f + c.g * 0.59f + c.b * 0.11f;
    switch (pal) {
      case 1: return {l + (c.r - l) * 1.5f, l + (c.g - l) * 1.5f, l + (c.b - l) * 1.6f};  // vivid
      case 2: return {l * 1.15f + 20, l * 0.95f + 10, l * 0.7f};                            // sepia
      case 3: return {l, l, l * 1.05f};                                                      // mono
      case 4: return {l * 0.35f, l * 0.75f + 20, l * 1.2f + 40};                             // blueprint
      case 5: return {l * 0.15f, l * 1.1f + 10, l * 0.3f};                                   // green screen
      default: return c;
    }
  }
  // where a body is overhead (latitude, longitude in degrees) from its right ascension and declination
  static void overhead(double raDeg, double decDeg, double gmst, float& lat, float& lon) {
    lat = (float)decDeg;
    double l = fmod(raDeg - gmst, 360.0);
    if (l > 180) l -= 360;
    if (l < -180) l += 360;
    lon = (float)l;
  }
  // low-precision sun and moon (good to about a degree): days since 2000-01-01 12:00 UTC
  static void sunMoon(double d, float& sLat, float& sLon, float& mLat, float& mLon) {
    const double R = 0.0174532925, eps = 23.439 * R;
    const double gmst = fmod(280.46061837 + 360.98564736629 * d, 360.0);
    const double g = fmod(357.529 + 0.98560028 * d, 360.0) * R, q = fmod(280.459 + 0.98564736 * d, 360.0);
    const double L = (q + 1.915 * sin(g) + 0.020 * sin(2 * g)) * R;
    overhead(atan2(cos(eps) * sin(L), cos(L)) / R, asin(sin(eps) * sin(L)) / R, gmst, sLat, sLon);
    const double Lm = fmod(218.316 + 13.176396 * d, 360.0) * R, Mm = fmod(134.963 + 13.064993 * d, 360.0) * R;
    const double Fm = fmod(93.272 + 13.229350 * d, 360.0) * R;
    const double lam = Lm + 6.289 * R * sin(Mm), bet = 5.128 * R * sin(Fm);
    const double ra = atan2(sin(lam) * cos(eps) - tan(bet) * sin(eps), cos(lam));
    const double dec = asin(sin(bet) * cos(eps) + cos(bet) * sin(eps) * sin(lam));
    overhead(ra / R, dec / R, gmst, mLat, mLon);
  }
  bool toScreen(float lat, float lon, float& x, float& y) const {
    float dl = lon - lon0;
    dl -= floorf((dl + 180.f) / 360.f) * 360.f;
    x = W * 0.5f + dl / degPx; y = (latTop - lat) / degPx;
    return x >= -3 && x < W + 3 && y >= -3 && y < H + 3;
  }

 public:
  ~WorldMap() { release(); }
  void release() override {
    free(day); free(lights); free(sinLat); free(cosLat); free(cosCol);
    day = nullptr; lights = nullptr; sinLat = cosLat = cosCol = nullptr; lon0 = 1e9f;
  }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0; lapse = 0;
    day = (RGB*)malloc(sizeof(RGB) * W * H); lights = (uint8_t*)malloc(W * H);
    sinLat = (float*)malloc(sizeof(float) * H); cosLat = (float*)malloc(sizeof(float) * H); cosCol = (float*)malloc(sizeof(float) * W);
  }
  void step(float dt, const Params& p) override {
    T += dt; blink += p.realDt;
    if (optIndex(p.amount2, 2) == 1) lapse += dt * 1440.0;  // a day a minute (at 1x speed)
    else lapse = 0;
  }
  void draw(RGB* out, const Params& p) override {
    if (!day || !lights || !sinLat || !cosLat || !cosCol) return;
    const int centre = optIndex(p.amount, 3);
    const bool here = !isnan(p.lat) && !isnan(p.lon);
    const float c = centre == 0 ? (here ? p.lon : 0.f) : centre == 1 ? 0.f : 180.f;
    const int pal = p.palette % NUM_PALETTES;
    if (c != lon0 || pal != look) build(c, pal);
    // the time: now, or a fixed moment while the clock isn't set
    const double ep = (p.epoch ? (double)p.epoch + p.secFrac : 1796460120.0) + lapse;
    const double d = ep / 86400.0 - 10957.5;
    float sLat, sLon, mLat, mLon;
    sunMoon(d, sLat, sLon, mLat, mLon);
    const float sd = sinf(sLat * 0.0174533f), cd = cosf(sLat * 0.0174533f);
    for (int x = 0; x < W; x++) cosCol[x] = cosf((lon0 + (x + 0.5f - W * 0.5f) * degPx - sLon) * 0.0174533f);
    const bool cities = p.flag;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int i = y * W + x;
        const float cz = sinLat[y] * sd + cosLat[y] * cd * cosCol[x];  // height of the sun, as a sine
        float dl = clampf((cz + 0.1f) * 5.f, 0.f, 1.f);                  // full day from 6 degrees up
        dl = pal == 6 ? 0.f : pal == 7 ? 1.f : dl * dl * (3.f - 2.f * dl);
        const RGB& m = day[i];
        const float lit = 0.07f + 0.93f * dl, tw = fmaxf(0.f, 1.f - fabsf(cz) * 10.f) * 0.25f;
        const float L = cities ? lights[i] * (1.f / 255.f) * (1.f - dl) * 1.6f : 0.f;
        out[i] = toRGB({m.r * lit + 255.f * L + 60.f * tw, m.g * lit + 185.f * L + 25.f * tw, m.b * (0.1f + 0.9f * dl) + 100.f * L});
      }
    float x, y;
    if (p.flag2) {
      if (toScreen(mLat, mLon, x, y)) { dot(out, W, H, x, y, 1.6f, {60, 60, 70}, 1.f, true); dot(out, W, H, x, y, 0.9f, {200, 205, 220}, 1.f, false); }
      if (toScreen(sLat, sLon, x, y)) { dot(out, W, H, x, y, 2.6f, {90, 70, 20}, 1.f, true); dot(out, W, H, x, y, 1.3f, {255, 235, 140}, 1.f, false); }
    }
    if (p.flag3 && here && toScreen(p.lat, p.lon, x, y)) {
      const float k = 0.5f + 0.5f * fsin(blink * 4.f);
      dot(out, W, H, x, y, 0.8f, {255, 60, 60}, 0.4f + 0.6f * k, false);
    }
  }
};

}  // namespace fx

FX_REGISTER(worldmap, fx::effect<fx::WorldMap>("worldmap", "World map")
    .group("clocks", 25)
    .amount(0)
    .amount2(0)
    .flag(1)
    .flag2(1)
    .flag3(1)
    .card(R"card(clock:1,tog2:'City lights',tog3:'Sun and moon',tog4:'Mark your location (the weather location)',cl:['Dark','Middle','Bright'],amt:'Centre on',amtOpts:['Your location','Greenwich','The Pacific'],amt2:'Time',amt2Opts:['Now','A day a minute'],pals:[['Natural','#1e3c78','#f0dcaa'],['Vivid','#0a32a0','#78c83c'],['Sepia','#5a4628','#ffe6b4'],['Mono','#323236','#e6e6eb'],['Blueprint','#0a1e50','#a0d2ff'],['Green screen','#002800','#64ff6e'],['Always night','#05050f','#ffbe64'],['Always day','#1e5ab4','#dcd2a0']])card"));
