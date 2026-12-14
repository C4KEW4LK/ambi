#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Countdown
// Days (and hours, minutes, seconds) to a date you choose, such as a birthday or New Year, every year.
// On the day itself it says TODAY, with sparkles. Amount = month, amount2 = day, amount3 = what to show
// (days; days and hours; down to minutes; down to seconds), flag = sparkles on the day, flag2 = a bar
// filling up over the year towards the date.
// The count runs to midnight at the start of the date, local time. A day that the month doesn't have
// (30 February) counts to the month's last day.
class Countdown : public Effect {
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {  // number, words, background
        {{255, 255, 255}, {150, 160, 180}, {0, 0, 0}},     // white
        {{255, 200, 60}, {200, 140, 40}, {10, 4, 0}},      // gold
        {{255, 60, 160}, {170, 80, 255}, {6, 0, 10}},      // party pink
        {{60, 200, 255}, {120, 140, 255}, {0, 4, 12}},     // ice blue
        {{255, 40, 30}, {40, 200, 60}, {0, 0, 0}},         // Christmas
        {{80, 255, 120}, {40, 160, 80}, {0, 6, 2}},        // green
        {{255, 140, 0}, {255, 60, 0}, {6, 2, 0}},          // orange
        {{255, 230, 200}, {255, 150, 120}, {20, 6, 10}},   // warm
    };
    return P[i % NUM_PALETTES];
  }
  // days since 1970-01-01 of a civil date (H. Hinnant's algorithm)
  static int64_t daysFrom(int y, int m, int d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
  }
  static void civil(int64_t z, int& y, int& m, int& d) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = (unsigned)(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1); m = (int)(mp < 10 ? mp + 3 : mp - 9);
    y = (int)(yoe + era * 400) + (m <= 2);
  }
  static int monthDays(int y, int m) {
    static const int D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    return m == 2 && leap ? 29 : D[m - 1];
  }
  static int64_t target(int y, int m, int d) { return daysFrom(y, m, d < monthDays(y, m) ? d : monthDays(y, m)); }
  // a line of 5 x 7 text, centred, s times the size
  void line(RGB* out, const char* t, int y, int s, Col c) {
    const int n = (int)strlen(t), w = n * 6 * s - s;
    for (int i = 0; i < n; i++) char57(out, W, H, (W - w) / 2 + i * 6 * s, y, t[i], s, c, 1.f);
  }
  void small(RGB* out, const char* t, int y, Col c) {
    const int w = (int)strlen(t) * 4 - 1;
    tinyText(out, W, H, (W - w) / 2, y, t, c, 1.f);
  }

 public:
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    for (int i = 0; i < W * H; i++) out[i] = toRGB(C[2]);
    if (!p.epoch) { line(out, "--", (H - 7) / 2, 1, C[1]); return; }
    const int M = optIndex(p.amount, 12) + 1, D = optIndex(p.amount2, 31) + 1, show = optIndex(p.amount3, 4);
    const int64_t loc = (int64_t)p.epoch + (int64_t)p.tzMin * 60;
    const int64_t today = loc / 86400;
    int y, m, d;
    civil(today, y, m, d);
    int64_t t = target(y, M, D);
    if (t < today) t = target(y + 1, M, D);
    const bool isToday = t == today;
    const int big = H >= 48 ? 3 : (H >= 24 ? 2 : 1);
    if (isToday) {
      line(out, "TODAY", (H - 7 * big) / 2, big >= 3 ? 2 : big, C[0]);
      if (p.flag)  // sparkles: twinkling points all over
        for (int i = 0; i < W * H / 40; i++) {
          const float h = hash2f(i, 1, (int)(T * 3.f + hash1(i) * 3.f));
          if (h < 0.6f) continue;
          const int x = (int)(hash1(i * 3 + 1) * W), yy = (int)(hash1(i * 3 + 2) * H);
          addPx(out, W, H, x, yy, i % 2 ? C[0] : C[1], (h - 0.6f) * 2.5f);
        }
      return;
    }
    const int64_t secs = t * 86400 - loc;  // until midnight starting the day
    const int64_t days = secs / 86400;
    const int hh = (int)(secs % 86400 / 3600), mm = (int)(secs % 3600 / 60), ss = (int)(secs % 60);
    char num[16], rest[24];
    snprintf(num, sizeof num, "%lld", (long long)days);
    if (show == 0) snprintf(num, sizeof num, "%lld", (long long)(days + (secs % 86400 ? 1 : 0)));  // days only: count today
    const bool one = (show == 0 ? days + (secs % 86400 ? 1 : 0) : days) == 1;
    // the number of days, big, with the word under it; then the rest of the time
    int s = big;
    while (s > 1 && (int)strlen(num) * 6 * s > W - 4) s--;
    const bool second = show > 0;
    const int total = 7 * s + 2 + 5 + (second ? 3 + (H >= 48 ? 14 : 7) : 0);
    int y0 = (H - total) / 2;
    if (p.flag2) y0 -= 2;
    line(out, num, y0, s, C[0]);
    small(out, one ? "DAY" : "DAYS", y0 + 7 * s + 2, C[1]);
    if (second) {
      if (show == 1) snprintf(rest, sizeof rest, "%02d H", hh);
      else if (show == 2) snprintf(rest, sizeof rest, "%02d:%02d", hh, mm);
      else snprintf(rest, sizeof rest, "%02d:%02d:%02d", hh, mm, ss);
      const int s2 = H >= 48 && (int)strlen(rest) * 12 <= W ? 2 : 1;
      line(out, rest, y0 + 7 * s + 2 + 5 + 3, s2, C[0]);
    }
    if (p.flag2) {  // the year's progress towards the date: from a year before it
      int ty, tm, td;
      civil(t, ty, tm, td);
      const int64_t span = t - target(ty - 1, M, D);  // since the date came round last
      const float f = clampf(1.f - (float)secs / (float)((span > 0 ? span : 365) * 86400), 0.f, 1.f);
      const int bw = W - 8, n = (int)(f * bw + 0.5f);
      for (int x = 0; x < bw; x++) blendPx(out, W, H, 4 + x, H - 3, x < n ? C[0] : C[1], x < n ? 1.f : 0.25f);
    }
  }
};

}  // namespace fx

FX_REGISTER(countdown, fx::effect<fx::Countdown>("countdown", "Countdown")
    .group("clocks", 98)
    .fixedSpeed()
    .amount(0)
    .amount2(0)
    .amount3(67)
    .flag(1)
    .flag2(1)
    .card(R"card(clock:1,noSpeed:1,tog2:'Sparkles on the day',tog3:'Progress bar',cc:['Number','Words','Background'],cl:['Number','Words','Background'],amt:'Month',amtOpts:['January','February','March','April','May','June','July','August','September','October','November','December'],amt2:'Day',amt2Opts:['1','2','3','4','5','6','7','8','9','10','11','12','13','14','15','16','17','18','19','20','21','22','23','24','25','26','27','28','29','30','31'],amt3:'Show',amt3Opts:['Days','Days and hours','Days, hours and minutes','Days, hours, minutes and seconds'],pals:[['White','#96a0b4','#ffffff'],['Gold','#c88c28','#ffc83c'],['Party pink','#aa50ff','#ff3ca0'],['Ice blue','#788cff','#3cc8ff'],['Christmas','#28c83c','#ff281e'],['Green','#28a050','#50ff78'],['Orange','#ff3c00','#ff8c00'],['Warm','#ff9678','#ffe6c8']])card"));
