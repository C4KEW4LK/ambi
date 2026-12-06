#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Arcade (self-playing)
// Falling blocks, snake and pong, each played by the computer. Amount = game (blocks,
// snake, pong), amount2 = skill, flag = show the score.
class Arcade : public Effect {
  int game = 1, chosen = -1;
  float since = 0, acc = 0, skill = 0.5f;
  struct Pal { Col bg, frame, c[7]; Col text; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{0, 0, 0}, {50, 50, 70}, {{0, 220, 230}, {240, 220, 0}, {170, 0, 240}, {0, 220, 60}, {240, 30, 30}, {30, 80, 255}, {255, 140, 0}}, {200, 200, 220}},  // bright
        {{0, 3, 0}, {0, 60, 10}, {{80, 255, 120}, {40, 200, 80}, {150, 255, 150}, {20, 160, 50}, {100, 230, 100}, {60, 255, 60}, {180, 255, 180}}, {120, 255, 140}},  // monochrome green
        {{6, 2, 10}, {60, 20, 80}, {{255, 0, 160}, {0, 230, 255}, {255, 230, 0}, {150, 60, 255}, {255, 90, 60}, {0, 255, 150}, {255, 255, 255}}, {255, 120, 220}},  // neon
        {{12, 10, 8}, {60, 50, 40}, {{230, 120, 90}, {240, 200, 120}, {140, 180, 200}, {150, 200, 140}, {200, 140, 200}, {120, 150, 220}, {230, 230, 210}}, {230, 220, 200}},  // pastel
        {{15, 30, 10}, {48, 98, 48}, {{139, 172, 15}, {155, 188, 15}, {48, 98, 48}, {120, 160, 30}, {100, 140, 20}, {170, 200, 60}, {80, 120, 40}}, {155, 188, 15}},  // pea green
        {{6, 2, 0}, {70, 30, 0}, {{255, 170, 30}, {255, 120, 0}, {255, 210, 90}, {200, 90, 0}, {255, 150, 40}, {230, 110, 10}, {255, 230, 150}}, {255, 190, 80}},  // amber
        {{0, 2, 8}, {20, 50, 90}, {{120, 220, 255}, {60, 160, 255}, {200, 240, 255}, {40, 120, 220}, {150, 200, 255}, {90, 190, 240}, {230, 250, 255}}, {200, 235, 255}},  // ice
        {{10, 2, 10}, {70, 20, 50}, {{255, 90, 60}, {255, 170, 50}, {230, 50, 120}, {255, 210, 90}, {180, 40, 160}, {255, 130, 90}, {255, 230, 170}}, {255, 200, 170}},  // sunset
    };
    return P[i % NUM_PALETTES];
  }
  // shared grid (blocks / snake)
  int gw = 0, gh = 0, cell = 4, ox = 0, oy = 0;
  uint8_t board[40 * 32];
  int score = 0, hiscore = 0;
  float overT = 0;  // game over animation

  // ---- falling blocks
  struct Piece { int8_t x[4], y[4]; };
  int pk = 0, prot = 0, pxx = 0, pyy = 0, nextPk = 0, tgtX = 0, tgtRot = 0;
  float flashT = 0;
  uint8_t flashRows[32];
  static void shape(int k, int r, Piece& o) {
    static const int8_t S[7][8] = {{0, 1, 1, 1, 2, 1, 3, 1}, {1, 0, 2, 0, 1, 1, 2, 1}, {1, 0, 0, 1, 1, 1, 2, 1}, {1, 0, 2, 0, 0, 1, 1, 1},
                                   {0, 0, 1, 0, 1, 1, 2, 1}, {0, 0, 0, 1, 1, 1, 2, 1}, {2, 0, 0, 1, 1, 1, 2, 1}};
    for (int i = 0; i < 4; i++) {
      int x = S[k][2 * i], y = S[k][2 * i + 1];
      const float c = k == 0 ? 1.5f : (k == 1 ? 1.5f : 1.f);
      float fx = x - c, fy = y - (k == 0 ? 1.5f : (k == 1 ? 0.5f : 1.f));
      for (int t = 0; t < (k == 1 ? 0 : r); t++) { float n = -fy; fy = fx; fx = n; }
      o.x[i] = (int8_t)floorf(fx + c + 0.01f); o.y[i] = (int8_t)floorf(fy + 1.f + 0.01f);
    }
  }
  bool fits(int k, int r, int x, int y) const {
    Piece s; shape(k, r, s);
    for (int i = 0; i < 4; i++) {
      int X = x + s.x[i], Y = y + s.y[i];
      if (X < 0 || X >= gw || Y >= gh) return false;
      if (Y >= 0 && board[Y * gw + X]) return false;
    }
    return true;
  }
  float evaluate(int k, int r, int x) {
    if (!fits(k, r, x, 0) && !fits(k, r, x, -1)) return -1e9f;
    int y = -1;
    while (fits(k, r, x, y + 1)) y++;
    if (y < -1) return -1e9f;
    memcpy(save, board, gw * gh);
    Piece s; shape(k, r, s);
    for (int i = 0; i < 4; i++) { int Y = y + s.y[i]; if (Y < 0) { memcpy(board, save, gw * gh); return -1e8f; } board[Y * gw + x + s.x[i]] = 1; }
    int lines = 0;
    for (int yy = 0; yy < gh; yy++) { bool full = true; for (int xx = 0; xx < gw; xx++) full &= board[yy * gw + xx] != 0; lines += full; }
    int heights[16], holes = 0, agg = 0, bump = 0;
    for (int xx = 0; xx < gw; xx++) {
      int hgt = 0;
      for (int yy = 0; yy < gh; yy++) if (board[yy * gw + xx]) { hgt = gh - yy; break; }
      heights[xx] = hgt; agg += hgt;
      for (int yy = gh - hgt + 1; yy < gh; yy++) if (!board[yy * gw + xx]) holes++;
    }
    for (int xx = 0; xx + 1 < gw; xx++) bump += abs(heights[xx] - heights[xx + 1]);
    memcpy(board, save, gw * gh);
    return -0.51f * agg + 0.76f * lines - 0.36f * holes - 0.18f * bump;
  }
  void newPiece() {
    pk = nextPk; nextPk = (int)(rng.f() * 7) % 7; prot = 0; pxx = gw / 2 - 2; pyy = -1;
    if (!fits(pk, prot, pxx, pyy)) { overT = 2.5f; return; }
    float best = -1e10f, second = -1e10f; int bx = pxx, br = 0, sx2 = pxx, sr = 0;
    for (int r = 0; r < 4; r++)
      for (int x = -2; x < gw; x++) {
        float v = evaluate(pk, r, x);
        if (v > best) { second = best; sx2 = bx; sr = br; best = v; bx = x; br = r; }
        else if (v > second) { second = v; sx2 = x; sr = r; }
      }
    if (rng.f() > 0.75f + 0.25f * skill && second > -1e8f) { bx = sx2; br = sr; }  // a mistake now and then
    tgtX = bx; tgtRot = br;
  }
  void blocksStart() {
    cell = W > H ? 4 : 6;
    gw = 10; gh = (H - (W > H ? 0 : 14)) / cell;
    if (gh > 32) gh = 32;
    ox = W > H ? (W - gw * cell) / 2 - 14 : (W - gw * cell) / 2;
    oy = H - gh * cell;
    memset(board, 0, sizeof(board));
    score = 0; flashT = 0; overT = 0;
    nextPk = (int)(rng.f() * 7) % 7;
    newPiece();
  }
  void blocksTick() {
    if (flashT > 0) return;
    // steer towards the chosen place, then drop
    if (prot != tgtRot && fits(pk, (prot + 1) & 3, pxx, pyy)) { prot = (prot + 1) & 3; return; }
    if (pxx < tgtX && fits(pk, prot, pxx + 1, pyy)) { pxx++; return; }
    if (pxx > tgtX && fits(pk, prot, pxx - 1, pyy)) { pxx--; return; }
    if (fits(pk, prot, pxx, pyy + 1)) { pyy++; return; }
    Piece s; shape(pk, prot, s);
    for (int i = 0; i < 4; i++) {
      int Y = pyy + s.y[i];
      if (Y < 0) { overT = 2.5f; return; }
      board[Y * gw + pxx + s.x[i]] = (uint8_t)(pk + 1);
    }
    int lines = 0;
    for (int y = 0; y < gh; y++) {
      bool full = true;
      for (int x = 0; x < gw; x++) full &= board[y * gw + x] != 0;
      flashRows[y] = full; lines += full;
    }
    if (lines) { flashT = 0.35f; score += lines; if (score > hiscore) hiscore = score; }
    else newPiece();
  }
  void clearFlashed() {
    for (int y = 0; y < gh; y++)
      if (flashRows[y]) {
        memmove(board + gw, board, y * gw);
        memset(board, 0, gw);
        flashRows[y] = 0;
      }
    newPiece();
  }

  // ---- snake
  // body (head first), search scratch: one heap block, too big for the stack
  int16_t *sx = nullptr, *sy = nullptr, *dist = nullptr, *q = nullptr, *tbx = nullptr, *tby = nullptr;
  uint8_t *occ = nullptr, *save = nullptr;
  void* mem = nullptr;
  int slen = 0, sdir = 1, fx = 0, fy = 0, sinceFood = 0;
  bool blocked(int x, int y, int len) const {  // body cells, except the tail end (it moves on)
    if (x < 0 || y < 0 || x >= gw || y >= gh) return true;
    for (int i = 0; i < len - 1; i++) if (sx[i] == x && sy[i] == y) return true;
    return false;
  }
  // breadth-first distances from (x, y) avoiding the given body
  void bfs(int x0, int y0, const int16_t* bx, const int16_t* by, int len) {
    memset(occ, 0, gw * gh);
    for (int i = 0; i < len - 1; i++) occ[by[i] * gw + bx[i]] = 1;
    for (int i = 0; i < gw * gh; i++) dist[i] = -1;
    int h = 0, t = 0;
    dist[y0 * gw + x0] = 0; q[t++] = (int16_t)(y0 * gw + x0);
    static const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
    while (h < t) {
      int c = q[h++], cx2 = c % gw, cy2 = c / gw;
      for (int k = 0; k < 4; k++) {
        int nx = cx2 + DX[k], ny = cy2 + DY[k];
        if (nx < 0 || ny < 0 || nx >= gw || ny >= gh) continue;
        int ni = ny * gw + nx;
        if (dist[ni] >= 0 || occ[ni]) continue;
        dist[ni] = dist[c] + 1; q[t++] = (int16_t)ni;
      }
    }
  }
  void placeFood() {
    for (int tries = 0; tries < 500; tries++) {
      int x = (int)(rng.f() * gw) % gw, y = (int)(rng.f() * gh) % gh;
      bool on = false;
      for (int i = 0; i < slen; i++) if (sx[i] == x && sy[i] == y) on = true;
      if (!on) { fx = x; fy = y; return; }
    }
    overT = 2.5f;  // board full
  }
  void snakeStart() {
    cell = 4; gw = W / cell; gh = H / cell;
    if (gw > 40) gw = 40;
    if (gh > 32) gh = 32;
    ox = (W - gw * cell) / 2; oy = (H - gh * cell) / 2;
    slen = 3; score = 0; overT = 0; sinceFood = 0;
    for (int i = 0; i < slen; i++) { sx[i] = (int16_t)(gw / 2 - i); sy[i] = (int16_t)(gh / 2); }
    placeFood();
  }
  void snakeTick() {
    static const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
    int hx = sx[0], hy = sy[0];
    int choice = -1;
    // 1: shortest way to the food, if afterwards the tail can still be reached
    bfs(fx, fy, sx, sy, slen);
    if (dist[hy * gw + hx] >= 0 || true) {
      int bestD = 1 << 30;
      for (int k = 0; k < 4; k++) {
        int nx = hx + DX[k], ny = hy + DY[k];
        if (blocked(nx, ny, slen)) continue;
        int d = dist[ny * gw + nx];
        if (d >= 0 && d < bestD) { bestD = d; choice = k; }
      }
    }
    if (choice >= 0 && skill > 0.3f) {
      // look ahead: move the head one step and check the tail is still reachable
      int16_t *bx = tbx, *by = tby;
      bool eat = hx + DX[choice] == fx && hy + DY[choice] == fy;
      int len = slen + (eat ? 1 : 0);
      bx[0] = (int16_t)(hx + DX[choice]); by[0] = (int16_t)(hy + DY[choice]);
      for (int i = 1; i < len; i++) { bx[i] = sx[i - 1]; by[i] = sy[i - 1]; }
      bfs(bx[0], by[0], bx, by, len);
      if (len > 4 && dist[by[len - 1] * gw + bx[len - 1]] < 0) choice = -1;
    }
    if (choice < 0) {
      // 2: stay safe: the move with the most room, preferring to keep the tail in reach
      int bestScore = -1;
      for (int k = 0; k < 4; k++) {
        int nx = hx + DX[k], ny = hy + DY[k];
        if (blocked(nx, ny, slen)) continue;
        int16_t *bx = tbx, *by = tby;
        bx[0] = (int16_t)nx; by[0] = (int16_t)ny;
        for (int i = 1; i < slen; i++) { bx[i] = sx[i - 1]; by[i] = sy[i - 1]; }
        bfs(nx, ny, bx, by, slen);
        int room = 0;
        for (int i = 0; i < gw * gh; i++) room += dist[i] >= 0;
        int sc2 = room * 4 + (dist[by[slen - 1] * gw + bx[slen - 1]] >= 0 ? 100000 : 0) + (dist[by[slen - 1] * gw + bx[slen - 1]] > 0 ? dist[by[slen - 1] * gw + bx[slen - 1]] : 0);
        if (sc2 > bestScore) { bestScore = sc2; choice = k; }
      }
    }
    if (choice < 0) { overT = 2.5f; return; }
    sdir = choice;
    int nx = hx + DX[choice], ny = hy + DY[choice];
    bool eat = nx == fx && ny == fy;
    if (eat && slen < gw * gh - 1) slen++;
    for (int i = slen - 1; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
    sx[0] = (int16_t)nx; sy[0] = (int16_t)ny;
    if (eat) { score++; if (score > hiscore) hiscore = score; sinceFood = 0; placeFood(); }
    else if (++sinceFood > gw * gh * 3) overT = 2.5f;  // going round in circles
  }

  // ---- pong (u along the long side, v across)
  float bu = 0, bv = 0, vu = 0, vv = 0, pa = 0, pb = 0, aimA = 0, aimB = 0;
  float errA = 0, errB = 0;  // how far off each player will be this time the ball comes to them
  int lastDir = 0;
  // a fresh misjudgement each time the ball heads to a player: at low skill often more than the
  // paddle can cover (a miss), at full skill none
  float misjudge() {
    const float k = 1.f - skill, pl = Lv() * 0.22f;
    return (rng.f() * 2.f - 1.f) * pl * 1.6f * k * sqrtf(k);
  }
  int scA = 0, scB = 0;
  float serveT = 0;
  float Lu() const { return (float)(W > H ? W : H); }
  float Lv() const { return (float)(W > H ? H : W); }
  void serve(int dir) {
    bu = Lu() * 0.5f; bv = Lv() * 0.5f;
    float a = (rng.f() - 0.5f) * 1.0f, sp = Lu() * 0.45f;
    vu = cosf(a) * sp * dir; vv = sinf(a) * sp;
    serveT = 0.8f; lastDir = 0;
  }
  void pongStart() { scA = scB = 0; overT = 0; pa = pb = Lv() * 0.5f; serve(rng.f() < 0.5f ? 1 : -1); }
  float predict(float u0, float v0, float du, float dv, float target) const {
    if (fabsf(du) < 1e-3f) return Lv() * 0.5f;
    float t = (target - u0) / du;
    if (t < 0) return Lv() * 0.5f;
    float v = v0 + dv * t, L = Lv() - 2.f;
    v = fmodf(v - 1.f, 2.f * L); if (v < 0) v += 2.f * L;
    if (v > L) v = 2.f * L - v;
    return v + 1.f;
  }
  void pongStep(float dt) {
    const float pl = Lv() * 0.22f, pu = 3.f, sp = Lv() * (0.35f + 1.25f * skill);
    if (serveT > 0) { serveT -= dt; return; }
    const int dir = vu < 0 ? -1 : 1;
    if (dir != lastDir) { lastDir = dir; if (dir < 0) errA = misjudge(); else errB = misjudge(); }
    // each player aims for where the ball will arrive, a little off when it's moving away
    float tA = vu < 0 ? predict(bu, bv, vu, vv, pu) : Lv() * 0.5f;
    float tB = vu > 0 ? predict(bu, bv, vu, vv, Lu() - pu) : Lv() * 0.5f;
    if (vu < 0) tA += errA; else tB += errB;
    aimA += (tA + (1.f - skill) * 3.f * sinf(T * 1.3f) - aimA) * fminf(1.f, dt * (2.f + 6.f * skill));
    aimB += (tB + (1.f - skill) * 3.f * sinf(T * 1.7f + 1.f) - aimB) * fminf(1.f, dt * (2.f + 6.f * skill));
    pa += clampf(aimA - pa, -sp * dt, sp * dt); pb += clampf(aimB - pb, -sp * dt, sp * dt);
    pa = clampf(pa, pl * 0.5f, Lv() - pl * 0.5f); pb = clampf(pb, pl * 0.5f, Lv() - pl * 0.5f);
    bu += vu * dt; bv += vv * dt;
    if (bv < 1.f) { bv = 2.f - bv; vv = fabsf(vv); }
    if (bv > Lv() - 1.f) { bv = 2.f * (Lv() - 1.f) - bv; vv = -fabsf(vv); }
    auto hit = [&](float pad, int side) {
      float off = (bv - pad) / (pl * 0.5f);
      if (fabsf(off) > 1.15f) return false;
      float spd = sqrtf(vu * vu + vv * vv) * 1.04f, a = off * 0.9f;
      if (spd > Lu() * 1.6f) spd = Lu() * 1.6f;
      vu = cosf(a) * spd * side; vv = sinf(a) * spd;
      return true;
    };
    if (bu < pu + 1.f && vu < 0) { if (!hit(pa, 1)) { if (bu < -2.f) { scB++; serve(1); } } else bu = pu + 1.f; }
    if (bu > Lu() - pu - 1.f && vu > 0) { if (!hit(pb, -1)) { if (bu > Lu() + 2.f) { scA++; serve(-1); } } else bu = Lu() - pu - 1.f; }
    if (scA >= 9 || scB >= 9) overT = 2.5f;
  }
  void toScreen(float u, float v, float& x, float& y) const {
    if (W > H) { x = u; y = v; } else { x = v; y = u; }
  }

  void startGame(int g) {
    game = g; since = 0; acc = 0;
    if (g == 1) blocksStart(); else if (g == 2) snakeStart(); else pongStart();
  }
 public:
  ~Arcade() { free(mem); }
  void release() override { free(mem); mem = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; chosen = -1; hiscore = 0;
    const int N = 40 * 32;
    if (!mem) mem = malloc(N * (6 * sizeof(int16_t) + 2));
    if (!mem) return;
    int16_t* b = (int16_t*)mem;
    sx = b; sy = b + N; dist = b + 2 * N; q = b + 3 * N; tbx = b + 4 * N; tby = b + 5 * N;
    occ = (uint8_t*)(b + 6 * N); save = occ + N;
  }
  bool atBreak() const override { return overT > 0; }  // game over
  void step(float dt, const Params& p) override {
    T += dt;
    if (!mem) return;
    skill = p.amount2;
    const int want = optIndex(p.amount, 3);
    if (want != chosen) { chosen = want; startGame(want + 1); }
    since += dt;
    if (overT > 0) {
      overT -= dt;
      if (overT <= 0) startGame(game);
      return;
    }
    if (game == 1) {
      if (flashT > 0) { flashT -= dt; if (flashT <= 0) clearFlashed(); return; }
      float rate = 14.f + score * 0.25f;  // moves per (sim) second, quicker as it goes
      acc += dt * rate;
      while (acc >= 1.f && overT <= 0 && flashT <= 0) { acc -= 1.f; blocksTick(); }
    } else if (game == 2) {
      acc += dt * (16.f + slen * 0.05f);
      while (acc >= 1.f && overT <= 0) { acc -= 1.f; snakeTick(); }
    } else {
      float h = dt * 2.f;
      while (h > 0) { float s = fminf(h, 0.01f); pongStep(s); h -= s; }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!mem) return;
    const float over = overT > 0 ? overT / 2.5f : 0.f;
    char buf[16];
    if (game == 1) {
      // well
      for (int y = oy - 1; y < H; y++) { blendPx(out, W, H, ox - 1, y, P.frame, 1.f); blendPx(out, W, H, ox + gw * cell, y, P.frame, 1.f); }
      auto box = [&](int gx, int gy, Col c) {
        for (int yy = 0; yy < cell; yy++)
          for (int xx = 0; xx < cell; xx++) {
            float sh = (xx == 0 || yy == 0) ? 1.15f : ((xx == cell - 1 || yy == cell - 1) ? 0.6f : 0.9f);
            blendPx(out, W, H, ox + gx * cell + xx, oy + gy * cell + yy, mul(c, sh), 1.f);
          }
      };
      for (int y = 0; y < gh; y++) {
        const bool fl = flashT > 0 && flashRows[y];
        for (int x = 0; x < gw; x++) {
          int c = board[y * gw + x];
          if (!c) continue;
          Col col = fl ? Col{255, 255, 255} : P.c[c - 1];
          if (over > 0 && (gh - y) > over * gh) col = mul(P.frame, 1.4f);  // game over: greys from the bottom
          box(x, y, col);
        }
      }
      if (over <= 0 && flashT <= 0) {
        Piece s; shape(pk, prot, s);
        for (int i = 0; i < 4; i++) if (pyy + s.y[i] >= 0) box(pxx + s.x[i], pyy + s.y[i], P.c[pk]);
      }
      // next piece and score
      Piece s; shape(nextPk, 0, s);
      int nx0 = W > H ? ox + gw * cell + 6 : 2, ny0 = W > H ? oy + 10 : 2;
      for (int i = 0; i < 4; i++)
        for (int yy = 0; yy < 3; yy++)
          for (int xx = 0; xx < 3; xx++) blendPx(out, W, H, nx0 + s.x[i] * 3 + xx, ny0 + s.y[i] * 3 + yy, P.c[nextPk], 1.f);
      if (p.flag) {
        snprintf(buf, sizeof(buf), "%d", score);
        tinyText(out, W, H, W > H ? ox + gw * cell + 6 : W - 2 - 4 * (int)strlen(buf), W > H ? oy + 24 : 3, buf, P.text, 1.f);
        if (W > H) { snprintf(buf, sizeof(buf), "%d", hiscore); tinyText(out, W, H, ox + gw * cell + 6, oy + 34, "HI", mul(P.text, 0.6f), 1.f); tinyText(out, W, H, ox + gw * cell + 6, oy + 41, buf, mul(P.text, 0.6f), 1.f); }
      }
    } else if (game == 2) {
      for (int x = ox - 1; x <= ox + gw * cell; x++) { blendPx(out, W, H, x, oy - 1, P.frame, 1.f); blendPx(out, W, H, x, oy + gh * cell, P.frame, 1.f); }
      for (int y = oy - 1; y <= oy + gh * cell; y++) { blendPx(out, W, H, ox - 1, y, P.frame, 1.f); blendPx(out, W, H, ox + gw * cell, y, P.frame, 1.f); }
      // food
      float pulse = 0.75f + 0.25f * sinf(T * 12.f);
      for (int yy = 0; yy < cell; yy++)
        for (int xx = 0; xx < cell; xx++)
          if (!((xx == 0 || xx == cell - 1) && (yy == 0 || yy == cell - 1))) blendPx(out, W, H, ox + fx * cell + xx, oy + fy * cell + yy, P.c[4], pulse);
      for (int i = slen - 1; i >= 0; i--) {
        float t = slen > 1 ? (float)i / (slen - 1) : 0.f;
        Col c = mix(P.c[3], mul(P.c[3], 0.45f), t);
        if (i == 0) c = add(c, {40, 40, 40});
        if (over > 0) c = (int)(over * 10) & 1 ? P.frame : c;
        for (int yy = 0; yy < cell; yy++)
          for (int xx = 0; xx < cell; xx++) {
            // joined to the next segment, with a gap elsewhere
            bool edgeX = xx == cell - 1, edgeY = yy == cell - 1;
            if (edgeX || edgeY) {
              bool joined = false;
              for (int k = -1; k <= 1; k += 2) {
                int j = i + k;
                if (j < 0 || j >= slen) continue;
                if (edgeX && !edgeY && sx[j] == sx[i] + 1 && sy[j] == sy[i]) joined = true;
                if (edgeY && !edgeX && sy[j] == sy[i] + 1 && sx[j] == sx[i]) joined = true;
              }
              if (!joined) continue;
            }
            blendPx(out, W, H, ox + sx[i] * cell + xx, oy + sy[i] * cell + yy, c, 1.f);
          }
      }
      if (p.flag) { snprintf(buf, sizeof(buf), "%d", score); tinyText(out, W, H, ox + 1, oy + 1, buf, P.text, 0.8f); }
    } else {
      // net
      for (int k = 0; k < (int)Lv(); k += 4) { float x, y; toScreen(Lu() * 0.5f, k + 1.f, x, y); blendPx(out, W, H, (int)x, (int)y, P.frame, 1.f); blendPx(out, W, H, (int)x, (int)y + (W > H ? 1 : 0), P.frame, 1.f); }
      const float pl = Lv() * 0.22f;
      for (int side = 0; side < 2; side++) {
        float pos = side ? pb : pa, u0 = side ? Lu() - 3.f : 1.f;
        for (float v = pos - pl * 0.5f; v < pos + pl * 0.5f; v += 0.5f)
          for (int du = 0; du < 2; du++) { float x, y; toScreen(u0 + du, v, x, y); blendPx(out, W, H, (int)x, (int)y, P.c[side ? 1 : 0], 1.f); }
      }
      if (serveT <= 0 || ((int)(serveT * 8) & 1)) {
        float x, y; toScreen(bu, bv, x, y);
        dot(out, W, H, x, y, 1.1f, P.text, 1.f, false);
      }
      if (p.flag) {
        snprintf(buf, sizeof(buf), "%d", scA);
        float x, y; toScreen(Lu() * 0.5f - 8.f, 3.f, x, y);
        if (W > H) tinyText(out, W, H, (int)x, (int)y, buf, P.text, 0.7f);
        else tinyText(out, W, H, 3, H / 2 - 8, buf, P.text, 0.7f);
        snprintf(buf, sizeof(buf), "%d", scB);
        if (W > H) tinyText(out, W, H, W / 2 + 6, 3, buf, P.text, 0.7f);
        else tinyText(out, W, H, 3, H / 2 + 4, buf, P.text, 0.7f);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(arcade, fx::effect<fx::Arcade>("arcade", "Arcade")
    .group("computers", 70)
    .amount(0)
    .amount2(70)
    .flag(1)
    .cycleChoices(30)
    .psram()
    .card(R"card(tog2:'Show the score',cl:['Background','Pieces','Bright pieces'],amt:'Game',amtOpts:['Falling blocks','Snake','Pong'],amt2:'Skill',pals:[['Bright','#00dce6','#f0dc00'],['Green screen','#28c850','#b4ffb4'],['Neon','#ff00a0','#00e6ff'],['Pastel','#e6785a','#8cb4c8'],['Pea green','#306230','#9bbc0f'],['Amber','#c86400','#ffd25a'],['Ice','#3c78dc','#c8f0ff'],['Sunset','#e63278','#ffaa32']])card"));
