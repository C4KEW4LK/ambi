# Ambi

ESP32-S3 driven 128 x 64 HUB75 RGB LED panel with 85 effects (70 ambient ones including an IMU-driven tilt tank, 11 that react to sound from the board's microphones, and 4 clocks) and a test pattern, an optional clock, IMU auto-orientation and three hardware buttons, controlled from a web page on your phone:

lava lamp (optional lamp-shaped crop when vertical), fire, candles, wave machine (particle-simulated rocking two-liquid desk toy; optionally with chamfered corners, cut at 45 degrees, that the liquid runs along), breakers (a real 2D fluid simulation of about 1,200 water particles: waves from a hidden wave maker steepen over a sloping beach, break, run up the sand and drain back; foam is water actually thrown into the air or churned), beach, open sea (perspective view to the horizon with a glitter path), ocean from above (seen straight down as from a plane, or as an isometric block of sea with its sides cut away; whitecaps grow with the wind), aurora, Arctic night (a starry sky over a treeline with a faint aurora), rain on a window, rain on a pond (seen from above: rings spread and cross, autumn leaves float, drift on the breeze and bob on the ripples, optional lily pads), thunderstorm (with lightning flickering inside the clouds, a faint mottled sheet of more distant rain falling behind the drops; optional extra brightness for the bolts), pool light, night sky, starfield, fireworks (rockets over a city skyline, many burst types, optional reflections in water and extra brightness for the bursts), orbits (bodies on tilted Kepler orbits with comet-like trails), plasma, kaleidoscope, hourglass (turns itself over, or turn the panel over by hand), embers, snowfall (with a settling layer), snow globe (shake the panel to stir the snow), Christmas tree (a fir built from tiers of drooping branches, lights that glow onto the needles round them, twinkling, chasing or sparkling; falling snow that settles on the branches), falling leaves (with a leaf pile), isometric grass blowing in the wind (flowers optional), murmuration (a flock of starlings at dusk, with an optional falcon), sandfall (full-width box with a V-shaped shelf), sand art bottle, sand drawing (a steel ball draws spirals, rose curves, spirograph loops and more in raked sand, then a rake sweeps it smooth for the next), pendulum wave, double pendulum (one or several, drifting apart), Newton's cradle, Galton board (beads pile into a bell curve), bouncing balls (box, circle or polygon containers, some spinning), bouncing logo, dominoes (spiral, snake, branches across the whole panel, waves, double spiral, rings and pinwheel, toppling, seen from above), maze mouse (a maze is carved, or appears at once, then a mouse hunts for the cheese), maze generator (mazes built step by step by ten algorithms: recursive backtracker, Prim's, Kruskal's, Wilson's, Aldous-Broder, binary tree, sidewinder, hunt and kill, recursive division and growing tree, each cell coloured by when it joined, then solved, optionally step by step by a search that backs out of dead ends), fractal zoom (endless dives into the Mandelbrot set, Julia sets, the Burning Ship, the Tricorn and the cubic and quartic Mandelbrots), space-filling curves (Hilbert, Moore, Z-order, filling the screen down to every pixel), Lissajous figures, Platonic solids (tumbling, zooming wireframes, or all five nested; up to six at once, the same or mixed, drifting and bouncing off each other), strange attractors (Lorenz, Aizawa, Thomas, Halvorsen, Rossler, Dadras as glowing threads turning in 3D), vortex street (flow past a cylinder, square, diamond, flat plate or triangle; optionally the whole flow coloured, top and bottom halves in different colours), wind tunnel (evenly spaced lines of smoke from a rake on the left flow past an airfoil, a racing car, a ball, a flat plate, a square, a wedge, a teardrop or a cow; the racing car (proportioned after the 2026 Formula 1 rules) has a front wing, body and rear wing with air flowing between them, each pressing down on its own, and air flows freely under its floor and between the cow's legs; the airfoil lifts the flow and stalls into a turbulent wake when tilted steeply, bluff objects shed swirling wakes; adjustable angle, or the angle slowly sweeping from -10 to 30 degrees and back; 8 to 24 smoke lines, optional colouring of the air by its speed and pulsed smoke), ripple tank (slits, sources, mirror, lens, rain), Chladni plate (sand gathering on the still lines of a vibrating plate as it steps through its frequencies; the time per pattern is real time, whatever the speed; optional smooth lines instead of sand, which bend, split and rejoin into each new figure), ink in water (sinking, curling plumes; with gravity off the drops shoot in and roll into mushrooms; a Momentum setting sets how long the water keeps moving), reaction-diffusion (coral, dividing cells, worms, maze, spots, waves), slime mould (thousands of agents laying scent trails into vein networks; optionally three rival species), Voronoi cells (filled, or borders only), Voronoi growth (cell centres drop in one by one and spread out to claim the screen), circle packing (circles of every size popping in wherever they fit), flow field, Truchet tiles (turning tiles that re-route paths, one colour or each joined path its own), crystal growth (snowflake, coral, frost), cellular automata (Rule 30 / 90 / 110, Langton's ant, many-colour turmites, Brian's Brain, cyclic spirals), sorting algorithms (ten of them, bogo sort included, step by step, optionally moving on to the next after each sort, as bars or as blocks along a Hilbert curve filling the whole panel), arcade (falling blocks, snake and pong, played by the computer), fireflies, bokeh (soft out-of-focus lights drifting at different depths), sunset clouds, galaxy, planets (Earth with optional city lights on the night side, Moon, Mars, Jupiter, Saturn, Neptune, the Sun, and a ray-traced black hole), Game of Life, digital rain, tilt tank (the wave liquid pulled by real gravity from the board's QMI8658 IMU: tilt the panel and the liquid flows, knock it and it sloshes), zen garden (a rake draws lines through the sand, ripples round rocks, a stone lantern and a pagoda, then the garden fades into a new one; lines straight or in waves, or a small rake for everything), lawn mowing (a mower cuts stripes, a checkerboard, diagonal stripes or a spiral into long grass, with smooth turns and the passes blending into each other; or a snow blower clearing a path through snow, throwing up a plume), jellyfish (drifting, pulsing bells with trailing tentacles, each a different size, shape, pace and colour, in marine snow), quasicrystal (waves at 5, 7, 9 or 11 angles adding up into patterns that never repeat), pathfinding (A*, Dijkstra, breadth-first or greedy best-first searching a map of grass, mud and water, or just floor and walls, then showing the path; optional diagonal moves), voxel landscape (a slow flight over an endless landscape of sea, beaches, forest, desert dunes, mesas, swamp, tundra and snowy peaks, steering round the mountains; the time of day, and the world: earthlike, alien, lava world, ice world, desert planet, toxic, fantasy or crystal), synthwave road (a striped sun setting over a neon grid road and mountains), blinking lights (a grid of lights blinking on and off at random: the share of lights on, how far their colours stray from the three chosen ones, light size from 1 to 8 pixels, square or round, dark spacing between the lights from none to 8 pixels, fading in and out, snapping on and easing off, or snapping both ways), perimeter chase (colour running round the edge of the panel in rings, from the border alone all the way in to the centre: a spinning rainbow, stripes, chase lights or comets; a twist that turns the rings into spirals, alternate rings turning the other way, gaps between rings, reverse), campfire at night (flames, smoke, embers drifting up, stars, a comet and shooting stars), crystal domains (crystals growing from seeds until they meet along straight borders, or ice freezing in six-armed feathery dendrites, then fading or thawing), weather (needs internet).

![Every effect, about 1.6 seconds each, in the order the buttons step through them](docs/effects.gif)

*A quick look at every effect with its default settings, rendered on a computer from the same code (the sound effects hear made-up music). Each effect on its own, 5 seconds as a GIF and as a video, with stills of every setting and colour choice: [docs/effects/](docs/effects/README.md). All of them in turn, 5 seconds each: [docs/effects.mp4](docs/effects.mp4) ([WebM](docs/effects.webm) for players without H.264, such as VS Code). To make them again after changing effects: `../tools/gallery/make_gallery.sh`.*

## Parts

| Part | Notes |
|---|---|
| 1 x P2 128x64 HUB75 panel | 2 mm pitch, **256 x 128 mm, 128 x 64 px** (8192 LEDs), 1/32 scan. (2 x P2 64x64 chained also works: set `PANEL_RES_X 64`, `PANEL_CHAIN 2`.) |
| Waveshare ESP32-S3-RGB-Matrix driver board | ESP32-S3 with octal PSRAM, HUB75 connector and panel power terminals. Pin map is built into the sketch. |
| 5 V power supply, 6-8 A | Check your panel's rating. The firmware caps brightness (`MAX_BRIGHTNESS`) so a 6 A supply is enough at the default cap. |
| Diffuser (optional) | Opal acrylic 5-15 mm in front of the panel turns the dots into a smooth glow. Recommended for the lava lamp look. |

**Alternative, closer to the 10 x 30 cm shape but lower resolution:** 2 x Waveshare RGB-Matrix-P2.5-64x32 = 320 x 80 mm, 32 x 128 px. Set `PANEL_RES_Y 32` in the sketch.

**Alternative driver:** ESP32 Trinity (classic ESP32). Select `BOARD_TRINITY`. Works, but 128 x 64 with double buffering is close to the classic ESP32's RAM limit; the S3 board has headroom.

**Adafruit MatrixPortal S3:** build in Arduino with **Adafruit MatrixPortal ESP32-S3**, **QSPI PSRAM**, **Default (3MB APP/1.5MB SPIFFS)** and USB CDC enabled. Board selection sets the display pins and LIS3DH accelerometer driver. For a 1/32-scan panel, set the physical address-E jumper to the pin specified by the panel maker. Use the two-position IMU calibration after mounting. WiFi and live preview with an active panel still need hardware verification. The DMA library documents WiFi interference on this board. The bundled browser installer targets Waveshare. [Adafruit board guide](https://learn.adafruit.com/adafruit-matrixportal-s3/pinouts) · [DMA library](https://github.com/mrcodetastic/ESP32-HUB75-MatrixPanel-DMA)

### Optional I²C sensors on either board

Connect sensor GND, 3.3 V, SDA and SCL to the shared I²C bus. MatrixPortal's STEMMA QT uses SDA 16 and SCL 17. Waveshare's onboard sensor bus uses SDA 47 and SCL 48. Its U8 button header carries GPIO 45 and 46. Check access to the sensor bus on your board before wiring. The light sensor and sound meter can share the bus.

- **Room light:** choose BH1750 (address 0x23 or 0x5C) or VEML7700 (0x10) under Panel → Adjust brightness to room light. The brightness slider sets the ceiling. Ambi smooths the light reading, uses 10% of the slider setting in darkness and reaches the slider setting at 500 lux. The supply current limit still applies. With the feature off or a sensor missing, the slider controls brightness directly. Mount the sensor where it sees the room rather than the LEDs.
- **I²C sound:** select the PCB Artists I²C decibel meter (0x48, firmware IDs 0x31, 0x32 or 0x81) and enable the microphone. Ambi reads sound level for VU meters and loudness reactions. Both VU needles show the same mono level. Effects needing frequency bands, waveform, stereo position or pitch, and the double-clap control, require sampled audio. The Waveshare onboard stereo microphones remain its default. MatrixPortal defaults to the external meter. [Meter register reference](https://pcbartists.com/product-documentation/i2c-decibel-meter-programming-manual/)
- **MatrixPortal buttons:** open Panel → Button wiring. WiFi defaults to Up (GPIO 6), brightness to Down (GPIO 7), and the third action to Disconnected. Each can use either onboard button or an exposed A0–A4, RX or TX pin. Connect each external momentary switch between its selected GPIO and GND. Apply all three assignments together to swap pins. Each connected button needs its own pin. GPIO 3 (A1) is a strapping pin, so release that switch during reset.

## Wiring

1. Driver board -> the panel's HUB75 **IN** connector (the arrows on the back point away from IN).
2. Power the panel from the 5 V supply directly, not through the driver board.
4. For vertical use, stand the strip on its end. Choose Vertical / Vertical (flipped) in the web UI so the flames and lava go up.

## Flashing from the browser

`../webflash/` is a Web Serial flasher (esptool-js, bundled locally), also at https://c4kew4lk.github.io/ambi/ (USB only: updating over WiFi needs the local copy). Run `../webflash/serve.sh`, open http://localhost:8723 in Chrome or Edge, and press Connect. On Linux your user must be in the `dialout` group. Updates keep your settings unless you tick Erase. (Updating from a LavaPanel version, 1.25 or earlier, keeps the WiFi, panel and weather settings but starts every effect from its defaults.)

## Flashing (Arduino IDE)

1. Boards Manager: install **esp32 by Espressif** (3.x).
2. Library Manager: install **ESP32 HUB75 LED MATRIX PANEL DMA Display** by mrcodetastic.
3. Open `Ambi.ino`. Set `WIFI_SSID` / `WIFI_PASS` at the top (or leave empty for access point mode).
4. Library Manager: also install **Adafruit GFX Library** (a dependency of the HUB75 library).
5. Board: **ESP32S3 Dev Module**. Flash Mode **OPI 80MHz** (the board has octal 1.8 V flash, Macronix MX25UM25645G; Waveshare's screenshot says QIO), Flash Size **32MB**, Partition Scheme **32M Flash (4.8MB APP/22MB FATFS)**, PSRAM **OPI PSRAM**, USB CDC On Boot **Enabled** . Upload.

Build-tested with esp32 core 3.3.7, ESP32 HUB75 LED MATRIX PANEL DMA Display 3.1.3.

## Using it

- On your WiFi: open `http://ambi.local` (or the IP printed on the serial monitor at 115200 baud).
- No WiFi / can't connect: join the `Ambi` network (password `lavalamp123`). Most phones and laptops then open the control page by themselves (a sign-in page, as on hotel WiFi); otherwise open `http://192.168.4.1`.

**The control page:** on a phone, the live view and the effect's name stay at the top of the screen, and a bar at the bottom picks one section at a time: *Effects* (favourites and every effect), *Adjust* (the effect's settings), *Clock* and *Panel* (brightness, microphone, buttons and Setup). Tap the effect's name to jump to its settings. On a wider screen the sections sit side by side and the live view stays in sight as the page scrolls.

**Colours:** every effect has eight built-in colour choices of its own, then Custom (Dark / Middle / Bright pickers), Rainbow (hues slowly turning) and Cycle palettes (each of the eight in turn, cross-faded). With Custom the effect is recoloured by brightness along black, Dark, Middle, Bright. Each effect remembers its own colours, speed and amount slider (blobs, flame height, tilt, aurora height, rain, ripple size, stars, plasma size, sand flow, sparks, snowfall, shelf gap; pool light also has an intensity slider). Settings survive power cycles. Every effect's card has a **Reset** button that clears the effect and starts it again from the beginning (its settings stay).

**Clock overlay:** turn it on in the Clock panel to show the time over any effect: nine positions (corners, edges, centre), small to XL, across, stacked or 2 x 2 (hours over minutes), 12 or 24 hour, your time zone. On your WiFi it takes internet time; in access-point mode it uses your phone's time each time you open the page.

**Extra brightness (thunderstorm, fireworks):** the panel normally lights one pair of rows at a time, each for 1/32 of every refresh. As a bolt strikes or a shell bursts, extra brightness gives the bolt's main trunk, or a small white flash where the shell bursts, far more of that time for a moment (1 to 8 frames of 1/120 s), in one of two ways chosen in the same dropdown: *on its own*, where between two whole refreshes of the picture the panel shows only the flash, at 32 divided by the number of row pairs it covers times the usual brightness (16 times for the firework's flash); or *on top of the picture*, where after every refresh the panel adds half a refresh of just the flash, so the flash comes out several times brighter while the picture stays up, a little dimmer for that moment. The picture itself is drawn as usual throughout, and the flash's colours are either fully on or off. Bolts are drawn straighter with it on (a bolt across many rows would gain little). It works best with the panel standing vertical, where the panel's rows run up and down and a bolt sits on only a few of them. Each boost is short (at most 0.6 s, then a rest twice as long).

**Choices are dropdowns:** where a setting picks from a fixed set (an algorithm, a pattern, a logo, a count of up to a dozen), it is a dropdown rather than a slider.

**Cycling an effect's own choices:** effects whose first setting is a list of choices (ripple tank scenarios, arcade games, maze and sorting algorithms, fractals...) have *Cycle through these* below it: tick the choices to show and the time on each, and the panel steps through them by itself. The saved choice itself doesn't change.

## Favourites

Press **☆ Add to favourites** at the top of an effect's settings. Favourites get a star and their own row at the top of the page. Turn on **Cycle through** there and the panel moves from one favourite to the next by itself, each for its own time (30 seconds to an hour, set next to the star or under *Time on each favourite*); **Shuffle** picks them in random order. While cycling, clap control steps through the favourites only (the third button can be set to step through all effects or only favourites). An effect picked by hand that isn't a favourite stays 5 minutes, then the favourites carry on. The timer pauses while the panel is off.

## Sound effects (microphones)

Eleven effects react to sound picked up by the board's two microphones: **spectrum bars** (bars, LED segments, mirrored or low notes in the middle; 16 / 32 / 64 bars; falling peak markers), **spectrogram** (the spectrum scrolling over time), **oscilloscope** (line, mirrored or circle, with phosphor afterglow), **spectrum ring** (spokes around a disc that swells with the bass, sparks on the beat), **ridge lines** (stacked spectrum lines rolling back like hills), **VU meters** (left and right needles with real meter swing and peak lights) **beat ripples** (rings across dark water on every beat, sparkles from the treble), **spark fountain** (jets of sparks thrown up by the music, bursts on the beat), **sound tunnel** (rings shaped by the spectrum flying towards you), **pitch trail** (the note you sing, hum or whistle on a piano roll, with its name) and **stereo field** (left against right, as on a studio phase scope, with a correlation meter).

Every other effect has a **React to sound** switch: the music pushes its speed and brightness, beats give it a kick, and fire, aurora and starfield respond more directly (flames leap, curtains rise, stars warp).

**Clap control** (under the Microphone switch): two claps in a quiet room can turn the panel on or off, or step to the next effect. It only listens for claps when no music is playing.

The microphone is **off until you turn it on**: the *Microphone (sound effects)* switch under Brightness. With it off nothing is listening, the sound effects show *MIC OFF* on the panel, and the page shows a warning with a button to turn it on. The sound is processed locally on the board (64 bands from 40 Hz to 16 kHz, levels, beats) and is not stored. Levels adjust themselves to the room, so quiet music and a loud party both fill the display; steady background hum is ignored.

Hardware: the microphones go into an ES7210 ADC on the shared I2C bus (address 0x40), sending 48 kHz stereo over I2S (MCLK 12, BCLK 43, WS 38, data 39). If no ES7210 answers, the page says so and the effects show *NO MIC*. The pins and ES7210 setup come from Waveshare's WLED guide for this board and the community ES7210 usermod; check the serial monitor (`Audio: ES7210 at 0x40, 48000 Hz`) if it doesn't respond.

## Clocks

Seven effects show the time (from the internet, or the clock chip when offline): **analogue clock** (eight faces: classic, numbers, Roman numerals, railway, minimal, aviator, night and one with the date; second hand optional, ticking or sweeping), **digital clock** (nixie tubes, flip cards or a 7-segment display; seconds and a blinking colon optional), **world map** (the Earth by day and night where the sun really is, city lights on the night side, the sun and moon; centred on your location, Greenwich or the Pacific), **word clock** (IT IS TWENTY PAST SEVEN, the unlit letters faint or hidden, a corner dot per extra minute), **day and night sky** (the sun and moon where they really are, twilight colours, stars at night, over hills, a city, the sea or desert; set the weather location for exact sunrise and sunset, otherwise it guesses from the time zone; fast forward shows a day in two minutes), **binary clock** (binary digits, binary bars, or the Berlin clock) and **timer** (1 minute to 1 hour, or pomodoro: 25 minutes' work and 5 minutes' break, with a longer break every fourth; *Reset* starts it again). The clock overlay still works on top of any effect.

## WiFi on demand

The flasher asks for **WiFi at power-up**: *Always on* (default) or *Off until the WiFi button is held for 3 s*. In the second mode WiFi stays off until you hold the WiFi button, and turns itself off after 10 minutes without page use. Change it later in Setup (applies from the next restart). The clock keeps time from the board's PCF85063 clock chip while WiFi is off; it is set from internet or phone time whenever available.

## Setup page (no recompiling needed)

The web page's **Setup** section sets the WiFi network, calibrates the motion sensor (stand it up the normal wide way, Step 1; lay it flat screen-up, Step 2) and picks the panel driver chip (Generic, FM6126A, ICN2038S...) and clock phase. Auto-orient is a switch under Brightness; it pauses while the tilt tank is on so the liquid can flow.

**Display output while using the web page:** in Setup, choose Lower panel clock (5 MHz, default), Normal, or Pause panel output. The lower clock keeps the picture visible at a lower refresh rate. Pause blanks the panel and stops its clock while the web preview continues. Opening the page or using its controls activates the setting. After five seconds without interaction, the panel resumes its configured output. Background polling and live preview requests do not extend the timer.

## Buttons (U8 header)

U8 pin 1 = IO45, pin 2 = IO46, pin 3 = 3V3, pin 4 = GND. The board has 10k pull-downs on both pins, and three buttons share them:

| Button | Wired between | Press | Hold |
|---|---|---|---|
| WiFi | IO45 and 3V3 | shows how to reach the web page for 15 s (press again to hide it): on your WiFi, the network name, the panel's address and ambi.local; on the panel's own network, its name (Ambi), password and address | 3 s: WiFi on / off (an icon on the panel confirms; turned on, it then shows how to reach it) |
| Brightness | IO46 and 3V3 | brightness 25 / 50 / 75 / 100 % (turns the panel on if it is off) | 0.8 s: panel on / off |
| Third | IO45 and IO46 (no 3V3) | your choice | 0.8 s: your choice |

The third button is found by briefly driving IO45 high and seeing whether IO46 follows. Two buttons held at the same time can't be told apart, so they do nothing. Both pins are strapping pins: don't hold a button while powering on (IO45 high at power-up stops it booting), and don't add pull-up resistors.

The third button's press and hold are each set under Brightness on the web page (defaults: next effect / previous effect). The choices: nothing, next or previous effect, next or previous favourite, cycle favourites on or off, shuffle on or off, a random effect or favourite, next or previous colours, turn the picture a quarter (this turns auto-orient off), auto-orient on or off, pause or carry on (the effect freezes until pressed again or the effect changes), start the effect again, clock on or off, show the time and date for 4 s, microphone on or off, and panel on or off. A step to another effect shows its name on the panel for a moment, and the switches show what they changed (*Cycle on*, *Paused*...).

The effect steps go in the same order as the web page, which groups them: glow and light, water, sky and space, nature and seasons, physics toys, science, maths and patterns, computers and games, sound, clocks, weather, then the test pattern. Clap control steps through the favourites only while they are cycling.

## Performance notes

The wave machine is a FLIP particle simulation (~1,500 particles, 15 solver passes) and is the heaviest effect; expect roughly 20-30 fps on the ESP32-S3, which suits its slow motion. If it stutters, lower `SOLVER_ITERS` in `effects.h`. Breakers is a particle simulation too (about 1,200 particles, Clavet-style double-density relaxation); it runs fixed 5 ms simulation steps and slows rather than stalls if the board can't keep up. Only the effect on screen holds memory. The globe's black hole traces every pixel's light ray once when it appears (a few rows per frame, under a second); changing its view tilt or disc size traces again.

## Diagnostics

`http://ambi.local/api/diag` (or the panel's IP address) returns JSON on speed and health: frames a second, step and draw time and the slowest frame for the effect showing, the same for every effect shown since boot, free RAM and PSRAM (with the lowest they've been), chip temperature, the last reset reason (power on, software, crash, watchdog, brownout...), WiFi signal, panel colour depth and buffering, power estimate and sensor status. `../tools/diag.py 192.168.1.120` prints it as a table with effect names, slowest first (`--json` for the raw JSON). Draw time includes everything done to the frame after the effect draws (colour choices, power limit, clock overlay).

## Troubleshooting

- **Panel dark or full of noise:** Setup > Panel driver chip > FM6126A (common on P2 panels), then restart.
- **Image shifted by one pixel or doubled:** Setup > Clock phase > Inverted.
- **Colour banding in dark gradients:** Setup > Colour depth > Smooth (12-bit), the default since 1.2.0. 8-bit depth plus gamma correction squeezes the darkest shades into a few levels.
- **Sparkles, glitches or wrong pixels:** Setup > Panel clock > 10 MHz.
- **Wrong colours at any brightness:** Setup > Colour order (pick the one that makes the Test pattern bars red, green, blue, white) and the Red / Green / Blue level sliders for a tint. Both apply instantly.
- **Power limit:** set Power supply (under Brightness) to your supply's rating. The firmware estimates the panel's current each frame and dims bright scenes just enough to stay inside it. Default 3 A.
- **Colours look wrong (blue looks turquoise, white looks yellow):** use the Test pattern effect. Full white turning yellow or pink as you raise Level means the 5 V supply or its wiring is sagging (blue LEDs drop out first). Fix the power: a 5 V supply rated 4 A or more, short thick leads straight to the panel.
- **Only top half lights / rows repeat:** the E line isn't connected. Check the driver board's E jumper.
- **Upside down or mirrored:** pick another orientation in the web UI.
- **Flicker at low brightness:** normal for HUB75 at very low levels; a diffuser helps.

## Files

- `Ambi.ino` - hardware, WiFi, settings, web API
- `src/effects/` - the effects, one file each, with their settings cards (hardware independent). **To add an effect, drop a new `.cpp` file in here and build**: see [src/effects/README.md](src/effects/README.md). `planets.h` there holds the globe's surface maps and Earth's night lights (generated by `../tools/planets_gen.py`)
- `src/fx.h` - what the effects share: colours, settings, drawing helpers, the `Effect` base class and the list effects register themselves in
- `fonts.h` - the clock's smooth fonts (generated by `../tools/fonts_gen.py`)
- `docs/` - `effects.gif` (a quick look at every effect), `effects.mp4` / `.webm` (every effect for 5 seconds) and `effects/` (a GIF, an MP4 and a WebM of each, and a sheet of stills with every setting, listed in [effects/README.md](docs/effects/README.md)), all made by `../tools/gallery/make_gallery.sh`
- `overlay.h` - the clock overlay
- `audio.h` - microphones: ES7210 setup and I2S capture; `audio_analysis.h` - spectrum, levels and beats (hardware independent)
- `imu.h` - QMI8658 accelerometer and its calibration
- `rtc.h` - PCF85063 clock chip
- `web_ui.h` - the control page
