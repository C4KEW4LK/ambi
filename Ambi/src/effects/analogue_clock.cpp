#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Analogue clock
// A clock face drawn with smooth (anti-aliased) edges. Amount = face: classic (ticks), numbers, Roman
// numerals, railway (bold bars, a red second hand ending in a disc), minimal (four marks), aviator
// (a triangle at 12, big numbers), night (no face, glowing hands, the seconds a dot running round the
// rim), and the classic face with the day, date and time beside it (panels about twice as wide as tall).
// The colours come from the palette. flag = second hand, flag2 = it sweeps instead of ticking.
class AnalogueClock : public Effect {
  enum { CLASSIC, NUMBERS, ROMAN, RAILWAY, MINIMAL, AVIATOR, NIGHT, DATE, NSTYLES };
  struct Pal { Col face, rim, ticks, hands, sec; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{226, 222, 212}, {80, 80, 88}, {40, 40, 48}, {30, 30, 36}, {210, 40, 40}},         // white face
        {{235, 218, 182}, {120, 90, 50}, {70, 50, 30}, {50, 35, 20}, {190, 60, 30}},        // cream
        {{18, 18, 22}, {150, 150, 160}, {220, 220, 230}, {235, 235, 240}, {255, 140, 40}},  // black face
        {{15, 30, 70}, {190, 160, 90}, {230, 200, 120}, {240, 215, 140}, {255, 90, 80}},    // navy and gold
        {{14, 50, 34}, {190, 170, 110}, {230, 220, 180}, {240, 230, 200}, {255, 120, 60}},  // racing green
        {{6, 0, 16}, {255, 40, 200}, {0, 220, 255}, {0, 240, 255}, {255, 60, 200}},         // neon
        {{190, 195, 205}, {90, 95, 105}, {30, 35, 45}, {20, 25, 35}, {30, 110, 230}},       // silver
        {{240, 215, 215}, {150, 90, 100}, {110, 50, 60}, {90, 40, 50}, {200, 40, 90}},      // rose
    };
    return P[i % NUM_PALETTES];
  }
  // a line with round ends, w wide, anti-aliased
  void capsule(RGB* out, float x0, float y0, float x1, float y1, float w, Col c, float a) const {
    const float r = w * 0.5f;
    const int bx0 = (int)floorf(fminf(x0, x1) - r - 1), bx1 = (int)ceilf(fmaxf(x0, x1) + r + 1);
    const int by0 = (int)floorf(fminf(y0, y1) - r - 1), by1 = (int)ceilf(fmaxf(y0, y1) + r + 1);
    const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, il2 = l2 > 1e-6f ? 1.f / l2 : 0.f;
    for (int y = by0 < 0 ? 0 : by0; y <= by1 && y < H; y++)
      for (int x = bx0 < 0 ? 0 : bx0; x <= bx1 && x < W; x++) {
        const float px = x + 0.5f - x0, py = y + 0.5f - y0;
        const float t = clampf((px * dx + py * dy) * il2, 0.f, 1.f);
        const float ex = px - dx * t, ey = py - dy * t;
        const float cov = clampf(r - sqrtf(ex * ex + ey * ey) + 0.5f, 0.f, 1.f);
        if (cov > 0.f) blendPx(out, W, H, x, y, c, cov * a);
      }
  }
  void disc(RGB* out, float cx, float cy, float r, Col c, float a) const { capsule(out, cx, cy, cx, cy, 2 * r, c, a); }
  // a hand or mark from l0 to l1 along the direction of frac (0 = 12 o'clock)
  void radial(RGB* out, float cx, float cy, float frac, float l0, float l1, float w, Col c) const {
    const float an = frac * 6.2831853f, s = fsin(an), co = fcos(an);
    capsule(out, cx + s * l0, cy - co * l0, cx + s * l1, cy - co * l1, w, c, 1.f);
  }
  // text centred on (x, y): the 3 x 5 letters on small faces, 5 x 7 on big ones
  void label(RGB* out, float x, float y, const char* s, bool big, Col c) const {
    const int n = (int)strlen(s);
    if (big) {
      int x0 = (int)lroundf(x - (n * 6 - 1) * 0.5f), y0 = (int)lroundf(y - 3.5f);
      for (int i = 0; i < n; i++) char57(out, W, H, x0 + 6 * i, y0, s[i], 1, c, 1.f);
    } else {
      tinyText(out, W, H, (int)lroundf(x - (n * 4 - 1) * 0.5f), (int)lroundf(y - 2.5f), s, c, 1.f);
    }
  }
  // a numeral just inside radius l, pulled in by however far its box reaches outwards in that direction
  void numeral(RGB* out, float cx, float cy, float frac, float l, const char* s, bool big, Col c) const {
    const int n = (int)strlen(s);
    const float tw = big ? n * 6 - 1 : n * 4 - 1, th = big ? 7 : 5;
    const float an = frac * 6.2831853f, sx = fsin(an), sy = fcos(an);
    const float r = l - 0.5f - fabsf(sx) * tw * 0.5f - fabsf(sy) * th * 0.5f;
    label(out, cx + sx * r, cy - sy * r, s, big, c);
  }
  void face(RGB* out, float cx, float cy, float R, const Pal& P, int st) const {
    const float k = R / 30.f;
    if (st == NIGHT) {
      for (int i = 0; i < 60; i++) {
        const bool hour = i % 5 == 0, big = i % 15 == 0;
        if (!hour && R < 20) continue;
        const float an = i * 6.2831853f / 60, l = R * 0.93f;
        const float r = (big ? 1.4f : hour ? 0.9f : 0.4f) * fmaxf(k, 0.6f);
        disc(out, cx + fsin(an) * l, cy - fcos(an) * l, r, hour ? mix(P.ticks, P.hands, 0.5f) : mul(P.rim, 0.6f), 1.f);
      }
      return;
    }
    const float rimW = fmaxf(1.f, (st == RAILWAY || st == MINIMAL ? 1.f : 1.6f) * k);
    for (int y = (int)(cy - R - 2); y <= (int)(cy + R + 2); y++)
      for (int x = (int)(cx - R - 2); x <= (int)(cx + R + 2); x++) {
        const float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
        const float cov = clampf(R - d + 0.5f, 0.f, 1.f);
        if (cov <= 0.f) continue;
        const float rim = clampf(rimW * 0.5f - fabsf(d - (R - rimW * 0.5f)) + 0.5f, 0.f, 1.f);
        const float sh = 1.f + 0.06f * ((cy - y) + (cx - x)) / R;  // lighter towards the top left
        blendPx(out, W, H, x, y, mix(mul(P.face, sh), P.rim, rim), cov);
      }
    const float edge = R - rimW - 0.6f * k;  // where the marks start, inside the rim
    const bool bigText = R >= 40;
    const Col minor = mix(P.ticks, P.face, 0.45f);
    static const char* ARABIC[12] = {"12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"};
    static const char* ROMANS[12] = {"XII", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI"};
    for (int i = 0; i < 60; i++) {
      const bool hour = i % 5 == 0, quarter = i % 15 == 0;
      const float f = i / 60.f;
      switch (st) {
        case MINIMAL:
          if (quarter) radial(out, cx, cy, f, edge - 4.5f * k, edge, fmaxf(1.4f, 2.f * k), P.ticks);
          break;
        case RAILWAY:
          if (hour) radial(out, cx, cy, f, edge - 6.5f * k, edge, fmaxf(1.5f, 2.6f * k), P.ticks);
          else if (R >= 20) radial(out, cx, cy, f, edge - 2.f * k, edge, fmaxf(0.7f, 0.9f * k), P.ticks);
          break;
        case NUMBERS:
        case ROMAN:
          if (!hour && R >= 20) radial(out, cx, cy, f, edge - 1.6f * k, edge, fmaxf(0.6f, 0.6f * k), minor);
          if (hour && (quarter || R >= 22)) {  // on small faces only 12, 3, 6 and 9
            const int h = i / 5;
            const char* s = st == NUMBERS ? ARABIC[h] : ROMANS[h];
            numeral(out, cx, cy, f, edge - 1.f * k, s, bigText, P.ticks);
          }
          break;
        case AVIATOR:
          if (i == 0) {  // a triangle pointing in at 12
            const float l1 = edge, l0 = edge - 6.f * k, hw = 2.6f * k;
            float px[3] = {cx - hw, cx + hw, cx}, py[3] = {cy - l1, cy - l1, cy - l0};
            fillConvex(out, W, H, px, py, 3, P.ticks, 1.f);
          } else if (quarter) {
            numeral(out, cx, cy, f, edge - 1.f * k, ARABIC[i / 5], bigText, P.ticks);
          } else if (hour) radial(out, cx, cy, f, edge - 4.f * k, edge, fmaxf(1.2f, 1.6f * k), P.ticks);
          else if (R >= 20) disc(out, cx + fsin(f * 6.2831853f) * (edge - 0.8f * k), cy - fcos(f * 6.2831853f) * (edge - 0.8f * k), fmaxf(0.4f, 0.45f * k), minor, 1.f);
          break;
        default:  // classic, and the face beside the date
          if (hour) radial(out, cx, cy, f, edge - 4.f * k, edge, fmaxf(1.2f, 1.6f * k), P.ticks);
          else if (R >= 20) radial(out, cx, cy, f, edge - 1.8f * k, edge, fmaxf(0.6f, 0.6f * k), minor);
      }
    }
  }
  void hands(RGB* out, float cx, float cy, float R, const Pal& P, float hf, float mf, float sf, bool secs, int st) const {
    const float k = R / 30.f;
    auto hand = [&](float frac, float len, float tail, float w, Col c) { radial(out, cx, cy, frac, -tail, len, w, c); };
    switch (st) {
      case NIGHT:
        hand(hf, R * 0.5f, 0, fmaxf(1.5f, 2.6f * k), P.ticks);
        hand(mf, R * 0.8f, 0, fmaxf(1.f, 1.7f * k), P.hands);
        if (secs) {
          const float an = sf * 6.2831853f, l = R * 0.93f;
          disc(out, cx + fsin(an) * l, cy - fcos(an) * l, fmaxf(1.f, 1.6f * k), P.sec, 1.f);
        }
        disc(out, cx, cy, fmaxf(1.f, 1.5f * k), P.hands, 1.f);
        return;
      case RAILWAY:  // broad straight hands; the second hand ends in a disc
        hand(hf, R * 0.55f, 5.f * k, fmaxf(2.f, 3.4f * k), P.hands);
        hand(mf, R * 0.86f, 5.f * k, fmaxf(1.6f, 2.6f * k), P.hands);
        if (secs) {
          hand(sf, R * 0.6f, 8.f * k, fmaxf(0.7f, 0.9f * k), P.sec);
          const float an = sf * 6.2831853f;
          disc(out, cx + fsin(an) * R * 0.62f, cy - fcos(an) * R * 0.62f, fmaxf(1.4f, 2.5f * k), P.sec, 1.f);
        }
        return;
      case MINIMAL:  // thin hands, no tails
        hand(hf, R * 0.5f, 0, fmaxf(1.2f, 1.8f * k), P.hands);
        hand(mf, R * 0.82f, 0, fmaxf(0.9f, 1.2f * k), P.hands);
        if (secs) hand(sf, R * 0.86f, 0, fmaxf(0.6f, 0.6f * k), P.sec);
        disc(out, cx, cy, fmaxf(0.9f, 1.2f * k), secs ? P.sec : P.hands, 1.f);
        return;
      case AVIATOR:  // wide hands with a bright stripe down the middle
        hand(hf, R * 0.52f, 2.f * k, fmaxf(2.f, 3.6f * k), P.hands);
        hand(hf, R * 0.48f, 0, fmaxf(0.8f, 1.4f * k), mix(P.hands, P.face, 0.55f));
        hand(mf, R * 0.82f, 2.f * k, fmaxf(1.6f, 2.8f * k), P.hands);
        hand(mf, R * 0.78f, 0, fmaxf(0.7f, 1.1f * k), mix(P.hands, P.face, 0.55f));
        if (secs) hand(sf, R * 0.88f, 6.f * k, fmaxf(0.7f, 0.8f * k), P.sec);
        disc(out, cx, cy, fmaxf(1.f, 1.8f * k), P.hands, 1.f);
        return;
      default:
        hand(hf, R * 0.52f, 3.f * k, fmaxf(1.6f, 3.f * k), P.hands);
        hand(mf, R * 0.8f, 4.f * k, fmaxf(1.1f, 2.f * k), P.hands);
        if (secs) hand(sf, R * 0.86f, 7.f * k, fmaxf(0.7f, 0.8f * k), P.sec);
        disc(out, cx, cy, fmaxf(1.f, 1.6f * k), secs ? P.sec : P.hands, 1.f);
    }
  }
  void text(RGB* out, int x, int y, const char* s, int sc, Col c) const {
    for (; *s; s++, x += 6 * sc) char57(out, W, H, x, y, *s, sc, c, 1.f);
  }
  static int textW(const char* s, int sc) { return (int)strlen(s) * 6 * sc - sc; }

 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    const int st = optIndex(p.amount, NSTYLES);
    Pal P = pal(p.palette);
    if (st == NIGHT && P.hands.r + P.hands.g + P.hands.b < 300) {  // dark hands (light faces): glow in the face's colour
      P.ticks = mix(P.face, P.rim, 0.25f); P.hands = P.face; P.rim = mix(P.face, P.rim, 0.5f);
    }
    const Col bg = st == NIGHT ? Col{0, 0, 0} : Col{8, 8, 12};
    for (int i = 0; i < W * H; i++) out[i] = toRGB(bg);
    const bool known = p.epoch != 0;
    const int hh = known ? p.hour : 10, mm = known ? p.minute : 10;
    const float ss = known ? p.second + (p.flag2 ? p.secFrac : 0.f) : 0.f;
    const float sf = ss / 60.f, mf = (mm + ss / 60.f) / 60.f, hf = ((hh % 12) + mf) / 12.f;
    const bool withDate = st == DATE && W >= H * 7 / 4;
    float cx = W * 0.5f, cy = H * 0.5f;
    const float R = (W < H ? W : H) * 0.5f - 1.5f;
    if (withDate) cx = H * 0.5f;
    face(out, cx, cy, R, P, st);
    hands(out, cx, cy, R, P, hf, mf, sf, p.flag, st);
    if (withDate && known) {
      static const char* DAY[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
      static const char* MON[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
      char date[12], tm[12];
      snprintf(date, sizeof date, "%d %s", p.mday, MON[(p.month + 11) % 12]);
      int hd = hh;
      if (!p.h24) { hd = hh % 12; if (hd == 0) hd = 12; }
      snprintf(tm, sizeof tm, "%d:%02d", hd, mm);
      const int x0 = H, aw = W - H;
      const int big = (aw >= 40 && H >= 40) ? 2 : 1;
      const int tot = 7 * big + 5 + 7 + 5 + 7, y0 = (H - tot) / 2;
      const bool darkFace = P.face.r + P.face.g + P.face.b < 300;
      const Col txt = darkFace ? P.hands : P.face;
      text(out, x0 + (aw - textW(DAY[p.wday % 7], big)) / 2, y0, DAY[p.wday % 7], big, txt);
      text(out, x0 + (aw - textW(date, 1)) / 2, y0 + 7 * big + 5, date, 1, mul(txt, 0.7f));
      text(out, x0 + (aw - textW(tm, 1)) / 2, y0 + 7 * big + 17, tm, 1, P.sec);
    }
  }
};

}  // namespace fx

FX_REGISTER(analogue, fx::effect<fx::AnalogueClock>("analogue", "Analogue clock")
    .group("clocks", 5)
    .amount(0)
    .flag(1)
    .flag2(1)
    .fixedSpeed()
    .card(R"card(clock:1,noSpeed:1,tog2:'Second hand',tog3:'Sweeping second hand',cl:['Background','Face','Hands'],amt:'Face',amtOpts:['Classic','Numbers','Roman numerals','Railway','Minimal','Aviator','Night','With the date'],pals:[['White face','#e2ded4','#d22828'],['Cream','#ebdab6','#be3c1e'],['Black face','#121216','#ff8c28'],['Navy and gold','#0f1e46','#e6c878'],['Racing green','#0e3222','#ff783c'],['Neon','#ff28c8','#00e6ff'],['Silver','#bec3cd','#1e6ee6'],['Rose','#f0d7d7','#c8285a']])card"));
