// audio_analysis.h - turns microphone samples into an AudioFrame: spectrum (64 log-spaced bands),
// loudness, left / right levels, bass / mid / treble, beats and a steady waveform. Automatic gain
// keeps quiet and loud rooms both filling the display. Hardware independent (tested on a PC).
#pragma once
#include "src/fx.h"

namespace fx {

class AudioAnalyser {
 public:
  static const int N = 1024, HOP = 512;
  float rate = 48000.f;
  ~AudioAnalyser() { free(mem); free(bitrev); }
  bool init(float sampleRate) {
    rate = sampleRate;
    mem = (float*)malloc(sizeof(float) * (N * 5 + N / 2 + PW + PMAX + PMAX));
    bitrev = (uint16_t*)malloc(sizeof(uint16_t) * N);
    if (!mem || !bitrev) return false;
    hist = mem; re = hist + N; im = re + N; win = im + N; cs = win + N; pw = cs + N;  // cs: cos then sin (N/2 each)
    dec = pw + N / 2; yd = dec + PW + PMAX;
    for (int i = 0; i < N; i++) { hist[i] = 0; win[i] = 0.5f - 0.5f * cosf(6.2831853f * i / (N - 1)); }
    for (int i = 0; i < N / 2; i++) { cs[i] = cosf(6.2831853f * i / N); cs[N / 2 + i] = -sinf(6.2831853f * i / N); }
    int bits = 0;
    while ((1 << bits) < N) bits++;
    for (int i = 0; i < N; i++) {
      int r = 0;
      for (int b = 0; b < bits; b++) r |= ((i >> b) & 1) << (bits - 1 - b);
      bitrev[i] = r;
    }
    // band edges: log-spaced from 40 Hz to 16 kHz, in FFT bins
    const float binHz = rate / N;
    for (int b = 0; b <= AudioFrame::NB; b++) edge[b] = 40.f * powf(400.f, (float)b / AudioFrame::NB) / binHz;
    for (int b = 0; b < AudioFrame::NB; b++) tilt[b] = 3.f * log2f(40.f * powf(400.f, (b + 0.5f) / AudioFrame::NB) / 1000.f);
    return true;
  }
  // stereo samples (left, right, left, right ...); returns true when a new analysis is in `out`
  bool feed(const int16_t* lr, int frames, AudioFrame& out) {
    bool fresh = false;
    for (int i = 0; i < frames; i++) {
      float l = lr[2 * i], r = lr[2 * i + 1];
      // remove any DC offset
      dcL += (l - dcL) * 0.001f; dcR += (r - dcR) * 0.001f;
      l -= dcL; r -= dcR;
      hist[pos] = 0.5f * (l + r);
      pos = (pos + 1) & (N - 1);
      ringL[rpos] = l; ringR[rpos] = r; rpos = (rpos + 1) & (AudioFrame::NW - 1);
      sumL += l * l; sumR += r * r;
      if (++fill >= HOP) { fill = 0; analyse(out); fresh = true; sumL = sumR = 0; }
    }
    return fresh;
  }

 private:
  float* mem = nullptr;
  float *hist = nullptr, *re = nullptr, *im = nullptr, *win = nullptr, *cs = nullptr, *pw = nullptr;
  uint16_t* bitrev = nullptr;
  float edge[AudioFrame::NB + 1], tilt[AudioFrame::NB];
  int pos = 0, fill = 0;
  float dcL = 0, dcR = 0, sumL = 0, sumR = 0;
  float specPeak = -40.f, lvPeak = 20.f, noise = 30.f, ampPeak = 1000.f, bassAvg = 0, bassPrev = 0, sinceBeat = 1.f, beat = 0;
  uint32_t seq = 0, beats = 0;
  float ringL[AudioFrame::NW] = {0}, ringR[AudioFrame::NW] = {0};
  int rpos = 0;
  // pitch (YIN on the last 1024 samples halved to 24 kHz)
  static const int PW = 256, PMAX = 256;
  float *dec = nullptr, *yd = nullptr;  // pitch scratch (in mem)
  float pitchHz = 0, pitchC = 0;
  // handclaps: a sudden burst of treble well above the room's recent level
  float hfAvg = 0, quietAvg = 0, sinceClap = 10.f, firstClapAt = -10.f, clock = 0;
  uint32_t claps = 0, doubleClaps = 0;

  void detectPitch(float gate) {
    if (gate < 0.3f) { pitchC *= 0.8f; if (pitchC < 0.1f) pitchHz = 0; return; }
    for (int i = 0; i < PW + PMAX; i++) {  // oldest first
      int k = pos + 2 * i;
      dec[i] = 0.5f * (hist[k & (N - 1)] + hist[(k + 1) & (N - 1)]);
    }
    const float sr = rate * 0.5f;
    const int tmin = (int)(sr / 2400.f), tmax = PMAX - 1;  // 2.4 kHz .. ~94 Hz
    float run = 0;
    yd[0] = 1.f;
    int best = -1;
    for (int t = 1; t <= tmax; t++) {
      float d = 0;
      for (int j = 0; j < PW; j++) { float e = dec[j] - dec[j + t]; d += e * e; }
      run += d;
      yd[t] = run > 0 ? d * t / run : 1.f;
      if (best < 0 && t > tmin + 1 && yd[t - 1] < 0.15f && yd[t - 1] <= yd[t] && yd[t - 1] <= yd[t - 2]) best = t - 1;
    }
    if (best < 0) { pitchC *= 0.7f; if (pitchC < 0.1f) pitchHz = 0; return; }
    float a = yd[best - 1], b = yd[best], c = yd[best + 1], den = a - 2.f * b + c;
    float tau = best + (fabsf(den) > 1e-9f ? 0.5f * (a - c) / den : 0.f);
    pitchHz = sr / tau;
    pitchC = clamp01(1.f - b / 0.15f) * 0.5f + 0.5f;
  }

  void fft() {
    for (int i = 0; i < N; i++) { int j = bitrev[i]; if (j > i) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
    for (int len = 2; len <= N; len <<= 1) {
      int half = len >> 1, step = N / len;
      for (int i = 0; i < N; i += len)
        for (int k = 0; k < half; k++) {
          float wr = cs[k * step], wi = cs[N / 2 + k * step];
          int a = i + k, b = a + half;
          float xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr;
          re[b] = re[a] - xr; im[b] = im[a] - xi;
          re[a] += xr; im[a] += xi;
        }
    }
  }
  static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
  void analyse(AudioFrame& o) {
    const float dtHop = HOP / rate;
    // loudness of the last hop, and whether there's anything above the room's background
    const float rmsL = sqrtf(sumL / HOP), rmsR = sqrtf(sumR / HOP), rms = 0.5f * (rmsL + rmsR);
    if (rms < noise) noise += (rms - noise) * 0.2f;
    else noise *= 1.f + 0.04f * dtHop;  // creeps up slowly (about 0.35 dB a second), so music isn't mistaken for it
    if (noise < 4.f) noise = 4.f;
    if (noise > 400.f) noise = 400.f;
    const float g = smoothstepf(noise * 1.6f, noise * 4.f, rms);
    // spectrum
    for (int i = 0; i < N; i++) { re[i] = hist[(pos + i) & (N - 1)] * win[i]; im[i] = 0; }
    fft();
    const float sc = 1.f / ((float)N * N);
    for (int k = 0; k < N / 2; k++) pw[k] = (re[k] * re[k] + im[k] * im[k]) * sc;
    float db[AudioFrame::NB], mx = -200.f;
    for (int b = 0; b < AudioFrame::NB; b++) {
      float lo = edge[b], hi = edge[b + 1], p;
      if (hi - lo < 1.f) {  // narrower than a bin: read between bins
        float c = 0.5f * (lo + hi);
        int k = (int)c; float f = c - k;
        p = pw[k] * (1.f - f) + pw[k + 1 < N / 2 ? k + 1 : k] * f;
      } else {
        int k0 = (int)ceilf(lo), k1 = (int)floorf(hi);
        if (k1 >= N / 2) k1 = N / 2 - 1;
        p = 0; int c = 0;
        for (int k = k0; k <= k1; k++) { p += pw[k]; c++; }
        p = c ? p / c : pw[k0 < N / 2 ? k0 : N / 2 - 1];
      }
      db[b] = 10.f * log10f(p + 1e-9f) + tilt[b];  // tilted up 3 dB an octave, so treble shows
      if (db[b] > mx) mx = db[b];
    }
    specPeak = mx > specPeak ? mx : specPeak - 4.f * dtHop;  // follows the loudest, sinks back slowly
    const float range = 42.f, floorDb = specPeak - range;
    float bass = 0, mid = 0, treble = 0; int nb = 0, nm = 0, nt = 0;
    for (int b = 0; b < AudioFrame::NB; b++) {
      float v = clamp01((db[b] - floorDb) / range) * g;
      o.bands[b] = v;
      float fc = 40.f * powf(400.f, (b + 0.5f) / AudioFrame::NB);
      if (fc < 250.f) { bass += v; nb++; } else if (fc < 2000.f) { mid += v; nm++; } else { treble += v; nt++; }
    }
    o.bass = nb ? bass / nb : 0; o.mid = nm ? mid / nm : 0; o.treble = nt ? treble / nt : 0;
    // levels (dB against the loudest lately)
    const float lv = 20.f * log10f(rms + 1e-3f);
    lvPeak = lv > lvPeak ? lv : lvPeak - 2.f * dtHop;
    o.level = clamp01((lv - (lvPeak - 30.f)) / 30.f) * g;
    o.levelL = clamp01((20.f * log10f(rmsL + 1e-3f) - (lvPeak - 30.f)) / 30.f) * g;
    o.levelR = clamp01((20.f * log10f(rmsR + 1e-3f) - (lvPeak - 30.f)) / 30.f) * g;
    // beats: a jump in the low end against its recent average
    float be = 0;
    const float binHz = rate / N;
    for (int k = (int)(40.f / binHz); k <= (int)(160.f / binHz) + 1; k++) be += pw[k];
    sinceBeat += dtHop;
    beat *= expf(-dtHop / 0.12f);
    if (be > 1.5f * bassAvg && be > bassPrev && sinceBeat > 0.28f && g > 0.5f) { beat = 1.f; beats++; sinceBeat = 0; }
    bassAvg += (be - bassAvg) * (1.f - expf(-dtHop / 1.2f));
    bassPrev = be;
    o.beat = beat; o.beats = beats;
    // waveform: start on a rising edge so it holds still, scaled to the loudest lately
    float pk = 0;
    for (int i = 0; i < N; i++) { float a = fabsf(hist[i]); if (a > pk) pk = a; }
    ampPeak = pk > ampPeak ? pk : ampPeak * (1.f - 0.5f * dtHop);
    if (ampPeak < 50.f) ampPeak = 50.f;
    int start = N - AudioFrame::NW - 1;
    for (int i = N - AudioFrame::NW - 1; i > N / 2 - AudioFrame::NW; i--) {
      float a = hist[(pos + i - 1) & (N - 1)], b = hist[(pos + i) & (N - 1)];
      if (a < 0 && b >= 0) { start = i; break; }
    }
    for (int i = 0; i < AudioFrame::NW; i++) o.wave[i] = hist[(pos + start + i) & (N - 1)] / ampPeak * g;
    for (int i = 0; i < AudioFrame::NW; i++) {
      int k = (rpos + i) & (AudioFrame::NW - 1);
      o.xl[i] = ringL[k] / ampPeak * g; o.xr[i] = ringR[k] / ampPeak * g;
    }
    detectPitch(g);
    o.pitch = pitchHz; o.pitchConf = pitchHz > 0 ? pitchC : 0.f;
    // handclaps: treble (2 - 8 kHz) jumps far above its recent average, in an otherwise quiet room
    {
      float hf = 0;
      for (int k = (int)(2000.f / binHz); k <= (int)(8000.f / binHz); k++) hf += pw[k];
      clock += dtHop; sinceClap += dtHop;
      const bool quiet = quietAvg < noise * 3.f;  // no music playing
      if (hf > 12.f * hfAvg + 1e-9f && rms > noise * 6.f && quiet && sinceClap > 0.1f) {
        claps++;
        if (clock - firstClapAt > 0.12f && clock - firstClapAt < 0.6f) { doubleClaps++; firstClapAt = -10.f; }
        else firstClapAt = clock;
        sinceClap = 0;
      }
      hfAvg += (hf - hfAvg) * (1.f - expf(-dtHop / 0.4f));
      // the room's level, ignoring the short bursts themselves
      if (sinceClap > 0.15f) quietAvg += (rms - quietAvg) * (1.f - expf(-dtHop / 1.5f));
      o.claps = claps; o.doubleClaps = doubleClaps;
    }
    o.seq = ++seq;
  }
};

}  // namespace fx
