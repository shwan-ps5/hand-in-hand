#pragma once
// Two skaters on a pond at night. platform-free. A skate leaves a line that glows for a while; the lines of both together count. When they close round
// a lantern it lights. Lanterns of one kind (group > 0) must be inside one loop together; a loop with a sleeping swan in it does not count.
// U: metres, seconds. The pond: x -16..16, y -9..9 (y down), the ice a rounded shape in it. Lines are looked at on a grid of 0.1 m.
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace pond {
struct P { float x = 0, y = 0; };
inline P operator+(P a, P b) { return {a.x + b.x, a.y + b.y}; }
inline P operator-(P a, P b) { return {a.x - b.x, a.y - b.y}; }
inline P operator*(P a, float k) { return {a.x * k, a.y * k}; }
inline float len(P a) { return std::sqrt(a.x * a.x + a.y * a.y); }
constexpr int kGw = 320, kGh = 180;
constexpr float kCell = 0.1f, kTop = 6.6f, kReach = 2.0f, kArms = 1.5f, kSlow = 1.6f;  // kTop: m/s. kArms: apart when hand in hand. kSlow: thin ice holds above this

struct Ring { float x, y, rx, ry; int child = -1; };  // a loop that solves something: for the hint and the bot. child: it goes with that little one
struct Lamp { P at; int group = 0; bool lit = false; float since = 0; int child = -1; };
struct Swan { P at; float awake = 0; };
struct Disc { P at; float r; };                    // rock, thin ice, snow
struct Child { P a, b; float speed; P at{}; float t = 0; P dir{}; };  // a little one with a lamp, to and fro
struct Level {
  const char *name, *hint;
  std::vector<Lamp> lamps;
  std::vector<Disc> rocks, thin, snow;
  std::vector<P> swans;
  std::vector<Child> children;  // each brings a lamp of its own
  std::vector<Ring> rings;
  float par;
};
const std::vector<Level> &levels();

struct Mark { P at; float age; bool pen; };  // pen: joined to the mark before it
struct Skater { P at, vel; float face = 1, lean = 0, wet = 0, slow = 0, push = 0; std::deque<Mark> line; };
struct Event { enum Kind { Lit, Closed, Swan, Join, Part, Crack, Splash, Bump, Done } kind; P at; float power = 1; int index = 0; };

class Pond {
 public:
  void start(const Level &l);
  void update(float dt, const P (&stick)[2], bool hands, std::vector<Event> &out);  // hands: held = take each other's when near
  Skater skater[2];
  std::vector<Lamp> lamps;
  std::vector<Swan> swans;
  std::vector<Child> children;
  std::vector<Disc> rocks, thin, snow;
  std::vector<uint8_t> inside;  // kGw * kGh: 255 where the last loop closed; the picture lets it fade
  bool joined = false, done = false, endless = false;  // endless: lamps come and go, it is never done
  float clock = 0, life = 9;    // life: how long a line glows
  int splashes = 0, loops = 0, left = 0;
  static bool onIce(P p, float in = 0) { const float x = p.x / (14.9f - in), y = (p.y - 0.4f) / (7.5f - in); return x * x * x * x + y * y * y * y < 1; }

 private:
  std::vector<uint8_t> wall;
  float look = 0;
  void draw(P a, P b);
  void loopsNow(std::vector<Event> &out);
};
}  // namespace pond
