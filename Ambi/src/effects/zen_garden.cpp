#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Zen garden
// A raked gravel garden, seen from a little above. Rocks (and a stone lantern or pagoda) are set down at
// random; then a rake works the gravel: pass after pass of straight (or wavy) lines across it, lifting
// clear of each rock, then a small rake circles every rock to leave rings round it. Each tine carves its
// own groove along the path the rake actually takes, with the small wobble of a hand, so neighbouring
// passes meet with slight seams as real ones do. After a long pause, a new garden.
// Between strokes the rake is carried, lifted, to where the next one starts. Once done the garden rests
// a while, then fades into a new one.
// Amount = rocks, amount2 = rake (wide, or the small one for everything), amount3 = how long the finished
// garden stays, amount4 = line size (groove spacing 2..6 px at 64 px high), flag = lantern, flag2 = pagoda,
// flag3 = wavy lines.
class ZenGarden : public Effect {
  static const int MAXO = 8;
  struct Obj { float cx, cy, r, hgt, tone; int kind; bool moss; };  // kind 0 rock, 1 lantern, 2 pagoda
  Obj ob[MAXO];
  int no = 0;
  int8_t* zone = nullptr;    // -2 under an object, -1 open gravel (lines), k: the ring zone of object k
  int8_t* hh = nullptr;      // gravel height -100..100
  int8_t* grain = nullptr;   // fixed speckle
  RGB* ovc = nullptr;        // objects drawn once a garden: colour...
  uint8_t* ova = nullptr;    // ...and cover (255 = the lantern's window, lit at drawing time)
  int16_t* obase = nullptr;  // ...and the y of that object's base on the ground (how near the viewer it stands)
  float curBase = 0;         // the object being drawn
  uint8_t* shade = nullptr;  // shadows on the gravel, 0..255 (255 = none)
  float s = 4, RZ = 12, SQ = 1.3f, k = 1;  // groove spacing, ring zone width, ground squash, scale
  // the strokes: lines across (band centre, direction), then a ring round each object
  int stroke = 0, nLines = 0, nTines = 4;
  float pos = 0, prev = 0;   // along the current stroke: x for lines, angle for rings
  float ph = 0, fade = 1;
  int phase = 0;             // 0 raking, 1 resting, 2 fading out, 3 fading in
  float wob[2 * 16];         // per line stroke: wobble phases
  float a0[MAXO];            // per ring: starting angle
  int pattern = 0;
  // carrying the rake to the next stroke: from (fx0, fy0) facing fa0, to the start of the stroke
  bool carry = false;
  float cpos = 0, clen = 1, fx0 = 0, fy0 = 0, fa0 = 0, fhalf = 0;
  int fnt = 4;
  int sizeIdx = -1;          // the Line size the garden was laid out with

  float lineY(int li, float x) const {
    const float band = nTines * s;
    const float yc = (li + 0.5f) * band;
    float y = yc + 0.35f * k * fsin(x * 0.09f / k + wob[2 * li]) + 0.25f * k * fsin(x * 0.23f / k + wob[2 * li + 1]);
    if (pattern == 1) y += s * 0.8f * fsin(x * 6.2831853f / (W * 0.5f));
    return y;
  }
  static float profile(float across, float sp, int n) {  // a groove under each tine, ridges between
    const float u = across / sp + (n - 1) * 0.5f;
    return -fcos(u * 6.2831853f);
  }
  void stampLine(int li, float xa, float xb) {
    const int dir = li % 2 == 0 ? 1 : -1;
    (void)dir;
    const float half = nTines * s * 0.5f;
    for (int x = (int)floorf(fminf(xa, xb)); x <= (int)floorf(fmaxf(xa, xb)); x++) {
      if (x < 0 || x >= W) continue;
      const float yc = lineY(li, x + 0.5f);
      for (int y = (int)(yc - half - 1); y <= (int)(yc + half + 1); y++) {
        if (y < 0 || y >= H) continue;
        const int i = y * W + x;
        if (zone[i] != -1) continue;
        const float a = y + 0.5f - yc;
        if (fabsf(a) > half) continue;
        hh[i] = (int8_t)(100.f * profile(a, s, nTines));
      }
    }
  }
  void stampRing(int o, float aa, float ab) {
    const Obj& b = ob[o];
    const float rc = b.r + RZ * 0.5f, half = RZ * 0.5f;
    const int x0 = (int)(b.cx - b.r - RZ - 1), x1 = (int)(b.cx + b.r + RZ + 1);
    const int y0 = (int)(b.cy - (b.r + RZ) / SQ - 1), y1 = (int)(b.cy + (b.r + RZ) / SQ + 1);
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < H; y++)
      for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < W; x++) {
        const int i = y * W + x;
        if (zone[i] != o) continue;
        const float dx = x + 0.5f - b.cx, dy = (y + 0.5f - b.cy) * SQ;
        float rel = atan2f(dy, dx) - a0[o];
        while (rel < 0) rel += 6.2831853f;
        while (rel >= 6.2831853f) rel -= 6.2831853f;
        if (!((rel >= aa && rel <= ab) || (rel + 6.2831853f >= aa && rel + 6.2831853f <= ab))) continue;
        const float a = sqrtf(dx * dx + dy * dy) - rc;
        if (fabsf(a) > half) continue;
        hh[i] = (int8_t)(100.f * profile(a, s, 3));
      }
  }
  void layout(const Params& p) {
    k = (W < H ? W : H) / 64.f; SQ = 1.3f;  // by the shorter side: the same sizes on a wide or a tall panel
    sizeIdx = optIndex(p.amount4, 5);
    s = fmaxf(2.f, (2 + sizeIdx) * ((W < H ? W : H) >= 48 ? k : 0.75f));  // groove spacing: 2..6 px at 64 px high
    RZ = 3 * s;  // one pass of the small rake
    static const int NR[5] = {2, 3, 4, 5, 6};
    const int rocks = NR[optIndex(p.amount, 5)];
    nTines = optIndex(p.amount2, 2) == 1 ? 3 : 4;
    pattern = p.flag3 ? 1 : 0;
    int kinds[MAXO], nk = 0;
    if (p.flag) kinds[nk++] = 1;
    if (p.flag2) kinds[nk++] = 2;
    for (int i = 0; i < rocks && nk < MAXO; i++) kinds[nk++] = 0;
    no = 0;
    for (int n = 0; n < nk; n++) {
      for (int tries = 0; tries < 300; tries++) {
        const float r = kinds[n] ? 5.f * k : (float)(int)(3 + rng.f() * 5) * k;
        const float cx = W * 0.08f + rng.f() * W * 0.84f, cy = H * 0.28f + rng.f() * H * 0.6f;
        bool ok = true;
        for (int m = 0; m < no && ok; m++)
          if (hypotf(cx - ob[m].cx, (cy - ob[m].cy) * SQ) < r + ob[m].r + 2 * RZ + 2) ok = false;
        if (!ok) continue;
        ob[no++] = {cx, cy, r, kinds[n] ? 16.f * k : r * (1.1f + 0.6f * rng.f()), 0.8f + 0.35f * rng.f(), kinds[n], rng.f() < 0.5f};
        break;
      }
    }
    // zones, smooth gravel, shadows and the objects themselves
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int i = y * W + x;
        float bd = 1e9f; int best = -1;
        for (int m = 0; m < no; m++) {
          const float d = hypotf(x + 0.5f - ob[m].cx, (y + 0.5f - ob[m].cy) * SQ) - ob[m].r;
          if (d < bd) { bd = d; best = m; }
        }
        zone[i] = (int8_t)(bd < 0 ? -2 : bd < RZ ? best : -1);
        hh[i] = (int8_t)(25.f * (noise2(x / (9.f * k), y / (9.f * k)) - 0.5f));
        grain[i] = (int8_t)(rng.f() * 2 * 5 - 5);
        ova[i] = 0; shade[i] = 255;
      }
    for (int m = 0; m < no; m++) {  // shadows, down and to the right
      const Obj& b = ob[m];
      for (int y = (int)(b.cy - b.r); y <= (int)(b.cy + b.r * 1.2f) + 2; y++)
        for (int x = (int)(b.cx - b.r); x <= (int)(b.cx + b.r * 2.f) + 2; x++) {
          if (x < 0 || y < 0 || x >= W || y >= H) continue;
          const float d = hypotf(x + 0.5f - b.cx - b.r * 0.5f, (y + 0.5f - b.cy - 1) * SQ * 1.1f);
          if (d < b.r + 1.5f * k) shade[y * W + x] = (uint8_t)fminf(shade[y * W + x], d < b.r ? 184 : 220);
        }
    }
    int order[MAXO];
    for (int m = 0; m < no; m++) order[m] = m;
    for (int a = 1; a < no; a++) for (int b = a; b > 0 && ob[order[b]].cy < ob[order[b - 1]].cy; b--) { int t = order[b]; order[b] = order[b - 1]; order[b - 1] = t; }
    for (int n = 0; n < no; n++) drawObj(ob[order[n]]);
    // the strokes
    nLines = (int)ceilf(H / (nTines * s));
    if (nLines > 16) nLines = 16;
    for (int i = 0; i < 2 * nLines; i++) wob[i] = rng.f() * 6.28f;
    for (int m = 0; m < no; m++) a0[m] = rng.f() * 6.28f;
    stroke = 0; startStroke(); carry = false;
  }
  void put(int x, int y, Col c, uint8_t a) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    ovc[y * W + x] = {(uint8_t)clampf(c.r, 0, 255), (uint8_t)clampf(c.g, 0, 255), (uint8_t)clampf(c.b, 0, 255)};
    ova[y * W + x] = a;
    obase[y * W + x] = (int16_t)curBase;
  }
  // draw the objects again over the rake where they stand in front of it: in the box x0..x1, y0..y1,
  // every object pixel whose base is further down the screen (nearer) than ground
  void objectsOver(RGB* out, float x0, float y0, float x1, float y1, float ground, float glow) const {
    const int xa = (int)fmaxf(0.f, x0 - 2.f), xb = (int)fminf(W - 1.f, x1 + 2.f);
    const int ya = (int)fmaxf(0.f, y0 - 2.f), yb = (int)fminf(H - 1.f, y1 + 2.f);
    for (int y = ya; y <= yb; y++)
      for (int x = xa; x <= xb; x++) {
        const int i = y * W + x;
        if (!ova[i] || obase[i] <= ground) continue;
        if (ova[i] == 255) { out[i] = toRGB(mul({255.f * glow, 185.f * glow, 90.f * glow}, fade)); continue; }
        const Col now = {(float)out[i].r, (float)out[i].g, (float)out[i].b};
        const Col obj = mul({(float)ovc[i].r, (float)ovc[i].g, (float)ovc[i].b}, fade);
        out[i] = toRGB(mix(now, obj, ova[i] * (1.f / 254.f)));
      }
  }
  void drawObj(const Obj& o) {
    curBase = o.cy + 2.f;  // its foot (the rock's ellipsoid reaches o.cy + 1.5)
    if (o.kind == 0) {  // a rock: an upright ellipsoid, lit from the upper left, mottled, perhaps mossy
      const float a = o.r + 0.5f, b = o.hgt * 0.5f + 1, ccy = o.cy + 1.5f - b;
      const float L[3] = {-0.47f, -0.66f, 0.58f};
      const float off = rng.f() * 50;
      for (int y = (int)(ccy - b) - 1; y <= (int)(ccy + b) + 1; y++)
        for (int x = (int)(o.cx - a) - 1; x <= (int)(o.cx + a) + 1; x++) {
          const float u = (x + 0.5f - o.cx) / a, v = (y + 0.5f - ccy) / b, e = u * u + v * v;
          if (e > 1.f) continue;
          const float nz = sqrtf(1 - e);
          const float lit = 0.32f + 0.85f * fmaxf(0.f, u * L[0] + v * L[1] + nz * L[2]);
          const float tex = 0.85f + 0.3f * fbm2(x / (2.5f * k) + off, y / (2.5f * k), 2);
          Col c = mul({118, 114, 108}, o.tone * lit * tex);
          if (o.moss && v < -0.25f && noise2(x / (1.7f * k) + off + 50, y / (1.7f * k)) > 0.45f) c = mix(c, {70 * lit, 105 * lit, 45 * lit}, 0.7f);
          const float edge = clampf((1.f - sqrtf(e)) * fminf(a, b) + 0.5f, 0.f, 1.f);
          put(x, y, c, (uint8_t)(edge * 254));
        }
      return;
    }
    static const char* LANTERN[15] = {"    ##    ", "  ######  ", " ######## ", "##########", "  #oooo#  ", "  #oooo#  ",
                                      "  ######  ", " ######## ", "   ####   ", "   ####   ", "   ####   ", "   ####   ",
                                      "  ######  ", " ######## ", " ######## "};
    static const char* PAGODA[15] = {"    #     ", "    #     ", "   ###    ", " ######## ", "  ######  ", "  ##o###  ",
                                     " ######## ", "  ######  ", "  ######  ", "##########", "  ######  ", "  ######  ",
                                     "   ####   ", "  ######  ", " ######## "};
    const char* const* art = o.kind == 1 ? LANTERN : PAGODA;
    const int sc = k >= 1.5f ? (int)(k + 0.5f) : 1;
    const int ox = (int)o.cx - 5 * sc, oy = (int)o.cy + 1 - 15 * sc;
    for (int j = 0; j < 15; j++)
      for (int i = 0; i < 10; i++) {
        const char ch = art[j][i];
        if (ch == ' ') continue;
        for (int yy = 0; yy < sc; yy++)
          for (int xx = 0; xx < sc; xx++) {
            const int x = ox + i * sc + xx, y = oy + j * sc + yy;
            if (ch == 'o') { put(x, y, {255, 185, 90}, 255); continue; }
            const float lit = i < 4 ? 1.15f : i < 7 ? 0.95f : 0.75f;
            put(x, y, mul({125, 122, 115}, lit * (0.9f + 0.2f * hash2f(x, y, 3))), 254);
          }
      }
  }
  void startStroke() { pos = prev = 0; }
  // where the rake is on stroke st at pos along it: centre, direction, half width, tines
  bool pose(int st, float at, float& cx, float& cy, float& tx, float& ty, float& half, int& nt) const {
    if (st < nLines) {
      const int dir = st % 2 == 0 ? 1 : -1;
      half = nTines * s * 0.5f;
      cx = dir > 0 ? at - half - 2 : W + half + 2 - at; cy = lineY(st, cx);
      tx = (float)dir; ty = 0; nt = nTines;
      return true;
    }
    const int o = st - nLines;
    if (o >= no) return false;
    const float rc = ob[o].r + RZ * 0.5f, an = a0[o] + at;
    cx = ob[o].cx + fcos(an) * rc; cy = ob[o].cy + fsin(an) * rc / SQ;
    tx = -fsin(an); ty = fcos(an) / SQ;
    const float l = sqrtf(tx * tx + ty * ty); tx /= l; ty /= l;
    half = RZ * 0.5f; nt = 3;
    return true;
  }
  // a stroke is done: carry the rake from where it is to the start of the next one (if there is one)
  void nextStroke() {
    float cx, cy, tx, ty, half; int nt;
    const bool had = pose(stroke, pos, cx, cy, tx, ty, half, nt);
    stroke++; startStroke();
    float nx, ny, ntx, nty, nh; int nn;
    if (!had || !pose(stroke, 0, nx, ny, ntx, nty, nh, nn)) return;
    fx0 = cx; fy0 = cy; fa0 = atan2f(ty, tx); fhalf = half; fnt = nt;
    clen = hypotf(nx - cx, ny - cy); cpos = 0;
    carry = clen > 1.f;
  }
  // advance the rake by dist; true when every stroke is done
  bool rake(float dist) {
    if (carry) { cpos += dist * 1.5f; if (cpos >= clen) carry = false; return false; }  // a little quicker, lifted
    if (stroke < nLines) {
      const int li = stroke, dir = li % 2 == 0 ? 1 : -1;
      const float half = nTines * s * 0.5f, len = W + 2 * half + 4;
      prev = pos; pos = fminf(len, pos + dist);
      const float xa = dir > 0 ? prev - half - 2 : W + half + 2 - prev, xb = dir > 0 ? pos - half - 2 : W + half + 2 - pos;
      stampLine(li, xa, xb);
      if (pos >= len) nextStroke();
      return false;
    }
    const int o = stroke - nLines;
    if (o >= no) return true;
    const float rc = ob[o].r + RZ * 0.5f, end = 6.2831853f * 1.06f;
    prev = pos; pos = fminf(end, pos + dist / rc);
    stampRing(o, prev, pos);
    if (pos >= end) nextStroke();
    return false;
  }
  struct Pal { Col sand; };
  static Col sandCol(int i) {
    static const Col P[NUM_PALETTES] = {{206, 192, 158}, {225, 225, 218}, {150, 150, 148}, {222, 185, 120},
                                        {190, 110, 80}, {80, 82, 90}, {120, 135, 165}, {225, 185, 180}};
    return P[i % NUM_PALETTES];
  }

 public:
  ~ZenGarden() { release(); }
  void release() override {
    free(zone); free(hh); free(grain); free(ovc); free(ova); free(shade); free(obase);
    zone = hh = grain = nullptr; ovc = nullptr; ova = shade = nullptr; obase = nullptr;
  }
  bool atBreak() const override { return phase == 1; }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
    zone = (int8_t*)malloc(W * H); hh = (int8_t*)malloc(W * H); grain = (int8_t*)malloc(W * H);
    ovc = (RGB*)malloc(sizeof(RGB) * W * H); ova = (uint8_t*)malloc(W * H); shade = (uint8_t*)malloc(W * H);
    obase = (int16_t*)malloc(sizeof(int16_t) * W * H);
    no = -1; phase = 0; fade = 1;
  }
  void step(float dt, const Params& p) override {
    if (!zone || !hh || !grain || !ovc || !ova || !shade || !obase) return;
    T += dt;
    if (no < 0) { layout(p); phase = 3; ph = 0; }
    if (optIndex(p.amount4, 5) != sizeIdx && phase != 2) { phase = 2; ph = 0; }  // new Line size: fade into a new garden
    switch (phase) {
      case 0: {
        const float speed = 20.f * k;  // px a second along the stroke
        if (rake(speed * dt)) { phase = 1; ph = 0; }
        break;
      }
      case 1: {  // resting: for the chosen time (real time, whatever the speed)
        static const float REST[5] = {40.f, 120.f, 300.f, 900.f, 3600.f};
        ph += p.realDt > 0 ? p.realDt : dt;
        if (ph > REST[optIndex(p.amount3, 5)]) { phase = 2; ph = 0; }
        break;
      }
      case 2: ph += dt; fade = fmaxf(0.f, 1.f - ph / 1.5f); if (ph > 1.5f) { layout(p); phase = 3; ph = 0; } break;
      case 3: ph += dt; fade = fminf(1.f, ph / 1.5f); if (ph > 1.5f) { phase = 0; fade = 1; } break;
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (!zone || !obase || no < 0) { for (int i = 0; i < W * H; i++) out[i] = {0, 0, 0}; return; }
    const Col sand = sandCol(p.palette);
    const float glow = 0.8f + 0.2f * fsin(T * 7.f) * fsin(T * 3.1f);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int i = y * W + x;
        if (ova[i] == 255) { out[i] = toRGB(mul({255.f * glow, 185.f * glow, 90.f * glow}, fade)); continue; }
        const int up = y > 0 ? hh[i - W] : hh[i], dn = y < H - 1 ? hh[i + W] : hh[i];
        const int lf = x > 0 ? hh[i - 1] : hh[i], rt = x < W - 1 ? hh[i + 1] : hh[i];
        const float sh = ((up - dn) + 0.4f * (lf - rt)) * 0.01f;
        // lit by its slope, and a little darker down in a groove (which is all that shows on the finest lines,
        // where a pixel's neighbours above and below sit at the same height)
        const float f = (1.f + 0.09f * sh + 0.0008f * hh[i]) * shade[i] * (1.f / 255.f);
        const float gr = grain[i];
        Col c = {sand.r * f + gr, sand.g * f + gr, sand.b * f + gr};
        if (ova[i]) c = mix(c, {(float)ovc[i].r, (float)ovc[i].g, (float)ovc[i].b}, ova[i] * (1.f / 254.f));
        out[i] = toRGB(mul(c, fade));
      }
    if (phase != 0) return;
    // the rake: a bar across its path with tines, the handle trailing behind and up
    const Col wood = mul({150, 100, 55}, fade), tine = mul({90, 60, 35}, fade);
    float cx, cy, tx, ty, half; int nt;
    if (!pose(stroke, pos, cx, cy, tx, ty, half, nt)) return;
    if (carry) {  // on its way there: turning round to face the next stroke as it goes
      const float t = smoothstepf(0.f, 1.f, cpos / clen);
      cx = lerpf(fx0, cx, t); cy = lerpf(fy0, cy, t);
      float da = atan2f(ty, tx) - fa0;
      while (da > 3.14159265f) da -= 6.2831853f;
      while (da < -3.14159265f) da += 6.2831853f;
      const float an = fa0 + da * t;
      tx = fcos(an); ty = fsin(an);
      half = lerpf(fhalf, half, t);
      if (t < 0.5f) nt = fnt;
    }
    const float nx = -ty, ny = tx;  // across the path (squashed a little on the ground)
    blendLine(out, W, H, cx - nx * half, cy - ny * half / SQ, cx + nx * half, cy + ny * half / SQ, wood, 1.f);
    blendLine(out, W, H, cx - nx * half + tx * 0.5f, cy - ny * half / SQ, cx + nx * half + tx * 0.5f, cy + ny * half / SQ, wood, 1.f);
    for (int j = 0; j < nt; j++) {
      const float a = (j - (nt - 1) * 0.5f) * s;
      splat4(out, W, H, cx + nx * a + tx * 1.2f, cy + ny * a / SQ + ty * 1.2f, tine, 0.9f);
    }
    // the bar and tines lie on the gravel: any object drawn over them stands nearer, so hides them
    const float bw = fabsf(nx) * half + 2.f, bh = fabsf(ny) * half / SQ + 2.f;
    objectsOver(out, cx - bw, cy - bh, cx + bw, cy + bh, -1e9f, glow);
    // the handle rises from where the rake meets the gravel: hidden by the objects standing in front of that
    const float hx = cx - tx * 12.f * k + 3.f * k, hy = cy - ty * 12.f * k - 10.f * k;
    blendLine(out, W, H, cx, cy, hx, hy, wood, 1.f);
    objectsOver(out, fminf(cx, hx), fminf(cy, hy), fmaxf(cx, hx), fmaxf(cy, hy), cy, glow);
  }
};

}  // namespace fx

FX_REGISTER(zengarden, fx::effect<fx::ZenGarden>("zengarden", "Zen garden")
    .group("nature", 70)
    .amount(50)
    .amount2(0)
    .amount3(0)
    .amount4(50)
    .flag(1)
    .flag2(0)
    .card(R"card(tog2:'Stone lantern',tog3:'Stone pagoda',cl:['Shadow','Gravel','Highlights'],amt:'Rocks',amtOpts:['2','3','4','5','6'],amt2:'Rake',amt2Opts:['Wide rake for the lines','Small rake for everything'],tog4:'Wavy lines',amt3:'New garden after',amt3Opts:['40 s','2 min','5 min','15 min','1 hour'],amt4:'Line size',amt4Opts:['2 px','3 px','4 px','5 px','6 px'],pals:[['Pale sand','#a08c64','#cec09e'],['White gravel','#b4b4aa','#e1e1da'],['Grey gravel','#6e6e6c','#969694'],['Golden sand','#a07840','#deb978'],['Red earth','#82462e','#be6e50'],['Dark slate','#32343a','#50525a'],['Moonlit','#4a5670','#7887a5'],['Pink sand','#a87870','#e1b9b4']])card"));
