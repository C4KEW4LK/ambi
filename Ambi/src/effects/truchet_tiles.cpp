#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Truchet tiles
// A grid of tiles, each with a simple pattern that joins up with its neighbours. Tiles turn a
// quarter at a time, so the joined-up paths keep re-routing; each path can have its own colour.
// Amount = tile style, amount2 = tile size, flag = colour each path.
class Truchet : public Effect {
  int s = -1, nx = 0, ny = 0, style = 1, sel = -1, nT = 0;
  uint8_t* r = nullptr;   // quarter turns per tile
  float* an = nullptr;    // turning progress (< 0 = still)
  Col* col = nullptr;     // shown colour per path piece (2 per tile)
  Col* tgt = nullptr;     // colour it is easing toward
  int* uf = nullptr;      // union-find over the joining points
  int* mn = nullptr;
  float rotAcc = 0, fade = 1;
  bool needColours = true;
  int lastEach = -1;
  uint32_t lastPal = 0xffffffffu;  // colourKey
  struct Pal { Col bg, a, b; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{4, 4, 10}, {0, 0, 0}, {0, 0, 0}, true},                // rainbow
        {{88, 80, 64}, {10, 10, 20}, {80, 22, 14}, false},       // ink on paper
        {{2, 0, 6}, {255, 0, 160}, {0, 220, 255}, false},        // neon
        {{6, 8, 10}, {200, 210, 225}, {110, 125, 150}, false},   // silver
        {{0, 4, 10}, {30, 180, 220}, {20, 60, 160}, false},     // ocean
        {{4, 1, 0}, {255, 140, 20}, {150, 20, 0}, false},        // ember
        {{2, 6, 2}, {120, 210, 70}, {30, 100, 50}, false},       // forest
        {{2, 2, 2}, {230, 180, 60}, {90, 60, 20}, false},        // gold
    };
    return P[i % NUM_PALETTES];
  }
  // custom colours: background and the two path colours
  int customColours() const override { return 3; }
  static Pal use(const Params& p) { return p.direct ? Pal{directCol(p, 0), directCol(p, 1), directCol(p, 2), false} : pal(p.palette); }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, P.bg); putCol(rgb, 1, P.rainbow ? hueCol(0.9f) : P.a); putCol(rgb, 2, P.rainbow ? hueCol(0.5f) : P.b); putCol(rgb, 3, P.bg);
  }
  int find(int x) { while (uf[x] != x) { uf[x] = uf[uf[x]]; x = uf[x]; } return x; }
  void join(int a, int b) { a = find(a); b = find(b); if (a != b) uf[a] = b; }
  // joining points: arcs join tile edge midpoints, diagonals join corners
  int edgeT(int i, int j) const { return j * nx + i; }
  int edgeL(int i, int j) const { return (ny + 1) * nx + j * (nx + 1) + i; }
  int corner(int i, int j) const { return j * (nx + 1) + i; }
  // the two path pieces of a tile: piece 0 is around corner r, piece 1 around corner r + 2
  // (corners 0 top left, 1 top right, 2 bottom right, 3 bottom left)
  void pieceEnds(int i, int j, int c, int& e0, int& e1) const {
    const int T = edgeT(i, j), B = edgeT(i, j + 1), L = edgeL(i, j), R = edgeL(i + 1, j);
    switch (c & 3) {
      case 0: e0 = T; e1 = L; break;
      case 1: e0 = T; e1 = R; break;
      case 2: e0 = R; e1 = B; break;
      default: e0 = L; e1 = B; break;
    }
  }
  void cornerXY(int i, int j, int c, int& X, int& Y) const {
    c &= 3;
    X = i + (c == 1 || c == 2); Y = j + (c >= 2);
  }
  void colours(const Pal& P, bool each) {
    const int NE = (ny + 1) * nx + ny * (nx + 1), NC = (nx + 1) * (ny + 1), NP = style == 2 ? NC : NE;
    for (int i = 0; i < NP; i++) { uf[i] = i; mn[i] = 1 << 30; }
    for (int j = 0; j < ny; j++)
      for (int i = 0; i < nx; i++) {
        int t = j * nx + i;
        if (style == 2) {
          int x0, y0, x1, y1; cornerXY(i, j, r[t], x0, y0); cornerXY(i, j, r[t] + 2, x1, y1);
          join(corner(x0, y0), corner(x1, y1));
        } else {
          int a, b; pieceEnds(i, j, r[t], a, b); join(a, b);
          pieceEnds(i, j, r[t] + 2, a, b); join(a, b);
        }
      }
    for (int i = 0; i < NP; i++) { int f = find(i); if (i < mn[f]) mn[f] = i; }
    for (int j = 0; j < ny; j++)
      for (int i = 0; i < nx; i++) {
        int t = j * nx + i;
        for (int k = 0; k < 2; k++) {
          int id;
          if (style == 2) { int x0, y0; cornerXY(i, j, r[t], x0, y0); id = mn[find(corner(x0, y0))]; }
          else { int a, b; pieceEnds(i, j, r[t] + 2 * k, a, b); id = mn[find(a)]; }
          float h = hash1(id * 7 + 3);
          // one colour for every path when not colouring each (rainbow drifts slowly through the hues)
          const Col one = P.rainbow ? mul(hueCol(fmodf(T * 0.01f, 1.f)), 0.9f) : P.a;
          Col c = !each ? one : (P.rainbow ? mul(hueCol(h), 0.9f) : mix(P.a, P.b, h));
          tgt[t * 2 + k] = c;
        }
      }
  }
  void setup(int sz) {
    s = sz; nx = (W + s - 1) / s; ny = (H + s - 1) / s; nT = nx * ny;
    const int NE = (ny + 1) * nx + ny * (nx + 1) + (nx + 1) * (ny + 1);
    free(r);
    size_t bytes = nT * (1 + sizeof(float)) + nT * 2 * sizeof(Col) * 2 + NE * 2 * sizeof(int) + 16;
    r = (uint8_t*)malloc(bytes);
    if (!r) return;
    an = (float*)(((uintptr_t)(r + nT) + 3) & ~(uintptr_t)3);
    col = (Col*)(an + nT); tgt = col + nT * 2; uf = (int*)(tgt + nT * 2); mn = uf + NE;
    for (int t = 0; t < nT; t++) { r[t] = rng.next() & 3; an[t] = -1.f; }
    needColours = true;
  }
 public:
  ~Truchet() { free(r); }
  void release() override { free(r); r = nullptr; s = -1; }
  void reset(int w, int h) override { W = w; H = h; T = 0; s = -1; sel = -1; }
  void step(float dt, const Params& p) override {
    T += dt;
    static const int SZ[4] = {6, 8, 12, 16};
    int sz = SZ[optIndex(p.amount2, 4)];
    bool first = s != sz;
    if (first) setup(sz);
    if (!r) return;
    const int st = optIndex(p.amount, 3) + 1;
    if (sel < 0) { sel = style = st; fade = 1; needColours = true; first = true; }
    sel = st;
    if (style != sel) {  // a new style: fade out, swap, fade back in
      fade -= dt;
      if (fade <= 0) { fade = 0; style = sel; needColours = true; first = true; }
    } else fade = fminf(1.f, fade + dt);
    // start a few tiles turning
    rotAcc += dt * (0.5f + nT * 0.05f);
    while (rotAcc >= 1.f) {
      rotAcc -= 1.f;
      int t = rng.next() % nT;
      if (an[t] < 0) an[t] = 0;
    }
    for (int t = 0; t < nT; t++)
      if (an[t] >= 0) {
        an[t] += dt / 0.7f;
        if (an[t] >= 1.f) { an[t] = -1.f; r[t] = (r[t] + 1) & 3; needColours = true; }
      }
    const Pal P = use(p);
    if ((int)p.flag != lastEach || colourKey(p) != lastPal) { lastEach = p.flag; lastPal = colourKey(p); needColours = true; }
    if (P.rainbow && !p.flag && fmodf(T, 1.f) < dt) needColours = true;  // keep the single colour drifting
    if (needColours) { colours(P, p.flag); needColours = false; if (first) for (int i = 0; i < nT * 2; i++) col[i] = tgt[i]; }
    float k = fminf(1.f, dt * 2.5f);
    for (int i = 0; i < nT * 2; i++) col[i] = mix(col[i], tgt[i], k);
  }
  void draw(RGB* out, const Params& p) override {
    const Pal P = use(p);
    if (!r) { for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg); return; }
    const float h = s * 0.5f, w = fmaxf(1.3f, s * 0.2f);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int i = x / s, j = y / s, t = j * nx + i;
        float lx = x + 0.5f - i * s - h, ly = y + 0.5f - j * s - h;
        if (an[t] > 0.f) {  // turning: look up the tile's pattern turned back
          float e = smoothstepf(0.f, 1.f, an[t]) * 1.5708f, c = fcos(e), sn = fsin(e);
          float rx = lx * c + ly * sn, ry = -lx * sn + ly * c;
          lx = rx; ly = ry;
        }
        int c0 = r[t] & 3;
        static const float CX[4] = {-1, 1, 1, -1}, CY[4] = {-1, -1, 1, 1};
        Col c = P.bg;
        if (style == 1) {  // quarter circles round two opposite corners
          for (int k = 0; k < 2; k++) {
            int cc = (c0 + 2 * k) & 3;
            float dx = lx - CX[cc] * h, dy = ly - CY[cc] * h, d = fabsf(sqrtf(dx * dx + dy * dy) - h);
            float a = clampf(w * 0.5f - d + 0.5f, 0.f, 1.f);
            if (a > 0) c = mix(c, col[t * 2 + k], a);
          }
        } else if (style == 2) {  // a diagonal from corner to corner
          float dx = CX[c0], dy = CY[c0];
          float d = fabsf(lx * dy - ly * dx) * 0.7071f;
          float a = clampf(w * 0.5f - d + 0.5f, 0.f, 1.f);
          c = mix(c, col[t * 2], a);
        } else {  // two-tone triangles split along a diagonal
          float side = (lx * CX[c0] + ly * CY[c0]) * 0.7071f;
          Col ca = P.rainbow ? col[t * 2] : P.a, cb = mul(P.rainbow ? col[t * 2 + 1] : P.b, 0.55f);
          c = mix(cb, ca, clampf(side + 0.5f, 0.f, 1.f));
        }
        out[y * W + x] = toRGB(mix(P.bg, c, fade));
      }
  }
};

}  // namespace fx

FX_REGISTER(truchet, fx::effect<fx::Truchet>("truchet", "Truchet tiles")
    .group("maths", 90)
    .amount(0)
    .amount2(33)
    .flag(1)
    .cycleChoices(30)
    .card(R"card(tog2:'Colour each path',cc:['Background','Paths 1','Paths 2'],cl:['Background','Paths','Paths 2'],amt:'Tiles',amtOpts:['Arcs','Diagonals','Triangles'],amt2:'Tile size',amt2Opts:['6 px','8 px','12 px','16 px'],pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ink on paper','#0c0c16','#5a1e14'],['Neon','#ff00a0','#00dcff'],['Silver','#c8d2e1','#6e7d96'],['Ocean','#1eb4dc','#143ca0'],['Ember','#ff8c14','#961400'],['Forest','#78d246','#1e6432'],['Gold','#e6b43c','#5a3c14']])card"));
