// every sound: is heard, does not clip or blow up, and ends.
#include <cmath>
#include <cstdio>
#include "../game/sound.h"
int main() {
  static const char *n[] = {"bass", "click", "chord", "flute", "bell", "box", "crack", "splash", "whoosh", "honk", "soft"};
  int bad = 0;
  sound::volume(0.8f);
  static float b[512];
  for (int k = 0; k < 11; k++) {
    sound::play((sound::Kind)k, 0.8f, 0, k == sound::Bass ? 98 : k == sound::Click ? 0 : 523);
    float peak = 0, tail = 0, sum = 0;
    const int blocks = 6 * sound::kRate / 256;
    for (int i = 0; i < blocks; i++) {
      sound::fill(b, 256);
      for (float x : b) { if (!(std::fabs(x) <= 1)) bad++; peak = std::fmax(peak, std::fabs(x)), sum += x * x; if (i > blocks - 40) tail = std::fmax(tail, std::fabs(x)); }
    }
    const bool ok = peak > 0.03f && peak < 0.97f && tail < 0.003f;
    std::printf("%-7s peak %.3f energy %7.1f left after 6 s %.5f %s\n", n[k], peak, sum, tail, ok ? "" : "<-- FAIL"), bad += !ok;
  }
  std::puts(bad ? "FAILED" : "sounds: all passed");
  return bad != 0;
}
