#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Mirror ball
// A mirror ball turning slowly near the ceiling, throwing spots of light round a dark room. Amount =
// how many spots, amount2 = spot size, flag = show the ball, flag2 = twinkle (spots flicker as the
// mirrors catch the light).
// Each mirror sends a beam in a fixed direction from the ball (a latitude and longitude); the ball turns
// about the vertical, so a beam's longitude grows with time. Beams heading towards the wall in front
// (the screen) land at the point where that direction meets it, so spots sweep across, faster and
// fainter towards the sides, and slide off at the edges.
class MirrorBall : public Effect {
  static const int MAXS = 360;
  struct Spot { float lon, lat, seed; };
  Spot s[MAXS];
  int ns = 0;
  float rot = 0;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 255, 255}, {230, 240, 255}, {255, 245, 230}},  // white
        {{255, 210, 150}, {255, 190, 120}, {255, 230, 190}},  // warm
        {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}},              // rainbow (each spot its own hue)
        {{255, 40, 200}, {40, 220, 255}, {255, 230, 40}},     // party: magenta, cyan, yellow
        {{80, 140, 255}, {150, 200, 255}, {60, 90, 255}},     // blue
        {{255, 90, 200}, {255, 160, 230}, {200, 80, 255}},    // pink
        {{255, 200, 90}, {255, 230, 160}, {255, 170, 60}},    // gold
        {{80, 255, 140}, {160, 255, 200}, {60, 220, 255}},    // green
    };
    return P[i % NUM_PALETTES];
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; rot = 0; ns = 0;
    // rows of mirrors from the bottom of the ball to the top, fewer towards the poles, each a little jittered
    const int rows = 13;
    for (int j = 0; j < rows && ns < MAXS; j++) {
      const float lat = -1.2f + 2.4f * (j + 0.5f) / rows;  // radians, about +-69 degrees
      const int n = (int)(34.f * fcos(lat)) + 1;
      for (int i = 0; i < n && ns < MAXS; i++) {
        Spot& k = s[ns++];
        k.lon = 6.2832f * (i + 0.3f * (rng.f() - 0.5f)) / n + j * 0.7f;
        k.lat = lat + 0.04f * (rng.f() - 0.5f);
        k.seed = rng.f();
      }
    }
  }
  void step(float dt, const Params&) override { T += dt; rot += dt * 0.25f; if (rot > 6.2832f) rot -= 6.2832f; }
  void draw(RGB* out, const Params& p) override {
    memset(out, 0, sizeof(RGB) * W * H);
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const bool rainbow = !p.direct && p.palette % NUM_PALETTES == 2;
    const float m = (float)(W < H ? W : H);
    const float bx = W * 0.5f, by = m * 0.26f, br = m * 0.15f;  // the ball
    const float f = W * 0.42f;  // the wall's distance, in pixels: how spread out the spots are
    const float rs = (0.5f + 1.6f * p.amount2) * m / 64.f;  // spot radius
    // a dim glow of scattered light in the room
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const float dx = (x - bx) / W, dy = (y - by) / H;
        const float g = 0.07f * fmaxf(0.f, 1.f - 1.6f * sqrtf(dx * dx + dy * dy));  // up to 7 %
        out[y * W + x] = toRGB(mul(C[0], g));
      }
    for (int i = 0; i < ns; i++) {
      const Spot& k = s[i];
      if (k.seed > p.amount) continue;  // the slider picks how many
      const float lon = k.lon + rot, cl = fcos(k.lat);
      const float dx = fsin(lon) * cl, dy = fsin(k.lat), dz = fcos(lon) * cl;
      if (dz < 0.12f) continue;  // heading for the side walls or behind
      const float iz = 1.f / dz;
      const float x = bx + f * dx * iz, y = by - f * dy * iz * 0.85f;
      if (x < -4 || x > W + 4 || y < -4 || y > H + 4) continue;
      float b = dz * dz;  // fainter (and more spread) at a slant
      if (p.flag2) b *= 0.55f + 0.45f * fsin(T * (3.f + 4.f * k.seed) + k.seed * 40.f);
      const Col c = rainbow ? hueCol(k.seed * 7.f) : C[(int)(k.seed * 300.f) % 3];
      const float r = rs * (0.7f + 0.5f * iz * 0.5f);
      dot(out, W, H, x, y, r * 1.8f, mul(c, 0.25f), b, true);
      dot(out, W, H, x, y, r, c, b, true);
    }
    if (p.flag) {
      // the wire it hangs from, and the ball: mirror tiles in a grid of latitude and longitude, each
      // catching the light by its own amount, a few glinting
      for (int y = 0; y < (int)(by - br); y++) blendPx(out, W, H, (int)bx, y, {60, 60, 70}, 1.f);
      const int x0 = (int)(bx - br - 1), x1 = (int)(bx + br + 1), y0 = (int)(by - br - 1), y1 = (int)(by + br + 1);
      const float tile = 0.26f;  // radians a tile
      for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
          const float nx = (x + 0.5f - bx) / br, ny = (y + 0.5f - by) / br, d2 = nx * nx + ny * ny;
          if (d2 >= 1.f) continue;
          const float nz = sqrtf(1.f - d2);
          const float lat = fastAtan2(-ny, sqrtf(nx * nx + nz * nz));
          const float lon = fastAtan2(nx, nz) + rot;
          const float u = lon / tile, v = lat / tile;
          const int iu = (int)floorf(u), iv = (int)floorf(v);
          const float fu = u - iu, fv = v - iv;
          const bool grout = fu < 0.12f || fv < 0.12f;
          const float h = hash2f(iu & 63, iv, 7);
          float lum = grout ? 0.08f : 0.18f + 0.45f * h * (0.4f + 0.6f * nz);
          if (!grout && hash2f(iu & 63, iv, (int)(T * 6.f)) > 0.96f) lum = 1.f;  // a glint
          const float edge = clampf((1.f - sqrtf(d2)) * br, 0.f, 1.f);
          blendPx(out, W, H, x, y, mul(mix({200, 205, 215}, C[0], 0.3f), lum), edge);
        }
    }
  }
};

}  // namespace fx

FX_REGISTER(mirror_ball, fx::effect<fx::MirrorBall>("mirrorball", "Mirror ball")
    .group("glow", 98)
    .amount(60)
    .amount2(40)
    .flag(1)
    .flag2(1)
    .card(R"card(tog2:'Show the ball',tog3:'Twinkle',cc:['Colour 1','Colour 2','Colour 3'],cl:['Colour 1','Colour 2','Colour 3'],amt:'Spots',amt2:'Spot size',pals:[['White','#c8c8d2','#ffffff'],['Warm','#ffbe78','#ffe6be'],['Rainbow','#ff0000','#0000ff'],['Party','#ff28c8','#28dcff'],['Blue','#3c5aff','#96c8ff'],['Pink','#c850ff','#ff5ac8'],['Gold','#ffaa3c','#ffe6a0'],['Green','#3cdcff','#50ff8c']])card"));
