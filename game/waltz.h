#pragma once
// The waltz: sixteen bars in G, made for this game. It grows with the lights: bass, then chords, then the music box, then a flute.
#include "sound.h"
namespace waltz {
constexpr float kBeat = 0.47f;
struct Bar { int bass, a, b, c; int tune[3]; };  // midi; tune: one note a beat, 0 = the last one goes on
constexpr Bar kBars[16] = {
    {43, 59, 62, 67, {71, 0, 74}}, {43, 59, 62, 67, {79, 0, 0}},  {40, 59, 64, 67, {78, 0, 76}}, {40, 59, 64, 67, {71, 0, 0}},
    {48, 60, 64, 67, {72, 0, 76}}, {45, 60, 64, 69, {81, 0, 79}}, {38, 60, 62, 66, {78, 0, 0}},  {38, 60, 62, 66, {74, 0, 0}},
    {43, 59, 62, 67, {71, 0, 74}}, {47, 59, 62, 67, {79, 0, 81}}, {40, 59, 64, 67, {83, 0, 81}}, {48, 60, 64, 67, {79, 0, 76}},
    {38, 59, 62, 67, {74, 0, 79}}, {38, 60, 62, 66, {81, 0, 78}}, {43, 59, 62, 67, {79, 0, 0}},  {43, 59, 62, 67, {0, 0, 0}}};
struct Player {
  float t = 0;
  int beat = 0;
  // full: 0..1, how much of the band plays
  void update(float dt, float full, float gain) {
    if ((t -= dt) > 0) return;
    t += kBeat;
    const Bar &b = kBars[beat / 3 % 16];
    const int n = beat % 3;
    if (n == 0) sound::note(sound::Bass, b.bass, gain * 0.55f, -0.1f, 0);
    else if (full > 0.2f) { const int c[3] = {b.a, b.b, b.c}; for (int i = 0; i < 3; i++) sound::note(sound::Chord, c[i], gain * 0.30f, 0.3f * (i - 1), 0.012f * i); }
    if (b.tune[n] && full > 0.45f) sound::note(sound::Box, b.tune[n], gain * 0.42f, 0.15f, 0);
    if (b.tune[n] && full > 0.8f) sound::note(sound::Flute, b.tune[n] - 12, gain * 0.34f, -0.25f, 0.02f);
    beat++;
  }
};
}  // namespace waltz
