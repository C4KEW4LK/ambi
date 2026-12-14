#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Ant farm
// A slice of soil between two panes of glass. Ants dig tunnels and chambers down from the surface,
// carrying each grain up and dropping it on a mound outside. Amount = number of ants, amount2 = when the
// farm starts again (a quarter dug, half dug, never), flag = wooden frame.
// An ant digging heads down the tunnels to a dead end and digs on in the direction that tunnel was dug,
// wandering a little; now and then it starts a branch from a tunnel's side instead. Sometimes a tunnel's
// end becomes a chamber: an oval round it that any ant passing next to it digs out. Carrying a grain it
// heads up by the shortest way through the tunnels (a distance field from the surface, worked out again
// whenever a grain is dug), out onto the surface and a little way along, and drops it.
class AntFarm : public Effect {
  enum { SOIL = 0, DUG = 1, AIR = 2 };
  enum { GOING = 0, DIGGING = 1, CARRYING = 2, DROPPING = 3 };
  static const int MAXA = 40;
  struct Ant { int x, y, dir, state, ent, dropX; float t; Col grain; };
  struct Chamber { int x, y, rx, ry, left; };  // an oval being hollowed out; left: soil cells still to dig
  static const int MAXC = 6;
  Chamber ch[MAXC];
  Ant A[MAXA];
  uint8_t* cell = nullptr;
  uint8_t* cdir = nullptr;  // the way each tunnel cell was dug (0..7)
  int16_t* far = nullptr;   // steps up to the surface through the tunnels
  uint16_t* queue = nullptr;
  uint8_t* mound = nullptr; // grains piled in each column
  int sky = 8, ents[3], nEnt = 2, dugCount = 0, soilCount = 1;
  bool fieldDirty = true;
  float restart = 0;        // > 0: fading out to start again
  uint32_t soilSeed = 1;
  static const int DX[8], DY[8];
  struct Pal { Col soil, soil2, tunnel, ant, sky; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{200, 160, 100}, {150, 105, 60}, {55, 35, 20}, {170, 40, 20}, {40, 80, 140}},     // sand
        {{110, 75, 45}, {70, 45, 25}, {30, 18, 10}, {160, 50, 25}, {60, 110, 170}},       // garden soil
        {{60, 150, 220}, {30, 100, 190}, {10, 40, 90}, {200, 50, 30}, {10, 20, 50}},      // blue gel
        {{90, 220, 120}, {40, 170, 80}, {10, 60, 30}, {200, 40, 30}, {10, 30, 20}},       // green gel
        {{200, 90, 50}, {150, 55, 30}, {95, 45, 28}, {10, 5, 3}, {150, 110, 80}},         // red clay (black ants)
        {{170, 170, 165}, {120, 120, 118}, {40, 40, 40}, {180, 40, 20}, {70, 90, 120}},   // grey
        {{240, 220, 170}, {210, 180, 120}, {90, 70, 40}, {20, 12, 8}, {120, 180, 230}},   // pale sand
        {{70, 55, 40}, {45, 35, 25}, {14, 10, 8}, {190, 60, 30}, {8, 10, 24}},            // night
    };
    return P[i % NUM_PALETTES];
  }
  void colours(const Params& p, Col& soil, Col& soil2, Col& tunnel, Col& ant, Col& skyc) const {
    const Pal& P = pal(p.palette);
    if (p.direct) {
      soil = directCol(p, 0); soil2 = mul(soil, 0.7f); tunnel = directCol(p, 1); ant = directCol(p, 2); skyc = P.sky;
    } else { soil = P.soil; soil2 = P.soil2; tunnel = P.tunnel; ant = P.ant; skyc = P.sky; }
  }
  // the soil's colour at a pixel: layers that wander a little, and grain
  Col soilAt(int x, int y, const Col& a, const Col& b) const {
    const float s = (float)(soilSeed % 1000);
    const float band = noise2(x * 0.04f + s, y * 0.18f) * 0.7f + 0.3f * (float)(y - sky) / (H - sky);
    const float grain = hash2f(x, y, (int)soilSeed) * 0.25f - 0.12f;
    return mul(mix(a, b, clampf(band, 0.f, 1.f)), 1.f + grain);
  }
  bool inside(int x, int y) const { return x >= 0 && x < W && y >= 0 && y < H - 1; }
  bool inChamber(int x, int y) {
    for (auto& c : ch) {
      if (c.left <= 0) continue;
      const float dx = (float)(x - c.x) / c.rx, dy = (float)(y - c.y) / c.ry;
      if (dx * dx + dy * dy <= 1.f) { c.left--; return true; }
    }
    return false;
  }
  void startChamber(int x, int y) {
    for (auto& c : ch)
      if (c.left <= 0) {
        c.x = x; c.y = y; c.rx = 3 + (int)(rng.f() * 4.f) * (W >= 96 ? 1 : 0) + 1; c.ry = 2 + (int)(rng.f() * 2.f);
        c.left = (int)(3.14f * c.rx * c.ry);
        return;
      }
  }
  int top(int x) const { return sky - 1 - mound[x]; }  // the surface (where ants walk) in column x
  void newFarm() {
    soilSeed = rng.next() | 1;
    sky = H / 7 < 4 ? 4 : H / 7;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) cell[y * W + x] = y < sky ? AIR : SOIL;
    memset(mound, 0, W);
    nEnt = W >= 96 ? 3 : 2;
    for (int i = 0; i < nEnt; i++) ents[i] = (int)(W * (i + 0.5f) / nEnt + (rng.f() - 0.5f) * W * 0.15f);
    dugCount = 0; soilCount = W * (H - 1 - sky);
    for (auto& c : ch) c.left = 0;
    fieldDirty = true; restart = 0;
    for (int i = 0; i < MAXA; i++) {
      Ant& a = A[i];
      a.x = (int)(rng.f() * W); a.ent = i % nEnt; a.y = top(a.x);
      a.dir = 2; a.state = GOING; a.t = rng.f() * 0.3f;
    }
  }
  // breadth-first from every open-air cell down through the tunnels
  void field() {
    int qh = 0, qt = 0;
    for (int i = 0; i < W * H; i++) {
      far[i] = 32767;
      if (cell[i] == AIR) { far[i] = 0; queue[qt++] = (uint16_t)i; }
    }
    while (qh < qt) {
      const int i = queue[qh++], x = i % W, y = i / W;
      for (int d = 0; d < 8; d++) {
        const int nx = x + DX[d], ny = y + DY[d];
        if (!inside(nx, ny)) continue;
        const int j = ny * W + nx;
        if (cell[j] == DUG && far[j] > far[i] + 1) { far[j] = (int16_t)(far[i] + 1); queue[qt++] = (uint16_t)j; }
      }
    }
    fieldDirty = false;
  }
  void dig(int x, int y, Ant& a, const Params& p, int dir) {
    if (!inside(x, y) || y < sky || cell[y * W + x] != SOIL) return;
    Col s, s2, t, an, sk;
    colours(p, s, s2, t, an, sk);
    a.grain = soilAt(x, y, s, s2);
    cell[y * W + x] = DUG;
    cdir[y * W + x] = (uint8_t)dir;
    dugCount++; fieldDirty = true;
  }
  void move(Ant& a, const Params& p) {
    const bool underground = a.y >= sky && cell[a.y * W + a.x] == DUG;
    if (a.state == GOING || a.state == DROPPING) {
      // along the surface: to the entrance, or (dropping) a little way from it
      const int goal = a.state == GOING ? ents[a.ent] : a.dropX;
      if (a.x == goal) {
        if (a.state == DROPPING) {  // drop the grain on the mound, sliding down if the pile is steep
          int x = a.x;
          for (int k = 0; k < 4; k++) {
            if (x > 0 && mound[x - 1] + 1 < mound[x]) x--;
            else if (x < W - 1 && mound[x + 1] + 1 < mound[x]) x++;
          }
          bool atEntrance = false;  // keep the entrances clear
          for (int e = 0; e < nEnt; e++) atEntrance |= abs(x - ents[e]) <= 1;
          if (!atEntrance && mound[x] < sky - 2) mound[x]++;
          a.state = GOING; a.ent = (int)(rng.f() * nEnt);
        } else {  // down into the entrance
          a.state = DIGGING; a.dir = 2;
          if (cell[sky * W + a.x] == SOIL) { dig(a.x, sky, a, p, 2); a.state = CARRYING; }
          else a.y = sky;
          return;
        }
      } else a.x += goal > a.x ? 1 : -1;
      a.y = a.state == DIGGING ? a.y : top(a.x);
      return;
    }
    if (a.state == CARRYING) {
      if (!underground) {  // out: carry it a little way off to the side
        a.state = DROPPING;
        const int e = ents[a.ent], off = 3 + (int)(rng.f() * 10.f);
        a.dropX = (int)clampf(e + (rng.f() < 0.5f ? -off : off), 0, W - 1);
        a.y = top(a.x);
        return;
      }
      if (fieldDirty) field();
      int best = -1, bv = far[a.y * W + a.x];
      for (int d = 0; d < 8; d++) {
        const int nx = a.x + DX[d], ny = a.y + DY[d];
        if (!inside(nx, ny)) continue;
        const int j = ny * W + nx;
        if (cell[j] != SOIL && far[j] < bv) { bv = far[j]; best = d; }
      }
      if (best < 0) best = (int)(rng.f() * 8.f);
      const int nx = a.x + DX[best], ny = a.y + DY[best];
      if (inside(nx, ny) && cell[ny * W + nx] != SOIL) { a.x = nx; a.y = ny; a.dir = best; }
      if (cell[a.y * W + a.x] == AIR) a.y = top(a.x);
      return;
    }
    // digging: down the tunnels to a dead end, then on in the direction that tunnel was dug
    if (!underground) { a.state = GOING; return; }
    if (fieldDirty) field();
    const int here = a.y * W + a.x;
    for (int d = 0; d < 8; d++) {  // soil of a chamber being hollowed out, next to it: dig that
      const int nx = a.x + DX[d], ny = a.y + DY[d];
      if (inside(nx, ny) && cell[ny * W + nx] == SOIL && inChamber(nx, ny)) { dig(nx, ny, a, p, d); a.state = CARRYING; return; }
    }
    if (a.y > sky + 8 && rng.f() < 0.006f) {  // now and then a new branch from the side of a tunnel
      const int d = (cdir[here] + (rng.f() < 0.5f ? 2 : 6) + (rng.f() < 0.5f ? 1 : 0)) % 8;
      const int nx = a.x + DX[d], ny = a.y + DY[d];
      if (inside(nx, ny) && ny > sky && cell[ny * W + nx] == SOIL) { dig(nx, ny, a, p, DY[d] < 0 ? (d + 4) % 8 : d); a.state = CARRYING; return; }
    }
    // deeper along the tunnels, if there is anywhere deeper to go
    int cand[8], nc = 0;
    for (int d = 0; d < 8; d++) {
      const int nx = a.x + DX[d], ny = a.y + DY[d];
      if (inside(nx, ny) && cell[ny * W + nx] == DUG && far[ny * W + nx] > far[here]) cand[nc++] = d;
    }
    if (nc) {
      const int d = cand[(int)(rng.f() * nc) % nc];
      a.x += DX[d]; a.y += DY[d]; a.dir = d;
      return;
    }
    // a dead end: dig on, wandering a little, never back up
    int d = cdir[here];
    if (rng.f() < 0.25f) d = (d + (rng.f() < 0.5f ? 1 : 7)) % 8;
    if (DY[d] < 0) d = (d + 4) % 8;
    if (a.y > H - 4 && DY[d] > 0) d = rng.f() < 0.5f ? 0 : 4;  // near the bottom: along it
    int nx = a.x + DX[d], ny = a.y + DY[d];
    if (!inside(nx, ny)) { d = DX[d] > 0 ? 3 : 1; nx = a.x + DX[d]; ny = a.y + DY[d]; }  // a side wall: turn down
    if (!inside(nx, ny) || ny <= sky) return;
    const int j = ny * W + nx;
    a.dir = d;
    if (cell[j] == SOIL) {
      dig(nx, ny, a, p, d);
      const int px = DX[d] == 0 ? 1 : 0, py = DX[d] == 0 ? 0 : 1;  // tunnels two wide, mostly
      if (rng.f() < 0.6f) { Ant tmp = a; dig(nx + px, ny + py, tmp, p, d); }
      a.state = CARRYING;
      if (a.y > sky + 10 && a.y < H - 6 && rng.f() < 0.03f) startChamber(nx, ny);
    } else { a.x = nx; a.y = ny; }
  }

 public:
  ~AntFarm() { release(); }
  void release() override { free(cell); free(cdir); free(far); free(queue); free(mound); cell = nullptr; cdir = nullptr; far = nullptr; queue = nullptr; mound = nullptr; }
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Pal& P = pal(i); putCol(rgb, 0, P.soil); putCol(rgb, 1, P.tunnel); putCol(rgb, 2, P.ant); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
    cell = (uint8_t*)malloc(W * H);
    cdir = (uint8_t*)calloc(W * H, 1);
    far = (int16_t*)malloc(sizeof(int16_t) * W * H);
    queue = (uint16_t*)malloc(sizeof(uint16_t) * W * H);
    mound = (uint8_t*)malloc(W);
    if (!cell || !cdir || !far || !queue || !mound) { release(); return; }
    newFarm();
  }
  void step(float dt, const Params& p) override {
    if (!cell) return;
    T += dt;
    if (restart > 0) {
      restart -= dt;
      if (restart <= 0) newFarm();
      return;
    }
    const int n = 3 + (int)(p.amount * (MAXA - 3) + 0.5f);
    const float stepT = 1.f / 9.f;  // ants move about 9 pixels a second
    for (int i = 0; i < n; i++) {
      Ant& a = A[i];
      a.t -= dt;
      int guard = 0;
      while (a.t <= 0 && guard++ < 4) { a.t += stepT * (0.8f + 0.4f * rng.f()); move(a, p); }
    }
    static const float AT[3] = {0.25f, 0.5f, 2.f};
    if ((float)dugCount / soilCount > AT[optIndex(p.amount2, 3)]) restart = 3.f;
  }
  void draw(RGB* out, const Params& p) override {
    if (!cell) { memset(out, 0, sizeof(RGB) * W * H); return; }
    Col soil, soil2, tunnel, ant, skyc;
    colours(p, soil, soil2, tunnel, ant, skyc);
    const float fade = restart > 0 ? restart / 3.f : 1.f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int i = y * W + x;
        Col c;
        if (y < sky) {
          c = mix(mul(skyc, 0.5f), skyc, (float)y / sky);
          if (sky - 1 - y < mound[x]) c = mul(soilAt(x, y + 40, soil, soil2), 0.9f);  // the mound
        } else if (cell[i] == DUG) {
          // a tunnel: darker towards its middle, as you see into it
          c = tunnel;
        } else c = soilAt(x, y, soil, soil2);
        out[i] = toRGB(fade < 1.f && y >= sky && cell[i] == DUG ? mix(soilAt(x, y, soil, soil2), c, fade) : c);
      }
    if (restart <= 0) {
      const int n = 3 + (int)(p.amount * (MAXA - 3) + 0.5f);
      for (int i = 0; i < n; i++) {
        const Ant& a = A[i];
        const int bx = a.x - DX[a.dir], by = a.y - DY[a.dir];  // abdomen behind the head
        blendPx(out, W, H, bx, by, ant, 1.f);
        blendPx(out, W, H, a.x, a.y, mul(ant, 0.8f), 1.f);
        if (a.state == CARRYING || a.state == DROPPING) blendPx(out, W, H, a.x + DX[a.dir], a.y + DY[a.dir], mul(a.grain, 1.2f), 1.f);
      }
    }
    if (p.flag) {  // the wooden frame: sides and bottom
      const Col wood = {90, 55, 30}, dark = {50, 30, 15};
      for (int y = 0; y < H; y++) { blendPx(out, W, H, 0, y, wood, 1.f); blendPx(out, W, H, W - 1, y, dark, 1.f); }
      for (int x = 0; x < W; x++) blendPx(out, W, H, x, H - 1, dark, 1.f);
    }
  }
};
const int AntFarm::DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};  // east, then clockwise (y down)
const int AntFarm::DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

}  // namespace fx

FX_REGISTER(ant_farm, fx::effect<fx::AntFarm>("antfarm", "Ant farm")
    .group("nature", 95)
    .amount(30)
    .amount2(50)
    .flag(1)
    .card(R"card(tog2:'Wooden frame',cc:['Soil','Tunnels','Ants'],cl:['Soil','Tunnels','Ants'],amt:'Ants',amtCount:[3,40],amt2:'Start again',amt2Opts:['When a quarter is dug','When half is dug','Never'],pals:[['Sand','#966937','#c8a064'],['Garden soil','#462d19','#6e4b2d'],['Blue gel','#1e64be','#3c96dc'],['Green gel','#28aa50','#5adc78'],['Red clay','#963720','#c85a32'],['Grey','#787876','#aaaaa5'],['Pale sand','#d2b478','#f0dcaa'],['Night','#2d2319','#463728']])card"));
