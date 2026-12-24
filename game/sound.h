#pragma once
namespace sound {
constexpr int kRate = 48000;
enum Kind { Bass, Click, Chord, Flute, Bell, Box, Crack, Splash, Whoosh, Honk, Soft };
void play(Kind k, float gain, float pan = 0, float hz = 0, float delay = 0);
void note(Kind k, int midi, float gain, float pan, float delay);
void skate(int who, float speed, float turn, float pan);  // the blades: 0..1 each, every frame
void volume(float v);

void fill(float *out, int frames);
}  // namespace sound
