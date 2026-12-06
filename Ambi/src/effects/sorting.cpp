#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Sorting algorithms
// Bars shuffled, then sorted by one method after another, each step shown as it happens (the two
// bars being compared light up). Amount = algorithm, amount2 = bar width (or block
// size), flag = show the algorithm's name, flag2 = Hilbert curve: the whole panel is a Hilbert curve
// of coloured blocks (two 64 x 64 curves joined on a 128 x 64 panel), sorted into a rainbow along it.
class Sorting : public Effect {
  static const int MAXN = 2048, NALG = 10, BOGO = 9, BOGO_N = 6;
  int MAXOPS = 0;
  uint32_t* ops = nullptr;
  int nops = 0, opi = 0, n = 0, bw = 0, bwSel = -1, alg = 0, algSel = -1, phase = 0, hl0 = -1, hl1 = -1;
  uint16_t *a = nullptr, *sim = nullptr, *aux = nullptr, *hil = nullptr;  // hil: place on the curve -> pixel
  int hilSel = -1, blkSel = 4;
  bool hilOK = false;
  float opAcc = 0, phT = 0, rate = 1;
  static void d2xy(int side, int d, int& x, int& y) {  // the classic Hilbert curve walk
    x = y = 0;
    for (int s = 1; s < side; s *= 2) {
      const int rx = 1 & (d / 2), ry = 1 & (d ^ rx);
      if (!ry) { if (rx) { x = s - 1 - x; y = s - 1 - y; } const int t = x; x = y; y = t; }
      x += s * rx; y += s * ry; d /= 4;
    }
  }
  // elements for this algorithm: bars across, or Hilbert blocks (the slow sorts get no smaller than 4 x 4)
  int count(int which) const {
    if (which == BOGO) return BOGO_N;  // shuffling until sorted: only a handful has a chance of finishing
    if (hilSel != 1) { int m = W / bw; return m > MAXN ? MAXN : m; }
    int b = blkSel;
    if (which <= 3 && b < 4) b = 4;
    if (MAXOPS < 100000 && b < 8) b = 8;  // no big memory: keep it small
    return W * H / (b * b);
  }
  enum { CMP = 0, SWP = 1, SET = 2 };
  static const char* name(int i) {
    static const char* N[NALG] = {"BUBBLE", "COCKTAIL", "INSERTION", "SELECTION", "SHELL", "MERGE", "HEAP", "QUICK", "RADIX", "BOGO"};
    return N[i];
  }
  struct Pal { Col bg, lo, hi, done; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 2, 6}, {0, 0, 0}, {0, 0, 0}, {255, 255, 255}, true},              // rainbow
        {{0, 2, 8}, {20, 60, 160}, {170, 240, 255}, {255, 255, 255}, false},   // ice
        {{6, 1, 0}, {120, 20, 0}, {255, 210, 90}, {255, 255, 200}, false},     // ember
        {{0, 4, 0}, {0, 70, 20}, {80, 255, 120}, {220, 255, 220}, false},      // phosphor
        {{3, 0, 6}, {60, 10, 140}, {255, 150, 240}, {255, 255, 255}, false},   // violet
        {{0, 3, 6}, {0, 60, 90}, {60, 240, 210}, {255, 255, 255}, false},      // ocean
        {{6, 0, 4}, {120, 10, 70}, {255, 190, 70}, {255, 255, 220}, false},    // sunset
        {{2, 2, 3}, {50, 50, 60}, {240, 240, 245}, {255, 220, 100}, false},    // mono
    };
    return P[i % NUM_PALETTES];
  }
  void rec(int t, int i, int j) { if (nops < MAXOPS) ops[nops++] = ((uint32_t)t << 24) | ((uint32_t)i << 12) | (uint32_t)j; }
  bool less(int i, int j) { rec(CMP, i, j); return sim[i] < sim[j]; }
  void swp(int i, int j) { rec(SWP, i, j); uint16_t t = sim[i]; sim[i] = sim[j]; sim[j] = t; }
  void set(int i, uint16_t v) { rec(SET, i, v); sim[i] = v; }
  void sift(int i, int len) {
    for (;;) {
      int c = 2 * i + 1;
      if (c >= len) return;
      if (c + 1 < len && less(c, c + 1)) c++;
      if (less(i, c)) { swp(i, c); i = c; } else return;
    }
  }
  void quick(int lo, int hi) {
    while (lo < hi) {
      int pv = lo + (int)(rng.next() % (hi - lo + 1));
      swp(pv, hi);
      int i = lo;
      for (int j = lo; j < hi; j++)
        if (less(j, hi)) { if (i != j) swp(i, j); i++; }
      if (i != hi) swp(i, hi);
      if (i - lo < hi - i) { quick(lo, i - 1); lo = i + 1; } else { quick(i + 1, hi); hi = i - 1; }
    }
  }
  void record(int which) {
    nops = 0;
    switch (which) {
      case 0:  // bubble
        for (int i = 0; i < n - 1; i++) {
          bool sw = false;
          for (int j = 0; j < n - 1 - i; j++) if (less(j + 1, j)) { swp(j, j + 1); sw = true; }
          if (!sw) break;
        }
        break;
      case 1: {  // cocktail shaker
        int lo = 0, hi = n - 1;
        bool sw = true;
        while (sw && lo < hi) {
          sw = false;
          for (int j = lo; j < hi; j++) if (less(j + 1, j)) { swp(j, j + 1); sw = true; }
          hi--;
          for (int j = hi; j > lo; j--) if (less(j, j - 1)) { swp(j, j - 1); sw = true; }
          lo++;
        }
        break;
      }
      case 2:  // insertion
        for (int i = 1; i < n; i++) for (int j = i; j > 0 && less(j, j - 1); j--) swp(j, j - 1);
        break;
      case 3:  // selection
        for (int i = 0; i < n - 1; i++) {
          int m = i;
          for (int j = i + 1; j < n; j++) if (less(j, m)) m = j;
          if (m != i) swp(i, m);
        }
        break;
      case 4: {  // shell (Ciura's gaps)
        static const int G[6] = {57, 23, 10, 4, 1, 0};
        for (int g = 0; G[g]; g++)
          for (int i = G[g]; i < n; i++)
            for (int j = i; j >= G[g] && less(j, j - G[g]); j -= G[g]) swp(j, j - G[g]);
        break;
      }
      case 5:  // merge (bottom up)
        for (int w = 1; w < n; w *= 2)
          for (int lo = 0; lo < n; lo += 2 * w) {
            int mid = lo + w < n ? lo + w : n, hi = lo + 2 * w < n ? lo + 2 * w : n, i = lo, j = mid, k = 0;
            while (i < mid && j < hi) aux[k++] = less(j, i) ? sim[j++] : sim[i++];
            while (i < mid) aux[k++] = sim[i++];
            while (j < hi) aux[k++] = sim[j++];
            for (int t = 0; t < k; t++) if (sim[lo + t] != aux[t]) set(lo + t, aux[t]);
          }
        break;
      case 6:  // heap
        for (int i = n / 2 - 1; i >= 0; i--) sift(i, n);
        for (int e = n - 1; e > 0; e--) { swp(0, e); sift(0, e); }
        break;
      case 7:  // quick
        quick(0, n - 1);
        break;
      case BOGO:  // bogo: look whether it's sorted; if not, shuffle the lot and look again
        for (;;) {
          int i = 0;
          while (i < n - 1 && !less(i + 1, i)) i++;
          if (i >= n - 1 || nops > MAXOPS - 4 * n) break;
          for (int k = n - 1; k > 0; k--) swp(k, (int)(rng.next() % (k + 1)));
        }
        break;
      default: {  // radix (least significant digit first, base 4)
        for (int sh = 0; (n - 1) >> sh; sh += 2) {
          int c[5] = {0, 0, 0, 0, 0};
          for (int i = 0; i < n; i++) c[((sim[i] >> sh) & 3) + 1]++;
          for (int d = 1; d < 5; d++) c[d] += c[d - 1];
          for (int i = 0; i < n; i++) aux[c[(sim[i] >> sh) & 3]++] = sim[i];
          for (int i = 0; i < n; i++) if (sim[i] != aux[i]) set(i, aux[i]);
        }
      }
    }
  }
  void begin() {  // shuffle (shown), then sort
    const int m = count(alg);
    if (m != n) { n = m; for (int i = 0; i < n; i++) a[i] = (uint16_t)i; }
    for (int i = 0; i < n; i++) sim[i] = a[i];
    nops = 0;
    for (int i = n - 1; i > 0; i--) swp(i, (int)(rng.next() % (i + 1)));
    opi = 0; phase = 0; phT = 0; rate = nops / 1.5f;
  }
  void apply(uint32_t op) {
    int t = op >> 24, i = (op >> 12) & 0xFFF, j = op & 0xFFF;
    hl0 = i; hl1 = t == SET ? -1 : j;
    if (t == SWP) { uint16_t x = a[i]; a[i] = a[j]; a[j] = x; }
    else if (t == SET) a[i] = (uint16_t)j;
  }
 public:
  ~Sorting() { release(); }
  void release() override { free(ops); ops = nullptr; free(a); a = nullptr; hil = nullptr; bwSel = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; bwSel = -1; hilSel = -1;
    if (!a) {
      a = (uint16_t*)malloc(sizeof(uint16_t) * (3 * MAXN + W * H));
      if (!a) return;
      sim = a + MAXN; aux = sim + MAXN; hil = aux + MAXN;
      // Hilbert curves of side H laid side by side; they join end to start along the top
      hilOK = H >= 4 && (H & (H - 1)) == 0 && W % H == 0;
      if (hilOK)
        for (int c = 0; c < W / H; c++)
          for (int d = 0; d < H * H; d++) { int x, y; d2xy(H, d, x, y); hil[c * H * H + d] = (uint16_t)(y * W + c * H + x); }
    }
    if (!ops) {  // room for the slow sorts on thousands of blocks (in PSRAM); a small fallback otherwise
      MAXOPS = 320000; ops = (uint32_t*)malloc(sizeof(uint32_t) * MAXOPS);
      if (!ops) { MAXOPS = 20000; ops = (uint32_t*)malloc(sizeof(uint32_t) * MAXOPS); }
    }
  }
  bool atBreak() const override { return phase == 2; }  // sorted: the sweep and hold
  int customBase() const override { return 1; }  // custom colours recolour the Ice palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    if (!ops || !a) return;
    static const int BW[3] = {1, 2, 4}, BLK[3] = {2, 4, 8};
    const int bi = optIndex(p.amount2, 3), b = BW[bi], s = optIndex(p.amount, NALG), hs = p.flag2 && hilOK;
    if (b != bwSel || s != algSel || hs != hilSel) {
      bwSel = bw = b; algSel = s; hilSel = hs; blkSel = BLK[bi];
      n = 0;  // begin() lays the elements out afresh
      alg = s;
      begin();
    }
    phT += dt;
    if (phase <= 1) {
      opAcc += dt * rate;
      int k = (int)opAcc;
      opAcc -= k;
      while (k-- > 0 && opi < nops) apply(ops[opi++]);
      if (opi >= nops) {
        if (phase == 0) {  // shuffled: record the sort from here and play it back
          for (int i = 0; i < n; i++) sim[i] = a[i];
          record(alg);
          opi = 0; phase = 1; phT = 0; opAcc = 0;
          rate = nops / (5.f + 9.f * fminf(1.f, nops / 6000.f));
          if (alg == BOGO) rate = fmaxf(160.f, nops / 30.f);  // about 15 shuffles a second, at most half a minute (1x: a minute)
        } else { phase = 2; phT = 0; hl0 = hl1 = -1; for (int i = 0; i < n; i++) a[i] = (uint16_t)i; }
      }
    } else if (phase == 2 && phT > 3.5f) {  // sweep and hold done: shuffle and go again
      if (p.flag3) alg = (alg + 1) % NALG;    // ... with the next algorithm
      begin();
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!ops || !a || !n) return;
    const float sweep = phase == 2 ? phT / 1.2f : -1.f;
    if (hilSel == 1) {  // Hilbert blocks: colour each element once, then paint the pixels from the curve
      const int per = W * H / n;
      for (int i = 0; i < n; i++) {
        float t = (float)a[i] / (n - 1);
        Col c = P.rainbow ? mul(hueCol(t * 0.83f), 0.9f) : mix(P.lo, P.hi, t);
        if (phase == 1 && (i == hl0 || i == hl1)) c = {255, 255, 255};
        if (sweep >= 0.f) {
          float sw = clampf((sweep * n - i) / (n * 0.15f), 0.f, 1.f) * (1.f - smoothstepf(1.4f, 2.6f, sweep));
          c = mix(c, P.done, sw * 0.7f);
        }
        const RGB rc = toRGB(c);
        // write straight to every pixel of this element's stretch of curve
        const int qe = i == n - 1 ? W * H : (i + 1) * per;
        for (int q = i * per; q < qe; q++) out[hil[q]] = rc;
      }
      if (p.flag) {
        const char* s = name(alg);
        tinyText(out, W, H, 3, 3, s, {0, 0, 0}, 0.7f);
        tinyText(out, W, H, 2, 2, s, {255, 255, 255}, 0.9f);
      }
      return;
    }
    const int bw = alg == BOGO ? W / n : this->bw;  // bogo's few bars share the width
    const int gap = bw >= 3 ? 1 : 0, x0 = (W - n * bw) / 2;
    for (int i = 0; i < n; i++) {
      float t = (float)a[i] / (n - 1);
      Col c = P.rainbow ? mul(hueCol(t * 0.83f), 0.9f) : mix(P.lo, P.hi, t);
      if (phase == 1 && (i == hl0 || i == hl1)) c = {255, 255, 255};
      if (sweep >= 0.f) {
        float s = clampf((sweep * n - i) / (n * 0.15f), 0.f, 1.f) * (1.f - smoothstepf(1.4f, 2.6f, sweep));
        c = mix(c, P.done, s * 0.7f);
      }
      float h = (a[i] + 1.f) * H / n;
      int full = (int)h;
      float frac = h - full;
      for (int x = x0 + i * bw; x < x0 + (i + 1) * bw - gap; x++) {
        for (int y = H - full; y < H; y++) out[y * W + x] = toRGB(c);
        if (full < H && frac > 0.f) blendPx(out, W, H, x, H - full - 1, c, frac);
      }
    }
    if (p.flag) {
      const char* s = name(alg);
      tinyText(out, W, H, 3, 3, s, {0, 0, 0}, 0.7f);
      tinyText(out, W, H, 2, 2, s, {255, 255, 255}, 0.9f);
    }
  }
};

}  // namespace fx

FX_REGISTER(sorting, fx::effect<fx::Sorting>("sorting", "Sorting algorithms")
    .group("computers", 40)
    .amount(0)
    .amount2(50)
    .flag(1)
    .cycleChoices(30)
    .card(R"card(tog2:'Show the name',tog3:'Hilbert curve (sort the whole panel)',cl:['Background','Short bars','Tall bars'],amt:'Algorithm',tog4:'Next algorithm after each sort',amtOpts:['Bubble','Cocktail shaker','Insertion','Selection','Shell','Merge','Heap','Quick','Radix','Bogo (shuffle until sorted)'],amt2:'Bars / blocks',amt2Opts:['Thin (2 px blocks)','Medium (4 px blocks)','Wide (8 px blocks)'],pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ice','#143ca0','#aaf0ff'],['Ember','#781400','#ffd25a'],['Phosphor','#004614','#50ff78'],['Violet','#3c0a8c','#ff96f0'],['Ocean','#003c5a','#3cf0d2'],['Sunset','#780a46','#ffbe46'],['Mono','#32323c','#f0f0f5']])card"));
