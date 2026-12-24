#include "pond.h"

#include <algorithm>

namespace pond {
const std::vector<Level> &levels() {
  static const std::vector<Level> all = {
#include "levels.inc"
  };
  return all;
}
namespace {
int cell(P p) {
  const int x = (int)((p.x + 16) / kCell), y = (int)((p.y + 9) / kCell);
  return x < 0 || y < 0 || x >= kGw || y >= kGh ? -1 : y * kGw + x;
}
}  // namespace

void Pond::start(const Level &l) {
  const float keep = life;
  *this = Pond();
  life = keep;
  lamps = l.lamps, rocks = l.rocks, thin = l.thin, snow = l.snow, children = l.children;
  for (P s : l.swans) swans.push_back({s});
  for (size_t i = 0; i < children.size(); i++) { children[i].at = children[i].a; Lamp c; c.at = children[i].a, c.child = (int)i; lamps.push_back(c); }
  left = (int)lamps.size();
  skater[0].at = {-0.5f, 6.4f}, skater[1].at = {0.5f, 6.4f}, skater[1].face = -1;
  for (Skater &s : skater) s.line.push_back({{0, 6.4f}, 0, false});  // they set off from one spot: no gap in a loop begun together
  wall.assign(kGw * kGh, 0), inside.assign(kGw * kGh, 0);
}

void Pond::draw(P a, P b) {
  const int n = std::max(1, (int)(len(b - a) / (kCell * 0.5f)));
  for (int i = 0; i <= n; i++) {
    const P p = a + (b - a) * (i / (float)n);
    // three cells wide: a loop that all but meets is a loop
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { const int c = cell({p.x + dx * kCell, p.y + dy * kCell}); if (c >= 0) wall[c] = 1; }
  }
}

void Pond::loopsNow(std::vector<Event> &out) {
  std::fill(wall.begin(), wall.end(), 0);
  for (const Skater &s : skater) {
    for (size_t i = 1; i < s.line.size(); i++) if (s.line[i].pen) draw(s.line[i - 1].at, s.line[i].at);
    if (!s.line.empty()) draw(s.line.back().at, s.at);
  }
  if (joined) draw(skater[0].at, skater[1].at);  // arms close a loop too
  std::vector<int> seen(kGw * kGh, -1), q;
  for (size_t i = 0; i < lamps.size(); i++) {
    const int from = cell(lamps[i].at);
    if (lamps[i].lit || from < 0 || wall[from] || seen[from] >= 0) continue;
    // everything that can be reached from the lamp without crossing a line; open if that is the edge of the world
    bool open = false;
    q.assign(1, from), seen[from] = (int)i;
    for (size_t k = 0; k < q.size(); k++) {
      const int c = q[k], x = c % kGw, y = c / kGw;
      if (x == 0 || y == 0 || x == kGw - 1 || y == kGh - 1) { open = true; continue; }
      for (int n : {c - 1, c + 1, c - kGw, c + kGw}) if (!wall[n] && seen[n] < 0) seen[n] = (int)i, q.push_back(n);
    }
    if (open) continue;
    auto in = [&](P p) { const int c = cell(p); return c >= 0 && seen[c] == (int)i; };
    bool swan = false;
    for (size_t s = 0; s < swans.size(); s++) if (in(swans[s].at)) { swan = true; if (swans[s].awake <= 0) out.push_back({Event::Swan, swans[s].at, 1, (int)s}); swans[s].awake = 2.5f; }
    if (swan) continue;
    int caught = 0;
    for (Lamp &l : lamps) {
      if (l.lit || !in(l.at)) continue;
      bool whole = true;
      if (l.group) for (const Lamp &m : lamps) if (m.group == l.group && !m.lit && !in(m.at)) whole = false;
      if (whole) l.since = -1, caught++;  // marked; lit below, when every lamp of its kind has been looked at
    }
    if (!caught) continue;
    for (size_t k = 0; k < lamps.size(); k++) if (lamps[k].since < 0) lamps[k].lit = true, lamps[k].since = 0, left--, out.push_back({Event::Lit, lamps[k].at, 1, (int)(lamps.size() - left - 1)});
    for (int c : q) inside[c] = 255;
    loops++, out.push_back({Event::Closed, lamps[i].at, (float)caught});
  }
}

void Pond::update(float dt, const P (&stick)[2], bool hands, std::vector<Event> &out) {
  dt = std::min(dt, 0.05f);
  if (!done) clock += dt;
  for (Lamp &l : lamps) if (l.lit) l.since += dt;
  for (Swan &s : swans) s.awake = std::max(0.0f, s.awake - dt);
  for (Child &c : children) {
    c.t += dt * c.speed / std::max(0.1f, len(c.b - c.a));
    const float u = 0.5f - 0.5f * std::cos(c.t * 3.14159f);
    const P was = c.at;
    c.at = c.a + (c.b - c.a) * u, c.dir = c.at - was;
  }
  for (Lamp &l : lamps) if (l.child >= 0) l.at = children[l.child].at;

  const int steps = 4;
  const float h = dt / steps;
  for (int n = 0; n < steps; n++) {
    for (int i = 0; i < 2; i++) {
      Skater &s = skater[i];
      if (s.wet > 0) { s.vel = {}; continue; }
      P in = stick[i];
      float l = len(in);
      if (l < 0.12f) in = {}, l = 0;
      if (l > 1) in = in * (1 / l), l = 1;
      const float v = len(s.vel);
      if (l > 0) {
        // an edge turns the way you go without costing much speed; a push adds to it
        const P want = in * kTop;
        const P d = want - s.vel;
        const float dl = len(d), most = (v > 0.5f && (s.vel.x * in.x + s.vel.y * in.y) > 0 ? 12.0f : 9.0f) * h;
        s.vel = s.vel + d * (dl > 0 ? std::min(1.0f, most / dl) : 0);
      } else
        s.vel = s.vel * std::exp(-0.35f * h);  // ice: it goes on
      s.at = s.at + s.vel * h;
    }
    if (joined) {  // arms: as far apart as kArms, and nobody slower or faster along them
      Skater &a = skater[0], &b = skater[1];
      P d = b.at - a.at;
      const float l = std::max(0.01f, len(d));
      d = d * (1 / l);
      const float fix = (l - kArms) * std::min(1.0f, 14 * h), along = (b.vel.x - a.vel.x) * d.x + (b.vel.y - a.vel.y) * d.y;
      a.at = a.at + d * (fix / 2), b.at = b.at - d * (fix / 2);
      a.vel = a.vel + d * (along / 2), b.vel = b.vel - d * (along / 2);
    }
    for (Skater &s : skater) {
      if (s.wet > 0) continue;
      if (!onIce(s.at, 0.3f)) {  // the bank: a soft way back
        const P n0 = {std::pow(s.at.x / 14.6f, 3.0f), std::pow((s.at.y - 0.4f) / 7.2f, 3.0f) * 2};
        const P u = n0 * (1 / std::max(0.01f, len(n0)));
        const float into = s.vel.x * u.x + s.vel.y * u.y;
        if (into > 0) { if (into > 2.5f) out.push_back({Event::Bump, s.at, into / kTop}); s.vel = s.vel - u * (into * 1.25f); }
        for (int k = 0; k < 40 && !onIce(s.at, 0.3f); k++) s.at = s.at - u * 0.02f;
      }
      for (const Disc &r : rocks) {
        P d = s.at - r.at;
        const float l = std::max(0.01f, len(d)), gap = l - r.r - 0.35f;
        if (gap >= 0) continue;
        d = d * (1 / l), s.at = s.at - d * gap;
        const float into = -(s.vel.x * d.x + s.vel.y * d.y);
        if (into > 0) { if (into > 2.5f) out.push_back({Event::Bump, s.at, into / kTop}); s.vel = s.vel + d * (into * 1.25f); }
      }
    }
  }

  const bool can = skater[0].wet <= 0 && skater[1].wet <= 0;
  if (joined && (!hands || !can)) joined = false, out.push_back({Event::Part, (skater[0].at + skater[1].at) * 0.5f, len(skater[0].vel) / kTop});
  else if (!joined && hands && can && len(skater[0].at - skater[1].at) < kReach) joined = true, out.push_back({Event::Join, (skater[0].at + skater[1].at) * 0.5f});

  for (int i = 0; i < 2; i++) {
    Skater &s = skater[i];
    if (s.wet > 0) {
      if ((s.wet -= dt) <= 0) s.at = {i ? 1.0f : -1.0f, 6.6f}, s.vel = {}, s.line.clear();
      continue;
    }
    const float v = len(s.vel);
    if (std::fabs(s.vel.x) > 0.4f) s.face = s.vel.x > 0 ? 1.0f : -1.0f;
    s.lean += (std::clamp(s.vel.x / kTop, -1.0f, 1.0f) - s.lean) * std::min(1.0f, dt * 8), s.push += v * dt;
    // thin ice: fine to cross, not to stand on. two seconds of warning
    bool weak = false;
    for (const Disc &t : thin) weak |= len(s.at - t.at) < t.r;
    if (weak && v < kSlow) {
      const float was = s.slow;
      s.slow += dt;
      if (was < 0.35f && s.slow >= 0.35f) out.push_back({Event::Crack, s.at, 0.5f});
      if (was < 1.2f && s.slow >= 1.2f) out.push_back({Event::Crack, s.at, 1});
      if (s.slow > 2) s.wet = 1.6f, s.slow = 0, splashes++, out.push_back({Event::Splash, s.at});
    } else
      s.slow = std::max(0.0f, s.slow - dt * 2);
    for (Mark &m : s.line) {
      float k = 1;
      for (const Disc &d : snow) if (len(m.at - d.at) < d.r) k = 2.6f;  // falling snow covers a line sooner
      m.age += dt * k;
    }
    // marks in the snow go first, from the middle of the line: what follows a gone mark is not joined to it
    for (size_t k = 0; k < s.line.size();) {
      if (s.line[k].age <= life) { k++; continue; }
      if (k + 1 < s.line.size()) s.line[k + 1].pen = false;
      s.line.erase(s.line.begin() + k);
    }
    if (s.line.empty() || len(s.line.back().at - s.at) > 0.16f) s.line.push_back({s.at, 0, !s.line.empty() && s.line.back().age < 0.5f});
  }
  if (!done && (look += dt) > 0.05f) {
    look = 0, loopsNow(out);
    if (!left && !endless) done = true, out.push_back({Event::Done, (skater[0].at + skater[1].at) * 0.5f});
  }
}
}  // namespace pond
