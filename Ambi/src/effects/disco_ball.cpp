#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Disco ball
// A close-up disco ball turning in the beams of three coloured spotlights: each mirror tile flashes as it
// turns to throw a spotlight's beam towards you. Amount = ball size, amount2 = tile size, flag = spots
// on the wall behind, flag2 = light rays, flag3 = the wire it hangs from.
// The tiles sit in rows of latitude, fewer to a row towards the poles, as on a real ball. A tile is
// flat, so all of it has one normal (its centre's, nudged a little at random as real tiles are): it
// flashes when that normal is near the half-way direction between a spotlight and the viewer.
class DiscoBall : public Effect {
  static const int MAXS = 160;
  struct Spot { float lon, lat, seed; };
  Spot s[MAXS];
  float rot = 0;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {  // the three spotlights
        {{255, 40, 200}, {40, 220, 255}, {255, 230, 60}},    // party
        {{255, 255, 255}, {220, 230, 255}, {255, 240, 220}}, // white
        {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}},             // red, green, blue
        {{255, 190, 110}, {255, 150, 60}, {255, 220, 170}},  // warm
        {{80, 120, 255}, {170, 80, 255}, {60, 220, 255}},    // cool
        {{255, 60, 160}, {170, 60, 255}, {255, 150, 220}},   // pink and violet
        {{255, 60, 0}, {255, 160, 0}, {255, 230, 80}},       // fire
        {{0, 255, 120}, {0, 200, 255}, {180, 255, 60}},      // green and cyan
    };
    return P[i % NUM_PALETTES];
  }
  static float pow64(float x) {  // x^64 by squaring
    x *= x; x *= x; x *= x; x *= x; x *= x; return x * x;
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; rot = 0;
    for (auto& k : s) { k.lon = rng.f() * 6.2832f; k.lat = (rng.f() - 0.5f) * 2.2f; k.seed = rng.f(); }
  }
  void step(float dt, const Params&) override { T += dt; rot += dt * 0.35f; if (rot > 6.2832f) rot -= 6.2832f; }
  void draw(RGB* out, const Params& p) override {
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const float m = (float)(W < H ? W : H);
    static const float SIZE[4] = {0.28f, 0.36f, 0.44f, 0.6f};
    const float R = m * SIZE[optIndex(p.amount, 4)];
    const float bx = W * 0.5f, by = H * 0.5f;
    static const int ROWS[3] = {18, 13, 9};  // rows of tiles from pole to pole
    const int rows = ROWS[optIndex(p.amount2, 3)];
    const float tile = 3.14159265f / rows;
    // the spotlights swing slowly; half-way vectors between each and the viewer (0, 0, 1)
    float hx[3], hy[3], hz[3];
    for (int i = 0; i < 3; i++) {
      const float a = i * 2.094f + fsin(T * 0.23f + i * 1.7f) * 0.6f;
      const float lx = fcos(a) * 0.75f, ly = fsin(a) * 0.75f, lz = 0.66f;
      const float nx = lx, ny = ly, nz = lz + 1.f, inv = fastRsqrt(nx * nx + ny * ny + nz * nz);
      hx[i] = nx * inv; hy[i] = ny * inv; hz[i] = nz * inv;
    }
    // the room: dark, with light rays from the ball turning slowly
    const bool rays = p.flag2;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        Col c = {2, 1, 4};
        if (rays) {
          const float dx = x + 0.5f - bx, dy = y + 0.5f - by;
          float a = fastAtan2(dy, dx) * 0.15915494f + rot * 0.1f;
          a -= floorf(a);
          const float q = a * 9.f;
          const int i = (int)q;
          const float band = fsin((q - i) * 3.14159265f);
          const float r = sqrtf(dx * dx + dy * dy) / m;
          c = add(c, mul(C[i % 3], 0.10f * band * band * band * band / (0.4f + r)));
        }
        out[y * W + x] = toRGB(c);
      }
    // spots thrown on the wall behind, sweeping round with the ball
    if (p.flag) {
      const float f = W * 0.5f;
      for (int i = 0; i < MAXS; i++) {
        const Spot& k = s[i];
        const float lon = k.lon + rot, cl = fcos(k.lat);
        const float dx = fsin(lon) * cl, dy = fsin(k.lat), dz = fcos(lon) * cl;
        if (dz < 0.15f) continue;
        const float x = bx + f * dx / dz, y = by - f * dy / dz * 0.8f;
        if (x < -3 || x > W + 3 || y < -3 || y > H + 3) continue;
        const float b = dz * (0.6f + 0.4f * fsin(T * 3.f + k.seed * 50.f));
        dot(out, W, H, x, y, 0.9f * m / 64.f + 0.4f, C[(int)(k.seed * 99.f) % 3], b * 0.8f, true);
      }
    }
    if (p.flag3) for (int y = 0; y < (int)(by - R); y++) blendPx(out, W, H, (int)bx, y, {70, 70, 80}, 1.f);
    // the ball
    const int x0 = (int)(bx - R - 1), x1 = (int)(bx + R + 1), y0 = (int)(by - R - 1), y1 = (int)(by + R + 1);
    const float iR = 1.f / R;
    for (int y = y0; y <= y1; y++) {
      if (y < 0 || y >= H) continue;
      for (int x = x0; x <= x1; x++) {
        if (x < 0 || x >= W) continue;
        const float nx = (x + 0.5f - bx) * iR, ny = (y + 0.5f - by) * iR, d2 = nx * nx + ny * ny;
        if (d2 >= 1.f) continue;
        const float nz = sqrtf(1.f - d2);
        // which tile: latitude row, then longitude (turning with the ball) in that row's count of tiles
        const float lat = fastAtan2(-ny, sqrtf(nx * nx + nz * nz));
        const float v = (lat + 1.5707963f) / tile;
        const int iv = (int)v;
        const float latC = (iv + 0.5f) * tile - 1.5707963f;
        const float clat = fcos(latC);
        const int n = (int)(2.f * rows * clat) + 1;  // tiles round this row
        float lon = fastAtan2(nx, nz) + rot;
        const float u = lon * n * 0.15915494f;
        const int iu = (int)floorf(u);
        const float fu = u - iu, fv = v - iv;
        const float edge = clampf((1.f - sqrtf(d2)) * R, 0.f, 1.f);
        Col c;
        if (fu < 0.14f || fv < 0.14f) c = {6, 6, 8};  // the gaps between tiles
        else {
          // the tile's normal: its centre's, nudged
          const int key = (iu % n + n) % n;
          const float lonC = (key + 0.5f) * 6.2832f / n - rot + (hash2f(key, iv, 3) - 0.5f) * 0.12f;
          const float la = latC + (hash2f(key, iv, 5) - 0.5f) * 0.12f;
          const float cl = fcos(la);
          const float tx = fsin(lonC) * cl, ty = -fsin(la), tz = fcos(lonC) * cl;
          // a dim grey from the room, varying tile to tile, and the spotlights' flashes
          c = mul({150, 150, 165}, 0.10f + 0.16f * hash2f(key, iv, 9) + 0.12f * fmaxf(tz, 0.f));
          for (int i = 0; i < 3; i++) {
            const float d = tx * hx[i] + ty * hy[i] + tz * hz[i];
            if (d > 0.9f) c = add(c, mul(C[i], 1.4f * pow64(d)));
          }
          if (hash2f(key, iv, (int)(T * 8.f)) > 0.985f) c = add(c, {160, 160, 170});  // a stray glint
        }
        blendPx(out, W, H, x, y, c, edge);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(disco_ball, fx::effect<fx::DiscoBall>("discoball", "Disco ball")
    .group("glow", 98)
    .amount(67)
    .amount2(50)
    .flag(1)
    .flag2(1)
    .flag3(1)
    .card(R"card(tog2:'Spots on the wall',tog3:'Light rays',tog4:'Wire',cc:['Spotlight 1','Spotlight 2','Spotlight 3'],cl:['Spotlight 1','Spotlight 2','Spotlight 3'],amt:'Ball size',amtOpts:['Small','Medium','Large','Fill the height'],amt2:'Tile size',amt2Opts:['Small','Medium','Large'],pals:[['Party','#ff28c8','#28dcff'],['White','#dce6ff','#ffffff'],['Red, green, blue','#ff0000','#0000ff'],['Warm','#ff963c','#ffdcaa'],['Cool','#5078ff','#3cdcff'],['Pink and violet','#aa3cff','#ff3ca0'],['Fire','#ff3c00','#ffe650'],['Green and cyan','#00ff78','#00c8ff']])card"));
