# Effects

Every effect is one `.cpp` file in this folder. To add an effect, drop a new file in here and build. Nothing else needs editing: the sketch, the web page's tabs and settings card, the buttons' order and the PC renderer (`tools/gallery`) all pick it up. To remove an effect, delete its file.

## A minimal effect

```cpp
#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Breathing glow
// The whole panel slowly brightens and dims. Amount = how deep the breath is.
class Breathe : public Effect {
 public:
  void reset(int w, int h) override { W = w; H = h; T = 0; }
  void step(float dt, const Params&) override { T += dt; }
  void draw(RGB* out, const Params& p) override {
    static const Col P[NUM_PALETTES] = {{255, 120, 40}, {60, 140, 255}, {255, 60, 160}, {120, 255, 120},
                                        {255, 200, 60}, {170, 90, 255}, {40, 220, 210}, {240, 240, 250}};
    const float k = 1.f - p.amount * (0.5f + 0.5f * fsin(T * 1.2f));
    for (int i = 0; i < W * H; i++) out[i] = toRGB(mul(P[p.palette % NUM_PALETTES], k));
  }
};

}  // namespace fx

FX_REGISTER(breathe, fx::effect<fx::Breathe>("breathe", "Breathing glow")
    .group("glow", 85)
    .amount(70)
    .card(R"card(cl:['Dark','Middle','Bright'],amt:'Depth',pals:[['Amber','#3c1400','#ff7828'],['Blue','#001030','#3c8cff'],['Pink','#300010','#ff3ca0'],['Green','#003010','#78ff78'],
           ['Gold','#3c3000','#ffc83c'],['Violet','#200040','#aa5aff'],['Teal','#003030','#28dcd2'],['White','#303034','#f0f0fa']])card"));
```

## The effect class

Subclass `fx::Effect` (in `../fx.h`, which also has the colour and drawing helpers):

- `reset(w, h)`: start again at this size. Allocate buffers here, with `FX_FAST_CALLOC` for the busiest ones.
- `step(dt, p)`: move on by `dt` seconds. `dt` is already scaled by the speed slider.
- `draw(out, p)`: fill `out`, W x H pixels, row by row, y = 0 at the top.
- `release()`: free the buffers. Only the effect on screen holds memory.
- Optional: `atBreak()` (effects that run in rounds), `customBase()` (which palette Custom colours recolour), `react()` (push settings with the music), `turnOver()` (with `.turnsOver()`).

Settings arrive in `Params`: `amount`, `amount2`, `amount3`, `amount4` (0..1), `flag`, `flag2`, `flag3`, `palette` (0..7), plus time, audio and the IMU. A dropdown's choice is `optIndex(p.amount, number of choices)`.

## FX_REGISTER

`FX_REGISTER(var, fx::effect<Class>("id", "Tab name") ...)`. The first argument is any unique C++ name.

| Call | What it does |
|---|---|
| `"id"` | Keys the effect's saved settings. Never change it once the effect has been on a panel. |
| `.group(key, place)` | The row of tabs it goes in and its place there (smaller first). Keys: `glow`, `water`, `sky`, `nature`, `physics`, `science`, `maths`, `computers`, `sound`, `clocks`, `internet`, `test` (see `FX_GROUPS` in `fx.h`). An unknown key puts it in a row called Other. |
| `.amount(v)` `.amount2(v)` `.amount3(v)` `.amount4(v)` `.speed(v)` | Starting values, 0..100. The usual defaults are 50, 30, 50, 50 and 50 (50 speed = 1x). |
| `.flag(v)` `.flag2(v)` `.flag3(v)` `.palette(v)` | Starting switches (0 / 1) and colour choice (0..7). |
| `.cycleChoices(secs)` | Starts out cycling through all its first setting's choices, about this long on each. |
| `.psram()` | Build the object in PSRAM: for big objects that touch little each frame. |
| `.fixedSpeed()` | Always runs at 1x (clocks, sound effects). |
| `.needsInternet()` | Skipped while the panel isn't on your WiFi. |
| `.turnsOver()` | Turned upside down, it gets `turnOver()` instead of the picture rotating. |
| `.smoothSmall()` | On small panels (64 x 32 and smaller: a quarter of 128 x 64's pixels at most) it is set up and drawn at twice the width and height, then shrunk, which smooths its edges. For effects of lines and round shapes; not for text, pixel art, single-pixel sparks or extra brightness (`boostMask`). |
| `.card(...)` | The settings card on the web page (below). |

## The card

The fields of a JavaScript object, written as a raw string: `R"card( ... )card"`. The tab name comes from the registration, so leave out `name`.

| Field | Meaning |
|---|---|
| `cl:['Dark','Middle','Bright']` | Names of the three Custom colours (a fourth if listed). `cc:` overrides them for effects that take named colours. |
| `pals:[['Name','#dark','#bright'], ...]` | The eight built-in colour choices (`NUM_PALETTES`): a name and two swatch colours each. The effect's table needs all eight too: a shorter one still compiles, with black for the missing ones. |
| `amt:'Label'` | The first slider (`amount`). `amtOpts:['A','B',...]` makes it a dropdown of choices, `amtCount:[lo,hi]` shows it as a number, `hideAmt:1` hides it. |
| `amt2:'Label'`, `amt2Opts`, `amt2Count` | The second slider (`amount2`), likewise. |
| `amt3:'Label'`, `amt3Opts` | The third slider (`amount3`). |
| `amt4:'Label'`, `amt4Opts` | The fourth slider (`amount4`). |
| `amtIf`, `amt2If`, `amt3If`, `amt4If` | Show that setting only while others are set a certain way: `amt3If:[['amount2',0]]` shows it only while `amount2` is on its first choice. Each condition is `[setting, choice or list of choices]` (a dropdown by its choice number, a switch `flag`/`flag2`/`flag3` as 0 or 1); all must hold. For a setting that does nothing in the other choices. |
| `text:'Label'` | A text box for the scrolling message. There is one message for the whole panel, saved by the sketch; the effect reads it from `fx::fxMessage` (printable ASCII). |
| `tog:'Label'` | A switch stored in `amount2` (on = 100). |
| `tog2:'Label'`, `tog3:'Label'`, `tog4:'Label'` | Switches for `flag`, `flag2` and `flag3`. |
| `noSpeed:1` | No speed slider. |
| `sound:1` | A sound effect (asks for the microphone). `clock:1`: a clock. |

Choices from a fixed set always get a dropdown (`amtOpts`), never a slider.

## Checking it on the PC

From the project folder, this renders the effect without a board:

```sh
g++ -O2 -std=gnu++17 -IAmbi/src tools/gallery/gallery.cpp Ambi/src/effects/*.cpp -o /tmp/gallery
cd /tmp && ./gallery 4 50 2 breathe   # 4 s warm-up, 50 frames, writes fNN.rgb (128 x 64 RGB) and labels.txt
```
