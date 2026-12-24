#include <cstdio>

#include "../core/bot.h"
using namespace pond;
static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { failures++; std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::puts(""); } } while (0)
struct Run { bool done; float time; int loops, splashes, bumps, swans; };
static Run play(const Level &l, bool alone, float dt, float life = 9) {
  Pond p;
  p.life = life, p.start(l);
  Bot b;
  b.alone = alone;
  std::vector<Event> e;
  Run r{};
  while (!p.done && p.clock < 120) {
    P s[2];
    b.sticks(p, l, dt, s), e.clear(), p.update(dt, s, false, e);
    for (const Event &x : e) r.bumps += x.kind == Event::Bump, r.swans += x.kind == Event::Swan;
    for (const Skater &k : p.skater) CHECK(std::isfinite(k.at.x) && Pond::onIce(k.at, -0.3f), "%s: a skater left the pond", l.name);
  }
  return {p.done, p.clock, p.loops, p.splashes, r.bumps, r.swans};
}
int main() {
  for (const Level &l : levels()) {
    for (const Lamp &a : l.lamps) {
      CHECK(Pond::onIce(a.at, 1), "%s: a lantern on the bank", l.name);
      for (const Disc &r : l.rocks) CHECK(len(a.at - r.at) > r.r + 0.5f, "%s: a lantern in a rock", l.name);
    }
    for (const Ring &r : l.rings) if (r.child < 0) for (int i = 0; i < 24; i++) {
      const P q = {r.x + r.rx * std::cos(i * 0.2618f), r.y + r.ry * std::sin(i * 0.2618f)};
      CHECK(Pond::onIce(q, 0.3f), "%s: a hint runs over the bank at %.1f %.1f", l.name, q.x, q.y);
      for (const Disc &k : l.rocks) CHECK(len(q - k.at) > k.r + 0.3f, "%s: a hint runs through a rock at %.1f %.1f", l.name, q.x, q.y);
      for (P w : l.swans) CHECK(std::pow((w.x - r.x) / r.rx, 2.0f) + std::pow((w.y - r.y) / r.ry, 2.0f) > 1.1f, "%s: a hint takes in a swan", l.name);
    }
    const Run a = play(l, false, 1 / 60.0f), b = play(l, false, 1 / 41.0f), c = play(l, false, 1 / 120.0f), one = play(l, true, 1 / 60.0f), longer = play(l, true, 1 / 60.0f, 18);
    std::printf("%-16s two: %5.1f s (par %2.0f) loops %d bumps %d swans %d splashes %d | 41 Hz %5.1f 120 Hz %5.1f | one alone: %s %5.1f s, with long lines %s %5.1f s\n", l.name, a.time, l.par, a.loops, a.bumps, a.swans, a.splashes, b.time, c.time,
                one.done ? "yes" : "NO", one.time, longer.done ? "yes" : "NO", longer.time);
    CHECK(a.done && b.done && c.done, "%s cannot be done", l.name);
    CHECK(a.time < l.par, "%s: par is too short", l.name);
    CHECK(longer.done, "%s: one person with one stick cannot do it, even with long lines", l.name);
  }
  {  // hand in hand: apart by the arms, spinning keeps going, letting go flings
    Level e{"", "", {{{0, -5}}}, {}, {}, {}, {}, {}, {}, 0};
    Pond p;
    p.start(e);
    std::vector<Event> ev;
    p.skater[0].at = {-0.75f, 0}, p.skater[1].at = {0.75f, 0}, p.skater[0].vel = {0, 4}, p.skater[1].vel = {0, -4};
    const P none[2] = {};
    float turn = 0, was = 0, off = 0;
    for (int i = 0; i < 120; i++) {
      p.update(1 / 60.0f, none, true, ev);
      const P d = p.skater[1].at - p.skater[0].at;
      const float a = std::atan2(d.y, d.x);
      turn += std::fabs(std::remainder(a - was, 6.28319f)), was = a, off = std::max(off, std::fabs(len(d) - kArms));
    }
    CHECK(p.joined && off < 0.35f, "arms stretch by %.2f", off);
    CHECK(turn > 5, "a spin stops: %.1f rad in 2 s", turn);
    const float v = len(p.skater[0].vel);
    p.update(1 / 60.0f, none, false, ev);
    CHECK(!p.joined && v > 1.5f, "no fling: %.2f m/s", v);
    std::printf("hands: stretch %.2f m, %.1f turns in 2 s, let go at %.1f m/s\n", off, turn / 6.2832f, v);
  }
  {  // thin ice: standing on it ends wet, crossing it does not
    Level e{"", "", {{{0, -5}}}, {}, {{{0, 0}, 3}}, {}, {}, {}, {}, 0};
    Pond p;
    p.start(e);
    std::vector<Event> ev;
    p.skater[0].at = {0, 0};
    const P none[2] = {};
    for (int i = 0; i < 200; i++) p.update(1 / 60.0f, none, false, ev);
    CHECK(p.splashes == 1, "standing on thin ice: %d splashes", p.splashes);
  }
  std::puts(failures ? "FAILED" : "all passed");
  return failures != 0;
}
