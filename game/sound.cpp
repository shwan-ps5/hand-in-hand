#include "sound.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace sound {
namespace {
constexpr float kTau = 6.2831853f, kDt = 1.0f / kRate;
struct Cmd { Kind k; float gain, pan, hz, delay; };
struct Voice { Cmd c; float t = 0, a = 0, b = 0, low = 0, band = 0; bool on = false; };
struct Bus {
  Cmd ring[256];
  std::atomic<unsigned> head{0}, tail{0};
  Voice v[48];
  uint32_t seed = 77;
  float noise() { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return (int32_t)seed / 2147483648.0f; }
  void push(const Cmd &c) {
    const unsigned h = head.load(std::memory_order_relaxed);
    if (h - tail.load(std::memory_order_acquire) >= 256) return;
    ring[h % 256] = c, head.store(h + 1, std::memory_order_release);
  }
  void take() {
    unsigned t = tail.load(std::memory_order_relaxed);
    for (; t != head.load(std::memory_order_acquire); t++) {
      Voice *best = &v[0];
      for (Voice &x : v) { if (!x.on) { best = &x; break; } if (x.t > best->t) best = &x; }
      *best = Voice(), best->c = ring[t % 256], best->on = true, best->t = -best->c.delay;
    }
    tail.store(t, std::memory_order_release);
  }
} tv;
std::atomic<float> vol{0.8f}, bladeSpeed[2], bladeTurn[2], bladePan[2];
float bs[2], bt[2], bl[2], bb[2], bw[2];

float decay(float t, float s) { return std::exp(-t / s); }
float swell(float t, float a, float b) { return t < a ? t / a : t < b ? 0.5f + 0.5f * std::cos(3.14159f * (t - a) / (b - a)) : 0; }
// one sample of a voice; clears `on` when it is over
float run(Bus &bus, Voice &v) {
  const float t = v.t;
  v.t += kDt;
  if (t < 0) return 0;
  auto osc = [&](float &p, float hz) { p += hz * kDt; p -= std::floor(p); return std::sin(kTau * p); };
  auto filter = [&](float x, float hz, float q) { const float f = 2 * std::sin(3.14159f * std::min(hz, 7000.0f) * kDt); v.low += f * v.band; v.band += f * (x - v.low - q * v.band); return v.band; };
  auto end = [&](float s) { if (t > s) v.on = false; };
  const float hz = v.c.hz;
  switch (v.c.k) {
    case Bass: end(1.4f); return (osc(v.a, hz) + 0.3f * osc(v.b, hz * 2)) * decay(t, 0.45f) * std::min(1.0f, t * 400) * 0.6f;
    case Chord: end(1.0f); return (osc(v.a, hz) + 0.25f * osc(v.b, hz * 3) * decay(t, 0.08f)) * decay(t, 0.28f) * std::min(1.0f, t * 500) * 0.32f;
    case Flute: { end(1.5f); const float vib = 1 + 0.006f * std::sin(t * 32) * std::min(1.0f, t * 3); return (osc(v.a, hz * vib) + 0.18f * osc(v.b, 2 * hz * vib) + 0.05f * bus.noise()) * swell(t, 0.07f, 1.5f) * 0.32f; }
    case Click: end(0.06f); return osc(v.a, hz ? hz : 1400) * decay(t, 0.012f) * 0.5f;
    case Bell: end(3); return (osc(v.a, hz) + 0.5f * osc(v.b, hz * 2.76f) * decay(t, 0.25f)) * decay(t, 0.8f) * std::min(1.0f, t * 600) * 0.4f;
    case Box: end(2.6f); return (osc(v.a, hz) + 0.35f * osc(v.b, hz * 4.02f) * decay(t, 0.12f)) * decay(t, 0.6f) * std::min(1.0f, t * 900) * 0.42f;
    case Crack: { end(0.7f); const float f = 900 * decay(t, 0.09f) + 170; return (osc(v.a, f) * decay(t, 0.12f) + filter(bus.noise(), 2200, 0.5f) * decay(t, 0.03f)) * 0.8f; }  // ice sings downwards
    case Splash: end(1.1f); return filter(bus.noise(), 1500 - 900 * t, 0.7f) * swell(t, 0.03f, 1.1f) * 0.7f;
    case Whoosh: end(0.6f); return filter(bus.noise(), 500 + 1500 * std::sin(t * 5.2f), 0.5f) * swell(t, 0.2f, 0.6f) * 0.5f;
    case Honk: end(0.32f); return filter(osc(v.a, 330 + 60 * std::sin(t * 9)) > 0.3f ? 1.0f : -0.4f, 1100, 0.25f) * swell(t, 0.04f, 0.32f) * 0.4f;
    case Soft: end(0.3f); return filter(bus.noise(), 380, 0.8f) * swell(t, 0.02f, 0.3f) * 0.8f;
  }
  return 0;
}
// a small wooden room: four combs a side
struct Comb { float buf[2600] = {}; int n = 1500, i = 0; float low = 0; float go(float x) { const float y = buf[i]; low += (y - low) * 0.35f; buf[i] = x + low * 0.78f; if (++i >= n) i = 0; return y; } } combs[2][4];
}  // namespace

void play(Kind k, float gain, float pan, float hz, float delay) { tv.push({k, gain, std::clamp(pan, -1.0f, 1.0f), hz, delay}); }
void note(Kind k, int midi, float gain, float pan, float delay) { play(k, gain, pan, 440 * std::pow(2.0f, (midi - 69) / 12.0f), delay); }
void skate(int who, float speed, float turn, float pan) { bladeSpeed[who] = speed, bladeTurn[who] = turn, bladePan[who] = pan; }
void volume(float v) { vol = v; }

void fill(float *out, int frames) {
  static const int len[4] = {1777, 1913, 2251, 2473};
  for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) combs[c][k].n = len[k] + 31 * c;
  tv.take();
  const float g = vol;
  for (int i = 0; i < frames; i++) {
    float l = 0, r = 0;
    for (Voice &v : tv.v) if (v.on) { const float s = run(tv, v) * v.c.gain; l += s * std::sqrt(0.5f - 0.45f * v.c.pan), r += s * std::sqrt(0.5f + 0.45f * v.c.pan); }
    float wl = 0, wr = 0;
    for (int k = 0; k < 4; k++) wl += combs[0][k].go(l), wr += combs[1][k].go(r);
    l += 0.13f * wl, r += 0.13f * wr;
    for (int k = 0; k < 2; k++) {  // a blade: a thin hiss that opens with speed, a rasp when it turns
      bs[k] += (bladeSpeed[k] - bs[k]) * 0.0004f, bt[k] += (bladeTurn[k] - bt[k]) * 0.0006f, bw[k] += kDt * (1.2f + 1.5f * bs[k]);
      const float x = tv.noise(), f = 0.10f + 0.28f * bs[k];
      bl[k] += f * bb[k], bb[k] += f * (x - bl[k] - 0.7f * bb[k]);
      const float s = bb[k] * (0.030f * bs[k] * (0.7f + 0.3f * std::sin(kTau * bw[k])) + 0.085f * bt[k] * bs[k]), p = bladePan[k];
      l += s * std::sqrt(0.5f - 0.45f * p), r += s * std::sqrt(0.5f + 0.45f * p);
    }
    out[2 * i] = std::tanh(l * g), out[2 * i + 1] = std::tanh(r * g);
  }
}
}  // namespace sound
