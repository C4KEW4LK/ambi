// Ambi - ESP32-S3 HUB75 ambient light with a web UI: about 85 effects (ambient scenes, physics and
// science simulations, maths patterns, sound-reactive visuals from the board's microphones, clocks), each
// in its own file in src/effects/. The list, with a picture of each, is in README.md and docs/effects/.
// Optional clock overlay on top of any effect. Tilt tank: liquid driven by the board's IMU.
// IMU auto-orientation, three buttons on two pins (IO45 / IO46).
//
// Library (Arduino Library Manager): "ESP32 HUB75 LED MATRIX PANEL DMA Display" by mrcodetastic
// Board: see the BOARD section below and README.md.

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <time.h>
#include <sys/time.h>
#include "src/fx.h"  // the effects' shared core; the effects themselves are src/effects/*.cpp, one per file
#include "audio.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Update.h>
#include "overlay.h"
#include "web_ui.h"
#include "imu.h"
#include "light.h"
#include "rtc.h"
#include <esp_partition.h>
#include <glcdfont.c>  // Adafruit GFX's classic 5 x 7 ASCII font (upper and lower case), for the network info
#include <nvs.h>
#include <esp_private/gdma.h>  // the panel DMA channel's id, for the small flash ring (ringStart)
#include <soc/gdma_struct.h>
#include <soc/lcd_cam_struct.h>
#include <atomic>
#include <hal/dma_types.h>

// ============================================================== USER SETTINGS
// WiFi. Leave WIFI_SSID empty to always run as an access point. WiFi can also be set from the
// web page (stored in flash; it takes priority over these).
static const char* WIFI_SSID = "";
static const char* WIFI_PASS = "";
// Access point used when there is no WiFi (or it can't connect). UI at http://192.168.4.1
static const char* AP_SSID = "Ambi";
static const char* AP_PASS = "lavalamp123";  // min 8 chars
static const char* HOSTNAME = "ambi";        // http://ambi.local
// Saved settings live under this name (see movePrefs for the project's old one).
static const char* PREFS_NS = "ambi";

// ---- Panels. Chosen in Setup (Panel hardware): the size of one panel and how many are chained side
// by side, up to 256 px across. Default: one P2 128 x 64 px panel (256 x 128 mm, 1/32 scan, uses E).
struct PanelSize { uint16_t w, h; };
static const PanelSize PANEL_SIZES[] = {{64, 32}, {80, 40}, {64, 64}, {96, 48}, {128, 32}, {128, 64}};
static const int NUM_PANEL_SIZES = sizeof(PANEL_SIZES) / sizeof(PANEL_SIZES[0]);
#define DEFAULT_PANEL_SIZE 5   // 128 x 64
static const int MAX_PANEL_W = 256;  // whole chain

// ---- Driver board. Pick exactly one.
#if !defined(ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3)
#define BOARD_WAVESHARE_S3_MATRIX
#endif
// #define BOARD_TRINITY            // Brian Lough ESP32 Trinity / library default pinout
// #define BOARD_CUSTOM             // fill in the pins below

// Brightness cap (0-255): the slider's 100%. Full: the supply is protected by the Power supply setting
// (powerScale dims the panel when the estimated draw would go over it), not by a cap that costs every
// panel a fifth of its light. A 128x64 panel at full white can draw over 6 A: set the supply's rating.
#define MAX_BRIGHTNESS 255
#define TARGET_FPS 50
#define FW_VERSION "1.51.17"

// Buttons on the U8 header (pin 1 = IO45, pin 2 = IO46, pin 3 = 3V3, pin 4 = GND).
// The board has 10k pull-downs on both, so wire each button between its IO pin and 3V3.
// A third button goes straight between IO45 and IO46 (no 3V3): to find it, IO45 is driven high for a
// few microseconds while neither pin reads high, and IO46 is read. Two buttons held at once can't be
// told apart, so they are ignored. Both are strapping pins: don't hold a button while powering on.
//   WiFi button (IO45-3V3): press = show how to reach the page (on your WiFi: its name and the panel's
//     address; on the panel's own network: that network's name and password), press again to hide it;
//     hold 3 s = WiFi on / off (a small icon confirms; turned on, the panel then shows how to reach it)
//   Brightness button (IO46-3V3): press = brightness 25 / 50 / 75 / 100 % (or on, if off); hold = power on/off
//   Third button (IO45-IO46): press and hold 0.8 s each do one of the B3_* actions, chosen in the page;
//     default next / previous effect
#define BTN_A 45
#define BTN_B 46
#define BTN_ACTIVE HIGH
// ============================================================================

#if defined(ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3)
#define R1 42
#define G1 41
#define B1 40
#define R2 38
#define G2 39
#define B2 37
#define PA 45
#define PB 36
#define PC 48
#define PD 35
#define PE 21
#define LAT 47
#define OE 14
#define CLK 2
// WiFi, brightness and configurable action. External switches connect to GND.
static const int buttonChoices[] = {-1, 6, 7, 12, 3, 9, 10, 11, 8, 18};
static int8_t buttonPins[3] = {6, 7, -1};
static bool validButtons(const int8_t* pins) {
  for (int i = 0; i < 3; ++i) {
    bool allowed = false;
    for (int choice : buttonChoices) if (pins[i] == choice) allowed = true;
    if (!allowed) return false;
    for (int j = 0; j < i; ++j) if (pins[i] >= 0 && pins[i] == pins[j]) return false;
  }
  return true;
}
#elif defined(BOARD_WAVESHARE_S3_MATRIX)
// Pin map published by Waveshare for the ESP32-S3-RGB-Matrix driver board
#define R1 4
#define G1 5
#define B1 6
#define R2 7
#define G2 15
#define B2 16
#define PA 18
#define PB 8
#define PC 3
#define PD 42
#define PE 9
#define LAT 40
#define OE 2
#define CLK 41
#elif defined(BOARD_TRINITY)
// ESP32-HUB75-MatrixPanel-DMA default pinout. E is needed for 64x64 panels;
// on the Trinity check which pad your board's E jumper is set to.
#define R1 25
#define G1 26
#define B1 27
#define R2 14
#define G2 12
#define B2 13
#define PA 23
#define PB 19
#define PC 5
#define PD 17
#define PE 18
#define LAT 4
#define OE 15
#define CLK 16
#elif defined(BOARD_CUSTOM)
#define R1 -1
#define G1 -1
#define B1 -1
#define R2 -1
#define G2 -1
#define B2 -1
#define PA -1
#define PB -1
#define PC -1
#define PD -1
#define PE -1
#define LAT -1
#define OE -1
#define CLK -1
#else
#error "Select a board"
#endif

static int panelX = 128, panelY = 64, panelChain = 1;  // one panel's size and how many side by side (setPanelSize)
static int PW = 128, PH = 64;                          // physical size of the whole chain

MatrixPanel_I2S_DMA* display = nullptr;
WebServer server(80);
Preferences prefs;

// Internal RAM for the showing effect's busiest buffers, keeping FAST_RESERVE free for WiFi, the web
// server and the rest; past that, PSRAM as usual. Only one effect runs at a time and release() frees them.
const size_t FAST_RESERVE = 32 * 1024;
void* fxFastCalloc(size_t n, size_t size) {
  const size_t bytes = n * size;
  if (bytes && heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > bytes + FAST_RESERVE &&
      heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > bytes + 1024) {
    void* m = heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (m) return m;
  }
  return calloc(n, size);
}
// ---- Effects. Each file in src/effects/ registers its effect with FX_REGISTER (id, name, tab row,
// defaults, web card); nothing is listed here. registerEffects() lists them at boot; only the effect on
// screen is built (activate), and switching away destroys it: effects keep no state between showings,
// only their settings (the per-slot arrays below).
// Settings are stored per position ("slot"): slotIds says which effect has which slot. It is saved
// ("slots"), so an effect keeps its settings when others are added or taken away; a new effect takes the
// next free slot.
#define MAX_MODES 128
#define OLD_MAX_MODES 96  // before 1.45: settings saved with this many slots are moved over by loadSettings()
const fx::EffectInfo* infos[MAX_MODES];    // by slot, once loadSettings() has settled the layout
int NUM_MODES = 0;
// every registered effect (in browsing order)
const fx::EffectInfo* regInfo[MAX_MODES];
int numReg = 0;
// the layout the settings arrays are in: the stored one while loading, then the live one
const char* slotIds[MAX_MODES];
int numSlots = 0;
int modeById(const char* id) {
  if (!id) return -1;
  for (int i = 0; i < numSlots; i++) if (slotIds[i] && !strcmp(slotIds[i], id)) return i;
  return -1;
}
const fx::EffectInfo* slotInfo(int m) { return m >= 0 && m < numSlots ? fx::findRegistered(slotIds[m]) : nullptr; }
// effects the sketch treats specially (found once the layout is settled; -1 if left out of the build)
int TANK_MODE = -1, HOURGLASS_MODE = -1, WEATHER_MODE = -1, GLOBE_MODE = -1;
bool needsInternet(int m) { return infos[m]->internet; }  // skipped while the panel is off your WiFi
bool fixedSpeed(int m) { return infos[m]->fixed; }        // 1x whatever the speed slider says (clocks, sound)
// List every registered effect, in browsing order.
void registerEffects() {
  for (fx::Registered* r = fx::Registered::head(); r; r = r->next) {
    if (numReg >= MAX_MODES) { Serial.printf("Too many effects: %s left out (MAX_MODES %d)\n", r->info.id, MAX_MODES); continue; }
    const fx::EffectInfo& i = r->info;
    if (fx::findRegistered(i.id) != &i) { Serial.printf("Two effects with the id %s: one left out\n", i.id); continue; }
    int k = numReg++;  // insertion sort into browsing order
    while (k > 0 && fx::browsesBefore(i, *regInfo[k - 1])) { regInfo[k] = regInfo[k - 1]; k--; }
    regInfo[k] = &i;
  }
}
int regIndex(const char* id) { for (int i = 0; i < numReg; i++) if (!strcmp(regInfo[i]->id, id)) return i; return -1; }
// effect slot <-> position in browsing order (filled by initBrowse)
int8_t browsePos[MAX_MODES], browseMode[MAX_MODES];
void initBrowse() {
  int n = 0;
  for (int r = 0; r < numReg; r++) for (int m = 0; m < NUM_MODES; m++) if (infos[m] == regInfo[r]) browseMode[n++] = (int8_t)m;
  for (int i = 0; i < NUM_MODES; i++) browsePos[browseMode[i]] = (int8_t)i;
}
int activeMode = -1;
// The effect on screen (slot activeMode), the only one that exists. Its object goes in internal RAM
// while there is room (fxFastCalloc), or in PSRAM if registered with .psram() (big, little work a frame).
fx::Effect* liveFx = nullptr;
void* liveMem = nullptr;
bool liveInternal = false;
fx::RGB* frame = nullptr;         // the frame being drawn (one of frames[])
fx::RGB* frames[2] = {nullptr, nullptr};
// Live view for the web page: while it asks (/api/frame), each finished frame is kept as RGB565 here
// (in PSRAM): 2 x uint16 width, height, then the pixels row by row, as shown (after rotation).
uint16_t* previewBuf = nullptr;
uint32_t previewUntil = 0;  // keep copying until then (the page asks several times a second)
bool previewReady = false;
int frameIdx = 0;
// Panel sender: a task on the other CPU core copies finished frames into the panel and flips,
// while this core draws the next frame. Only that task touches the panel once it runs.
TaskHandle_t pushTask = nullptr;
SemaphoreHandle_t pushGo = nullptr, pushIdle = nullptr;
volatile int pushSlot = 0, pushRot = 0, pushLW = 0, pushLH = 0;
// extra brightness (see boostPlan): this frame's row plan, read by the panel task with the frame
// pushKeep: the picture stays (Effect::boostKeepsPicture), the flash goes through the small DMA ring
// (pushRingPairs, pushRingMask)
volatile bool pushBoost = false, pushKeep = false;
uint8_t pushMap[32], boostMap[32];
uint8_t boostCols[256], boostRows[256];
bool boostKeep = false;
uint8_t boostFrames = 1, pushFlashFrames = 1;  // a kept-picture flash's length, in 120ths of a second
bool boostOnTop = false, pushFlashOnTop = false;  // ... and its way (see ringBuild)
std::atomic<int> wantBrightness{-1};   // brightness for the sender to apply (-1 = nothing pending)
volatile uint32_t pushUs = 0;       // how long the last send took

template <int N> struct SettingsT {  // N: effect slots (MAX_MODES; OLD_MAX_MODES for settings saved before 1.45)
  bool on = true;
  uint8_t mode = 0;          // effect slot (index into infos[])
  uint8_t brightness = 60;   // 0-100 %
  uint8_t rotation = 0;      // 0..3, 0 = horizontal 128x64, 1 = vertical
  uint8_t palette[N] = {0};
  uint8_t amount[N];
  uint8_t speed[N];     // 50 = normal
  uint8_t amount2[N];   // second slider (only some effects)
  uint8_t flag[N];      // on / off option (only some effects: settled snow / leaves)
  uint8_t flag2[N];     // a second on / off option (Voronoi: borders only)
  uint8_t react[N];     // React to sound (the microphones push the speed and brightness)
  // clock overlay
  uint8_t clockOn = 0, clock24 = 1, clockPos = 0, clockSize = 0, clockBright = 70;  // clockPos: see ClockStyle (9 places)
  uint8_t clockFont = 1;        // 0 pixel, 1 smooth bold, 2 smooth regular, 3 smooth mono
  uint8_t clockStack = 0;       // 0 across, 1 digits in a single column, 2 two rows (2 x 2)
  uint8_t clockBlink = 1;       // colon blinks every second
  uint8_t clockAmPm = 0;        // show AM / PM with the 12 hour clock
  uint8_t clockBorder = 1;      // outline around the digits
  uint8_t clockCol[3] = {255, 255, 255}, clockEdge[3] = {0, 0, 0};
  uint8_t tz = 0;               // index into TIMEZONES
  uint8_t autoRotate = 1;       // follow the IMU (not while the tilt tank is showing)
  fx::GlobeSettings globe;      // Globe: body, per-body settings, cycle time (no colour choices)
  SettingsT() {
    memset(amount, 50, sizeof(amount)); memset(speed, 50, sizeof(speed)); memset(amount2, 30, sizeof(amount2)); memset(flag, 0, sizeof(flag));
    memset(flag2, 0, sizeof(flag2)); memset(react, 0, sizeof(react));
    // each effect's own defaults: defaultEffectSettings(), from its FX_REGISTER
  }
};
using Settings = SettingsT<MAX_MODES>;
Settings cfg;
// Settings saved with OLD_MAX_MODES slots: the same fields with shorter arrays. Copies them into cfg (the
// slots past them keep their defaults) and says whether there were any.
bool loadOldSettings(Preferences& pr) {
  using Old = SettingsT<OLD_MAX_MODES>;
  if (pr.getBytesLength("cfg") != sizeof(Old)) return false;
  Old* o = new Old();
  pr.getBytes("cfg", o, sizeof(Old));
  cfg.on = o->on; cfg.mode = o->mode; cfg.brightness = o->brightness; cfg.rotation = o->rotation;
  memcpy(cfg.palette, o->palette, OLD_MAX_MODES); memcpy(cfg.amount, o->amount, OLD_MAX_MODES);
  memcpy(cfg.speed, o->speed, OLD_MAX_MODES); memcpy(cfg.amount2, o->amount2, OLD_MAX_MODES);
  memcpy(cfg.flag, o->flag, OLD_MAX_MODES); memcpy(cfg.flag2, o->flag2, OLD_MAX_MODES); memcpy(cfg.react, o->react, OLD_MAX_MODES);
  cfg.clockOn = o->clockOn; cfg.clock24 = o->clock24; cfg.clockPos = o->clockPos; cfg.clockSize = o->clockSize;
  cfg.clockBright = o->clockBright; cfg.clockFont = o->clockFont; cfg.clockStack = o->clockStack;
  cfg.clockBlink = o->clockBlink; cfg.clockAmPm = o->clockAmPm; cfg.clockBorder = o->clockBorder;
  memcpy(cfg.clockCol, o->clockCol, 3); memcpy(cfg.clockEdge, o->clockEdge, 3);
  cfg.tz = o->tz; cfg.autoRotate = o->autoRotate; cfg.globe = o->globe;
  delete o;
  return true;
}
// A per-effect array kept under its own key, saved with MAX_MODES or OLD_MAX_MODES slots of `each` bytes
void loadSlotArray(Preferences& pr, const char* key, void* dst, size_t each) {
  const size_t n = pr.getBytesLength(key);
  if (n == each * MAX_MODES || n == each * OLD_MAX_MODES) pr.getBytes(key, dst, n);
}

// Hardware settings: applied at boot (the page reboots the board after changing them)
struct HwSettings {
  uint8_t driver = 0;    // 0 generic shift register, 1 FM6126A, 2 ICN2038S, 3 FM6124, 4 MBI5124, 5 DP3246
  uint8_t clkphase = 1;  // inverted: fixes the flickering last column on this panel
  uint8_t depth = 0;     // 0 auto (most bits that fit double-buffered), 1 8-bit, 2 12-bit single buffer
  uint8_t clk = 0;       // panel clock: 0 = 20 MHz, 1 = 10 MHz
  uint8_t refresh = 0;   // minimum refresh: 0 = 60 Hz, 1 = 120 Hz, 2 = 240 Hz (camera friendly), 3 = maximum (8-bit colour), 4 = maximum at the chosen colour depth
  uint8_t panel = DEFAULT_PANEL_SIZE;  // index into PANEL_SIZES
  uint8_t chain = 1;     // panels side by side
  uint8_t blank = 2;     // LEDs off this many clocks either side of each latch (0 = the library's 8 at 20 MHz,
                         // 4 at 10 MHz). Fewer = more of each row lit = brighter; too few can ghost.
} hw;
int maxChain(int panel) { return MAX_PANEL_W / PANEL_SIZES[panel % NUM_PANEL_SIZES].w; }
void setPanelSize() {  // from hw, at boot (changing it restarts the board)
  if (hw.panel >= NUM_PANEL_SIZES) hw.panel = DEFAULT_PANEL_SIZE;
  hw.chain = hw.chain < 1 ? 1 : (hw.chain > maxChain(hw.panel) ? maxChain(hw.panel) : hw.chain);
  panelX = PANEL_SIZES[hw.panel].w; panelY = PANEL_SIZES[hw.panel].h; panelChain = hw.chain;
  PW = panelX * panelChain; PH = panelY;
}
bool doubleBuffered = true;
int panelBits = 0;     // colour depth actually running
uint32_t ramBeforePanel = 0;  // KB of internal RAM free before the panel took its buffers
static const HUB75_I2S_CFG::shift_driver DRIVERS[] = {HUB75_I2S_CFG::SHIFTREG, HUB75_I2S_CFG::FM6126A, HUB75_I2S_CFG::ICN2038S,
                                                     HUB75_I2S_CFG::FM6124, HUB75_I2S_CFG::MBI5124, HUB75_I2S_CFG::DP3246};
const int NUM_DRIVERS = sizeof(DRIVERS) / sizeof(DRIVERS[0]);
String wifiSsid, wifiPass;  // from the web page; empty = use WIFI_SSID / WIFI_PASS above
bool staMode = false;
uint32_t staRetryAt = 0, staLostAt = 0;  // wifiTick: next try at the home network, when it was lost
uint16_t wifiDrops = 0;                 // disconnects since power-up, and the last reason code
uint8_t wifiLastReason = 0;
// Captive portal: on the panel's own network every name leads to the panel, so phones and laptops that
// join it open the control page by themselves (their "am I online?" check lands here and is redirected)
DNSServer dnsServer;
bool dnsOn = false;
bool captiveRedirect() {  // on its own network, a request for another site: send it to the page
  if (staMode) return false;
  const String host = server.hostHeader(), ip = WiFi.softAPIP().toString();
  if (host == ip || host == String(HOSTNAME) + ".local" || host.length() == 0) return false;
  server.sendHeader("Location", "http://" + ip + "/", true);
  server.send(302, "text/plain", "");
  return true;
}
// ---- Colour order + balance (fixes panels with swapped colour lines or a colour tint).
// Order k sends the picture's channels PERM[k][0..2] to the panel's R, G, B inputs.
static const uint8_t PERM[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
// This P2 128x64 panel has its colour lines in BRG order: sending red lights blue, green lights
// red, blue lights green (found with the Test pattern). Index 4 = BRG.
#define DEFAULT_COLOUR_ORDER 4
uint8_t colOrder = DEFAULT_COLOUR_ORDER;  // index into PERM
uint8_t colGain[3] = {100, 100, 100}; // red, green, blue level in %
uint8_t gainLut[3][256];
void buildGainLut() {
  for (int c = 0; c < 3; c++)
    for (int i = 0; i < 256; i++) gainLut[c][i] = (uint8_t)(i * colGain[c] / 100);
}

// WiFi at power-up: 0 = always on, 1 = off until the WiFi button is held for 3 s (chosen in the flasher,
// changeable in Setup). On demand it also switches itself off after 10 minutes without page use.
uint8_t wifiOnDemand = 0;
bool wifiActive = false, webStarted = false;
enum WebOutput { WEB_NORMAL, WEB_SLOW, WEB_PAUSE };
constexpr WebOutput DEFAULT_WEB_OUTPUT = WEB_SLOW;
uint8_t webOutput = DEFAULT_WEB_OUTPUT;
static constexpr uint32_t WEB_OUTPUT_IDLE_MS = 5000;
// The web task posts activity. Only the panel sender changes the clock or stops DMA.
std::atomic<int> webOutputRequest{-1};
std::atomic<int> activeWebOutput{WEB_NORMAL};
static constexpr int WEB_CLOCK_DIV = 32;  // PLL160M / 32 = 5 MHz
#if CONFIG_IDF_TARGET_ESP32S3
constexpr bool WEB_CLOCK_SLOWS = true;   // only the S3 build slows the clock (see the panel task)
#else
constexpr bool WEB_CLOCK_SLOWS = false;
#endif
int normalClockDiv = 0;

void webInteraction() {
  if (webOutput != WEB_NORMAL) webOutputRequest.store(webOutput);
}
uint32_t lastWebUse = 0;
const uint32_t WIFI_IDLE_OFF_MS = 10UL * 60 * 1000;
uint32_t iconUntil = 0;  // show the WiFi on/off icon on the panel until this time
// Weather (Open-Meteo, no account needed): location chosen on the web page; fetched in the
// background every 15 minutes while the Weather effect is showing and the board is on your WiFi
float wLat = NAN, wLon = NAN;
String wName;
// The scrolling message: printable ASCII only (anything else, such as an accented letter, becomes '?')
void setMessage(const String& v) {
  int n = 0;
  for (unsigned i = 0; i < v.length() && n < (int)sizeof(fx::fxMessage) - 1; i++) {
    const uint8_t c = (uint8_t)v[i];
    if ((c & 0xC0) == 0x80) continue;  // the rest of a UTF-8 character
    fx::fxMessage[n++] = (c >= 32 && c < 127) ? (char)c : '?';
  }
  fx::fxMessage[n] = 0;
}
uint8_t wUnit = 0;            // 0 Celsius, 1 Fahrenheit
uint32_t wFetchedAt = 0;
bool wEverFetched = false, wWant = false;
volatile bool wBusy = false;
// Over-the-air updates: upload the app .bin from the panel's page or from the flasher (cross-origin).
// Optional password; the old firmware keeps running if an upload fails part way.
String otaPw;
bool otaOk = false, otaActive = false;
size_t otaTotal = 0, otaDone = 0;
String otaError;
int customFromReq = -1;  // palette to copy into this effect's custom colours on the next frame
uint8_t micOn = 0;     // microphones: off until turned on in the page (the sound effects need them)
uint8_t clapMode = 0;  // two claps: 0 nothing, 1 panel on / off, 2 next effect
// What the third button does: its press and its hold each take one of these (own preferences keys
// "btn3" and "btn3h"). New actions go at the end, so saved choices keep their meaning.
enum { B3_NOTHING, B3_NEXT, B3_PREV, B3_NEXT_FAV, B3_PREV_FAV, B3_CYCLE, B3_SHUFFLE, B3_RANDOM, B3_RANDOM_FAV,
       B3_NEXT_COL, B3_PREV_COL, B3_TURN, B3_AUTO_ORIENT, B3_PAUSE, B3_RESTART, B3_CLOCK, B3_TIME, B3_MIC,
       B3_POWER, B3_COUNT };
uint8_t btn3Press = B3_NEXT, btn3Hold = B3_PREV;  // default: through all the effects
bool fxPaused = false;  // the third button's pause: the effect stops moving (not saved)
// The clock's date line: 0 off, 1 SAT 5 DEC, 2 5 DEC, 3 5/12, 4 12/5. Own preferences key ("cdate").
uint8_t clockDate = 0;
// Favourites: favTime[m] = 0 not a favourite, else how long it shows when cycling (FAV_SECS[favTime]).
// Kept in their own preferences keys ("favs", "cycle"), so the main settings block keeps its size.
const uint16_t FAV_SECS[] = {0, 30, 60, 120, 180, 300, 600, 900, 1800, 3600};
const int FAV_CHOICES = sizeof(FAV_SECS) / sizeof(FAV_SECS[0]);
const uint8_t FAV_DEFAULT = 5;  // 5 minutes
uint8_t favTime[MAX_MODES] = {0};  // by effect index
// A third slider for a few effects. Like the favourites it has its own preferences key ("amt3"),
// so the main settings block keeps its size. Defaults: defaultAmount3().
uint8_t amount3[MAX_MODES];
// A fourth (own key "amt4"), likewise.
uint8_t amount4[MAX_MODES];
void defaultAmount3() {
  for (int m = 0; m < MAX_MODES; m++) {
    const fx::EffectInfo* i = slotInfo(m);
    amount3[m] = i ? i->def.amount3 : 50; amount4[m] = i ? i->def.amount4 : 50;
  }
}
// A third on / off option for a few effects, own preferences key ("flag3"). Defaults: defaultFlag3().
uint8_t flag3[MAX_MODES];
void defaultFlag3() {
  for (int m = 0; m < MAX_MODES; m++) { const fx::EffectInfo* i = slotInfo(m); flag3[m] = i ? i->def.flag3 : 0; }
}
uint8_t cycleOn = 0, cycleShuffle = 0;
uint32_t cycleMs = 0;           // how long the current effect has been showing (while the panel is on)
// Cycling through an effect's own choices (its first setting's dropdown: ripple tank scenarios, arcade
// games...): time on each (FAV_SECS index, 0 = off), which choices (bit per choice) and how many there
// are. The page sends all three; saved under "subc". The saved setting itself isn't changed.
struct SubCycle { uint8_t time, count; uint16_t mask; };
SubCycle subCyc[MAX_MODES] = {};
int subIdx = -1;      // the choice showing now (-1: not cycling)
// An effect registered with .cycleChoices(secs) starts out cycling through all its first setting's choices
void defaultSubCycle(int m, const fx::EffectInfo* i) {
  subCyc[m] = {};
  const int n = i ? fx::cardChoices(i->cardText) : 0;
  if (!i || !i->cycleSecs || n < 2 || n > 16) return;
  uint8_t t = 1;
  for (int k = 1; k < FAV_CHOICES; k++) if (FAV_SECS[k] <= i->cycleSecs) t = (uint8_t)k;  // the nearest time not above it
  subCyc[m] = {t, (uint8_t)n, (uint16_t)((1u << n) - 1)};
}
void defaultSubCycles() { for (int m = 0; m < MAX_MODES; m++) defaultSubCycle(m, slotInfo(m)); }
uint32_t subMs = 0;
fx::AudioFrame heard;  // the latest from the microphones
uint8_t psuAmps = 3;   // power supply rating in amps, 0 = no limit (see powerLimit)
// Custom colours, per effect: Dark, Middle, Bright (RGB each). Palette CUSTOM_PAL selects them.
const int CUSTOM_PAL = fx::Effect::NUM_PALETTES;  // one past the built-in palettes
const int RAINBOW_PAL = CUSTOM_PAL + 1;            // first palette, hues slowly turning
const int CYCLE_PAL = CUSTOM_PAL + 2;              // the built-in palettes in turn, cross-faded
const int NUM_COLOUR_CHOICES = CYCLE_PAL + 1;
fx::RGB* fadeBuf = nullptr;                        // second drawing during a palette cross-fade
bool dbl = false;                                  // the effect on screen draws at twice the size (fx::drawsDouble)
fx::RGB* dblBuf = nullptr;                         // ... into this, 2 LW x 2 LH, then shrinks into the frame
float colourClock = 0;                             // real seconds, drives rainbow and cycle
uint8_t customCol[MAX_MODES][9];
uint8_t customCol4[MAX_MODES][3];  // a fourth custom colour (only some effects use it); own key "custom4"
void defaultCustomAt(int i) {
  static const uint8_t def[9] = {24, 0, 48, 230, 40, 120, 255, 200, 90};  // deep violet, magenta, warm gold
  memcpy(customCol[i], def, 9);
  customCol4[i][0] = 60; customCol4[i][1] = 200; customCol4[i][2] = 255;
}
void defaultCustom() { for (int i = 0; i < MAX_MODES; i++) defaultCustomAt(i); }
// effects that take their custom colours as named colours (in order: c0..c3) instead of recolouring
bool directCustom(const fx::Effect* e) { return e->customColours() > 0; }
// frame timing (see perfFrame)
struct Perf { uint32_t frames = 0, tStep = 0, tDraw = 0, tPush = 0, t0 = 0; float fps = 0, step = 0, draw = 0, push = 0; } perf;
uint32_t perfWorstUs = 0;  // slowest step + draw in the current 2 s window
float perfWorstMs = 0;     // ... and in the last one
// The speed of each effect, kept while it shows (2 s windows that are all one effect), for /api/diag.
// Averages over the last few windows; reset at boot.
struct ModePerf { float fps = 0, step = 0, draw = 0, worst = 0; uint32_t windows = 0; };
ModePerf* const modePerf = [] {  // in PSRAM: only touched every 2 s
  void* m = heap_caps_calloc(MAX_MODES, sizeof(ModePerf), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!m) m = calloc(MAX_MODES, sizeof(ModePerf));
  return new (m) ModePerf[MAX_MODES];
}();
uint32_t bootMs = 0;
uint32_t perfWait = 0;  // time this core spent waiting for the panel sender
float perfWaitMs = 0;

// POSIX TZ strings; order must match TIMEZONES in web_ui.h
static const char* const TZ_POSIX[] = {
    "AEST-10AEDT,M10.1.0,M4.1.0/3",   // Sydney / Melbourne / Canberra / Hobart
    "AEST-10",                        // Brisbane
    "ACST-9:30ACDT,M10.1.0,M4.1.0/3", // Adelaide
    "ACST-9:30",                      // Darwin
    "AWST-8",                         // Perth
    "NZST-12NZDT,M9.5.0,M4.1.0/3",    // Auckland
    "JST-9",                          // Tokyo
    "<+08>-8",                        // Singapore / Hong Kong / Beijing
    "IST-5:30",                       // India
    "GMT0BST,M3.5.0/1,M10.5.0",       // London
    "CET-1CEST,M3.5.0,M10.5.0/3",     // Paris / Berlin / Rome
    "EST5EDT,M3.2.0,M11.1.0",         // New York
    "CST6CDT,M3.2.0,M11.1.0",         // Chicago
    "MST7MDT,M3.2.0,M11.1.0",         // Denver
    "PST8PDT,M3.2.0,M11.1.0",         // Los Angeles
    "UTC0",                           // UTC
};
const int NUM_TZ = sizeof(TZ_POSIX) / sizeof(TZ_POSIX[0]);
bool netTime = false;  // true once NTP has been started (station mode)

void applyTimezone() {
  setenv("TZ", TZ_POSIX[cfg.tz % NUM_TZ], 1);
  tzset();
}

int LW = 0, LH = 0;  // logical (rotated) size
bool dirty = false;
uint32_t dirtyAt = 0;

// ------------------------------------------------------------- the page's effect list (/modes.js)
// MODES: one object per effect slot, {id, name, ...its card}; GROUPS: [title, status note id, [names]] per
// row of tabs, in browsing order. Sent in pieces, so nothing big is held in RAM.
void jsString(String& out, const char* s) {
  out += '"';
  for (; *s; s++) { if (*s == '"' || *s == '\\') out += '\\'; out += *s; }
  out += '"';
}
void sendModesJs() {
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/javascript", "const MODES=[\n");
  String part;
  for (int m = 0; m < NUM_MODES; m++) {
    const fx::EffectInfo& i = *infos[m];
    part = " {id:";
    jsString(part, i.id);
    part += ",name:";
    jsString(part, i.name);
    if (i.cardText[0]) { part += ','; part += i.cardText; }
    part += "},\n";
    server.sendContent(part);
  }
  part = "];\nconst GROUPS=[\n";
  for (int g = 0; g < fx::FX_NUM_GROUPS; g++) {
    String names;
    for (int b = 0; b < NUM_MODES; b++) {
      const fx::EffectInfo& i = *infos[browseMode[b]];
      if (fx::groupIndex(i.groupKey) != g) continue;
      if (names.length()) names += ',';
      jsString(names, i.name);
    }
    if (!names.length()) continue;
    part += " [";
    jsString(part, fx::FX_GROUPS[g].title);
    part += ',';
    jsString(part, fx::FX_GROUPS[g].state);
    part += ",[" + names + "]],\n";
    server.sendContent(part);
    part = "";
  }
  part += "];\n";
  server.sendContent(part);
  server.sendContent("");  // end of the chunked reply
}

// ------------------------------------------------------------- settings
// ---- Slots: which effect's settings are where (see slotIds)
char storedSlotsBuf[MAX_MODES * 24];
void readSlotTable() {  // the saved layout (prefs open); none on a fresh panel
  numSlots = 0;
  const size_t n = prefs.getBytesLength("slots");
  if (n < 2 || n >= sizeof(storedSlotsBuf) || prefs.getBytes("slots", storedSlotsBuf, n) != n) return;
  storedSlotsBuf[n] = 0;
  for (char* p = storedSlotsBuf; *p && numSlots < MAX_MODES;) {
    char* c = strchr(p, ',');
    if (c) *c = 0;
    slotIds[numSlots++] = p;
    if (!c) break;
    p = c + 1;
  }
}
// An effect's own defaults (its FX_REGISTER) into slot m of the main settings
void defaultEffectSettingsAt(int m, const fx::EffectInfo* i) {
  static const fx::EffectInfo::Defaults none;
  const fx::EffectInfo::Defaults& d = i ? i->def : none;
  cfg.palette[m] = d.palette; cfg.amount[m] = d.amount; cfg.amount2[m] = d.amount2; cfg.speed[m] = d.speed;
  cfg.flag[m] = d.flag; cfg.flag2[m] = d.flag2; cfg.react[m] = 0;
}
void defaultEffectSettings() { for (int m = 0; m < MAX_MODES; m++) defaultEffectSettingsAt(m, slotInfo(m)); }
template <class T> void permuteSlots(T* arr, const int* from, int n) {
  T* old = (T*)malloc(sizeof(T) * MAX_MODES);
  if (!old) return;
  memcpy(old, arr, sizeof(T) * MAX_MODES);
  for (int i = 0; i < n; i++) if (from[i] >= 0) memcpy(&arr[i], &old[from[i]], sizeof(T));
  free(old);
}
void saveSettings();
void saveBlob(const char* key, const void* p, size_t n);
// After loading: the live layout is the stored one without effects that are no longer built, then any new
// ones (in browsing order). Settings move with their effects; new effects start from their defaults.
void settleSlots() {
  const bool hadLayout = numSlots > 0;
  const char* live[MAX_MODES];
  int from[MAX_MODES], n = 0;
  for (int i = 0; i < numSlots && n < MAX_MODES; i++) {
    const int r = regIndex(slotIds[i]);
    if (r < 0) { Serial.printf("Effect %s is no longer in the build: its settings are dropped\n", slotIds[i]); continue; }
    bool dup = false;
    for (int k = 0; k < n; k++) dup |= !strcmp(live[k], slotIds[i]);
    if (dup) continue;
    live[n] = regInfo[r]->id; from[n++] = i;
  }
  for (int r = 0; r < numReg && n < MAX_MODES; r++) {
    bool have = false;
    for (int k = 0; k < n; k++) have |= !strcmp(live[k], regInfo[r]->id);
    if (!have) { live[n] = regInfo[r]->id; from[n++] = -1; }
  }
  bool same = n == numSlots;
  for (int i = 0; i < n && same; i++) same = from[i] == i;
  if (!same) {
    permuteSlots(cfg.palette, from, n); permuteSlots(cfg.amount, from, n); permuteSlots(cfg.speed, from, n);
    permuteSlots(cfg.amount2, from, n); permuteSlots(cfg.flag, from, n); permuteSlots(cfg.flag2, from, n);
    permuteSlots(cfg.react, from, n); permuteSlots(amount3, from, n); permuteSlots(amount4, from, n); permuteSlots(flag3, from, n);
    permuteSlots(favTime, from, n); permuteSlots(subCyc, from, n); permuteSlots(customCol, from, n);
    permuteSlots(customCol4, from, n);
    int mode = -1;
    for (int i = 0; i < n; i++) if (from[i] == cfg.mode) mode = i;
    cfg.mode = mode >= 0 ? mode : 0;
  }
  for (int i = 0; i < n; i++) slotIds[i] = live[i];
  numSlots = n;
  for (int i = 0; i < n; i++) {
    if (from[i] >= 0) continue;
    const fx::EffectInfo* inf = slotInfo(i);
    defaultEffectSettingsAt(i, inf);
    amount3[i] = inf->def.amount3; amount4[i] = inf->def.amount4; flag3[i] = inf->def.flag3; favTime[i] = 0;
    defaultSubCycle(i, inf); defaultCustomAt(i);
    if (hadLayout) Serial.printf("New effect: %s\n", inf->id);
  }
  NUM_MODES = n;
  for (int i = 0; i < n; i++) { const int r = regIndex(live[i]); infos[i] = regInfo[r]; }
  TANK_MODE = modeById("tank"); HOURGLASS_MODE = modeById("hourglass");
  WEATHER_MODE = modeById("weatherFx"); GLOBE_MODE = modeById("globe");
  if (!same) {  // save the new layout and everything that moved with it
    String ids;
    for (int i = 0; i < n; i++) { if (i) ids += ","; ids += live[i]; }
    saveSettings();
    saveBlob("favs", favTime, sizeof(favTime));
    saveBlob("subc", subCyc, sizeof(subCyc));
    saveBlob("slots", ids.c_str(), ids.length());
  }
}
// Before the project was called Ambi its settings were under "lavapanel". Effect settings start afresh,
// but the panel's own (WiFi, update password, panel hardware and colours, IMU, weather place) move across
// once, so it comes back on your WiFi looking the same. Then the old name is cleared.
void movePrefs() {
  static const char* const KEEP[] = {"ssid", "pass", "otapw", "hw", "imucal", "ioff", "psu", "corder", "cgain",
                                     "wod", "wlat", "wlon", "wname", "wunit", "mic", "fcgen"};
  nvs_iterator_t it = nullptr;
  if (nvs_entry_find(NVS_DEFAULT_PART_NAME, "lavapanel", NVS_TYPE_ANY, &it) != ESP_OK || !it) return;
  nvs_handle_t from, to;
  if (nvs_open("lavapanel", NVS_READWRITE, &from) != ESP_OK) { nvs_release_iterator(it); return; }
  if (nvs_open(PREFS_NS, NVS_READWRITE, &to) != ESP_OK) { nvs_close(from); nvs_release_iterator(it); return; }
  int moved = 0;
  bool ok = true;
  do {
    nvs_entry_info_t e;
    nvs_entry_info(it, &e);
    bool keep = false;
    for (const char* k : KEEP) keep |= !strcmp(k, e.key);
    if (!keep) continue;
    esp_err_t r = ESP_OK;
    switch (e.type) {
      case NVS_TYPE_U8: { uint8_t v; r = nvs_get_u8(from, e.key, &v); if (r == ESP_OK) r = nvs_set_u8(to, e.key, v); break; }
      case NVS_TYPE_U32: { uint32_t v; r = nvs_get_u32(from, e.key, &v); if (r == ESP_OK) r = nvs_set_u32(to, e.key, v); break; }
      case NVS_TYPE_STR: {
        size_t len = 0;
        r = nvs_get_str(from, e.key, nullptr, &len);
        char* v = r == ESP_OK ? (char*)malloc(len) : nullptr;
        if (v) { r = nvs_get_str(from, e.key, v, &len); if (r == ESP_OK) r = nvs_set_str(to, e.key, v); free(v); }
        else if (r == ESP_OK) r = ESP_ERR_NO_MEM;
        break;
      }
      case NVS_TYPE_BLOB: {  // (Preferences stores floats as blobs too)
        size_t len = 0;
        r = nvs_get_blob(from, e.key, nullptr, &len);
        void* v = r == ESP_OK ? malloc(len ? len : 1) : nullptr;
        if (v) { r = nvs_get_blob(from, e.key, v, &len); if (r == ESP_OK) r = nvs_set_blob(to, e.key, v, len); free(v); }
        else if (r == ESP_OK) r = ESP_ERR_NO_MEM;
        break;
      }
      default: break;
    }
    if (r != ESP_OK) { ok = false; Serial.printf("Settings move: %s failed (%d)\n", e.key, (int)r); }
    else moved++;
  } while (nvs_entry_next(&it) == ESP_OK && it);
  nvs_release_iterator(it);
  if (ok && nvs_commit(to) == ESP_OK) {  // only once everything is safely across
    nvs_erase_all(from);
    nvs_commit(from);
    Serial.printf("WiFi and panel settings moved over from the old name (%d)\n", moved);
  }
  nvs_close(to);
  nvs_close(from);
}
void loadSettings() {
  movePrefs();
  prefs.begin(PREFS_NS, true);
  readSlotTable();  // the per-effect settings below are in this layout until settleSlots()
  const bool fresh = !numSlots;
  defaultEffectSettings(); defaultAmount3(); defaultFlag3(); defaultSubCycles(); defaultCustom();
  if (numSlots) {  // (no layout: a fresh panel, every effect at its defaults)
    if (prefs.getBytesLength("cfg") == sizeof(Settings)) prefs.getBytes("cfg", &cfg, sizeof(Settings));
    else loadOldSettings(prefs);
    // saved with fewer built-in palettes (4 before 1.28): Custom / Rainbow / Cycle move up past the new ones
    const int np = prefs.getUChar("npal", 4);
    if (np != fx::Effect::NUM_PALETTES)
      for (uint8_t& v : cfg.palette) if (v >= np) v = (uint8_t)min(v + fx::Effect::NUM_PALETTES - np, NUM_COLOUR_CHOICES - 1);
    loadSlotArray(prefs, "favs", favTime, sizeof(favTime[0]));
    loadSlotArray(prefs, "subc", subCyc, sizeof(subCyc[0]));
    loadSlotArray(prefs, "amt3", amount3, sizeof(amount3[0]));
    loadSlotArray(prefs, "amt4", amount4, sizeof(amount4[0]));
    loadSlotArray(prefs, "flag3", flag3, sizeof(flag3[0]));
    loadSlotArray(prefs, "custom", customCol, sizeof(customCol[0]));
    loadSlotArray(prefs, "custom4", customCol4, sizeof(customCol4[0]));
  }
  size_t hwLen = prefs.getBytesLength("hw");  // older firmware stored a shorter struct: keep its fields
  if (hwLen > 0 && hwLen <= sizeof(HwSettings)) prefs.getBytes("hw", &hw, hwLen);
  if (prefs.getBytesLength("imucal") == sizeof(imu::Cal)) prefs.getBytes("imucal", &imu::cal, sizeof(imu::Cal));
  if (imu::cal.magic != imu::CAL_MAGIC) imu::cal = imu::Cal();  // not calibrated: the board's default mounting
  imu::offset = prefs.getUChar("ioff", 0) & 3;
  psuAmps = prefs.getUChar("psu", 3);
  ambient::select((ambient::Sensor)min((int)prefs.getUChar("light", 0), (int)ambient::VEML7700));
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
  int8_t savedPins[3];
  if (prefs.getBytesLength("btnPins") == sizeof(savedPins) &&
      prefs.getBytes("btnPins", savedPins, sizeof(savedPins)) == sizeof(savedPins) && validButtons(savedPins))
    memcpy(buttonPins, savedPins, sizeof(savedPins));
#endif
  webOutput = prefs.getUChar("webOutput", DEFAULT_WEB_OUTPUT);
  if (webOutput > WEB_PAUSE) webOutput = DEFAULT_WEB_OUTPUT;
  audio::useMeter = !audio::hasCodec || prefs.getBool("meterMic", false);
  micOn = prefs.getUChar("mic", 0) ? 1 : 0;
  for (uint8_t& f : favTime) if (f >= FAV_CHOICES) f = FAV_DEFAULT;
  { const uint8_t c = prefs.getUChar("cycle", 0); cycleOn = c & 1; cycleShuffle = (c >> 1) & 1; }
  clapMode = prefs.getUChar("clap", 0) % 3;
  btn3Press = prefs.getUChar("btn3", B3_NEXT) % B3_COUNT;
  btn3Hold = prefs.getUChar("btn3h", B3_PREV) % B3_COUNT;
  clockDate = prefs.getUChar("cdate", 0) % 5;
  wifiOnDemand = prefs.getUChar("wod", 0) ? 1 : 0;
  wLat = prefs.getFloat("wlat", NAN);
  wLon = prefs.getFloat("wlon", NAN);
  wName = prefs.getString("wname", "");
  setMessage(prefs.getString("msg", fx::fxMessage));
  wUnit = prefs.getUChar("wunit", 0);
  otaPw = prefs.getString("otapw", "");
  colOrder = prefs.getUChar("corder", DEFAULT_COLOUR_ORDER) % 6;
  if (prefs.getBytesLength("cgain") == 3) prefs.getBytes("cgain", colGain, 3);
  buildGainLut();
  wifiSsid = prefs.getString("ssid", "");
  wifiPass = prefs.getString("pass", "");
  prefs.end();
  imu::cal.step1 = 0;
  if (hw.driver >= NUM_DRIVERS) hw.driver = 0;
  if (hw.blank > 8) hw.blank = 2;
  settleSlots();
  if (fresh) { const int lava = modeById("lava"); if (lava >= 0) cfg.mode = lava; }  // a fresh panel starts on the lava lamp
  cfg.mode %= NUM_MODES;
  cfg.tz %= NUM_TZ;
  cfg.rotation &= 3;
}
// Settings chosen in the web flasher: a 4 KB block in the last sector of the (unused) FAT partition,
// or of the (unused) SPIFFS partition on boards without one (MatrixPortal S3).
// Applied once per flash (the flasher writes a new generation number each time), then the saved
// settings take over, so Setup can still change them. Text fields starting 0xFF (or empty) mean keep.
// ver 2 adds the update password, ver 3 the home WiFi network.
struct FlashCfg { char magic[4]; uint8_t ver, wifiMode, pad[2]; uint32_t gen; char otaPw[41]; char ssid[33]; char pass[65]; };
void readFlashConfig() {
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, nullptr);
  if (!part) part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!part) return;
  FlashCfg fc;
  if (esp_partition_read(part, part->size - 4096, &fc, sizeof(fc)) != ESP_OK) return;
  if (memcmp(fc.magic, "LPCF", 4) != 0 || fc.ver < 1 || fc.ver > 3) return;
  prefs.begin(PREFS_NS, false);
  if (prefs.getUInt("fcgen", 0) != fc.gen) {
    wifiOnDemand = fc.wifiMode ? 1 : 0;
    prefs.putUChar("wod", wifiOnDemand);
    prefs.putUInt("fcgen", fc.gen);
    if (fc.ver >= 2 && fc.otaPw[0] != (char)0xFF && fc.otaPw[0]) {  // blank = keep the current password
      fc.otaPw[40] = 0;
      otaPw = fc.otaPw;
      prefs.putString("otapw", otaPw);
      Serial.println("Flasher settings: update password set");
    }
    if (fc.ver >= 3 && fc.ssid[0] != (char)0xFF && fc.ssid[0]) {  // blank = keep the current network
      fc.ssid[32] = 0; fc.pass[64] = 0;
      if (fc.pass[0] == (char)0xFF) fc.pass[0] = 0;
      wifiSsid = fc.ssid;
      wifiPass = fc.pass;
      prefs.putString("ssid", wifiSsid);
      prefs.putString("pass", wifiPass);
      Serial.printf("Flasher settings: WiFi network %s\n", wifiSsid.c_str());
    }
    Serial.printf("Flasher settings applied: WiFi %s\n", wifiOnDemand ? "on demand" : "always on");
  }
  prefs.end();
}

void saveSettings() {
  prefs.begin(PREFS_NS, false);
  prefs.putBytes("cfg", &cfg, sizeof(Settings));
  prefs.putUChar("npal", fx::Effect::NUM_PALETTES);
  prefs.putBytes("custom", customCol, sizeof(customCol));
  prefs.putBytes("custom4", customCol4, sizeof(customCol4));
  prefs.putBytes("amt3", amount3, sizeof(amount3));
  prefs.putBytes("amt4", amount4, sizeof(amount4));
  prefs.putBytes("flag3", flag3, sizeof(flag3));
  prefs.end();
}
void markDirty() { dirty = true; dirtyAt = millis(); }
void saveBlob(const char* key, const void* p, size_t n) {
  prefs.begin(PREFS_NS, false);
  prefs.putBytes(key, p, n);
  prefs.end();
}

// ------------------------------------------------------------- display
void dropLiveFx() {
  if (!liveFx) return;
  liveFx->release();
  liveFx->~Effect();
  free(liveMem);
  liveFx = nullptr; liveMem = nullptr;
}
// Only the effect on screen exists; switching destroys the old one and builds the new one afresh.
void activate(int mode) {
  cycleMs = 0; subIdx = -1; subMs = 0;  // the favourites cycle times each effect from when it comes on
  fxPaused = false;
  if (activeMode != mode || !liveFx) {
    dropLiveFx();
    activeMode = -1;
    const fx::EffectInfo& i = *infos[mode];
    void* m = i.inPsram ? heap_caps_calloc(1, i.size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : fxFastCalloc(1, i.size);
    if (!m) m = calloc(1, i.size);
    if (!m) { Serial.printf("No memory for effect %s\n", i.id); return; }
    liveInternal = esp_ptr_internal(m);
    liveMem = m;
    liveFx = i.construct(m);
    liveFx->seed(esp_random() ^ micros());  // a different start every time
  }
  dbl = fx::drawsDouble(*infos[mode], LW, LH);
  if (dbl && !dblBuf) dblBuf = (fx::RGB*)malloc(sizeof(fx::RGB) * 128 * 64);  // 4 LW LH is at most that
  if (!dbl && dblBuf) { free(dblBuf); dblBuf = nullptr; }
  if (!dblBuf) dbl = false;
  liveFx->reset(dbl ? 2 * LW : LW, dbl ? 2 * LH : LH);
  activeMode = mode;
}

// The effect draws into out (LW x LH), at twice the size and shrunk when dbl
void drawEffect(fx::Effect* e, fx::RGB* out, const fx::Params& p) {
  if (!dbl) { e->draw(out, p); return; }
  e->draw(dblBuf, p);
  fx::shrinkHalf(dblBuf, out, LW, LH);
}

void applyRotation() {
  bool portrait = cfg.rotation & 1;
  LW = portrait ? PH : PW;
  LH = portrait ? PW : PH;
  activate(cfg.mode);
}

inline void putPixel(int x, int y, const fx::RGB& c, int rotation) {
  int px, py;
  switch (rotation) {
    case 0: px = x; py = y; break;
    case 1: px = y; py = PH - 1 - x; break;
    case 2: px = PW - 1 - x; py = PH - 1 - y; break;
    default: px = PW - 1 - y; py = x; break;
  }
  const uint8_t v[3] = {gainLut[0][c.r], gainLut[1][c.g], gainLut[2][c.b]};
  const uint8_t* o = PERM[colOrder];
  display->drawPixelRGB888(px, py, v[o[0]], v[o[1]], v[o[2]]);  // library applies CIE1931 correction
}

// IMU "down" (panel frame) -> the current logical frame (inverse of putPixel's mapping)
void gravityLogical(const float* g, float& lx, float& ly) {
  switch (cfg.rotation) {
    case 0: lx = g[0]; ly = g[1]; break;
    case 1: lx = -g[1]; ly = g[0]; break;
    case 2: lx = -g[0]; ly = -g[1]; break;
    default: lx = g[1]; ly = -g[0]; break;
  }
}

int sensedRotation() {
  if (!imu::ok) return -1;
  float g[3];
  imu::gravityPanel(g, true);
  if (sqrtf(g[0] * g[0] + g[1] * g[1]) < 0.5f) return -1;
  float score[4] = {g[1], g[0], -g[1], -g[0]};
  int best = 0;
  for (int r = 1; r < 4; r++) if (score[r] > score[best]) best = r;
  return best;
}

// Auto-orientation: pick the rotation whose "down" best matches gravity, with hysteresis
void autoOrient(float dt) {
  static int cand = -1;
  static float held = 0;
  // hourglass turned by hand: turning the panel over turns the sand (and the picture, so it stays
  // upright), even with auto-orientation off
  const bool handGlass = infos[cfg.mode]->turns && cfg.flag[cfg.mode];  // the hourglass, turned by hand
  if ((!cfg.autoRotate && !handGlass) || !imu::ok || cfg.mode == TANK_MODE) { cand = -1; return; }
  float g[3];
  imu::gravityPanel(g, true);
  float inPlane = sqrtf(g[0] * g[0] + g[1] * g[1]);
  if (inPlane < 0.5f) { cand = -1; return; }  // lying (nearly) flat: keep the current orientation
  // "down" of rotation r in the panel frame: 0 -> +Y, 1 -> +X, 2 -> -Y, 3 -> -X
  float score[4] = {g[1], g[0], -g[1], -g[0]};
  int best = 0;
  for (int r = 1; r < 4; r++) if (score[r] > score[best]) best = r;
  if (best == cfg.rotation || score[best] - score[cfg.rotation] < 0.35f * inPlane) { cand = -1; return; }
  if (best != cand) { cand = best; held = 0; }
  held += dt;
  // turning the hourglass over turns the sand (no restart); a quarter turn has to be held for
  // longer, so passing through sideways on the way over doesn't restart it
  if (handGlass && ((best - cfg.rotation) & 3) == 2) {
    if (held > 0.3f) {
      cfg.rotation = best;
      if (liveFx) liveFx->turnOver();
      markDirty();
      cand = -1;
    }
    return;
  }
  if (handGlass && !cfg.autoRotate) return;  // auto-orientation off: only the half turn above
  if (held > (handGlass ? 3.f : 0.6f)) {
    cfg.rotation = best;
    applyRotation();
    markDirty();
    cand = -1;
  }
}

// ---- Power limit. The panel's current is estimated from each frame and the brightness is
// lowered just enough to stay inside the power supply's rating (dark scenes are unaffected).
// An overloaded supply sags and blue fades first: blue turns turquoise, white turns yellow.
const float PANEL_WHITE_A = 5.0f;  // estimated draw of a 128x64 P2 panel, full white at brightness 255
const float BOARD_A = 0.35f;       // driver board + WiFi
float powerScale = 1.f;         // 0..1 applied on top of the brightness setting
int appliedBrightness = -1;     // what the panel was last given (-1: nothing yet, so the first call always sends it)
float powerEstimate = 0;        // amps, last frame (for the web page)

// Changing the panel brightness rewrites its whole DMA buffer, so the power limit only nudges it
// when the change is worth it, at most ~6 times a second. Settings changes (force) apply at once.
void applyBrightness(bool force = true) {
  if (!display) return;
  static uint32_t lastAt = 0;
  uint8_t b = cfg.on ? (uint8_t)(cfg.brightness * MAX_BRIGHTNESS / 100 * ambient::scale * powerScale) : 0;
  if (b == appliedBrightness) return;
  if (!force) {
    bool down = b < appliedBrightness;
    int diff = down ? appliedBrightness - b : b - appliedBrightness;
    if (!down && (diff < 3 || millis() - lastAt < 150)) return;  // brighten slowly, in visible steps
    if (down && diff < 2 && millis() - lastAt < 150) return;      // dim promptly when it matters
  }
  appliedBrightness = b;
  lastAt = millis();
  if (pushTask) wantBrightness = b;  // the sender applies it between frames (no clash with drawing)
  else display->setBrightness8(b);
}

// Second-core helper for effects (fx::fxRunN): a job is split into chunks; this core and a worker on the
// other core each take the next chunk until none are left. The worker sits below the panel sender (and
// must: above it, it starves that core's idle task and the watchdog resets the board), so while a frame is
// being sent this core just does all the chunks itself and never waits for a worker that hasn't started.
static TaskHandle_t fxWorker = nullptr;
static SemaphoreHandle_t fxGo;
static portMUX_TYPE fxMux = portMUX_INITIALIZER_UNLOCKED;
static fx::FxJob fxJob;
static void* fxCtx;
static volatile int fxN = 0, fxNext = 0, fxDoneN = 0;
static bool fxClaim(fx::FxJob& job, void*& ctx, int& k) {  // the next chunk, if any
  taskENTER_CRITICAL(&fxMux);
  const bool ok = fxNext < fxN;
  if (ok) { job = fxJob; ctx = fxCtx; k = fxNext++; }
  taskEXIT_CRITICAL(&fxMux);
  return ok;
}
static void fxFinished() { taskENTER_CRITICAL(&fxMux); fxDoneN++; taskEXIT_CRITICAL(&fxMux); }
static void fxWorkerFn(void*) {
  for (;;) {
    xSemaphoreTake(fxGo, portMAX_DELAY);
    fx::FxJob job; void* ctx; int k;
    while (fxClaim(job, ctx, k)) { job(ctx, k); fxFinished(); }
  }
}
static void fxRunNBoard(fx::FxJob job, void* ctx, int n) {
  taskENTER_CRITICAL(&fxMux);
  fxJob = job; fxCtx = ctx; fxN = n; fxNext = 0; fxDoneN = 0;
  taskEXIT_CRITICAL(&fxMux);
  xSemaphoreGive(fxGo);
  int k;
  while (fxClaim(job, ctx, k)) { job(ctx, k); fxFinished(); }
  while (fxDoneN < n) {}  // the worker's last chunk (a fraction of a millisecond)
}
static void startFxWorker() {
  fxGo = xSemaphoreCreateBinary();
  if (fxGo && xTaskCreatePinnedToCore(fxWorkerFn, "fx2", 4096, nullptr, 1, &fxWorker, 1 - xPortGetCoreID()) == pdPASS)
    fx::fxRunN = fxRunNBoard;
}

// ---------------------------------------------------------------- extra brightness: panel side
// The panel lights one pair of rows at a time (y and y + PH/2), each for 1/(PH/2) of a refresh. Each
// pair has a slot in the library's frame buffer, and every word of a slot carries the row address the
// panel lights while it is sent. Copying a bright pair into other slots (with their addresses fixed)
// lights that pair in those slots too, so for longer each refresh: brighter. Slots left over go dark.
// The library keeps its frame buffer private: `fb` (the buffer being drawn) is reached the standard
// way, by naming the member in an explicit template instantiation.
template <typename Tag, typename Tag::type M> struct PanelRob { friend typename Tag::type panelGet(Tag) { return M; } };
struct PanelFb { typedef frameStruct* MatrixPanel_I2S_DMA::*type; friend type panelGet(PanelFb); };
template struct PanelRob<PanelFb, &MatrixPanel_I2S_DMA::fb>;
const uint16_t ADDR_MASK = 0x1F << BITS_ADDR_OFFSET;
// buffers whose slots are rearranged, with the plan they hold (single buffer: just the one)
struct BoostedBuf { frameStruct* fb = nullptr; uint8_t map[32]; };
BoostedBuf boosted[2];

static void setRowAddr(uint16_t* w, int n, int row) {
  const uint16_t a = (uint16_t)(row << BITS_ADDR_OFFSET);
  for (int i = 0; i < n; i++) w[i] = (w[i] & ~ADDR_MASK) | a;
}
static void darkSlot(rowBitStruct* r) {  // clear the colour bits, keep the latch and output-enable timing
  uint16_t* d = r->getDataPtr(0);
  const size_t words = r->width * r->colour_depth;
  for (size_t i = 0; i < words; i++) d[i] &= BITMASK_RGB12_CLEAR;
}
// content[k]: the row pair slot k shows. While bit plane 0 of a slot is sent the panel still shows the
// previous slot's last plane, so plane 0 carries the previous slot's address (as the library sets it).
static void setSlotAddresses(frameStruct* f, const uint8_t* content) {
  const int R = f->rowBits.size();
  for (int k = 0; k < R; k++) {
    rowBitStruct* r = f->rowBits[k].get();
    uint16_t* d = r->getDataPtr(0);
    setRowAddr(d, r->width, content[(k + R - 1) % R]);
    setRowAddr(d + r->width, r->width * (r->colour_depth - 1), content[k]);
  }
}
static void ownAddresses(frameStruct* f) {
  uint8_t content[32];
  for (int k = 0; k < 32; k++) content[k] = k;
  setSlotAddresses(f, content);
}
// map[k]: the bright pair slot k shows (itself in the bright pairs' own slots), 255 = dark. The bright
// pairs are already drawn in their own slots; everything else is already dark.
// The addresses go first, while the copy slots are still dark, so no copy ever shows at its own row.
static void applyBoost(frameStruct* f, const uint8_t* map) {
  const int R = f->rowBits.size();
  uint8_t content[32];
  for (int k = 0; k < R; k++) content[k] = map[k] == 255 ? k : map[k];
  setSlotAddresses(f, content);
  for (int k = 0; k < R; k++)
    if (map[k] != 255 && map[k] != k) {
      rowBitStruct* r = f->rowBits[k].get();
      const uint16_t* src = f->rowBits[map[k]]->getDataPtr(0);
      uint16_t* d = r->getDataPtr(0);
      const size_t words = r->width * r->colour_depth;
      for (size_t i = 0; i < words; i++) d[i] = (d[i] & ~0x3F) | (src[i] & 0x3F);  // colour bits only
    }
}

// ---- extra light for a flash, from a small DMA ring (pushTaskFn)
// The DMA follows a ring of descriptors through the panel's 32 slots, over and over (one refresh each
// time round). For a flash that keeps the picture (Effect::boostKeepsPicture, one buffer) the panel task
// draws the frame as usual, then for Effect::boostFrames 120ths of a second points the end of the panel's
// ring at a small ring of its own: a dark row to go in by, the flash pairs' rows with the flash alone in
// white (each row fully lit, as the top bit plane is), and a dark row out to the start of the panel's ring.
// Two ways (Effect::boostOnTop):
//  - on its own: the flash rows loop until it is time to come out, so between whole refreshes of the
//    picture the panel shows only the flash, with all the time (32 / n times its usual light);
//  - on top: the flash rows are sent RING_EXTRA of a refresh's worth and lead straight out, so every
//    refresh shows the whole picture and then the flash: the picture dims a little for the moment and the
//    flash gets several times its usual light.
// The panel's buffer is never touched. Each row sent carries the address of the row sent before it in its
// words (the panel shows a row while the next is clocked in): no row is ever shown elsewhere.
//<ring>
const int RING_MAXF = 16;              // flash pairs at most
const int RING_ROWS = 30;              // rows for the flash pairs (shared out among them)
const float RING_EXTRA = 0.5f;         // on top: the flash's extra time, as a share of a refresh
const uint32_t RING_FRAME_US = 8333;   // the flash lasts Effect::boostFrames of these (1/120 s)
struct FlashRing {
  uint16_t* data = nullptr;            // the way in, the way out (a row each), then the flash block
  dma_descriptor_t* desc = nullptr;    // the way in, the flash block (once round, or many times), the way out
  int w = 0, nDesc = 0, cap = 0;
  bool onTop = false;
  dma_descriptor_t *in = nullptr, *loopLast = nullptr, *out = nullptr;
};
FlashRing ring;
static void ringDesc(dma_descriptor_t* d, void* data, size_t bytes, dma_descriptor_t* next) {
  d->dw0.size = bytes; d->dw0.length = bytes; d->dw0.suc_eof = 0;
  d->dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_DMA;
  d->buffer = data; d->next = next;
}
// Builds the small ring for flash pairs pairs[0..n) (in order): each pair's rows lit in the colour bits
// mask[i * width + x] sets, its way out leading to head (the panel's ring d[0..count)). The flash block is
// the pairs' rows one after another (RING_ROWS / n each), sent by as few descriptors as fit it. False if
// there's no memory for it.
static bool ringBuild(frameStruct* f, const dma_descriptor_t* d, uint32_t count, const uint8_t* pairs, int n, const uint8_t* mask, dma_descriptor_t* head, bool onTop) {
  const int R = f->rowBits.size();
  rowBitStruct* r0 = f->rowBits[pairs[0]].get();
  const int w = r0->width, D = r0->colour_depth;
  const int per = max(1, RING_ROWS / n), rows = per * n;            // rows a pair, in the block
  const int chunk = max(1, 4092 / (w * 2));                          // rows a descriptor can send
  const int k = (rows + chunk - 1) / chunk;                          // descriptors for the block
  int rounds = 1;
  if (onTop) {
    size_t sent = 0;  // words a refresh
    for (uint32_t i = 0; i < count; i++) sent += d[i].dw0.length / 2;
    rounds = max(1, (int)ceilf(RING_EXTRA * sent / w / rows));
  }
  const int nd = rounds * k + 2;
  if (!ring.data || ring.w != w || ring.cap < nd) {
    heap_caps_free(ring.data); heap_caps_free(ring.desc);
    ring = FlashRing();
    ring.data = (uint16_t*)heap_caps_malloc((2 + RING_ROWS) * w * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    ring.desc = (dma_descriptor_t*)heap_caps_malloc(nd * sizeof(dma_descriptor_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!ring.data || !ring.desc) { heap_caps_free(ring.data); heap_caps_free(ring.desc); ring = FlashRing(); return false; }
    ring.w = w; ring.cap = nd;
  }
  // a row's timing bits (latch, output enable) as the top plane's: lit for the whole row
  const uint16_t* top = r0->getDataPtr(D - 1);
  auto row = [&](uint16_t* o, int addr, const uint8_t* colour) {
    const uint16_t a = (uint16_t)(addr << BITS_ADDR_OFFSET);
    for (int x = 0; x < w; x++) o[x] = (top[x] & BITMASK_RGB12_CLEAR & ~ADDR_MASK) | a | (colour ? colour[x] : 0);
  };
  uint16_t* in = ring.data;
  uint16_t* out = in + w;
  uint16_t* block = out + w;
  row(in, R - 1, nullptr);          // sent while the panel's last slot shows
  row(out, pairs[n - 1], nullptr);  // sent while the block's last row shows
  for (int i = 0; i < n; i++)
    for (int r = 0; r < per; r++)   // each row is sent while the row before it shows
      row(block + (i * per + r) * w, r == 0 ? pairs[(i + n - 1) % n] : pairs[i], mask + i * w);
  ring.onTop = onTop;
  ring.nDesc = nd;
  ring.in = &ring.desc[0];
  ring.out = &ring.desc[nd - 1];
  ringDesc(ring.in, in, w * 2, &ring.desc[1]);
  for (int t = 0; t < rounds; t++)
    for (int j = 0; j < k; j++) {
      dma_descriptor_t* dd = &ring.desc[1 + t * k + j];
      const int r0 = j * chunk, nr = min(chunk, rows - r0);
      const bool last = t == rounds - 1 && j == k - 1;
      ringDesc(dd, block + r0 * w, nr * w * 2, !last ? dd + 1 : onTop ? ring.out : &ring.desc[1]);
    }
  ring.loopLast = &ring.desc[nd - 2];
  ringDesc(ring.out, out, w * 2, head);
  return true;
}
static bool ringHas(uintptr_t a) { return ring.desc && a >= (uintptr_t)ring.desc && a < (uintptr_t)(ring.desc + ring.nDesc); }
//</ring>
// a kept-picture flash, planned with the frame (boostPlan) and handed to the panel task with it: its row
// pairs, and per pair the colour bits of its row (panel width each, PSRAM)
uint8_t boostRingPairs[RING_MAXF], pushRingPairs[RING_MAXF];
int boostRingN = 0, pushRingN = 0;
uint8_t* boostRingMask = nullptr;
uint8_t* pushRingMask = nullptr;
// the panel library's DMA ring and channel (private: reached as `fb` is)
struct BusRob { typedef Bus_Parallel16 MatrixPanel_I2S_DMA::*type; friend type panelGet(BusRob); };
template struct PanelRob<BusRob, &MatrixPanel_I2S_DMA::dma_bus>;
struct ChanRob { typedef gdma_channel_handle_t Bus_Parallel16::*type; friend type panelGet(ChanRob); };
template struct PanelRob<ChanRob, &Bus_Parallel16::dma_chan>;
struct DescRob { typedef dma_descriptor_t* Bus_Parallel16::*type; friend type panelGet(DescRob); };
template struct PanelRob<DescRob, &Bus_Parallel16::_dmadesc_a>;
struct DescNRob { typedef uint32_t Bus_Parallel16::*type; friend type panelGet(DescNRob); };
template struct PanelRob<DescNRob, &Bus_Parallel16::_dmadesc_count>;
volatile uint32_t ringShown = 0, ringMissed = 0, ringUs = 0;  // flashes shown, ones that couldn't be, how long the last took (µs)
int panelHz();
// The GDMA's register holding the descriptor it is on (nullptr if the channel can't be found)
static volatile uint32_t* gdmaNow() {
  static volatile uint32_t* reg = nullptr;
  static gdma_channel_handle_t was = nullptr;
  gdma_channel_handle_t ch = (display->*panelGet(BusRob())).*panelGet(ChanRob());
  if (ch != was) {
    was = ch; reg = nullptr;
    int id = -1;
    if (ch && gdma_get_channel_id(ch, &id) == ESP_OK && id >= 0 && id < 5) reg = &GDMA.channel[id].out.dscr;
  }
  return reg;
}
// The small ring in for len µs (see above), while frames go on being drawn. ringStart points the panel's
// ring at it: on top, it stays so (every refresh goes through it); on its own, it waits (up to three
// refreshes) for the DMA to go in and closes the panel's ring again behind it. ringDue says how long until
// it should come out (µs, 0: now); ringStop points it out and waits until the DMA has left it (so it can
// be rebuilt).
struct { bool on = false; uint32_t t0 = 0, len = 0; dma_descriptor_t* tail = nullptr; dma_descriptor_t* head = nullptr; volatile uint32_t* now = nullptr; } ringRun;
static void ringStop() {
  if (!ringRun.on) return;
  if (ring.onTop) __atomic_store_n(&ringRun.tail->next, ringRun.head, __ATOMIC_RELEASE);
  else __atomic_store_n(&ring.loopLast->next, ring.out, __ATOMIC_RELEASE);
  __sync_synchronize();
  const uint32_t t1 = micros();
  while (ringHas(*ringRun.now) && micros() - t1 < 20000) esp_rom_delay_us(5);
  ringUs = micros() - ringRun.t0;
  ringShown++;
  ringRun.on = false;
}
static void ringStart(dma_descriptor_t* d, uint32_t count, volatile uint32_t* now, uint32_t len) {
  ringRun.tail = &d[count - 1]; ringRun.head = d; ringRun.now = now; ringRun.len = len;
  __sync_synchronize();
  __atomic_store_n(&ringRun.tail->next, ring.in, __ATOMIC_RELEASE);
  if (ring.onTop) { ringRun.t0 = micros(); ringRun.on = true; return; }
  const uint32_t t0 = micros(), wait = 3000000 / max(panelHz(), 30) + 2000;
  bool inside = false;
  while (!(inside = ringHas(*now)) && micros() - t0 < wait) esp_rom_delay_us(5);
  __atomic_store_n(&ringRun.tail->next, d, __ATOMIC_RELEASE);  // the panel's ring closed again behind it
  __sync_synchronize();
  ringRun.t0 = micros();
  ringRun.on = true;
  if (!inside) { ringStop(); ringShown--; ringMissed++; }  // (out again at once, should it go in late)
}
static uint32_t ringDue() {
  if (!ringRun.on) return UINT32_MAX;
  const uint32_t el = micros() - ringRun.t0;
  return el >= ringRun.len ? 0 : ringRun.len - el;
}

void pushTaskFn(void*) {
  uint32_t expires = 0;
  int output = WEB_NORMAL;
  int brightness = appliedBrightness;
  for (;;) {
    // (a flash ring running: wake when it is due to come out)
    const uint32_t due = ringDue();
    const TickType_t wait = due == UINT32_MAX ? pdMS_TO_TICKS(50) : min<TickType_t>(pdMS_TO_TICKS(50), (due + 999) / 1000 / portTICK_PERIOD_MS);
    bool haveFrame = xSemaphoreTake(pushGo, wait) == pdTRUE;
    if (ringDue() == 0) ringStop();
    const int b = wantBrightness.exchange(-1);
    if (b >= 0) brightness = b;
    const uint32_t now = millis();
    int next = webOutputRequest.exchange(-1);
    if (next >= 0) expires = now + WEB_OUTPUT_IDLE_MS;
    else next = (int32_t)(now - expires) >= 0 ? WEB_NORMAL : output;
    const bool resuming = output == WEB_PAUSE && next != WEB_PAUSE;
    if (next != output) {
      ringStop();
      if (next == WEB_PAUSE) {
        display->setBrightness8(0);
        // Let OE go inactive throughout a scan before stopping on a latched row.
        delay(2 + 2000 / max(1, panelHz()));
        display->stopDMAoutput();
        for (auto& buffer : boosted) buffer.fb = nullptr;  // stopDMAoutput clears both buffers
      }
      // The S3 library uses PLL160M. Keep the driver's actual divider for restoration.
      LCD_CAM.lcd_clock.lcd_clkm_div_num = next == WEB_SLOW ? max(WEB_CLOCK_DIV, normalClockDiv) : normalClockDiv;
      LCD_CAM.lcd_user.lcd_update = 1;
      if (resuming) (display->*panelGet(BusRob())).dma_transfer_start();
      output = next;
      activeWebOutput.store(output);
    }
    if (output == WEB_PAUSE) {
      if (haveFrame) { pushUs = 0; xSemaphoreGive(pushIdle); }
      continue;
    }
    if (b >= 0 || resuming) display->setBrightness8(brightness);
    if (!haveFrame) continue;  // (timed out: still picks up brightness changes while off)
    uint32_t t0 = micros();
    const fx::RGB* f = frames[pushSlot];
    const int lw = pushLW, lh = pushLH, rot = pushRot;
    // Extra brightness. With one buffer the panel shows the buffer while it is drawn, so a slot must
    // never hold one row's picture with another row's address, even for a moment: slots that are not a
    // bright pair's own (now, or in the plan still showing) go dark first, then the addresses go back to
    // normal, then only the bright pairs are drawn, then copied (applyBoost). After a boost, the same
    // first steps, then the whole picture.
    frameStruct* fb = display->*panelGet(PanelFb());
    BoostedBuf* was = nullptr;
    for (auto& bb : boosted) if (bb.fb == fb) was = &bb;
    bool boost = pushBoost;
    const int R = fb->rowBits.size();
    bool keepPic = boost && pushKeep;
    bool own[32] = {false}, flash[32] = {false};  // flash: a pair other slots copy
    if (boost && !keepPic)
      for (int k = 0; k < R; k++) {
        own[k] = pushMap[k] == k;
        if (pushMap[k] != 255 && pushMap[k] != k) flash[pushMap[k]] = true;
      }
    bool idleGiven = false;
    // a flash on its own (keepPic) goes through the small DMA ring; if it can't, the frame is drawn plainly
    dma_descriptor_t* ringD = nullptr;
    uint32_t ringN = 0;
    volatile uint32_t* ringNow = nullptr;
    bool useRing = false;
    if (keepPic && !doubleBuffered && pushRingN >= 1 && pushRingN <= RING_MAXF && pushRingMask) {
      Bus_Parallel16& bus = display->*panelGet(BusRob());
      ringD = bus.*panelGet(DescRob());
      ringN = bus.*panelGet(DescNRob());
      ringNow = gdmaNow();
      ringStop();  // a flash still showing ends here
      useRing = ringD && ringN && ringNow && !ringHas(*ringNow) && fb->rowBits[0]->width == PW;
    }
    if (boost && !useRing) ringStop();  // a bolt's slot plan never runs with the flash ring in
    if (keepPic && !useRing) {  // drawn as a plain frame
      boost = false; keepPic = false;
      for (int k = 0; k < R; k++) { own[k] = false; flash[k] = false; }
    }
    if (useRing) {
      // the frame drawn as usual (the panel's buffer is never touched for the flash), then the small ring
      // built with the flash in white, then put in for a moment
      if (was) {
        for (int k = 0; k < R; k++) if (was->map[k] != k) darkSlot(fb->rowBits[k].get());
        ownAddresses(fb);
        was->fb = nullptr;
      }
      for (int y = 0; y < lh; y++)
        for (int x = 0; x < lw; x++) putPixel(x, y, f[y * lw + x], rot);
      if (useRing) useRing = ringBuild(fb, ringD, ringN, pushRingPairs, pushRingN, pushRingMask, ringD, pushFlashOnTop);
      pushUs = micros() - t0;
      xSemaphoreGive(pushIdle);  // the frame is used: the next can be handed over meanwhile
      idleGiven = true;
      if (useRing) ringStart(ringD, ringN, ringNow, pushFlashFrames * RING_FRAME_US);
      else ringMissed++;
    } else if (boost || was) {
      for (int k = 0; k < R; k++) {
        const bool keep = boost ? own[k] && !flash[k] && (!was || was->map[k] == k) : was->map[k] == k;
        if (!keep) darkSlot(fb->rowBits[k].get());
      }
      ownAddresses(fb);
    }
    if (idleGiven) {
      // (done above)
    } else if (boost) {
      for (int y = 0; y < lh; y++)
        for (int x = 0; x < lw; x++) {
          const int py = rot == 0 ? y : rot == 1 ? PH - 1 - x : rot == 2 ? PH - 1 - y : x;  // as putPixel
          if (own[py % R]) putPixel(x, y, f[y * lw + x], rot);
        }
      applyBoost(fb, pushMap);
      if (!was) for (auto& bb : boosted) if (!bb.fb) { was = &bb; break; }
      if (was) { was->fb = fb; memcpy(was->map, pushMap, sizeof(was->map)); }
    } else {
      if (was) was->fb = nullptr;
      for (int y = 0; y < lh; y++)
        for (int x = 0; x < lw; x++) putPixel(x, y, f[y * lw + x], rot);
    }
    if (idleGiven) continue;
    if (doubleBuffered) display->flipDMABuffer();  // waits for the panel: on this core it costs nothing
    pushUs = micros() - t0;
    xSemaphoreGive(pushIdle);
  }
}

// CIE 1931 lightness -> LED duty, 0..1024 (as the panel library does)
const uint16_t* cieLin() {
  static uint16_t lin[256];
  static bool init = false;
  if (!init) {
    for (int i = 0; i < 256; i++) {
      float L = i / 255.f * 100.f, Y = L <= 8.f ? L / 902.3f : powf((L + 16.f) / 116.f, 3.f);
      lin[i] = (uint16_t)(Y * 1024.f + 0.5f);
    }
    init = true;
  }
  return lin;
}

void powerLimit(const fx::RGB* f, int n) {
  const uint16_t* lin = cieLin();
  uint32_t sum = 0;
  for (int i = 0; i < n; i++) sum += lin[f[i].r] + lin[f[i].g] + lin[f[i].b];
  float load = sum / (3.f * 1024.f * n);  // 0..1, 1 = full white
  float bfrac = cfg.on ? cfg.brightness * MAX_BRIGHTNESS / 100.f / 255.f * ambient::scale : 0.f;
  float full = PANEL_WHITE_A * (PW * PH / 8192.f) * bfrac * load;  // amps at the brightness setting, before limiting (scaled by the pixel count)
  float target = 1.f;
  if (psuAmps) {
    float budget = psuAmps * 0.9f - BOARD_A;
    if (full > budget && full > 0.f) target = budget / full;
  }
  // drop at once, recover gently
  powerScale = target < powerScale ? target : powerScale + (target - powerScale) * 0.05f;
  powerEstimate = BOARD_A + full * powerScale;
  applyBrightness(false);
}

// ---------------------------------------------------------------- extra brightness: which rows
// While the effect marks a flash (Effect::boostMask), turn the columns / rows it covers into the panel's
// row pairs and give each up to BOOST_GAIN slots (applyBoost). A pair's row switches are made to be on
// 1/32 of the time, so a boost lasts at most BOOST_MS and then waits twice as long. The average current
// goes up with the gain (the peak doesn't: still one pair at a time), so the gain stays in the budget.
const int BOOST_GAIN = 8;
const uint32_t BOOST_MS = 600;
struct BoostStats { uint32_t asked = 0, shown = 0; uint8_t pairs = 0, gain = 0; } boostStats;  // for /api/diag
// ---------------------------------------------------------------- row test (/api/rowtest)
// Four numbered tests, each: the number on a black panel (1.5 s), then a black panel with one line along
// panel row 40 (pair 8) for 3.5 s. 1: grey 180, drawn normally. 2: full white, drawn normally (the most
// without a boost). 3: grey 180 boosted 8x (the most extra brightness uses). 4: grey 180 boosted 32x
// (the row lit the whole refresh; about 1 A by the power model, within a 3 A supply).
// Returns 0 (no test running), 1 (draw as normal) or 2 (boost with map).
void showMsg(const String& a, const String& b, const String& c, uint32_t ms);  // further down
uint32_t rowTestAt = 0;
int rowTestFrame(fx::RGB* f, uint8_t* map) {
  if (!rowTestAt) return 0;
  const uint32_t t = millis() - rowTestAt;
  const int test = 1 + t / 5000;
  if (test > 4) { rowTestAt = 0; return 0; }
  static int labelled = 0;
  memset(f, 0, sizeof(fx::RGB) * LW * LH);
  if (t % 5000 < 1500) {
    if (labelled != test) { labelled = test; showMsg("TEST", String(test), "", 1500); }
    return 1;
  }
  labelled = 0;
  const int rot = cfg.rotation, line = 40;
  const uint8_t v = test == 2 ? 255 : 180;
  for (int y = 0; y < LH; y++)
    for (int x = 0; x < LW; x++) {
      const int py = rot == 0 ? y : rot == 1 ? PH - 1 - x : rot == 2 ? PH - 1 - y : x;
      if (py == line) f[y * LW + x] = {v, v, v};
    }
  if (test <= 2) return 1;
  for (int k = 0; k < 32; k++) map[k] = test == 4 || (k >= 8 && k < 16) ? 8 : 255;
  return 2;
}

bool boostPlan(fx::Effect* e, const fx::Params& p, const fx::RGB* f, uint8_t* map) {
  static bool on = false;
  static uint32_t since = 0, coolUntil = 0;
  uint8_t* cols = boostCols; uint8_t* rows = boostRows;
  const uint32_t now = millis();
  memset(boostCols, 0, sizeof(boostCols)); memset(boostRows, 0, sizeof(boostRows));
  bool want = cfg.on && (int32_t)(now - coolUntil) >= 0 && LW <= 256 && LH <= 256 && e->boostMask(p, cols, rows);
  if (want && !on) { on = true; since = now; }
  if (on && (!want || now - since > BOOST_MS)) {
    on = false;
    coolUntil = now + max<uint32_t>(2 * (now - since), 300);
  }
  if (!on) return false;
  boostStats.asked++;
  const int R = PH / 2, N = LW * LH, rot = cfg.rotation;
  if (R > 32) return false;
  // the panel row of logical (x, y), as putPixel: turned a quarter, the panel's rows are the columns
  bool mark[32] = {false};
  if (rot & 1) { for (int x = 0; x < LW; x++) if (cols[x]) mark[(rot == 1 ? PH - 1 - x : x) % R] = true; }
  else { for (int y = 0; y < LH; y++) if (rows[y]) mark[(rot == 0 ? y : PH - 1 - y) % R] = true; }
  uint8_t sel[32];
  int n = 0;
  for (int k = 0; k < R; k++) if (mark[k]) sel[n++] = k;
  boostStats.pairs = n; boostStats.gain = 0;
  if (!n || n > R / 2) return false;  // across most of the panel: nothing to gain (also the ring's limit)
  // Keeping the picture (boostKeepsPicture): the effect draws the flash alone (Effect::boostFlash), and
  // its pixels become the flash pairs' rows for the small DMA ring (pushTaskFn), each colour channel on
  // or off (the ring's rows are lit fully).
  const bool keepPic = e->boostKeepsPicture();
  boostKeep = keepPic;
  if (keepPic) {
    static fx::RGB* fl = nullptr;
    static int flN = 0;
    if (flN != N) { heap_caps_free(fl); fl = (fx::RGB*)heap_caps_malloc(sizeof(fx::RGB) * N, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); flN = fl ? N : 0; }
    if (!boostRingMask) {
      boostRingMask = (uint8_t*)heap_caps_malloc(RING_MAXF * PW, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      pushRingMask = (uint8_t*)heap_caps_malloc(RING_MAXF * PW, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (!boostRingMask || !pushRingMask) { heap_caps_free(boostRingMask); heap_caps_free(pushRingMask); boostRingMask = pushRingMask = nullptr; }
    }
    if (!fl || !boostRingMask) return false;
    memset(fl, 0, sizeof(fx::RGB) * N);
    if (!e->boostFlash(p, fl)) return false;
    int idx[32];
    for (int k = 0; k < R; k++) idx[k] = -1;
    int nr = 0;
    for (int y = 0; y < LH; y++)
      for (int x = 0; x < LW; x++) {
        const fx::RGB c = fl[y * LW + x];
        if (!(c.r | c.g | c.b)) continue;
        const int py = rot == 0 ? y : rot == 1 ? PH - 1 - x : rot == 2 ? PH - 1 - y : x;  // as putPixel
        if (idx[py % R] < 0) { if (nr == RING_MAXF) return false; idx[py % R] = nr++; }
      }
    if (!nr) return false;
    // pairs in panel order, then their rows' colour bits (as putPixel: white balance, colour order; the
    // top half of the panel on bits 0-2, the bottom on 3-5)
    nr = 0;
    for (int k = 0; k < R; k++) if (idx[k] >= 0) { idx[k] = nr; boostRingPairs[nr++] = k; }
    memset(boostRingMask, 0, nr * PW);
    const uint8_t* o = PERM[colOrder];
    for (int y = 0; y < LH; y++)
      for (int x = 0; x < LW; x++) {
        const fx::RGB c = fl[y * LW + x];
        if (!(c.r | c.g | c.b)) continue;
        const int px = rot == 0 ? x : rot == 1 ? y : rot == 2 ? PW - 1 - x : PW - 1 - y;
        const int py = rot == 0 ? y : rot == 1 ? PH - 1 - x : rot == 2 ? PH - 1 - y : x;
        const uint8_t v[3] = {gainLut[0][c.r], gainLut[1][c.g], gainLut[2][c.b]};
        uint8_t bits = (v[o[0]] >= 128 ? 1 : 0) | (v[o[1]] >= 128 ? 2 : 0) | (v[o[2]] >= 128 ? 4 : 0);
        if (py >= R) bits <<= 3;
        boostRingMask[idx[py % R] * PW + px] |= bits;
      }
    boostRingN = nr;
    boostFrames = (uint8_t)constrain(e->boostFrames(p), 1, 16);
    boostOnTop = e->boostOnTop(p);
    boostStats.shown++; boostStats.pairs = nr; boostStats.gain = 32 / nr;
    return true;
  }
  // amps each marked pair draws per slot it is lit in (the same model as powerLimit)
  const uint16_t* lin = cieLin();
  const float bfrac = cfg.brightness * MAX_BRIGHTNESS / 100.f / 255.f * ambient::scale * powerScale;
  const float perLoad = PANEL_WHITE_A * (PW * PH / 8192.f) * bfrac / (3.f * 1024.f * N);
  uint32_t load = 0;
  for (int y = 0; y < LH; y++)
    for (int x = 0; x < LW; x++) {
      const int py = rot == 0 ? y : rot == 1 ? PH - 1 - x : rot == 2 ? PH - 1 - y : x;
      if (!mark[py % R]) continue;
      const fx::RGB c = f[y * LW + x];
      load += lin[c.r] + lin[c.g] + lin[c.b];
    }
  const float amps = load * perLoad;
  int gain = min(R / n, BOOST_GAIN);
  if (psuAmps && amps > 0.f) gain = min(gain, (int)((psuAmps * 0.9f - BOARD_A) / amps));
  if (gain < 2) return false;
  uint8_t count[32] = {0};
  for (int k = 0; k < R; k++) map[k] = 255;
  for (int i = 0; i < n; i++) { map[sel[i]] = sel[i]; count[sel[i]] = 1; }
  int j = 0;
  for (int k = 0; k < R; k++) {
    if (map[k] != 255) continue;
    for (int t = 0; t < n; t++, j++) {
      const int s = sel[j % n];
      if (count[s] < gain) { map[k] = s; count[s]++; j++; break; }
    }
  }
  int least = gain;
  for (int i = 0; i < n; i++) least = min<int>(least, count[sel[i]]);
  if (least < 2) return false;
  powerEstimate = BOARD_A + amps * least;
  boostStats.shown++; boostStats.gain = least;
  return true;
}

// ------------------------------------------------------------- web
String hex6(const uint8_t* c) { char b[7]; snprintf(b, sizeof(b), "%02x%02x%02x", c[0], c[1], c[2]); return String(b); }
void argHex(const char* name, uint8_t* c) {
  if (!server.hasArg(name) || server.arg(name).length() != 6) return;
  uint32_t v = strtoul(server.arg(name).c_str(), nullptr, 16);
  c[0] = v >> 16; c[1] = v >> 8; c[2] = v;
}

String stateJson() {
  lastWebUse = millis();  // every page request comes through here: keeps on-demand WiFi awake
  String s = "{";
  s += "\"on\":" + String(cfg.on ? "true" : "false");
  s += ",\"mode\":" + String(cfg.mode);
  s += ",\"webOutput\":" + String(webOutput);
  s += ",\"lightSensor\":" + String((int)ambient::sensor) + ",\"lux\":" + String(ambient::lux, 1);
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
  s += ",\"buttonPins\":[" + String((int)buttonPins[0]) + "," + String((int)buttonPins[1]) + "," + String((int)buttonPins[2]) + "]";
#endif
  s += ",\"brightness\":" + String(cfg.brightness);
  s += ",\"rotation\":" + String(cfg.rotation);
  auto arr = [&](const char* name, const uint8_t* v) {
    s += ",\"" + String(name) + "\":[";
    for (int i = 0; i < NUM_MODES; i++) {
      if (i) s += ",";
      s += String(v[i]);
    }
    s += "]";
  };
  arr("palette", cfg.palette);
  arr("amount", cfg.amount);
  arr("speed", cfg.speed);
  arr("amount2", cfg.amount2);
  arr("amount3", amount3);
  arr("amount4", amount4);
  arr("flag", cfg.flag);
  arr("flag2", cfg.flag2);
  arr("flag3", flag3);
  arr("react", cfg.react);
  arr("fav", favTime);
  s += ",\"sub\":[";
  for (int i = 0; i < NUM_MODES; i++) { if (i) s += ","; s += String(subCyc[i].time); }
  s += "],\"subNow\":" + String(subIdx);
  s += ",\"cycle\":{\"on\":" + String(cycleOn) + ",\"shuffle\":" + String(cycleShuffle) +
       ",\"left\":" + String(cycleOn && favTime[cfg.mode] ? (int)(FAV_SECS[favTime[cfg.mode]] - cycleMs / 1000) : -1) + "}";
  s += ",\"custom\":[";
  for (int i = 0; i < NUM_MODES; i++) {
    char b[32];
    const uint8_t *c = customCol[i], *d = customCol4[i];
    snprintf(b, sizeof(b), "%s\"%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x\"", i ? "," : "", c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], d[0], d[1], d[2]);
    s += b;
  }
  s += "]";
  s += ",\"clock\":{\"on\":" + String(cfg.clockOn) + ",\"h24\":" + String(cfg.clock24) + ",\"pos\":" + String(cfg.clockPos) +
       ",\"size\":" + String(cfg.clockSize) + ",\"bright\":" + String(cfg.clockBright) + ",\"tz\":" + String(cfg.tz) +
       ",\"font\":" + String(cfg.clockFont) + ",\"stack\":" + String(cfg.clockStack) + ",\"blink\":" + String(cfg.clockBlink) +
       ",\"ampm\":" + String(cfg.clockAmPm) + ",\"border\":" + String(cfg.clockBorder) + ",\"date\":" + String(clockDate) +
       ",\"col\":\"" + hex6(cfg.clockCol) + "\",\"edge\":\"" + hex6(cfg.clockEdge) + "\"" +
       ",\"synced\":" + String(time(nullptr) > 1700000000 ? 1 : 0) + "}";
  s += ",\"size\":\"" + String(LW) + "x" + String(LH) + "\"";
  s += ",\"imu\":{\"ok\":" + String(imu::ok ? 1 : 0) + ",\"cal\":" + String(imu::calibrated() ? 1 : 0) +
       ",\"step1\":" + String(imu::cal.step1) + ",\"auto\":" + String(cfg.autoRotate) +
       ",\"offset\":" + String(imu::offset) + ",\"sensed\":" + String(sensedRotation()) +
       ",\"chip\":\"" + imu::CHIP + "\",\"health\":" + String(imu::health()) + ",\"g\":" + String(imu::magnitude(), 2) +
       ",\"raw\":[" + String(imu::lp[0], 2) + "," + String(imu::lp[1], 2) + "," + String(imu::lp[2], 2) + "]" +  // g, the chip's own axes
       ",\"down\":[" + [] { float g[3]; imu::gravityPanel(g, true); return String(g[0], 2) + "," + String(g[1], 2) + "," + String(g[2], 2); }() + "]}";
  s += ",\"panel\":" + String(display ? 1 : 0);
  {
    const fx::GlobeSettings& g = cfg.globe;
    auto a7 = [&](const char* nm, const uint8_t* v) {
      s += String(",\"") + nm + "\":[";
      for (int i = 0; i < fx::GlobeSettings::N; i++) s += String(i ? "," : "") + String(v[i]);
      s += "]";
    };
    s += ",\"globe\":{\"body\":" + String(g.body) + ",\"shown\":" + String(fx::globeShown) + ",\"cyc\":" + String(g.cycleIdx) +
         ",\"stars\":" + String(g.stars ? 1 : 0) + ",\"city\":" + String(g.cityLights ? 1 : 0) + ",\"moon\":" + String(fx::globeSet.moonToday, 3);
    a7("light", g.light); a7("rot", g.rot); a7("a", g.a); a7("b", g.b); a7("flag", g.flag);
    s += "}";
  }
  {
    String m = fx::fxMessage; m.replace("\\", "\\\\"); m.replace("\"", "\\\"");
    s += ",\"msg\":\"" + m + "\"";
  }
  {
    String nm = wName; nm.replace("\\", "\\\\"); nm.replace("\"", "\\\"");
    s += ",\"weather\":{\"name\":\"" + nm + "\",\"set\":" + String(isnan(wLat) ? 0 : 1) + ",\"unit\":" + String(wUnit) +
         ",\"valid\":" + String(fx::weather.valid ? 1 : 0) + ",\"temp\":" + String(fx::weather.temp, 1) + ",\"code\":" + String(fx::weather.code) +
         ",\"age\":" + String(wEverFetched ? (int)((millis() - wFetchedAt) / 60000) : -1) + ",\"online\":" + String(staMode && WiFi.status() == WL_CONNECTED ? 1 : 0) + "}";
  }
  s += ",\"fw\":\"" FW_VERSION "\"";
  s += ",\"hw\":{\"driver\":" + String(hw.driver) + ",\"clkphase\":" + String(hw.clkphase) + ",\"depth\":" + String(hw.depth) +
       ",\"clk\":" + String(hw.clk) + ",\"refresh\":" + String(hw.refresh) + ",\"blank\":" + String(hw.blank) + ",\"panel\":" + String(hw.panel) + ",\"chain\":" + String(hw.chain) + ",\"pw\":" + String(PW) + ",\"ph\":" + String(PH) + ",\"bits\":" + String(display ? panelBits : 0) + ",\"dbl\":" + String(doubleBuffered ? 1 : 0) +
       ",\"hz\":" + String(panelHz()) + ",\"ram0\":" + String(ramBeforePanel) + "}";
  s += ",\"colour\":{\"order\":" + String(colOrder) + ",\"r\":" + String(colGain[0]) + ",\"g\":" + String(colGain[1]) +
       ",\"b\":" + String(colGain[2]) + "}";
  s += ",\"meterMic\":" + String((int)audio::useMeter) + ",\"hasCodec\":" + String((int)audio::hasCodec) + ",\"decibels\":" + String(audio::decibels);
  s += ",\"mic\":{\"on\":" + String(micOn) + ",\"ok\":" + String(audio::ok ? 1 : 0) + ",\"clap\":" + String(clapMode) + "}";
  s += ",\"btn3\":[" + String(btn3Press) + "," + String(btn3Hold) + "]";
  s += ",\"power\":{\"psu\":" + String(psuAmps) + ",\"amps\":" + String(powerEstimate, 1) + ",\"limit\":" + String((int)(powerScale * 100)) + "}";
  s += ",\"perf\":{\"fps\":" + String(perf.fps, 1) + ",\"step\":" + String(perf.step, 1) + ",\"draw\":" + String(perf.draw, 1) +
       ",\"push\":" + String(perf.push, 1) + ",\"wait\":" + String(perfWaitMs, 1) + ",\"ram\":" + String(ESP.getFreeHeap() / 1024) + "}";
  String ss = wifiSsid;
  ss.replace("\\", "\\\\");
  ss.replace("\"", "\\\"");
  s += ",\"wifi\":{\"ssid\":\"" + ss + "\",\"sta\":" + String(staMode ? 1 : 0) + ",\"wod\":" + String(wifiOnDemand) + ",\"otapw\":" + String(otaPw.length() ? 1 : 0) + ",\"ip\":\"" +
       (staMode ? WiFi.localIP().toString() : WiFi.softAPIP().toString()) + "\"}";
  s += "}";
  return s;
}

int argInt(const char* name, int lo, int hi, int fallback) {
  if (!server.hasArg(name)) return fallback;
  int v = server.arg(name).toInt();
  return v < lo ? lo : (v > hi ? hi : v);
}

void handleSet() {
  if (server.hasArg("webOutput")) {
    const int choice = argInt("webOutput", WEB_NORMAL, WEB_PAUSE, webOutput);
    if (choice != webOutput) {
      webOutput = choice;
      prefs.begin(PREFS_NS, false); prefs.putUChar("webOutput", webOutput); prefs.end();
    }
    webOutputRequest.store(webOutput);
  }
  webInteraction();
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
  if (server.hasArg("wifiPin") || server.hasArg("brightPin") || server.hasArg("actionPin")) {
    const char* keys[] = {"wifiPin", "brightPin", "actionPin"};
    int8_t pins[3];
    for (int i = 0; i < 3; ++i) {
      pins[i] = buttonPins[i];
      if (!server.hasArg(keys[i])) continue;
      String value = server.arg(keys[i]);
      int pin = value.toInt();
      if (pin < -1 || pin > 48 || value != String(pin)) { server.send(400, "text/plain", "Invalid GPIO"); return; }
      pins[i] = pin;
    }
    if (!validButtons(pins)) { server.send(400, "text/plain", "Choose distinct available button pins"); return; }
    for (int pin : buttonPins) if (pin >= 0) pinMode(pin, INPUT);
    memcpy(buttonPins, pins, sizeof(pins));
    for (int pin : buttonPins) if (pin >= 0) pinMode(pin, INPUT_PULLUP);
    prefs.begin(PREFS_NS, false); prefs.putBytes("btnPins", pins, sizeof(pins)); prefs.end();
  }
#endif
  if (server.hasArg("lightSensor")) {
    ambient::select((ambient::Sensor)argInt("lightSensor", 0, 2, ambient::sensor));
    prefs.begin(PREFS_NS, false); prefs.putUChar("light", ambient::sensor); prefs.end();
  }
  cfg.on = argInt("on", 0, 1, cfg.on);
  int mode = argInt("mode", 0, NUM_MODES - 1, cfg.mode);
  if (mode != cfg.mode) { cfg.mode = mode; activate(mode); }
  cfg.brightness = argInt("brightness", 0, 100, cfg.brightness);
  // favourites: fav = effect index, favTime = 0 (remove) .. 9; cycle / shuffle = 0 or 1
  if (server.hasArg("fav") && server.hasArg("favTime")) {
    const int m = argInt("fav", 0, NUM_MODES - 1, cfg.mode);
    favTime[m] = argInt("favTime", 0, FAV_CHOICES - 1, favTime[m]);
    saveBlob("favs", favTime, sizeof(favTime));
  }
  if (server.hasArg("sub")) {  // cycle through this effect's choices: sub = time (0 off), subN = choices, subMask = which
    SubCycle& c = subCyc[cfg.mode];
    c.time = argInt("sub", 0, FAV_CHOICES - 1, c.time);
    c.count = argInt("subN", 0, 16, c.count);
    c.mask = argInt("subMask", 0, 65535, c.mask);
    subIdx = -1; subMs = 0;
    saveBlob("subc", subCyc, sizeof(subCyc));
  }
  if (server.hasArg("cycle") || server.hasArg("shuffle")) {
    const uint8_t was = cycleOn;
    cycleOn = argInt("cycle", 0, 1, cycleOn);
    cycleShuffle = argInt("shuffle", 0, 1, cycleShuffle);
    if (cycleOn && !was) cycleMs = 0;
    prefs.begin(PREFS_NS, false); prefs.putUChar("cycle", cycleOn | (cycleShuffle << 1)); prefs.end();
  }
  // palette / amount / speed apply to the current mode
  cfg.speed[cfg.mode] = argInt("speed", 0, 100, cfg.speed[cfg.mode]);
  cfg.palette[cfg.mode] = argInt("palette", 0, NUM_COLOUR_CHOICES - 1, cfg.palette[cfg.mode]);
  if (server.hasArg("msg")) {
    setMessage(server.arg("msg"));
    prefs.begin(PREFS_NS, false); prefs.putString("msg", fx::fxMessage); prefs.end();
  }
  if (server.hasArg("wlat") && server.hasArg("wlon")) {
    wLat = server.arg("wlat").toFloat(); wLon = server.arg("wlon").toFloat();
    wName = server.arg("wname").substring(0, 60);
    fx::weather.valid = false; wWant = true;
    prefs.begin(PREFS_NS, false);
    prefs.putFloat("wlat", wLat); prefs.putFloat("wlon", wLon); prefs.putString("wname", wName);
    prefs.end();
  }
  if (server.hasArg("wunit")) {
    wUnit = argInt("wunit", 0, 1, wUnit);
    wWant = true;
    prefs.begin(PREFS_NS, false); prefs.putUChar("wunit", wUnit); prefs.end();
  }
  if (server.hasArg("wod")) {
    wifiOnDemand = argInt("wod", 0, 1, wifiOnDemand);
    prefs.begin(PREFS_NS, false);
    prefs.putUChar("wod", wifiOnDemand);
    prefs.end();
  }
  // Globe: gbody = body (8 = cycle); per-body settings for gfor: glight, grot, ga, gb, gflag; gcyc, gstars, gcity
  {
    fx::GlobeSettings& g = cfg.globe;
    const int NB = fx::GlobeSettings::N;
    g.body = argInt("gbody", 0, NB, g.body);
    int k = argInt("gfor", 0, NB - 1, g.body < NB ? g.body : 0);
    g.light[k] = argInt("glight", 0, 3, g.light[k]);
    g.rot[k] = argInt("grot", 0, 100, g.rot[k]);
    g.a[k] = argInt("ga", 0, 100, g.a[k]);
    g.b[k] = argInt("gb", 0, 100, g.b[k]);
    g.flag[k] = argInt("gflag", 0, 1, g.flag[k]);
    g.cycleIdx = argInt("gcyc", 0, 4, g.cycleIdx);
    g.stars = argInt("gstars", 0, 1, g.stars);
    g.cityLights = argInt("gcity", 0, 1, g.cityLights);
  }
  if (server.hasArg("customFrom")) customFromReq = argInt("customFrom", 0, fx::Effect::NUM_PALETTES - 1, 0);
  for (int k = 0; k < 4; k++) {  // custom colours for this effect: c0 / c1 / c2 (/ c3) = RRGGBB
    char key[3] = {'c', (char)('0' + k), 0};
    if (server.hasArg(key) && server.arg(key).length() == 6) {
      uint32_t v = strtoul(server.arg(key).c_str(), nullptr, 16);
      uint8_t* c = k < 3 ? customCol[cfg.mode] + k * 3 : customCol4[cfg.mode];
      c[0] = v >> 16; c[1] = v >> 8; c[2] = v;
    }
  }
  cfg.amount[cfg.mode] = argInt("amount", 0, 100, cfg.amount[cfg.mode]);
  cfg.amount2[cfg.mode] = argInt("amount2", 0, 100, cfg.amount2[cfg.mode]);
  amount3[cfg.mode] = argInt("amount3", 0, 100, amount3[cfg.mode]);
  amount4[cfg.mode] = argInt("amount4", 0, 100, amount4[cfg.mode]);
  cfg.flag[cfg.mode] = argInt("flag", 0, 1, cfg.flag[cfg.mode]);
  cfg.flag2[cfg.mode] = argInt("flag2", 0, 1, cfg.flag2[cfg.mode]);
  flag3[cfg.mode] = argInt("flag3", 0, 1, flag3[cfg.mode]);
  cfg.react[cfg.mode] = argInt("react", 0, 1, cfg.react[cfg.mode]);
  if (server.hasArg("restart")) activate(cfg.mode);  // start the effect afresh (the timer)
  if (server.hasArg("corder") || server.hasArg("lvr") || server.hasArg("lvg") || server.hasArg("lvb")) {
    colOrder = argInt("corder", 0, 5, colOrder);
    colGain[0] = argInt("lvr", 0, 100, colGain[0]);  // (not "gr"/"gb": "gb" is also a globe setting)
    colGain[1] = argInt("lvg", 0, 100, colGain[1]);
    colGain[2] = argInt("lvb", 0, 100, colGain[2]);
    buildGainLut();
    prefs.begin(PREFS_NS, false);
    prefs.putUChar("corder", colOrder);
    prefs.putBytes("cgain", colGain, 3);
    prefs.end();
  }
  if (server.hasArg("btn3") || server.hasArg("btn3h")) {
    btn3Press = argInt("btn3", 0, B3_COUNT - 1, btn3Press);
    btn3Hold = argInt("btn3h", 0, B3_COUNT - 1, btn3Hold);
    prefs.begin(PREFS_NS, false); prefs.putUChar("btn3", btn3Press); prefs.putUChar("btn3h", btn3Hold); prefs.end();
  }
  if (server.hasArg("clap")) {
    clapMode = argInt("clap", 0, 2, clapMode);
    prefs.begin(PREFS_NS, false); prefs.putUChar("clap", clapMode); prefs.end();
  }
  if (server.hasArg("meterMic") && audio::hasCodec) {
    bool useMeter = argInt("meterMic", 0, 1, audio::useMeter);
    if (useMeter != audio::useMeter) {
      audio::end();
      if (audio::ok) { server.send(503, "text/plain", "Microphone is busy"); return; }
      audio::useMeter = useMeter;
      prefs.begin(PREFS_NS, false); prefs.putBool("meterMic", useMeter); prefs.end();
      if (micOn) audio::begin(0);
    }
  }
  if (server.hasArg("mic")) {
    micOn = argInt("mic", 0, 1, micOn);
    prefs.begin(PREFS_NS, false);
    prefs.putUChar("mic", micOn);
    prefs.end();
    if (micOn) audio::begin(0); else audio::end();
  }
  if (server.hasArg("psu")) {
    psuAmps = argInt("psu", 0, 20, psuAmps);
    prefs.begin(PREFS_NS, false);
    prefs.putUChar("psu", psuAmps);
    prefs.end();
  }
  cfg.clockOn = argInt("clockOn", 0, 1, cfg.clockOn);
  cfg.clock24 = argInt("clock24", 0, 1, cfg.clock24);
  cfg.clockPos = argInt("clockPos", 0, 8, cfg.clockPos);
  cfg.clockSize = argInt("clockSize", 0, 3, cfg.clockSize);
  cfg.clockFont = argInt("clockFont", 0, 3, cfg.clockFont);
  cfg.clockStack = argInt("clockStack", 0, 2, cfg.clockStack);
  cfg.clockBlink = argInt("clockBlink", 0, 1, cfg.clockBlink);
  cfg.clockAmPm = argInt("clockAmPm", 0, 1, cfg.clockAmPm);
  if (server.hasArg("clockDate")) {
    clockDate = argInt("clockDate", 0, 4, clockDate);
    prefs.begin(PREFS_NS, false); prefs.putUChar("cdate", clockDate); prefs.end();
  }
  cfg.clockBorder = argInt("clockBorder", 0, 1, cfg.clockBorder);
  argHex("clockCol", cfg.clockCol);
  argHex("clockEdge", cfg.clockEdge);
  cfg.clockBright = argInt("clockBright", 5, 100, cfg.clockBright);
  int tz = argInt("tz", 0, NUM_TZ - 1, cfg.tz);
  if (tz != cfg.tz) { cfg.tz = tz; applyTimezone(); }
  // the page sends the phone's clock: used when there is no internet time (access point mode)
  if (server.hasArg("epoch") && (!netTime || time(nullptr) < 1700000000)) {
    struct timeval tv = {(time_t)strtoul(server.arg("epoch").c_str(), nullptr, 10), 0};
    if (tv.tv_sec > 1700000000) { settimeofday(&tv, nullptr); rtc::save(); }
  }
  cfg.autoRotate = argInt("autoRotate", 0, 1, cfg.autoRotate);
  if (server.hasArg("rotation")) cfg.autoRotate = 0;  // a manual choice turns auto-orientation off
  int rot = argInt("rotation", 0, 3, cfg.rotation);
  if (rot != cfg.rotation) { cfg.rotation = rot; applyRotation(); }
  applyBrightness();
  markDirty();
  server.send(200, "application/json", stateJson());
}

// Diagnostics for /api/diag: speed (now and per effect), memory, chip, WiFi, panel and sensors.
// Effects are by index in infos[] (names: MODES in web_ui.h; tools/diag.py prints them).
String diagJson() {
  static const char* const RESETS[] = {"unknown", "power on", "external pin", "software", "crash (panic)", "interrupt watchdog",
                                       "task watchdog", "other watchdog", "deep sleep", "brownout", "SDIO", "USB", "JTAG",
                                       "eFuse", "power glitch", "CPU lockup"};
  const int rr = (int)esp_reset_reason();
  String s;
  s.reserve(6000);
  s = "{\"fw\":\"" FW_VERSION "\",\"built\":\"" __DATE__ " " __TIME__ "\"";
  s += ",\"uptime\":" + String((millis() - bootMs) / 1000);
  s += ",\"reset\":\"" + String(rr >= 0 && rr < (int)(sizeof(RESETS) / sizeof(RESETS[0])) ? RESETS[rr] : "unknown") + "\"";
  s += ",\"chip\":{\"model\":\"" + String(ESP.getChipModel()) + "\",\"rev\":" + String(ESP.getChipRevision()) +
       ",\"cores\":" + String(ESP.getChipCores()) + ",\"mhz\":" + String(ESP.getCpuFreqMHz()) +
       ",\"tempC\":" + String(temperatureRead(), 1) + ",\"flash\":" + String(ESP.getFlashChipSize() / 1024) +
       ",\"sketch\":" + String(ESP.getSketchSize() / 1024) + ",\"sketchFree\":" + String(ESP.getFreeSketchSpace() / 1024) + "}";
  s += ",\"ram\":{\"free\":" + String(ESP.getFreeHeap() / 1024) + ",\"min\":" + String(ESP.getMinFreeHeap() / 1024) +
       ",\"biggest\":" + String(ESP.getMaxAllocHeap() / 1024) + ",\"beforePanel\":" + String(ramBeforePanel) +
       ",\"fxObject\":" + String(activeMode >= 0 ? (int)infos[activeMode]->size : 0) + ",\"fxObjectInternal\":" + String(liveInternal ? 1 : 0) +
       ",\"loopStack\":" + String(uxTaskGetStackHighWaterMark(nullptr)) + "}";
  s += ",\"psram\":{\"size\":" + String(ESP.getPsramSize() / 1024) + ",\"free\":" + String(ESP.getFreePsram() / 1024) +
       ",\"min\":" + String(ESP.getMinFreePsram() / 1024) + ",\"biggest\":" + String(ESP.getMaxAllocPsram() / 1024) + "}";
  s += ",\"perf\":{\"mode\":" + String(cfg.mode) + ",\"target\":" + String(TARGET_FPS) + ",\"fps\":" + String(perf.fps, 1) +
       ",\"step\":" + String(perf.step, 2) + ",\"draw\":" + String(perf.draw, 2) + ",\"push\":" + String(perf.push, 2) +
       ",\"wait\":" + String(perfWaitMs, 2) + ",\"worst\":" + String(perfWorstMs, 1) + "}";
  // extra brightness since boot: frames a flash was marked, frames boosted, the last one's row pairs and gain
  s += ",\"boost\":{\"asked\":" + String(boostStats.asked) + ",\"shown\":" + String(boostStats.shown) +
       ",\"pairs\":" + String(boostStats.pairs) + ",\"gain\":" + String(boostStats.gain) + ",\"ring\":" + String(ringShown) + ",\"ringMissed\":" + String(ringMissed) + ",\"ringUs\":" + String(ringUs) + "}";
  s += ",\"panel\":{\"w\":" + String(PW) + ",\"h\":" + String(PH) + ",\"lw\":" + String(LW) + ",\"lh\":" + String(LH) +
       ",\"rotation\":" + String(cfg.rotation) + ",\"bits\":" + String(panelBits) + ",\"double\":" + String(doubleBuffered ? 1 : 0) +
       ",\"on\":" + String(cfg.on ? 1 : 0) + ",\"brightness\":" + String(cfg.brightness) + ",\"applied\":" + String(appliedBrightness) +
       ",\"amps\":" + String(powerEstimate, 2) + ",\"powerScale\":" + String(powerScale, 2) + ",\"psuAmps\":" + String(psuAmps) + "}";
  s += ",\"wifi\":{\"sta\":" + String(staMode ? 1 : 0) + ",\"active\":" + String(wifiActive ? 1 : 0);
  if (staMode) {
    String id = WiFi.SSID(); id.replace("\\", "\\\\"); id.replace("\"", "\\\"");
    s += ",\"ssid\":\"" + id + "\",\"rssi\":" + String(WiFi.RSSI()) + ",\"channel\":" + String(WiFi.channel()) +
         ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
  }
  s += ",\"drops\":" + String(wifiDrops) + ",\"reason\":" + String(wifiLastReason);
  s += ",\"mac\":\"" + WiFi.macAddress() + "\"}";
  s += ",\"sensors\":{\"imu\":" + String(imu::ok ? 1 : 0) + ",\"rtc\":" + String(rtc::ok ? 1 : 0) +
       ",\"mic\":" + String(micOn ? 1 : 0) + ",\"micOk\":" + String(heard.ok ? 1 : 0) + "}";
  s += ",\"ota\":{\"password\":" + String(otaPw.length() ? 1 : 0) + ",\"lastError\":\"" + otaError + "\"}";
  s += ",\"effects\":[";  // [index, fps, step ms, draw ms, worst ms, windows] for each effect measured since boot
  bool first = true;
  for (int i = 0; i < NUM_MODES; i++) {
    const ModePerf& m = modePerf[i];
    if (!m.windows) continue;
    s += String(first ? "" : ",") + "[" + String(i) + "," + String(m.fps, 1) + "," + String(m.step, 2) + "," + String(m.draw, 2) +
         "," + String(m.worst, 1) + "," + String(m.windows) + "]";
    first = false;
  }
  s += "]}";
  return s;
}

void cors() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
}

void setupWeb() {
  { static const char* hdrs[] = {"Content-Length"}; server.collectHeaders(hdrs, 1); }
  server.on("/", [] {
    if (captiveRedirect()) return;
    webInteraction();
    server.send_P(200, "text/html", INDEX_HTML);
  });
  server.on("/api/interact", HTTP_POST, [] { webInteraction(); server.send(204); });
  server.on("/modes.js", sendModesJs);  // the effects' settings cards and tab rows, for the page
  // for the flasher's "update over WiFi": which version is running, is a password needed
  server.on("/api/version", [] {
    cors();
    server.send(200, "application/json", String("{\"fw\":\"") + FW_VERSION + "\",\"pw\":" + (otaPw.length() ? "1" : "0") + "}");
  });
  // WiFi scan for the Setup page: ?start=1 begins one (in the background), then poll until done
  server.on("/api/scan", [] {
    int n = WiFi.scanComplete();
    if (server.hasArg("start") || n == WIFI_SCAN_FAILED) {
      if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);  // scanning needs the station side; the AP keeps running
      WiFi.scanDelete();
      WiFi.scanNetworks(true);
      server.send(200, "application/json", "{\"running\":1}");
      return;
    }
    if (n == WIFI_SCAN_RUNNING) { server.send(200, "application/json", "{\"running\":1}"); return; }
    String s = "{\"running\":0,\"nets\":[";
    bool first = true;
    for (int i = 0; i < n; i++) {
      String id = WiFi.SSID(i);
      if (!id.length()) continue;
      bool dup = false;  // the same network seen on several access points: keep the strongest
      for (int j = 0; j < n && !dup; j++) if (j != i && WiFi.SSID(j) == id && (WiFi.RSSI(j) > WiFi.RSSI(i) || (WiFi.RSSI(j) == WiFi.RSSI(i) && j < i))) dup = true;
      if (dup) continue;
      id.replace("\\", "\\\\"); id.replace("\"", "\\\"");
      s += String(first ? "" : ",") + "{\"ssid\":\"" + id + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
           ",\"lock\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? 1 : 0) + "}";
      first = false;
    }
    s += "]}";
    server.send(200, "application/json", s);
  });
  server.on("/api/otapw", HTTP_POST, [] {  // set or clear the update password (needs the old one)
    if (otaPw.length() && server.arg("old") != otaPw) { server.send(403, "text/plain", "The current password is wrong."); return; }
    otaPw = server.arg("pw").substring(0, 40);
    prefs.begin(PREFS_NS, false); prefs.putString("otapw", otaPw); prefs.end();
    server.send(200, "text/plain", otaPw.length() ? "Password set." : "Password removed.");
  });
  server.on("/update", HTTP_OPTIONS, [] { cors(); server.send(204); });
  server.on("/update", HTTP_POST,
    [] {  // after the upload
      cors();
      otaActive = false;
      if (otaOk && !Update.hasError()) {
        server.send(200, "text/plain", "Update done. Restarting...");
        delay(600);
        ESP.restart();
      } else {
        server.send(otaError == "wrong password" ? 403 : 500, "text/plain", "Update failed: " + (otaError.length() ? otaError : String(Update.errorString())));
      }
    },
    [] {  // the upload itself, in chunks
      HTTPUpload& up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        otaOk = false; otaError = ""; otaDone = 0;
        otaTotal = server.header("Content-Length").toInt();
        if (otaPw.length() && server.arg("key") != otaPw) { otaError = "wrong password"; return; }
        Serial.printf("Update: %s\n", up.filename.c_str());
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) { otaError = Update.errorString(); return; }
        otaOk = true; otaActive = true;
      } else if (up.status == UPLOAD_FILE_WRITE) {
        if (otaOk && Update.write(up.buf, up.currentSize) != up.currentSize) { otaOk = false; otaError = Update.errorString(); Update.abort(); }
        otaDone += up.currentSize;
      } else if (up.status == UPLOAD_FILE_END) {
        if (otaOk && !Update.end(true)) { otaOk = false; otaError = Update.errorString(); }
        Serial.printf("Update: %u bytes, %s\n", (unsigned)up.totalSize, otaOk ? "verified" : otaError.c_str());
      } else if (up.status == UPLOAD_FILE_ABORTED) {
        if (otaOk) Update.abort();
        otaOk = false; otaActive = false; otaError = "upload interrupted";
      }
    });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/rowtest", [] {  // the numbered row test (rowTestFrame), about 20 s
    rowTestAt = millis() | 1;
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/diag", [] { cors(); server.send(200, "application/json", diagJson()); });
  // Memory speed and the current effect's phase timings (fxProf, since the last call). Blocks for ~0.5 s.
  server.on("/api/bench", [] {
    cors();
    String s = "{\"prof\":[";
    for (int i = 0; i < 12; i++) { s += String(i ? "," : "") + String(fx::fxProf[i]); fx::fxProf[i] = 0; }
    s += "],\"perfFrames\":" + String(perf.fps, 1);
    // float read-modify-write passes: MB/s for internal RAM, PSRAM that fits the cache, PSRAM that doesn't,
    // and random 4-byte accesses across 256 KB of PSRAM
    auto run = [](float* a, int n, int passes) {
      uint32_t t = micros();
      for (int p = 0; p < passes; p++) for (int i = 0; i < n; i++) a[i] = a[i] * 0.999f + 1.f;
      uint32_t us = micros() - t;
      return us ? (float)n * 4 * passes * 2 / us : 0.f;  // bytes read + written per microsecond = MB/s
    };
    const int SMALL = 4096, BIG = 65536;  // 16 KB, 256 KB of floats
    float* in = (float*)heap_caps_calloc(SMALL, 4, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    float* ps = (float*)heap_caps_calloc(BIG, 4, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (in && ps) {
      s += ",\"internalMBs\":" + String(run(in, SMALL, 40), 0);
      s += ",\"psramCachedMBs\":" + String(run(ps, SMALL, 40), 0);
      s += ",\"psramStreamMBs\":" + String(run(ps, BIG, 4), 0);
      uint32_t x = 12345, t = micros(); float acc = 0;
      for (int i = 0; i < 200000; i++) { x = x * 1664525u + 1013904223u; acc += ps[(x >> 8) & (BIG - 1)]; }
      uint32_t us = micros() - t;
      s += ",\"psramRandomNs\":" + String(us * 1000.f / 200000, 0);
      t = micros();
      for (int i = 0; i < 200000; i++) { x = x * 1664525u + 1013904223u; acc += in[(x >> 8) & (SMALL - 1)]; }
      us = micros() - t;
      s += ",\"internalRandomNs\":" + String(us * 1000.f / 200000, 0) + ",\"x\":" + String(acc > 1e30f ? 1 : 0);
    }
    free(in); free(ps);
    {  // pure arithmetic, nothing from memory: ns per iteration (240 MHz: ~4 ns per cycle)
      volatile float seed = 1.0001f;
      float a = seed, b = 0.5f, c = 0.25f;
      uint32_t t = micros();
      for (int i = 0; i < 1000000; i++) { a = a * 0.9999f + b; b = b * 1.0001f - c; }
      uint32_t us = micros() - t;
      s += ",\"fmaNs\":" + String(us / 1000.f, 2);
      t = micros();
      for (int i = 0; i < 200000; i++) { a += 1.f / (b + i); b += sqrtf(a + i); }
      us = micros() - t;
      s += ",\"divSqrtNs\":" + String(us * 1000.f / 200000, 1);
      volatile int vi = 3; int ia = vi, ib = 7;
      t = micros();
      for (int i = 0; i < 1000000; i++) { ia = ia * 1103515245 + ib; ib ^= ia >> 7; }
      us = micros() - t;
      s += ",\"intNs\":" + String(us / 1000.f, 2) + ",\"y\":" + String((a + b + ia) > 1e30f ? 1 : 0);
      s += ",\"cpuMHz\":" + String(getCpuFrequencyMhz());
    }
    s += "}";
    server.send(200, "application/json", s);
  });
  server.on("/api/frame", [] {  // the latest frame for the live view (see previewBuf); 204 until there is one
    cors();
    previewUntil = millis() + 3000;
    if (!previewReady || !cfg.on) { server.send(204); return; }
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "application/octet-stream", (const char*)previewBuf, 4 + 2 * previewBuf[0] * previewBuf[1]);
  });
  server.on("/api/set", handleSet);
  server.on("/api/imu", [] {  // ?cal=1 (upright landscape), ?cal=2 (flat, screen up), ?cal=0 (forget)
    int step = argInt("cal", -1, 2, -1);
    bool good = true;
    if (step == 1) good = imu::calStep1();
    else if (step == 2) { good = imu::calStep2(); if (good) saveBlob("imucal", &imu::cal, sizeof(imu::Cal)); }
    else if (step == 0) { imu::cal = imu::Cal(); saveBlob("imucal", &imu::cal, sizeof(imu::Cal)); }
    if (server.hasArg("offset")) {
      imu::offset = argInt("offset", 0, 3, imu::offset);
      prefs.begin(PREFS_NS, false);
      prefs.putUChar("ioff", imu::offset);
      prefs.end();
    }
    if (!good) { server.send(400, "text/plain", "calibration failed: keep the panel still and follow the two poses"); return; }
    server.send(200, "application/json", stateJson());
  });
  server.on("/api/hw", [] {  // panel driver chip / clock phase, then reboot
    hw.driver = argInt("driver", 0, NUM_DRIVERS - 1, hw.driver);
    hw.clkphase = argInt("clkphase", 0, 1, hw.clkphase);
    hw.depth = argInt("depth", 0, 2, hw.depth);
    hw.clk = argInt("clk", 0, 1, hw.clk);
    hw.refresh = argInt("refresh", 0, 4, hw.refresh);
    hw.panel = argInt("panel", 0, NUM_PANEL_SIZES - 1, hw.panel);
    hw.chain = argInt("chain", 1, maxChain(hw.panel), hw.chain);
    hw.blank = argInt("blank", 0, 8, hw.blank);
    saveBlob("hw", &hw, sizeof(hw));
    saveSettings();
    server.send(200, "text/plain", "rebooting");
    delay(300);
    ESP.restart();
  });
  server.on("/api/wifi", HTTP_POST, [] {  // save network, then reboot
    wifiSsid = server.arg("ssid");
    wifiPass = server.arg("pass");
    prefs.begin(PREFS_NS, false);
    prefs.putString("ssid", wifiSsid);
    prefs.putString("pass", wifiPass);
    prefs.end();
    saveSettings();
    server.send(200, "text/plain", "rebooting");
    delay(300);
    ESP.restart();
  });
  // anything else (including the phones' and laptops' online checks on the panel's own network): to the page
  server.onNotFound([] {
    if (captiveRedirect()) return;
    server.sendHeader("Location", "/");
    server.send(302);
  });
  server.begin();
}

// The home network: kept trying for as long as WiFi is on. If it can't be reached at power-up the panel
// opens its own network meanwhile, and goes over to the home one as soon as that answers; a dropped
// connection is retried too. Why it last dropped (the WiFi reason code) and how often show in /api/diag.
String homeSsid() { return wifiSsid.length() ? wifiSsid : String(WIFI_SSID); }
String homePass() { return wifiSsid.length() ? wifiPass : String(WIFI_PASS); }
void staOnline() {
  WiFi.setSleep(false);
  if (!netTime) { configTzTime(TZ_POSIX[cfg.tz % NUM_TZ], "pool.ntp.org", "time.google.com"); netTime = true; }  // internet time
  staMode = true;
  staLostAt = 0;
  Serial.printf("WiFi connected: http://%s  (http://%s.local)\n", WiFi.localIP().toString().c_str(), HOSTNAME);
}
void wifiTick() {
  if (!wifiActive || !homeSsid().length()) return;
  const uint32_t now = millis();
  const bool up = WiFi.status() == WL_CONNECTED;
  if (!staMode) {  // on the panel's own network, still looking for the home one
    if (up) {
      if (dnsOn) { dnsServer.stop(); dnsOn = false; }
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      staOnline();
      MDNS.end();
      if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
      showIcon();
    } else if ((int32_t)(now - staRetryAt) >= 0 && WiFi.scanComplete() != WIFI_SCAN_RUNNING) {
      WiFi.begin(homeSsid().c_str(), homePass().c_str());
      staRetryAt = now + 45000;
    }
    return;
  }
  if (up) { staLostAt = 0; return; }
  if (!staLostAt) { staLostAt = now; return; }
  if (now - staLostAt > 20000) {  // still down: start the connection again
    Serial.println("WiFi lost, reconnecting");
    WiFi.disconnect();
    WiFi.begin(homeSsid().c_str(), homePass().c_str());
    staLostAt = now;
  }
}

void setupWifi() {
  WiFi.setHostname(HOSTNAME);
  static bool hooked = false;
  if (!hooked) {
    hooked = true;
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
      wifiDrops++;
      wifiLastReason = info.wifi_sta_disconnected.reason;
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }
  bool ok = false;
  String ssid = homeSsid();
  String pass = homePass();
  if (ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(200);
    ok = WiFi.status() == WL_CONNECTED;
  }
  if (ok) staOnline();
  else {
    // its own network meanwhile; the station side stays on to keep trying the home one (wifiTick)
    WiFi.mode(ssid.length() ? WIFI_AP_STA : WIFI_AP);
    staRetryAt = millis() + 30000;
    WiFi.softAP(AP_SSID, AP_PASS);
    dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
    dnsOn = dnsServer.start(53, "*", WiFi.softAPIP());  // every name -> the panel (captive portal)
    Serial.printf("Access point '%s' started: http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
  }
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
}

// ---- weather fetch
static float jsonNum(const String& b, const char* key, int from, bool& ok) {
  int i = b.indexOf(key, from);
  if (i < 0) { ok = false; return 0; }
  i += strlen(key);
  ok = true;
  return atof(b.c_str() + i);
}
static bool parseWeather(const String& b) {
  int c = b.indexOf("\"current\":{");
  if (c < 0) return false;
  bool a, bb, cc, d, e, f;
  float t = jsonNum(b, "\"temperature_2m\":", c, a);
  float code = jsonNum(b, "\"weather_code\":", c, bb);
  float day = jsonNum(b, "\"is_day\":", c, cc);
  float cloud = jsonNum(b, "\"cloud_cover\":", c, d);
  float wind = jsonNum(b, "\"wind_speed_10m\":", c, e);
  float pr = jsonNum(b, "\"precipitation\":", c, f);
  if (!a || !bb) return false;
  fx::weather.temp = t; fx::weather.code = (int)code; fx::weather.day = !cc || day > 0.5f;
  fx::weather.cloud = d ? cloud : 50; fx::weather.wind = e ? wind : 0; fx::weather.precip = f ? pr : 0;
  fx::weather.fahrenheit = wUnit; fx::weather.valid = true;
  return true;
}
static bool fetchFrom(const String& url, bool secure) {
  HTTPClient http;
  http.setTimeout(8000);
  WiFiClientSecure tls;
  bool begun;
  if (secure) { tls.setInsecure(); begun = http.begin(tls, url); } else begun = http.begin(url);
  if (!begun) return false;
  int code = http.GET();
  bool ok = code == 200 && parseWeather(http.getString());
  if (code != 200) Serial.printf("Weather: HTTP %d\n", code);
  http.end();
  return ok;
}
void weatherTask(void*) {
  String q = "api.open-meteo.com/v1/forecast?latitude=" + String(wLat, 4) + "&longitude=" + String(wLon, 4) +
             "&current=temperature_2m,weather_code,is_day,cloud_cover,wind_speed_10m,precipitation&wind_speed_unit=kmh" +
             (wUnit ? "&temperature_unit=fahrenheit" : "");
  bool ok = fetchFrom("http://" + q, false) || fetchFrom("https://" + q, true);
  Serial.printf("Weather for %s: %s\n", wName.c_str(), ok ? "updated" : "failed");
  // next try: 15 minutes after a success, 1 minute after a failure
  wFetchedAt = ok ? millis() : millis() - 14UL * 60 * 1000;
  wEverFetched = true;
  wBusy = false;
  vTaskDelete(nullptr);
}
void weatherTick() {
  if (cfg.mode != WEATHER_MODE || !staMode || WiFi.status() != WL_CONNECTED || isnan(wLat) || wBusy) return;
  if (wEverFetched && !wWant && millis() - wFetchedAt < 15UL * 60 * 1000) return;
  wWant = false;
  wBusy = true;
  xTaskCreate(weatherTask, "weather", 10240, nullptr, 1, nullptr);
}

void showIcon() { iconUntil = millis() + 3000; }

// ---- Text on the panel: how to reach the control page (NET_INFO_MS, the WiFi button), or a short
// message from a button (MSG_MS: what it just did)
const uint32_t NET_INFO_MS = 15000, MSG_MS = 1500;
uint32_t netInfoAt = 0, netInfoUntil = 0;
String msgLines[3];
int msgN = 0;  // 0: the network info, else the message's lines
void showNetInfo() { msgN = 0; netInfoAt = millis(); netInfoUntil = netInfoAt + NET_INFO_MS; }
void hideNetInfo() { netInfoUntil = 0; }
bool netInfoShowing() { return msgN == 0 && (int32_t)(netInfoUntil - millis()) > 0; }
void showMsg(const String& a, const String& b = "", const String& c = "", uint32_t ms = MSG_MS) {
  msgLines[0] = a; msgLines[1] = b; msgLines[2] = c;
  msgN = c.length() ? 3 : (b.length() ? 2 : 1);
  netInfoAt = millis(); netInfoUntil = netInfoAt + ms;
}
// one 5 x 7 character (6 px apart), clipped to the frame
static void netChar(fx::RGB* f, int w, int h, int x, int y, char ch, fx::RGB c) {
  if (x <= -6 || x >= w) return;
  const unsigned char* g = font + (uint8_t)ch * 5;
  for (int col = 0; col < 5; col++) {
    const uint8_t bits = pgm_read_byte(g + col);
    const int xx = x + col;
    if (xx < 0 || xx >= w) continue;
    for (int row = 0; row < 7; row++)
      if (bits >> row & 1) { const int yy = y + row; if (yy >= 0 && yy < h) f[yy * w + xx] = c; }
  }
}
// a line of text: centred if it fits, else scrolling across (from the right, round and round)
static void netLine(fx::RGB* f, int w, int h, int y, const String& t, fx::RGB c, uint32_t ms) {
  const int tw = (int)t.length() * 6 - 1;
  int x0;
  if (tw <= w - 2) x0 = (w - tw) / 2;
  else {
    const int span = tw + 18;                   // text, then a gap before it comes round again
    const int hold = 1200;                      // still for a moment at the start, so it can be read
    const int px = ms < (uint32_t)hold ? 0 : (int)((ms - hold) / 45) % span;  // about 22 px a second
    x0 = 1 - px;
    for (int k = 0; k < (int)t.length(); k++) netChar(f, w, h, x0 + span + k * 6, y, t[k], c);
  }
  for (int k = 0; k < (int)t.length(); k++) netChar(f, w, h, x0 + k * 6, y, t[k], c);
}
void drawNetInfo(fx::RGB* f, int w, int h) {
  const uint32_t now = millis(), ms = now - netInfoAt, left = netInfoUntil - now;
  String L[3];
  int n = 0;
  if (msgN) { n = msgN; for (int i = 0; i < n; i++) L[i] = msgLines[i]; }
  else if (!wifiActive) { L[n++] = "WiFi"; L[n++] = "off"; }
  else if (staMode) { L[n++] = WiFi.SSID(); L[n++] = WiFi.localIP().toString(); L[n++] = String(HOSTNAME) + ".local"; }
  else { L[n++] = String("WiFi ") + AP_SSID; L[n++] = String("Pass ") + AP_PASS; L[n++] = WiFi.softAPIP().toString(); }
  // darken the picture behind (fading in and out), then the lines in the middle
  const float k = fminf(1.f, fminf(ms / 250.f, left / 400.f));
  const int keep = (int)(256 * (1.f - (msgN ? 0.6f : 0.85f) * k));
  for (int i = 0; i < w * h; i++) { f[i].r = f[i].r * keep >> 8; f[i].g = f[i].g * keep >> 8; f[i].b = f[i].b * keep >> 8; }
  const uint8_t v = (uint8_t)(255 * k), lab = (uint8_t)(150 * k);
  const fx::RGB white = {v, v, v}, blue = {(uint8_t)(lab / 2), lab, v};
  const int lh = 10, y0 = (h - n * lh + 3) / 2;
  for (int i = 0; i < n; i++) netLine(f, w, h, y0 + i * lh, L[i], i == 0 && n > 1 ? blue : white, ms);
}

void wifiStart() {
  if (wifiActive) return;
  setupWifi();
  if (!webStarted) { setupWeb(); webStarted = true; }
  wifiActive = true;
  lastWebUse = millis();
  showIcon();
}

void wifiStop() {
  if (!wifiActive) return;
  webOutputRequest.store(WEB_NORMAL);
  MDNS.end();
  if (dnsOn) { dnsServer.stop(); dnsOn = false; }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  wifiActive = false;
  staMode = false;
  Serial.println("WiFi off");
  showIcon();
}

// small WiFi symbol in the top-left corner: white = on, red with a slash = off
void drawWifiIcon(fx::RGB* f, int w, int h) {
  static const char* ICON[6] = {"..#####..", ".#.....#.", "#..###..#", "..#...#..", "....#....", "........."};
  const bool on = wifiActive;
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 11; x++) {
      if (x >= w || y >= h) continue;
      fx::RGB c = {0, 0, 0};  // dark backing so it reads on any effect
      int ix = x - 1, iy = y - 1;
      if (ix >= 0 && ix < 9 && iy >= 0 && iy < 6 && ICON[iy][ix] == '#') c = on ? fx::RGB{255, 255, 255} : fx::RGB{255, 60, 40};
      if (!on && x - 1 == 8 - (y - 1) * 9 / 6 && iy >= 0 && iy < 6) c = {255, 60, 40};  // slash
      f[y * w + x] = c;
    }
}

// ------------------------------------------------------------- main
// Panel DMA memory: width x (rows / 2) x colour bits x 2 bytes, per buffer
static size_t panelBytes(int bits) { return (size_t)PW * (PH / 2) * bits * 2; }

// Refresh rate for the page. The library works it out for the clock it was asked for, but the S3 makes
// "20 MHz" as 160 MHz / 7 (about 22.9 MHz), so the panel really refreshes 8/7 as fast; 10 MHz is exact.
int panelHz() {
  if (!display) return 0;
  int hz = display->calculated_refresh_rate;
#if CONFIG_IDF_TARGET_ESP32S3
  if (!hw.clk) hz = hz * 8 / 7;
  const int output = activeWebOutput.load();
  if (output == WEB_PAUSE) return 0;
  if (output == WEB_SLOW) hz = hz * normalClockDiv / max(WEB_CLOCK_DIV, normalClockDiv);
#endif
  return hz;
}

// Faster refresh = less flicker on cameras; the library gets there by shortening the faintest colour
// levels, so the very darkest shades are a little coarser. The two Maximums ask for more than the panel can
// reach, so every colour level is sent once a pass.
static const uint16_t MIN_HZ[5] = {60, 120, 240, 5000, 5000};
// The display clock's divider of PLL160M: normal, and while the web page is in use (Web output: Slow)
int clockDiv(bool webSlow) {
  const int normal = hw.clk ? 16 : 7;  // 10 MHz, or "20 MHz" (160 / 7, about 22.9)
  return webSlow ? max(WEB_CLOCK_DIV, normal) : normal;
}
// The most refresh the panel can reach with this many colour bits (every level sent once a pass: the
// library's own sums at the real clock). The web-use slow clock divides it by up to 32 / 7, and at 11 bits
// that left 32 Hz, a visible strobe, so startPanel picks fewer bits when Slow is on.
int maxPanelHz(int bits, bool webSlow) {
  const double nsPerFrame = (double)bits * PW * (PH / 2) * clockDiv(webSlow) * 1e9 / 160e6;
  return (int)(1e9 / nsPerFrame);
}

bool tryPanel(int bits, bool dbl) {
  HUB75_I2S_CFG::i2s_pins pins = {R1, G1, B1, R2, G2, B2, PA, PB, PC, PD, PE, LAT, OE, CLK};
  HUB75_I2S_CFG mx(panelX, panelY, panelChain, pins);
  mx.double_buff = dbl;                   // double: draw into the back buffer and flip (no tearing)
  mx.clkphase = hw.clkphase;              // set from the web page; true if the image is shifted by one pixel
  mx.driver = DRIVERS[hw.driver];         // panel shift-register chip, set from the web page
  mx.i2sspeed = hw.clk ? HUB75_I2S_CFG::HZ_10M : HUB75_I2S_CFG::HZ_20M;
  // the Refresh setting's minimum, kept at the slow clock too while the web page slows it (the library
  // works at the normal clock, so it is asked for that much more)
  const bool slow = WEB_CLOCK_SLOWS && webOutput == WEB_SLOW;
  const uint32_t want = (uint32_t)MIN_HZ[hw.refresh % 5] * clockDiv(slow) / clockDiv(false);
  mx.min_refresh_rate = (uint16_t)min<uint32_t>(want, 5000);
  if (hw.blank) mx.latch_blanking = hw.blank;  // dark clocks around each latch (the rest of the row is lit)
  mx.setPixelColorDepthBits(bits);        // 12 bits keeps dark gradients smooth after gamma correction
  Serial.printf("Starting panel: %dx%d x%d, %d-bit, %s buffer, %d MHz, driver %d, clkphase %d, latch blanking %d\n", panelX, panelY,
                panelChain, bits, dbl ? "double" : "single", hw.clk ? 10 : 20, hw.driver, hw.clkphase, mx.latch_blanking);
  display = new MatrixPanel_I2S_DMA(mx);
  if (display->begin()) {
    normalClockDiv = LCD_CAM.lcd_clock.lcd_clkm_div_num;
    doubleBuffered = dbl;
    panelBits = bits;
    Serial.printf("Panel started: %d Hz refresh, lsb/msb transition bit %d, %u KB internal RAM left\n",
                  panelHz(), display->get_lsbMsbTransitionBit(), ESP.getFreeHeap() / 1024);
    return true;
  }
  Serial.println("Panel start failed with these settings");
  delete display;
  display = nullptr;
  return false;
}

void startPanel() {
  // RAM left over for WiFi and the web server once the panel has its buffers. Each try is checked
  // against the free RAM first: a start that fails part way doesn't give all its memory back, and a
  // panel that does start but leaves too little stops the web page answering.
  const size_t keepFree = 48 * 1024;
  ramBeforePanel = ESP.getFreeHeap() / 1024;
  Serial.printf("Internal RAM free before panel: %u KB\n", ramBeforePanel);
  // buffers + DMA descriptors and the library's own (measured: ~28 KB over the buffers at 128 x 64)
  // colour bits whose refresh stays at the Refresh setting's minimum even at the web-use slow clock
  // (Maximum: no limit; checked off again if no depth gets there)
  const bool slow = WEB_CLOCK_SLOWS && webOutput == WEB_SLOW;
  bool hzCheck = hw.refresh < 3;
  auto fits = [&](int bits, bool dbl) {
    if (hzCheck && maxPanelHz(bits, slow) < MIN_HZ[hw.refresh % 5]) return false;
    const size_t need = (dbl ? 2 : 1) * panelBytes(bits) + panelBytes(1) * 4 + keepFree;
    const bool ok = ESP.getFreeHeap() > need;
    if (!ok) Serial.printf("%d-bit %s buffer needs %u KB, %u KB free\n", bits, dbl ? "double" : "single", need / 1024, ESP.getFreeHeap() / 1024);
    return ok;
  };
  bool ok = false;
  if (hw.refresh == 3) {  // Maximum refresh: 8-bit colour (fewer bits to send each pass), two buffers if they fit
    if (fits(8, true)) ok = tryPanel(8, true);
    if (!ok && fits(8, false)) ok = tryPanel(8, false);
  }
  if (!ok && hw.depth == 0)  // Auto: double buffered, as many colour bits as fit
    for (int bits = 12; bits >= 8 && !ok; bits--) if (fits(bits, true)) ok = tryPanel(bits, true);
  if (!ok && hw.depth == 1 && fits(8, true)) ok = tryPanel(8, true);
  // one buffer (12-bit asked for, or a big chain where two don't fit): as many bits as fit
  for (int bits = 12; bits >= 5 && !ok; bits--) if (fits(bits, false)) ok = tryPanel(bits, false);
  if (!ok && hzCheck) {  // nothing reaches that refresh: the most bits that fit after all
    hzCheck = false;
    for (int bits = 12; bits >= 5 && !ok; bits--) if (fits(bits, false)) ok = tryPanel(bits, false);
  }
  if (!ok) {
    Serial.println("HUB75 init failed (out of memory or bad pins). WiFi and the web page still run.");
    return;
  }
  applyBrightness();
  display->clearScreen();
  if (doubleBuffered) { display->flipDMABuffer(); display->clearScreen(); }
}

void setup() {
  bootMs = millis();
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never stall the animation when USB is plugged in but nothing reads the port
  delay(200);
  Serial.printf("\nAmbi %s booting. Heap %u KB free, PSRAM %u KB\n", FW_VERSION, ESP.getFreeHeap() / 1024, ESP.getPsramSize() / 1024);

  fx::fxNowUs = [] { return (uint32_t)micros(); };  // effects can time their phases (fxProf, /api/bench)
  fx::fxFastCallocFn = fxFastCalloc;                // effects' busiest buffers: internal RAM while there is room
  registerEffects();
  Serial.printf("%d effects\n", numReg);
  loadSettings();
  initBrowse();
  setPanelSize();
  applyTimezone();

  readFlashConfig();

  imu::begin();            // also starts the I2C bus
  if (micOn) audio::begin(0);  // the microphones (on the I2C bus too), analysed on core 0
  rtc::begin();
  rtc::load();             // the time, even without WiFi
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
  for (int pin : buttonPins) if (pin >= 0) pinMode(pin, INPUT_PULLUP);
#else
  pinMode(BTN_A, INPUT);   // external 10k pull-downs on the board
  pinMode(BTN_B, INPUT);
#endif

  // Network first, so the web page (and the Setup section) is reachable even if the panel won't start
  if (!wifiOnDemand) wifiStart();
  else Serial.println("WiFi is off until the WiFi button is held for 3 s");

  startPanel();

  frames[0] = (fx::RGB*)malloc(sizeof(fx::RGB) * PW * PH);
  frames[1] = (fx::RGB*)malloc(sizeof(fx::RGB) * PW * PH);
  frame = frames[0];
  if (display) {
    pushGo = xSemaphoreCreateBinary();
    pushIdle = xSemaphoreCreateBinary();
    xSemaphoreGive(pushIdle);
    xTaskCreatePinnedToCore(pushTaskFn, "panel", 4096, nullptr, 2, &pushTask, 1 - xPortGetCoreID());
    startFxWorker();
  }
  applyRotation();
}

// ------------------------------------------------------------- buttons
struct Button {
  uint32_t holdMs;
  bool down = false, longFired = false, raw = false;
  uint32_t changedAt = 0, downAt = 0;
  // r = pressed now; returns 1 = short press (on release), 2 = long press (fires once while held)
  int poll(uint32_t now, bool r) {
    if (r != raw) { raw = r; changedAt = now; }
    if (now - changedAt < 30) return 0;  // debounce
    if (raw && !down) { down = true; longFired = false; downAt = now; }
    else if (!raw && down) { down = false; if (!longFired) return 1; }
    else if (down && !longFired && now - downAt > holdMs) { longFired = true; return 2; }
    return 0;
  }
};
Button btnWifi{3000}, btnBright{800}, btn3{800};

// Which single button is held: WiFi (IO45 high), brightness (IO46 high), or the third (neither, but
// IO45 driven high reaches IO46). Two at once look like other buttons, so the last reading stands.
void readButtons(bool& w, bool& b, bool& t) {
#ifdef ARDUINO_ADAFRUIT_MATRIXPORTAL_ESP32S3
  w = buttonPins[0] >= 0 && digitalRead(buttonPins[0]) == LOW;
  b = buttonPins[1] >= 0 && digitalRead(buttonPins[1]) == LOW;
  t = buttonPins[2] >= 0 && digitalRead(buttonPins[2]) == LOW;
#else
  static bool lw = false, lb = false, lt = false;
  const bool a = digitalRead(BTN_A) == BTN_ACTIVE, c = digitalRead(BTN_B) == BTN_ACTIVE;
  if (a && c) { w = lw; b = lb; t = lt; return; }
  bool third = false;
  if (!a && !c) {
    pinMode(BTN_A, OUTPUT);
    digitalWrite(BTN_A, HIGH);  // only ever high: every button connects to 3V3, so nothing can short
    delayMicroseconds(5);
    third = digitalRead(BTN_B) == BTN_ACTIVE;
    pinMode(BTN_A, INPUT);
  }
  lw = w = a; lb = b = c; lt = t = third;
#endif
}

// next (dir 1) or previous (dir -1) effect in the grouped order of BROWSE
// (only: 1 favourites, 0 all of them, -1 only the favourites while they are cycling)
bool cycling() {
  if (!cycleOn) return false;
  for (int m = 0; m < NUM_MODES; m++) if (favTime[m]) return true;
  return false;
}
bool canShow(int m) { return !needsInternet(m) || staMode; }  // skip what needs the internet while off your WiFi
bool anyFav() {
  for (int m = 0; m < NUM_MODES; m++) if (favTime[m]) return true;
  return false;
}
void stepMode(int dir, int only = -1) {
  const bool favOnly = only < 0 ? cycling() : only == 1;
  int pos = browsePos[cfg.mode % NUM_MODES], m = cfg.mode;
  for (int k = 0; k < NUM_MODES; k++) {
    pos = (pos + dir + NUM_MODES) % NUM_MODES;
    m = browseMode[pos];
    if (canShow(m) && (!favOnly || favTime[m])) break;
  }
  cfg.mode = m;
  activate(cfg.mode);
  markDirty();
}

// Favourites cycle: when the current effect's time is up, the next favourite (in the page's order,
// or a random other one when shuffling). An effect that isn't a favourite (picked by hand) gets 5 min.
void cycleTick() {
  static uint32_t lastMs = millis();
  const uint32_t now = millis();
  if (cfg.on) cycleMs += now - lastMs;  // the clock stops while the panel is off
  lastMs = now;
  if (!cycling() || !cfg.on) return;
  const uint32_t limit = 1000UL * FAV_SECS[favTime[cfg.mode] ? favTime[cfg.mode] : FAV_DEFAULT];
  if (cycleMs < limit) return;
  if (cycleShuffle) {
    int pick[MAX_MODES], n = 0;
    for (int m = 0; m < NUM_MODES; m++) if (favTime[m] && m != cfg.mode && canShow(m)) pick[n++] = m;
    if (n) { cfg.mode = pick[esp_random() % n]; activate(cfg.mode); markDirty(); return; }
  }
  stepMode(1);
  cycleMs = 0;  // (also when it found nothing else to show)
}

// Clap control: two claps in a quiet room turn the panel on or off, or step to the next effect
void clapControl() {
  static uint32_t last = 0;
  static bool primed = false;
  if (!micOn || !heard.ok) { primed = false; return; }
  if (!primed) { last = heard.doubleClaps; primed = true; return; }
  if (heard.doubleClaps == last) return;
  last = heard.doubleClaps;
  if (clapMode == 1) { cfg.on = !cfg.on; applyBrightness(); markDirty(); }
  else if (clapMode == 2 && cfg.on) stepMode(1);
}

void showModeName() {
  const fx::EffectInfo* i = slotInfo(cfg.mode);
  if (i) showMsg(i->name);
}
void saveCycle() { prefs.begin(PREFS_NS, false); prefs.putUChar("cycle", cycleOn | (cycleShuffle << 1)); prefs.end(); }
void pickRandom(bool favs) {
  int pick[MAX_MODES], n = 0;
  for (int m = 0; m < NUM_MODES; m++) if (m != cfg.mode && canShow(m) && (!favs || favTime[m])) pick[n++] = m;
  if (!n) { showMsg(favs ? "No other" : "Nothing", favs ? "favourites" : "else"); return; }
  cfg.mode = pick[esp_random() % n];
  activate(cfg.mode);
  markDirty();
  showModeName();
}
void showTime() {
  static const char* DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const time_t now = time(nullptr);
  if (now < 1700000000) { showMsg("Time", "not set"); return; }
  struct tm t;
  localtime_r(&now, &t);
  char a[12], b[16];
  int hr = t.tm_hour;
  if (!cfg.clock24) { hr %= 12; if (!hr) hr = 12; }
  snprintf(a, sizeof a, cfg.clock24 ? "%02d:%02d" : "%d:%02d", hr, t.tm_min);
  snprintf(b, sizeof b, "%s %d %s", DAYS[t.tm_wday], t.tm_mday, MONTHS[t.tm_mon]);
  showMsg(a, b, "", 4000);
}

// The third button: one action (B3_*)
void button3(int act) {
  switch (act) {
    case B3_NEXT: case B3_PREV: stepMode(act == B3_NEXT ? 1 : -1, 0); showModeName(); break;
    case B3_NEXT_FAV: case B3_PREV_FAV:
      if (!anyFav()) { showMsg("No", "favourites"); break; }
      stepMode(act == B3_NEXT_FAV ? 1 : -1, 1); showModeName();
      break;
    case B3_CYCLE: cycleOn = !cycleOn; if (cycleOn) cycleMs = 0; saveCycle();
      showMsg("Cycle", cycleOn ? (anyFav() ? "on" : "on: no favs") : "off"); break;
    case B3_SHUFFLE: cycleShuffle = !cycleShuffle; saveCycle(); showMsg("Shuffle", cycleShuffle ? "on" : "off"); break;
    case B3_RANDOM: pickRandom(false); break;
    case B3_RANDOM_FAV: if (!anyFav()) showMsg("No", "favourites"); else pickRandom(true); break;
    case B3_NEXT_COL: case B3_PREV_COL:
      if (cfg.mode == GLOBE_MODE) cfg.globe.body = (cfg.globe.body + 1) % (fx::GlobeSettings::N + 1);  // next body (then cycle)
      else cfg.palette[cfg.mode] = (cfg.palette[cfg.mode] + (act == B3_PREV_COL ? NUM_COLOUR_CHOICES - 1 : 1)) % NUM_COLOUR_CHOICES;
      markDirty();
      break;
    case B3_TURN: cfg.autoRotate = 0; cfg.rotation = (cfg.rotation + 1) & 3; applyRotation(); markDirty(); break;
    case B3_AUTO_ORIENT: cfg.autoRotate = !cfg.autoRotate; markDirty(); showMsg("Auto-orient", cfg.autoRotate ? "on" : "off"); break;
    case B3_PAUSE: fxPaused = !fxPaused; showMsg(fxPaused ? "Paused" : "Playing"); break;
    case B3_RESTART: activate(cfg.mode); showMsg("Start", "again"); break;
    case B3_CLOCK: cfg.clockOn = !cfg.clockOn; markDirty(); showMsg("Clock", cfg.clockOn ? "on" : "off"); break;
    case B3_TIME: showTime(); break;
    case B3_MIC:
      micOn = !micOn;
      prefs.begin(PREFS_NS, false); prefs.putUChar("mic", micOn); prefs.end();
      if (micOn) audio::begin(0); else audio::end();
      showMsg("Mic", micOn ? "on" : "off");
      break;
    case B3_POWER: cfg.on = !cfg.on; applyBrightness(); markDirty(); break;
  }
}

void pollButtons() {
  const uint32_t now = millis();
  bool w, b, t;
  readButtons(w, b, t);
  const int pw = btnWifi.poll(now, w), pb = btnBright.poll(now, b), pt = btn3.poll(now, t);
  if (pw == 1) { if (netInfoShowing()) hideNetInfo(); else showNetInfo(); }  // how to reach the page
  if (pw == 2) {
    if (wifiActive) { wifiStop(); hideNetInfo(); }
    else { wifiStart(); showNetInfo(); }  // (connecting takes a few seconds; then where to find it)
  }
  if (pb == 1) {
    if (!cfg.on) cfg.on = true;
    else cfg.brightness = cfg.brightness >= 100 ? 25 : (cfg.brightness / 25 + 1) * 25;
    applyBrightness();
    markDirty();
  }
  if (pb == 2) { cfg.on = !cfg.on; applyBrightness(); markDirty(); }
  if (pt) {
    const int act = pt == 2 ? btn3Hold : btn3Press;
    if (cfg.on || act == B3_POWER) button3(act);
  }
}

// Recolour a frame by brightness along black -> Dark -> Middle -> Bright (a gradient map)
void applyCustom(fx::RGB* f, int n, const uint8_t* c) {
  static fx::RGB lut[256];
  static uint8_t lastKey[9] = {1};
  if (memcmp(lastKey, c, 9) != 0) {
    memcpy(lastKey, c, 9);
    const float pos[4] = {0.f, 0.12f, 0.5f, 1.f};
    const float col[4][3] = {{0, 0, 0}, {(float)c[0], (float)c[1], (float)c[2]}, {(float)c[3], (float)c[4], (float)c[5]}, {(float)c[6], (float)c[7], (float)c[8]}};
    for (int i = 0; i < 256; i++) {
      float t = i / 255.f;
      int sgm = t < pos[1] ? 0 : (t < pos[2] ? 1 : 2);
      float u = (t - pos[sgm]) / (pos[sgm + 1] - pos[sgm]);
      lut[i] = {(uint8_t)(col[sgm][0] + (col[sgm + 1][0] - col[sgm][0]) * u + 0.5f),
                (uint8_t)(col[sgm][1] + (col[sgm + 1][1] - col[sgm][1]) * u + 0.5f),
                (uint8_t)(col[sgm][2] + (col[sgm + 1][2] - col[sgm][2]) * u + 0.5f)};
    }
  }
  // Stretch so the effect's brightest parts reach the Bright colour (most effects peak well below
  // white). The peak is smoothed over time so the picture doesn't pump.
  static float peak = 255.f;
  int mx = 0;
  for (int i = 0; i < n; i++) {
    const fx::RGB& q = f[i];
    int l = (q.r * 77 + q.g * 150 + q.b * 29) >> 8;  // perceived brightness
    if (l > mx) mx = l;
  }
  peak += ((float)(mx < 60 ? 60 : mx) - peak) * (mx > peak ? 0.2f : 0.02f);
  const uint32_t scale = (uint32_t)(65536.f * 255.f / peak);
  for (int i = 0; i < n; i++) {
    const fx::RGB& q = f[i];
    // brightness in 16.16 fixed point, dithered before dropping the fraction (no bands)
    uint32_t l = (((q.r * 77 + q.g * 150 + q.b * 29) * scale) >> 8) + (uint32_t)(fx::ditherNext() * 65536.f);
    l >>= 16;
    f[i] = lut[l > 255 ? 255 : l];
  }
}

// Rainbow: turn every hue by the same angle (keeps the palette's look, just round the colour
// wheel), drifting over time, with ~60 degrees of spread across the panel so colours flow across it
void applyRainbow(fx::RGB* f, int w, int h, float t) {
  static int16_t M[128][9];  // per column, 8.8 fixed point (128 = widest the panel gets)
  if (w > 128) w = 128;
  for (int x = 0; x < w; x++) {
    float a = t * (6.2832f / 60.f) + (float)x / w * 1.05f;  // a full turn a minute
    float c = cosf(a), s = sinf(a);
    const float m[9] = {0.213f + c * 0.787f - s * 0.213f, 0.715f - c * 0.715f - s * 0.715f, 0.072f - c * 0.072f + s * 0.928f,
                        0.213f - c * 0.213f + s * 0.143f, 0.715f + c * 0.285f + s * 0.140f, 0.072f - c * 0.072f - s * 0.283f,
                        0.213f - c * 0.213f - s * 0.787f, 0.715f - c * 0.715f + s * 0.715f, 0.072f + c * 0.928f + s * 0.072f};
    for (int k = 0; k < 9; k++) M[x][k] = (int16_t)(m[k] * 256.f);
  }
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      fx::RGB& q = f[y * w + x];
      const int16_t* m = M[x];
      int r = (q.r * m[0] + q.g * m[1] + q.b * m[2]) >> 8, g = (q.r * m[3] + q.g * m[4] + q.b * m[5]) >> 8, b = (q.r * m[6] + q.g * m[7] + q.b * m[8]) >> 8;
      q.r = r < 0 ? 0 : (r > 255 ? 255 : r); q.g = g < 0 ? 0 : (g > 255 ? 255 : g); q.b = b < 0 ? 0 : (b > 255 ? 255 : b);
    }
}

// Custom colours from a built-in palette: sort a frame drawn with that palette into dark / middle /
// bright by brightness (relative to its brightest pixel) and take each group's average colour,
// scaled to the brightness where the custom gradient places it (0.12, 0.5, 1).
void deriveCustom(const fx::RGB* f, int n, uint8_t* out) {
  int mx = 1;
  for (int i = 0; i < n; i++) { int l = (f[i].r * 77 + f[i].g * 150 + f[i].b * 29) >> 8; if (l > mx) mx = l; }
  float sum[3][4] = {};  // r, g, b, brightness
  int cnt[3] = {};
  for (int i = 0; i < n; i++) {
    float t = ((f[i].r * 77 + f[i].g * 150 + f[i].b * 29) >> 8) / (float)mx;
    int band = t < 0.04f ? -1 : (t < 0.3f ? 0 : (t < 0.7f ? 1 : 2));
    if (band < 0) continue;
    sum[band][0] += f[i].r; sum[band][1] += f[i].g; sum[band][2] += f[i].b; sum[band][3] += t; cnt[band]++;
  }
  const float stop[3] = {0.12f, 0.5f, 1.f};
  float col[3][3];
  for (int b = 0; b < 3; b++) {
    if (cnt[b]) {
      float tAvg = sum[b][3] / cnt[b], k = stop[b] / (tAvg > 0.01f ? tAvg : 0.01f) * (mx / 255.f);
      for (int c = 0; c < 3; c++) col[b][c] = fminf(255.f, sum[b][c] / cnt[b] * k);
    } else col[b][0] = col[b][1] = col[b][2] = -1;
  }
  // fill an empty group from its neighbours
  for (int b = 0; b < 3; b++)
    if (col[b][0] < 0) {
      int o = b == 1 ? (cnt[2] ? 2 : 0) : 1;
      for (int c = 0; c < 3; c++) col[b][c] = col[o][c] < 0 ? 128 : col[o][c] * (b == 0 ? 0.3f : 1.f);
    }
  for (int b = 0; b < 3; b++) for (int c = 0; c < 3; c++) out[b * 3 + c] = (uint8_t)(col[b][c] + 0.5f);
}

// frame timing, averaged over ~2 s: shown on the web page and printed on the serial port
void perfFrame(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  static int winMode = -1;  // the effect this window measured (-2: more than one)
  if (perf.frames == 0) winMode = cfg.mode; else if (winMode != cfg.mode) winMode = -2;
  perf.frames++; perf.tStep += b - a; perf.tDraw += c - b; perf.tPush += d - c;
  if (c - a > perfWorstUs) perfWorstUs = c - a;
  uint32_t now = millis();
  if (now - perf.t0 >= 2000) {
    float n = perf.frames ? perf.frames : 1;
    perf.fps = perf.frames * 1000.f / (now - perf.t0);
    perf.step = perf.tStep / n / 1000.f; perf.draw = perf.tDraw / n / 1000.f; perf.push = perf.tPush / n / 1000.f;
    perfWaitMs = perfWait / n / 1000.f; perfWait = 0;
    perfWorstMs = perfWorstUs / 1000.f; perfWorstUs = 0;
    if (winMode >= 0 && winMode < NUM_MODES && perf.frames >= 10) {
      ModePerf& m = modePerf[winMode];
      const float k = m.windows ? 0.25f : 1.f;  // running average, the first window taken as it is
      m.fps += (perf.fps - m.fps) * k; m.step += (perf.step - m.step) * k; m.draw += (perf.draw - m.draw) * k;
      m.worst = m.windows ? fmaxf(m.worst * 0.9f, perfWorstMs) : perfWorstMs;
      m.windows++;
    }
    Serial.printf("%.1f fps: step %.1f ms, draw %.1f ms, panel %.1f ms (other core; waited %.1f ms)\n", perf.fps, perf.step, perf.draw, perf.push, perfWaitMs);
    perf = Perf{0, 0, 0, 0, now, perf.fps, perf.step, perf.draw, perf.push};
  }
}

void loop() {
  if (dnsOn) dnsServer.processNextRequest();
  if (wifiActive) server.handleClient();
  wifiTick();
  pollButtons();
  cycleTick();
  weatherTick();
  if (wifiOnDemand && wifiActive && millis() - lastWebUse > WIFI_IDLE_OFF_MS) wifiStop();
  // keep the RTC in step with internet time (and so correct while WiFi is off)
  static uint32_t lastRtcSave = 0;
  static bool rtcSavedOnce = false;
  if (netTime && time(nullptr) > 1700000000 && (!rtcSavedOnce || millis() - lastRtcSave > 3600000UL)) {
    rtc::save(); lastRtcSave = millis(); rtcSavedOnce = true;
  }

  if (dirty && millis() - dirtyAt > 3000) { saveSettings(); dirty = false; }  // spare the flash

  static uint32_t last = micros();
  uint32_t now = micros();
  if (now - last < 1000000UL / TARGET_FPS) return;
  float dt = (now - last) * 1e-6f;
  last = now;
  if (dt > 0.1f) dt = 0.1f;
  ambient::update();
  imu::update(dt);
  autoOrient(dt);
  audio::latest(heard);
  clapControl();
  if (!cfg.on || !display) return;
  if (activeMode != cfg.mode) activate(cfg.mode);  // (every change of mode activates it; this is a safety net)
  if (!liveFx) return;                              // no memory for the effect: nothing to draw

  // speed slider is logarithmic with 1x in the centre: 0 -> 0.1x, 50 -> 1x, 100 -> 10x.
  // "1x" runs at half the effects' original pace, which was too quick for an ambient light.
  float speed = 0.5f * powf(10.f, (cfg.speed[cfg.mode] - 50) / 50.f);
  if (cfg.mode == HOURGLASS_MODE || fixedSpeed(cfg.mode)) speed = 0.5f;  // 1x: no speed slider (clocks, sound, hourglass)
  fx::Params p;
  colourClock += dt;  // real time (not the speed slider)
  if (cfg.mode == GLOBE_MODE) {
    fx::globeSet = cfg.globe;
    time_t nowT = time(nullptr);  // today's moon phase from the clock (new moon 2000-01-06 18:14 UTC)
    fx::globeSet.moonToday = nowT > 1700000000 ? fmodf((float)((double)(nowT - 947182440) / 86400.0 / 29.530588853), 1.f) : -1.f;
  }
  const bool deriving = customFromReq >= 0;
  const int choice = cfg.mode == GLOBE_MODE ? 0 : cfg.palette[cfg.mode];  // the globe uses true colours
  const bool custom = choice == CUSTOM_PAL && !deriving;
  const bool rainbow = choice == RAINBOW_PAL && !deriving;
  const bool cycling = choice == CYCLE_PAL && !deriving;
  // cycle: each built-in palette for 20 s, then a 5 s cross-fade into the next
  const float HOLD = 20.f, FADE = 5.f;
  const int seg = (int)(colourClock / (HOLD + FADE));
  const float inSeg = colourClock - seg * (HOLD + FADE);
  const int palA = seg % fx::Effect::NUM_PALETTES, palB = (palA + 1) % fx::Effect::NUM_PALETTES;
  float fadeT = cycling ? fx::smoothstepf(HOLD, HOLD + FADE, inSeg) : 0.f;
  // custom: draw with the effect's base palette, then recolour (or it takes the colours itself); rainbow: the first palette, hues turned
  p.palette = deriving ? customFromReq : (cycling ? palA : (choice == CUSTOM_PAL ? liveFx->customBase() : (choice > CUSTOM_PAL ? 0 : choice)));
  static uint8_t direct[12];
  if (custom && directCustom(liveFx)) {
    memcpy(direct, customCol[cfg.mode], 9); memcpy(direct + 9, customCol4[cfg.mode], 3);
    p.direct = direct;
  }
  p.amount = cfg.amount[cfg.mode] / 100.f;
  {  // cycling through the effect's own choices: step to the next chosen one when its time is up
    const SubCycle& c = subCyc[cfg.mode];
    static uint32_t lastMs = millis();
    const uint32_t nowMs = millis();
    if (c.time && c.count >= 2 && (c.mask & ((1u << c.count) - 1))) {
      subMs += nowMs - lastMs;
      if (subIdx < 0) {  // start from the saved choice if it is one of them
        subIdx = (int)lroundf(p.amount * (c.count - 1));
        if (!(c.mask >> subIdx & 1)) subMs = 1000UL * FAV_SECS[c.time];
      }
      // time up: move on, but let an effect that runs in rounds finish the one it's on first
      if (subMs >= 1000UL * FAV_SECS[c.time] && (liveFx->atBreak() || !(c.mask >> subIdx & 1))) {
        subMs = 0;
        for (int k = 0; k < c.count; k++) { subIdx = (subIdx + 1) % c.count; if (c.mask >> subIdx & 1) break; }
      }
      p.amount = (float)subIdx / (c.count - 1);
    } else subIdx = -1;
    lastMs = nowMs;
  }
  p.amount2 = cfg.amount2[cfg.mode] / 100.f;
  p.amount3 = amount3[cfg.mode] / 100.f;
  p.amount4 = amount4[cfg.mode] / 100.f;
  p.flag = cfg.flag[cfg.mode];
  p.flag2 = cfg.flag2[cfg.mode];
  p.flag3 = flag3[cfg.mode];
  p.audio = micOn ? &heard : nullptr;  // none: the sound effects say the microphone is off
  {  // the time, for the clock effects
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    if (tv.tv_sec > 1700000000) {
      time_t nowT = tv.tv_sec;
      struct tm lt, ut;
      localtime_r(&nowT, &lt);
      gmtime_r(&nowT, &ut);
      int dd = lt.tm_yday - ut.tm_yday;
      if (dd > 1) dd = -1; else if (dd < -1) dd = 1;  // across new year
      p.epoch = (uint32_t)nowT;
      p.secFrac = tv.tv_usec * 1e-6f;
      p.tzMin = dd * 1440 + (lt.tm_hour - ut.tm_hour) * 60 + (lt.tm_min - ut.tm_min);
      p.hour = lt.tm_hour; p.minute = lt.tm_min; p.second = lt.tm_sec;
      p.month = lt.tm_mon + 1; p.mday = lt.tm_mday; p.wday = lt.tm_wday;
    }
    p.h24 = cfg.clock24;
    p.lat = wLat; p.lon = wLon;
  }
  // React to sound: louder and beats push the speed and the brightness (and a few effects a bit more)
  static float rLevel = 0, rBeat = 0;
  float reactGain = 1.f;
  if (cfg.react[cfg.mode] && micOn && heard.ok && !fixedSpeed(cfg.mode)) {
    rLevel += (heard.level - rLevel) * fminf(1.f, dt * 10.f);
    rBeat = fmaxf(rBeat * expf(-dt / 0.15f), heard.beat);
    speed *= 0.5f + 1.5f * rLevel + 1.5f * rBeat;
    reactGain = 0.35f + 0.65f * rLevel + 0.35f * rBeat;
    liveFx->react(p, rLevel, heard.bass, rBeat);  // and some effects push their own settings (fire, aurora...)
  }
  if (imu::ok) {
    float g[3];
    imu::gravityPanel(g, false);
    p.imu = true;
    gravityLogical(g, p.gx, p.gy);
  }

  fx::Effect* e = liveFx;
  uint32_t ta = micros();
  p.realDt = dt;
  if (!fxPaused) e->step(dt * speed, p);
  uint32_t tb = micros();
  fx::ditherReset();
  FX_PROF(11, drawEffect(e, frame, p));
  if (fadeT > 0.001f) {  // cycle cross-fade: draw again with the next palette and blend
    if (!fadeBuf) fadeBuf = (fx::RGB*)malloc(sizeof(fx::RGB) * PW * PH);
    fx::Params p2 = p;
    p2.palette = palB;
    p2.secondary = true;
    fx::ditherReset();
    drawEffect(e, fadeBuf, p2);
    const int k = (int)(fadeT * 256.f);
    for (int i = 0; i < LW * LH; i++) {
      fx::RGB& a = frame[i]; const fx::RGB& b = fadeBuf[i];
      a.r += ((b.r - a.r) * k) >> 8; a.g += ((b.g - a.g) * k) >> 8; a.b += ((b.b - a.b) * k) >> 8;
    }
  }
  if (rainbow) applyRainbow(frame, LW, LH, colourClock);
  if (deriving) {  // "start from" a palette: take its colours, switch to custom
    if (directCustom(e)) {  // named colours: the palette's own
      uint8_t c[12];
      e->paletteColours(customFromReq, c);
      memcpy(customCol[cfg.mode], c, 9); memcpy(customCol4[cfg.mode], c + 9, 3);
    } else deriveCustom(frame, LW * LH, customCol[cfg.mode]);
    cfg.palette[cfg.mode] = CUSTOM_PAL;
    customFromReq = -1;
    markDirty();
    if (!directCustom(e)) applyCustom(frame, LW * LH, customCol[cfg.mode]);
  }
  if (custom && !directCustom(liveFx)) applyCustom(frame, LW * LH, customCol[cfg.mode]);
  if (reactGain < 0.995f || reactGain > 1.005f) {
    const int k = (int)(fminf(reactGain, 1.f) * 256.f);
    for (int i = 0; i < LW * LH; i++) { frame[i].r = (frame[i].r * k) >> 8; frame[i].g = (frame[i].g * k) >> 8; frame[i].b = (frame[i].b * k) >> 8; }
  }
  FX_PROF(9, powerLimit(frame, LW * LH));
  const int testFrame = rowTestFrame(frame, boostMap);
  const bool boostFrame = display && (testFrame ? testFrame == 2 : boostPlan(e, p, frame, boostMap));  // before the clock is drawn over it
  if (cfg.clockOn) {
    time_t now = time(nullptr);
    if (now > 1700000000) {  // only once the time is known
      struct tm t;
      localtime_r(&now, &t);
      fx::ClockStyle st;
      st.position = cfg.clockPos;
      st.size = cfg.clockSize;
      st.font = cfg.clockFont;
      st.stacked = cfg.clockStack;
      st.ampm = !cfg.clock24 && cfg.clockAmPm;
      char date[16];
      if (clockDate) {
        static const char* const DAYS[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        static const char* const MONTHS[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
        const int d = t.tm_mday, m = t.tm_mon + 1;
        if (clockDate == 1) snprintf(date, sizeof(date), "%s %d %s", DAYS[t.tm_wday % 7], d, MONTHS[(m - 1) % 12]);
        else if (clockDate == 2) snprintf(date, sizeof(date), "%d %s", d, MONTHS[(m - 1) % 12]);
        else if (clockDate == 3) snprintf(date, sizeof(date), "%d/%d", d, m);
        else snprintf(date, sizeof(date), "%d/%d", m, d);
        st.date = date;
      }
      st.pm = t.tm_hour >= 12;
      st.border = cfg.clockBorder;
      st.colour = {(float)cfg.clockCol[0], (float)cfg.clockCol[1], (float)cfg.clockCol[2]};
      st.borderColour = {(float)cfg.clockEdge[0], (float)cfg.clockEdge[1], (float)cfg.clockEdge[2]};
      st.opacity = cfg.clockBright / 100.f;
      int hour = t.tm_hour;
      if (!cfg.clock24) { hour %= 12; if (hour == 0) hour = 12; }
      FX_PROF(10, fx::drawClock(frame, LW, LH, hour, t.tm_min, !cfg.clockBlink || (t.tm_sec & 1) == 0, cfg.clock24, st));
    }
  }
  if ((int32_t)(netInfoUntil - millis()) > 0) drawNetInfo(frame, LW, LH);
  if ((int32_t)(iconUntil - millis()) > 0) drawWifiIcon(frame, LW, LH);
  if (otaActive) {  // update in progress: a bar along the bottom
    float f = otaTotal ? (float)otaDone / otaTotal : 0.f;
    for (int y = LH - 4; y < LH; y++)
      for (int x = 0; x < LW; x++) frame[y * LW + x] = x < f * LW ? fx::RGB{40, 200, 90} : fx::RGB{20, 20, 24};
  }
  if ((int32_t)(previewUntil - millis()) > 0) {  // the web page's live view is open
    if (!previewBuf) previewBuf = (uint16_t*)heap_caps_malloc(4 + 2 * PW * PH, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (previewBuf) {
      previewBuf[0] = LW; previewBuf[1] = LH;
      uint16_t* o = previewBuf + 2;
      for (int i = 0; i < LW * LH; i++) {
        const fx::RGB c = frame[i];
        o[i] = (uint16_t)((c.r >> 3) << 11 | (c.g >> 2) << 5 | (c.b >> 3));
      }
      previewReady = true;
    }
  } else if (previewBuf) { free(previewBuf); previewBuf = nullptr; previewReady = false; }
  uint32_t tc = micros();
  // hand the frame to the panel sender on the other core, then draw the next one into the other buffer
  xSemaphoreTake(pushIdle, portMAX_DELAY);  // previous frame sent (normally already done)
  uint32_t td = micros();
  pushSlot = frameIdx; pushRot = cfg.rotation; pushLW = LW; pushLH = LH;
  pushBoost = boostFrame;
  pushKeep = boostFrame && !testFrame && boostKeep;
  if (boostFrame) memcpy(pushMap, boostMap, sizeof(pushMap));
  if (pushKeep) {
    pushRingN = boostRingN;
    memcpy(pushRingPairs, boostRingPairs, sizeof(pushRingPairs));
    memcpy(pushRingMask, boostRingMask, boostRingN * PW);
    pushFlashFrames = boostFrames; pushFlashOnTop = boostOnTop;
  }
  xSemaphoreGive(pushGo);
  frameIdx ^= 1;
  frame = frames[frameIdx];
  perfFrame(ta, tb, tc, tc + pushUs);
  perfWait += td - tc;
}
