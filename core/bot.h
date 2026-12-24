#pragma once
// Skates the loops the levels carry, one half each. For the tests and the title's show. alone: the second skater stands still (can one person with one stick do it?)
#include <algorithm>

#include "pond.h"
namespace pond {
struct Bot {
  bool alone = false;
  int ring = 0;
  float turned[2] = {0, 0}, last[2] = {0, 0}, tried = 0;
  bool on[2] = {false, false};
  static bool solved(const Pond &p, const Ring &r) {
    for (const Lamp &l : p.lamps) {
      const P c = r.child >= 0 ? p.children[r.child].at : P{r.x, r.y};
      if (r.child >= 0 ? l.child == r.child : l.child < 0 && std::pow((l.at.x - c.x) / r.rx, 2.0f) + std::pow((l.at.y - c.y) / r.ry, 2.0f) < 1) if (!l.lit) return false;
    }
    return true;
  }
  static P centre(const Pond &p, const Ring &r) { return r.child >= 0 ? p.children[r.child].at : P{r.x, r.y}; }
  void sticks(const Pond &p, const Level &l, float dt, P (&out)[2]) {
    out[0] = out[1] = {};
    int now = 0;
    while (now < (int)l.rings.size() && solved(p, l.rings[now])) now++;
    if (now >= (int)l.rings.size()) return;
    if (now != ring) ring = now, on[0] = on[1] = false, tried = 0;
    const Ring r = l.rings[ring];
    const P c = centre(p, r);
    tried += dt;
    for (int i = 0; i < (alone ? 1 : 2); i++) {
      const Skater &s = p.skater[i];
      const float a = std::atan2((s.at.y - c.y) / r.ry, (s.at.x - c.x) / r.rx), d = std::hypot((s.at.x - c.x) / r.rx, (s.at.y - c.y) / r.ry);
      float ahead = a + std::min(0.9f, 0.25f + 1.3f / std::hypot(r.rx * std::sin(a), r.ry * std::cos(a))) * (i ? -1 : 1);  // one each way round: they meet on the far side
      if (d > 1.6f && !alone) ahead = i ? 0.0f : 3.14159f;  // from afar: each to an own side
      P goal = {c.x + r.rx * std::cos(ahead), c.y + r.ry * std::sin(ahead)};
      for (const Disc &k : p.rocks) {  // round a rock on the way
        const P to = goal - s.at, q = k.at - s.at;
        const float tl = std::max(0.01f, len(to)), along = (q.x * to.x + q.y * to.y) / tl, off = (q.x * to.y - q.y * to.x) / tl;
        if (along > 0 && along < std::min(tl, 4.0f) && std::fabs(off) < k.r + 0.6f) goal = k.at + P{-to.y, to.x} * ((off > 0 ? 1.0f : -1.0f) * (k.r + 1.2f) / tl);
      }
      const P v = goal - s.at - s.vel * 0.12f;
      const float m = std::max(0.01f, len(v));
      out[i] = v * (std::min(1.0f, 0.55f + m * 0.2f) / m);
    }
  }
};
}  // namespace pond
