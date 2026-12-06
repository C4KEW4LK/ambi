# Ambi

Firmware for an ESP32-S3 driving a 128 x 64 HUB75 RGB LED panel as an ambient light: 85 effects (lava lamp, fire, ocean scenes, skies, physics toys, fluid and science simulations, maths patterns, sound-reactive visuals from the board's microphones, and clocks), chosen and adjusted from a web page the board serves over WiFi.

![Every effect, about 1.6 seconds each](Ambi/docs/effects.gif)

- **[Ambi/](Ambi/README.md)**: the firmware, with parts, wiring, building, flashing and using it
- **[Every effect](Ambi/docs/effects/README.md)**: a clip of each, and stills of every setting and colour choice
- **[Writing an effect](Ambi/src/effects/README.md)**: each effect is one file; drop in a new one and build
- **[webflash/](webflash/)**: flash the panel from the browser (Chrome or Edge, over USB), also served at **https://c4kew4lk.github.io/ambi/**
- **[tools/](tools/)**: the PC renderer that makes the gallery, font and planet-texture generators, and a diagnostics script
