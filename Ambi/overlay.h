// overlay.h - clock drawn on top of any effect (hardware independent)
// Fonts: 0 = pixel (5x7 blocks, scaled by whole pixels), 1..3 = smooth anti-aliased fonts from
// fonts.h (48 px masters scaled to any height). Layouts: across ("12:34") or stacked (one digit per
// row, the colon turned on its side) or 2 x 2 (hours over minutes). Nine positions. Sizes: small / medium / large, or XL = the largest that fits.
#pragma once
#include "src/fx.h"
#include "fonts.h"

namespace fx {

// 5x7 pixel font, one byte per row (low 5 bits, MSB on the left)
static const uint8_t DIGITS_5X7[10][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
};
static const uint8_t LETTERS_5X7[3][7] = {  // A, P, M
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},
};

struct ClockStyle {
  uint8_t position = 0;   // 0 centre, 1 top, 2 bottom, 3 top left, 4 top right, 5 left, 6 right, 7 bottom left, 8 bottom right
  uint8_t size = 0;       // 0 small, 1 medium, 2 large, 3 XL (as big as fits)
  uint8_t font = 0;       // 0 pixel, 1 smooth bold, 2 smooth regular, 3 smooth mono
  uint8_t stacked = 0;    // 0 across, 1 digits in a single column, 2 two rows (hours over minutes)
  bool ampm = false;      // show AM / PM (12 hour clock)
  bool pm = false;
  bool border = true;     // outline so it reads over any effect
  float opacity = 0.8f;   // 0..1
  Col colour = {255, 255, 255};
  Col borderColour = {0, 0, 0};
  const char* date = nullptr;  // a line under the time (capitals, digits, spaces, /), nullptr: none
};

// one thing to draw: a digit, the colon, the colon on its side (stacked), or a letter
enum GlyphKind : uint8_t { G_DIGIT, G_COLON, G_SEP, G_LETTER };

struct ClockFont {
  int font, h;  // h = digit height in pixels
  int sc() const { return h / 7 > 0 ? h / 7 : 1; }  // pixel font scale
  const AAGlyphs* aa() const { return AA_FONTS[font - 1]; }
  float k() const { return (float)h / aa()->h; }
  int width(GlyphKind g, int idx) const {
    if (font == 0) return g == G_COLON ? sc() : (g == G_SEP ? 7 * sc() : 5 * sc());
    const AAGlyphs* a = aa();
    int w = g == G_DIGIT ? a->dw : (g == G_COLON ? a->cw : (g == G_SEP ? a->h : a->lw[idx]));
    int r = (int)(w * k() + 0.5f);
    return r > 0 ? r : 1;
  }
  int height(GlyphKind g) const {
    if (g != G_SEP) return font == 0 ? 7 * sc() : h;
    if (font == 0) return sc();
    int r = (int)(aa()->cw * k() + 0.5f);
    return r > 0 ? r : 1;
  }
  // coverage 0..255 of output pixel (x, y) of a glyph drawn w x hh
  uint8_t alpha(GlyphKind g, int idx, int x, int y, int w, int hh) const {
    if (font == 0) {
      int s = sc(), cx = x / s, cy = y / s;
      if (g == G_COLON) return (cy == 2 || cy == 4) ? 255 : 0;
      if (g == G_SEP) return (cx == 2 || cx == 4) ? 255 : 0;
      const uint8_t* rows = g == G_DIGIT ? DIGITS_5X7[idx] : LETTERS_5X7[idx];
      return (cy < 7 && cx < 5 && ((rows[cy] >> (4 - cx)) & 1)) ? 255 : 0;
    }
    const AAGlyphs* a = aa();
    const uint8_t* src;
    int sw, sh = a->h;
    if (g == G_DIGIT) { src = a->digit[idx]; sw = a->dw; }
    else if (g == G_LETTER) { src = a->letter[idx]; sw = a->lw[idx]; }
    else { src = a->colon; sw = a->cw; }
    // G_SEP is the colon turned on its side: output (x, y) reads the colon at (y, x)
    bool tr = g == G_SEP;
    int ow = tr ? hh : w, oh = tr ? w : hh, ox = tr ? y : x, oy = tr ? x : y;
    float fx = (float)sw / ow, fy = (float)sh / oh;
    int n = (int)ceilf(fx > fy ? fx : fy) + 1;  // supersample: smooth at every size
    if (n > 6) n = 6;
    uint32_t sum = 0;
    for (int j = 0; j < n; j++)
      for (int i = 0; i < n; i++) {
        int sx = (int)((ox + (i + 0.5f) / n) * fx), sy = (int)((oy + (j + 0.5f) / n) * fy);
        if (sx >= sw) sx = sw - 1;
        if (sy >= sh) sy = sh - 1;
        sum += src[sy * sw + sx];
      }
    return (uint8_t)(sum / (n * n));
  }
};

struct ClockItem { GlyphKind g; int8_t idx; int x, y, w, h; };

// lay the clock out at digit height h; returns the item count, fills total width / height
static inline int layoutClock(const ClockFont& f, const int* digits, int nd, const ClockStyle& st, ClockItem* it, int& tw, int& th) {
  const int h = f.h;
  const int gap = f.font == 0 ? f.sc() : (h * 12 + 50) / 100 > 0 ? (h * 12 + 50) / 100 : 1;
  ClockFont fa = f;  // AM / PM letters at a bit under half the digit height
  fa.h = f.font == 0 ? 7 * (f.sc() / 2 > 0 ? f.sc() / 2 : 1) : (h * 42 + 50) / 100;
  if (fa.h < 5) fa.h = 5;
  int n = 0;
  auto add = [&](GlyphKind g, int idx, const ClockFont& ff) {
    it[n].g = g; it[n].idx = idx; it[n].w = ff.width(g, idx); it[n].h = ff.height(g); n++;
  };
  for (int i = 0; i < nd; i++) {
    if (i == nd - 2 && st.stacked != 2) add(st.stacked ? G_SEP : G_COLON, 0, f);  // 2 x 2: no separator
    add(G_DIGIT, digits[i], f);
  }
  int nl = 0;
  if (st.ampm) { add(G_LETTER, st.pm ? 1 : 0, fa); add(G_LETTER, 2, fa); nl = 2; }
  const int nm = n - nl;  // main items (digits and colon)
  if (!st.stacked) {
    int x = 0;
    for (int i = 0; i < nm; i++) { it[i].x = x; it[i].y = (h - it[i].h) / 2; x += it[i].w + gap; }
    x -= gap;
    if (nl) {
      x += gap * 2;
      for (int i = nm; i < n; i++) { it[i].x = x; it[i].y = 0; x += it[i].w + (f.font == 0 ? fa.sc() : 1); }
      x -= f.font == 0 ? fa.sc() : 1;
    }
    tw = x; th = h;
  } else {
    int y = 0, maxw = 0;
    if (st.stacked == 2) {
      // two rows: hour digits (1 or 2) over the minute digits, each row centred
      const int nh = nm - 2, rowGap = gap * 2;
      int rw[2] = {0, 0};
      for (int i = 0; i < nm; i++) rw[i >= nh] += it[i].w + gap;
      rw[0] -= gap; rw[1] -= gap;
      maxw = rw[0] > rw[1] ? rw[0] : rw[1];
      int x[2] = {(maxw - rw[0]) / 2, (maxw - rw[1]) / 2};
      for (int i = 0; i < nm; i++) { int r = i >= nh; it[i].x = x[r]; it[i].y = r ? h + rowGap : 0; x[r] += it[i].w + gap; }
      y = 2 * h + rowGap;
    } else {
      // single column; the sideways colon gets extra room on both sides so it sits evenly
      // between the hours and minutes instead of crowding the digit below
      for (int i = 0; i < nm; i++) {
        const int g = (it[i].g == G_SEP || (i + 1 < nm && it[i + 1].g == G_SEP)) ? gap * 2 : gap;
        it[i].y = y; y += it[i].h + g; if (it[i].w > maxw) maxw = it[i].w;
      }
      y -= gap;
    }
    int lw = 0;
    if (nl) {
      y += gap * 2;
      for (int i = nm; i < n; i++) lw += it[i].w + 1;
      lw -= 1;
      int lx = 0;
      for (int i = nm; i < n; i++) { it[i].y = y; it[i].x = lx; lx += it[i].w + 1; }
      y += fa.h;
      if (lw > maxw) maxw = lw;
    }
    if (st.stacked != 2) for (int i = 0; i < nm; i++) it[i].x = (maxw - it[i].w) / 2;
    if (nl) for (int i = nm; i < n; i++) it[i].x += (maxw - lw) / 2;
    tw = maxw; th = y;
  }
  return n;
}

// the date line's characters: glyph57's capitals and digits, plus /
static inline const uint8_t* dateGlyph(char c) {
  static const uint8_t SLASH[7] = {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10};
  return c == '/' ? SLASH : glyph57(c);
}

// Draws the time with an optional border so it reads over any effect.
// The smooth fonts are supersampled (up to 36 samples a pixel), far too slow to redo every frame on the
// board (~13 ms), so the shape (digit coverage and border) is kept and only rebuilt when something in
// it changes: the time, the colon blinking, the date or the style. Each frame just blends it on.
static inline bool buildClock(uint8_t* mask, uint8_t* edge, int W, int H, int hour, int minute, bool colonOn,
                              bool leadingZero, const ClockStyle& st, int& x0, int& y0, int& x1, int& y1);
struct ClockKey {
  int W, H, hour, minute;
  uint8_t colonOn, leadingZero, position, size, font, stacked, ampm, pm, border;
  char date[16];
};
static inline void drawClock(RGB* out, int W, int H, int hour, int minute, bool colonOn, bool leadingZero,
                             const ClockStyle& st) {
  static ClockKey last;
  static bool valid = false;
  static uint8_t *mask = nullptr, *edge = nullptr;  // digit coverage, border coverage (0..255)
  static int cap = 0, cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0;  // the area they cover
  ClockKey key;
  memset(&key, 0, sizeof(key));  // padding too: compared with memcmp
  key.W = W; key.H = H; key.hour = hour; key.minute = minute;
  key.colonOn = colonOn; key.leadingZero = leadingZero; key.position = st.position; key.size = st.size;
  key.font = st.font; key.stacked = st.stacked; key.ampm = st.ampm; key.pm = st.pm; key.border = st.border;
  if (st.date) strncpy(key.date, st.date, sizeof(key.date) - 1);
  if (!valid || memcmp(&key, &last, sizeof(key)) != 0) {
    valid = false;
    if (W * H > cap) {
      free(mask); free(edge);
      mask = (uint8_t*)malloc(W * H); edge = (uint8_t*)malloc(W * H);
      cap = mask && edge ? W * H : 0;
    }
    if (!cap || !buildClock(mask, edge, W, H, hour, minute, colonOn, leadingZero, st, cx0, cy0, cx1, cy1)) return;
    last = key; valid = true;
  }
  for (int y = cy0; y < cy1; y++)
    for (int x = cx0; x < cx1; x++) {
      const int i = y * W + x;
      if (edge[i]) blendPx(out, W, H, x, y, st.borderColour, st.opacity * 0.9f * edge[i] * (1.f / 255.f));
      if (mask[i]) blendPx(out, W, H, x, y, st.colour, st.opacity * mask[i] * (1.f / 255.f));
    }
}

// Lays the clock out and fills mask (digit coverage) and edge (border coverage) over the area
// [x0, x1) x [y0, y1). False if it doesn't fit.
static inline bool buildClock(uint8_t* mask, uint8_t* edge, int W, int H, int hour, int minute, bool colonOn,
                              bool leadingZero, const ClockStyle& st, int& x0, int& y0, int& x1, int& y1) {
  int digits[4], nd = 0;
  if (hour >= 10 || leadingZero) digits[nd++] = hour / 10;
  digits[nd++] = hour % 10;
  digits[nd++] = minute / 10;
  digits[nd++] = minute % 10;

  ClockFont f{st.font > 3 ? 0 : st.font, 14};
  const int maxW = W - 4, maxH = H - 4;   // leave room for the border
  const int step = f.font == 0 ? 7 : 1;
  static const int SIZES[3] = {14, 20, 28};
  int h = st.size >= 3 ? (f.font == 0 ? (H / 7) * 7 : (H < 64 ? H : 64)) : SIZES[st.size];
  if (f.font == 0 && st.size < 3) h = 7 * (st.size + 2);   // pixel font: 2x, 3x, 4x
  ClockItem it[8];
  int n = 0, tw = 0, th = 0;
  // the date: 5 x 7 capitals, scaled with the clock, centred under it
  const int nc = st.date ? (int)strlen(st.date) : 0;
  int ds = 0, dw = 0, dh = 0, dgap = 0, bw = 0, bh = 0;
  for (; h >= 7; h -= step) {             // shrink until it fits (XL starts as big as possible)
    f.h = h;
    n = layoutClock(f, digits, nd, st, it, tw, th);
    bw = tw; bh = th;
    if (nc) {
      ds = f.font == 0 ? (f.sc() / 2 > 0 ? f.sc() / 2 : 1) : ((h + 6) / 21 > 0 ? (h + 6) / 21 : 1);
      dw = nc * 6 * ds - ds; dh = 7 * ds; dgap = h / 6 > 2 ? h / 6 : 2;
      if (dw > bw) bw = dw;
      bh = th + dgap + dh;
    }
    if (bw <= maxW && bh <= maxH) break;
  }
  if (h < 7) return false;
  const int tx = (bw - tw) / 2;           // the time within the block (wider when the date is)

  // anchor: column 0 left / 1 centre / 2 right, row 0 top / 1 middle / 2 bottom (2 px margin
  // for the border)
  static const uint8_t AX[9] = {1, 1, 1, 0, 2, 0, 2, 0, 2}, AY[9] = {1, 0, 2, 0, 0, 1, 1, 2, 2};
  const int pos = st.position < 9 ? st.position : 0;
  const int bx = AX[pos] == 0 ? 2 : (AX[pos] == 2 ? W - bw - 2 : (W - bw) / 2);
  const int oy = AY[pos] == 0 ? 2 : (AY[pos] == 2 ? H - bh - 2 : (H - bh) / 2);
  const int ox = bx + tx;
  memset(mask, 0, W * H);
  memset(edge, 0, W * H);
  for (int i = 0; i < n; i++) {
    if ((it[i].g == G_COLON || it[i].g == G_SEP) && !colonOn) continue;
    for (int y = 0; y < it[i].h; y++)
      for (int x = 0; x < it[i].w; x++) {
        int px = ox + it[i].x + x, py = oy + it[i].y + y;
        if (px < 0 || py < 0 || px >= W || py >= H) continue;
        uint8_t a = f.font == 0 && it[i].g == G_LETTER
                        ? ClockFont{0, it[i].h}.alpha(it[i].g, it[i].idx, x, y, it[i].w, it[i].h)
                        : (it[i].g == G_LETTER ? ClockFont{f.font, it[i].h} : f).alpha(it[i].g, it[i].idx, x, y, it[i].w, it[i].h);
        if (a > mask[py * W + px]) mask[py * W + px] = a;
      }
  }
  if (nc) {  // the date line
    const int dx0 = bx + (bw - dw) / 2, dy0 = oy + th + dgap;
    for (int i = 0; i < nc; i++) {
      const uint8_t* g = dateGlyph(st.date[i]);
      if (!g) continue;  // space
      for (int y = 0; y < dh; y++)
        for (int x = 0; x < 5 * ds; x++) {
          if (!((g[y / ds] >> (4 - x / ds)) & 1)) continue;
          const int px = dx0 + i * 6 * ds + x, py = dy0 + y;
          if (px >= 0 && py >= 0 && px < W && py < H) mask[py * W + px] = 255;
        }
    }
  }
  // border: 1 px around the digits, strongest where the digits are solid
  if (st.border) {
    for (int y = oy - 2; y < oy + bh + 2; y++)
      for (int x = bx - 2; x < bx + bw + 2; x++) {
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        int m = 0;
        for (int dy = -1; dy <= 1; dy++)
          for (int dx = -1; dx <= 1; dx++) {
            int xx = x + dx, yy = y + dy;
            if (xx >= 0 && yy >= 0 && xx < W && yy < H && mask[yy * W + xx] > m) m = mask[yy * W + xx];
          }
        float a = m / 255.f * (1.f - mask[y * W + x] / 255.f);
        if (a > 0.01f) edge[y * W + x] = (uint8_t)(a * 255.f + 0.5f);
      }
  }
  x0 = bx - 2 > 0 ? bx - 2 : 0; y0 = oy - 2 > 0 ? oy - 2 : 0;
  x1 = bx + bw + 2 < W ? bx + bw + 2 : W; y1 = oy + bh + 2 < H ? oy + bh + 2 : H;
  return true;
}

}  // namespace fx
