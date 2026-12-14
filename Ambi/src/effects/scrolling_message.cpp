#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Scrolling message
// Text typed on the web page (fxMessage), scrolling across the panel like a sign. Amount = text size,
// amount2 = colouring (one colour, a gradient from top to bottom, each letter its own hue, a rainbow
// wave), amount3 = wave (letters bobbing up and down), flag = LED dots (each dot of the letters a
// separate light), flag2 = shadow, flag3 = stand still, centred, when the text fits.
// The letters are a 5 x 7 font with every printable character, trimmed to their own width, so the text
// is proportionally spaced. Each dot is drawn as a square of the size chosen, its left and right edges
// anti-aliased, so the scroll is smooth rather than jumping a whole pixel at a time.
class ScrollingMessage : public Effect {
  float pos = 0;  // pixels scrolled
  // columns of each character, 32 (space) to 126 (~): bit 0 is the top row
  static const uint8_t* glyph(char ch) {
    static const uint8_t F[95][5] = {
        {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00}, {0x14, 0x7F, 0x14, 0x7F, 0x14},
        {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62}, {0x36, 0x49, 0x55, 0x22, 0x50}, {0x00, 0x05, 0x03, 0x00, 0x00},
        {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x08, 0x2A, 0x1C, 0x2A, 0x08}, {0x08, 0x08, 0x3E, 0x08, 0x08},
        {0x00, 0x50, 0x30, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x60, 0x60, 0x00, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},
        {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
        {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03},
        {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x36, 0x36, 0x00, 0x00}, {0x00, 0x56, 0x36, 0x00, 0x00},
        {0x08, 0x14, 0x22, 0x41, 0x00}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x51, 0x09, 0x06},
        {0x32, 0x49, 0x79, 0x41, 0x3E}, {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
        {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A},
        {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
        {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
        {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31},
        {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},
        {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0x00, 0x7F, 0x41, 0x41, 0x00},
        {0x02, 0x04, 0x08, 0x10, 0x20}, {0x00, 0x41, 0x41, 0x7F, 0x00}, {0x04, 0x02, 0x01, 0x02, 0x04}, {0x40, 0x40, 0x40, 0x40, 0x40},
        {0x00, 0x01, 0x02, 0x04, 0x00}, {0x20, 0x54, 0x54, 0x54, 0x78}, {0x7F, 0x48, 0x44, 0x44, 0x38}, {0x38, 0x44, 0x44, 0x44, 0x20},
        {0x38, 0x44, 0x44, 0x48, 0x7F}, {0x38, 0x54, 0x54, 0x54, 0x18}, {0x08, 0x7E, 0x09, 0x01, 0x02}, {0x0C, 0x52, 0x52, 0x52, 0x3E},
        {0x7F, 0x08, 0x04, 0x04, 0x78}, {0x00, 0x44, 0x7D, 0x40, 0x00}, {0x20, 0x40, 0x44, 0x3D, 0x00}, {0x7F, 0x10, 0x28, 0x44, 0x00},
        {0x00, 0x41, 0x7F, 0x40, 0x00}, {0x7C, 0x04, 0x18, 0x04, 0x78}, {0x7C, 0x08, 0x04, 0x04, 0x78}, {0x38, 0x44, 0x44, 0x44, 0x38},
        {0x7C, 0x14, 0x14, 0x14, 0x08}, {0x08, 0x14, 0x14, 0x18, 0x7C}, {0x7C, 0x08, 0x04, 0x04, 0x08}, {0x48, 0x54, 0x54, 0x54, 0x20},
        {0x04, 0x3F, 0x44, 0x40, 0x20}, {0x3C, 0x40, 0x40, 0x20, 0x7C}, {0x1C, 0x20, 0x40, 0x20, 0x1C}, {0x3C, 0x40, 0x30, 0x40, 0x3C},
        {0x44, 0x28, 0x10, 0x28, 0x44}, {0x0C, 0x50, 0x50, 0x50, 0x3C}, {0x44, 0x64, 0x54, 0x4C, 0x44}, {0x00, 0x08, 0x36, 0x41, 0x00},
        {0x00, 0x00, 0x7F, 0x00, 0x00}, {0x00, 0x41, 0x36, 0x08, 0x00}, {0x08, 0x04, 0x08, 0x10, 0x08}};
    const int i = (uint8_t)ch - 32;
    return F[i >= 0 && i < 95 ? i : 31];  // anything else: '?'
  }
  // the columns of a character that have dots (a space: 3 columns), and where they start
  static void span(char ch, int& first, int& width) {
    const uint8_t* g = glyph(ch);
    int a = 0, b = 4;
    while (a <= 4 && !g[a]) a++;
    if (a > 4) { first = 0; width = 3; return; }
    while (!g[b]) b--;
    first = a; width = b - a + 1;
  }
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {  // text, second colour, background
        {{255, 140, 20}, {255, 60, 0}, {0, 0, 0}},        // amber sign
        {{255, 30, 20}, {255, 120, 0}, {0, 0, 0}},        // red sign
        {{40, 255, 80}, {0, 160, 255}, {0, 0, 0}},        // green
        {{255, 255, 255}, {150, 190, 255}, {0, 0, 0}},    // white
        {{255, 0, 0}, {0, 255, 0}, {0, 0, 0}},            // rainbow (drawn as hues)
        {{255, 0, 200}, {0, 230, 255}, {10, 0, 20}},      // neon
        {{255, 230, 80}, {255, 120, 0}, {0, 10, 40}},     // yellow on navy
        {{255, 255, 255}, {255, 200, 200}, {120, 0, 0}},  // white on red
    };
    return P[i % NUM_PALETTES];
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override { W = w; H = h; T = 0; pos = 0; }
  void step(float dt, const Params&) override {
    T += dt;
    pos += dt * 30.f * (H / 64.f + 0.5f) / 1.5f;  // about 30 px a second on a 64 px high panel
    if (pos > 1e6f) pos = 0;
  }
  void draw(RGB* out, const Params& p) override {
    static const int SZ[6] = {1, 2, 3, 4, 6, 8};
    int s = SZ[optIndex(p.amount, 6)];
    while (s > 1 && 7 * s > H) s--;  // keep the text on the panel
    const int colouring = optIndex(p.amount2, 4);
    const bool rainbow = !p.direct && p.palette % NUM_PALETTES == 4;
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    const Col bg = C[2];
    for (int i = 0; i < W * H; i++) out[i] = toRGB(bg);
    const char* msg = fxMessage;
    const int n = (int)strlen(msg);
    if (!n) return;
    // the text's width in dots
    int total = 0;
    for (int i = 0; i < n; i++) { int f, w; span(msg[i], f, w); total += w + 1; }
    total -= 1;
    const float textW = (float)total * s;
    float x0;
    if (p.flag3 && textW <= W) x0 = (W - textW) * 0.5f;  // it fits: stand still
    else {
      const float cycle = textW + W;  // all the way through, then in again from the right
      float q = pos - floorf(pos / cycle) * cycle;
      x0 = W - q;
    }
    const float wave = p.amount3 * 2.5f * s;  // letters bob by up to 2.5 dots
    const int y0 = (H - 7 * s) / 2;
    const bool led = p.flag && s >= 2;
    const int ds = led ? s - 1 : s;  // drawn size of a dot
    // drawn twice with a shadow: all the shadow first, so it never falls on a letter
    for (int pass = p.flag2 ? 0 : 1; pass < 2; pass++) {
    int cx = 0;  // column, in dots
    for (int i = 0; i < n; i++) {
      int f, w;
      span(msg[i], f, w);
      const float lx = x0 + cx * s;
      if (lx > W || lx + w * s < 0) { cx += w + 1; continue; }
      const uint8_t* g = glyph(msg[i]);
      const float bob = wave > 0 ? fsin(T * 4.f - i * 0.6f) * wave : 0.f;
      const int ly = y0 + (int)floorf(bob + 0.5f);
      Col letter = C[0];
      if (colouring == 2) letter = hueCol(i * 0.09f);
      else if (rainbow && colouring == 0) letter = hueCol(i * 0.09f + T * 0.05f);
      for (int c = 0; c < w; c++) {
        const uint8_t bits = g[f + c];
        if (!bits) continue;
        const float dx = lx + c * s;  // left edge of this column of dots
        if (dx >= W || dx + ds <= 0) continue;
        const int xa = (int)floorf(dx), xb = (int)floorf(dx + ds);
        const float fa = 1.f - (dx - xa), fb = dx + ds - xb;  // coverage of the first and last pixels
        for (int r = 0; r < 7; r++) {
          if (!(bits & (1 << r))) continue;
          Col col = letter;
          if (colouring == 1) col = mix(C[0], C[1], (r + 0.5f) / 7.f);
          else if (colouring == 3) col = hueCol((dx / W) * 0.7f - T * 0.15f);
          for (int yy = 0; yy < ds; yy++) {
            const int y = ly + r * s + yy;
            if (y < 0 || y >= H) continue;
            for (int x = xa; x <= xb; x++) {
              const float cov = x == xa ? (xa == xb ? (float)ds : fa) : (x == xb ? fb : 1.f);
              if (cov <= 0.001f) continue;
              if (pass == 0) blendPx(out, W, H, x + (s + 1) / 2, y + (s + 1) / 2, {0, 0, 0}, 0.7f * fminf(cov, 1.f));
              else blendPx(out, W, H, x, y, col, fminf(cov, 1.f));
            }
          }
        }
      }
      cx += w + 1;
    }
    }
  }
};

}  // namespace fx

FX_REGISTER(scrolling_message, fx::effect<fx::ScrollingMessage>("scrollingmessage", "Scrolling message")
    .group("computers", 96)
    .amount(40)
    .amount2(0)
    .amount3(0)
    .flag3(1)
    .card(R"card(text:'Message',tog2:'LED dots',tog3:'Shadow',tog4:'Stand still when it fits',cc:['Text','Second colour','Background'],cl:['Text','Second colour','Background'],amt:'Text size',amtOpts:['7 pixels high','14 pixels high','21 pixels high','28 pixels high','42 pixels high','56 pixels high'],amt2:'Colouring',amt2Opts:['One colour','Gradient, top to bottom','Each letter its own colour','Rainbow wave'],amt3:'Wave',pals:[['Amber','#ff3c00','#ff8c14'],['Red','#ff7800','#ff1e14'],['Green','#00a0ff','#28ff50'],['White','#96beff','#ffffff'],['Rainbow','#ff0000','#0000ff'],['Neon','#ff00c8','#00e6ff'],['Yellow on navy','#000a28','#ffe650'],['White on red','#780000','#ffffff']])card"));
