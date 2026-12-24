// Hand in Hand: the app. Screens, input, saving, and who draws and sounds what. The rules are core/pond.*, the pictures render/*, the sound game/sound.* and waltz.h.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "../core/bot.h"
#include "../core/pond.h"
#include "../platform/gl.h"
#include "../platform/platform.h"
#include "../render/render.h"
#include "sound.h"
#include "waltz.h"

#ifdef PLATFORM_PS5
#define SAVE "/download0/handinhand.txt"
#define ASSETS "/app0/assets/"
#else
#define SAVE "build/save.txt"
#define ASSETS "build/"
#endif

using namespace pond;
using render::C;
namespace {
enum Screen { Intro, Title, Ponds, Options, How, Skating, Paused, Lit, Over, Ending };
enum Mode { Story, Endless, Free };
const C kWarm = {1.0f, 0.82f, 0.52f}, kCold = {0.62f, 0.80f, 1.0f}, kDim = {0.50f, 0.58f, 0.72f}, kWhite = {0.96f, 0.97f, 1.0f}, kRed = {1.0f, 0.42f, 0.34f};
const C kLine[2] = {{1.5f, 0.62f, 0.30f}, {0.40f, 0.95f, 1.6f}};
const C kLamp[3] = {{1.0f, 0.66f, 0.34f}, {1.0f, 0.60f, 0.10f}, {1.0f, 0.36f, 0.62f}};

struct Saved {
  int stars[16] = {}, lines = 0, partner = 0, toggle = 0, volume = 8, rumble = 1, best = 0;
  void load() {
    if (FILE *f = std::fopen(SAVE, "r")) {
      int v = 0;
      if (std::fscanf(f, "%d %d %d %d %d %d %d", &v, &lines, &partner, &toggle, &volume, &rumble, &best) == 7) for (int &s : stars) if (std::fscanf(f, "%d", &s) != 1) break;
      std::fclose(f);
    }
    lines = std::clamp(lines, 0, 2), partner = std::clamp(partner, 0, 1), toggle = std::clamp(toggle, 0, 1), volume = std::clamp(volume, 0, 10), rumble = std::clamp(rumble, 0, 1), best = std::max(0, best);
    for (int &s : stars) s &= 7;
  }
  void store() const {
    if (FILE *f = std::fopen(SAVE, "w")) {
      std::fprintf(f, "1 %d %d %d %d %d %d", lines, partner, toggle, volume, rumble, best);
      for (int s : stars) std::fprintf(f, " %d", s);
      std::fclose(f);
    } else platform::log("save: could not write");
  }
  int next() const { for (size_t i = 0; i < levels().size(); i++) if (!(stars[i] & 1)) return (int)i; return 0; }
  bool open(int i) const { return i == 0 || (stars[i - 1] & 1) || (i > 1 && (stars[i - 2] & 1)); }
} saved;

Pond game;
Bot bot;
Level own;  // the pond of a mode that has none in the list
waltz::Player band;
Screen screen = Title;
Mode mode = Story;
int room = 0, cursor = 0, earned = 0, points = 0;
double now = 0;
float since = 0, lost = 0, buzz = 0, spawn = 0, aurora = 0, camx = 960, camy = 540, camk = 1;
bool demo = false, quit = false, hold = false, woke = false, muted = false, autoplay = false;
uint32_t dice = 12345;
struct Bit { P at, v; float age, life; C c; float r; };
std::vector<Bit> bits;
struct Flake { float x, y, z, w; };
std::vector<Flake> flakes;
P scarf[2][7];

float rnd() { dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5; return (dice % 10000) / 10000.0f; }
float sx(float x) { return 960 + x * render::kMetre; }
float sy(float y) { return 540 + y * render::kMetre; }
float pan(P p) { return std::clamp(p.x / 18, -0.8f, 0.8f); }
const Level &here() { return mode == Story && screen != Intro ? levels()[room] : own; }

void enter(Mode m, int r, bool asDemo) {
  mode = m, room = r, demo = asDemo, since = 0, lost = 0, points = 0, spawn = 0, hold = false, woke = false;
  static const float life[3] = {9, 13, 18};
  game.life = asDemo ? 9 : life[saved.lines];
  if (m != Story) own = Level{m == Endless ? "UNTIL MORNING" : "FREE SKATING", "", {}, {}, {}, {}, {}, {}, {}, 0};
  if (m == Free) own.lamps = {{{-10, -3.5f}}, {{-5, 3.5f}}, {{0, -4}}, {{5, 3.5f}}, {{10, -3.5f}}};
  game.start(m == Story ? levels()[r] : own);
  game.endless = m != Story;
  bot = Bot(), bits.clear(), render::freshIce();
  for (int i = 0; i < 2; i++) for (P &p : scarf[i]) p = game.skater[i].at;
}
void go(Screen s) { screen = s, cursor = 0, since = 0; }
void startDemo() { static int next = 3; enter(Story, next, true), next = (next + 4) % (int)levels().size(); }
void startIntro() {
  enter(Story, 0, false), mode = Story, screen = Intro, cursor = 0, since = 0;
  own = Level{"", "", {{{0, -0.5f}}}, {}, {}, {}, {}, {}, {{0, -0.5f, 3.2f, 2.6f}}, 0};
  game.start(own), game.skater[0].at = {-13, 1.5f}, game.skater[1].at = {13, 1.5f};
  for (Skater &s : game.skater) s.line.clear();
  for (int i = 0; i < 2; i++) for (P &p : scarf[i]) p = game.skater[i].at;
}

void burst(P at, int n, C c, float speed, float life, float r) {
  for (int i = 0; i < n && bits.size() < 700; i++) { const float a = rnd() * 6.283f, v = speed * (0.3f + 0.7f * rnd()); bits.push_back({at, {v * std::cos(a), v * std::sin(a) - 0.6f}, 0, life * (0.5f + 0.5f * rnd()), c, r * (0.6f + 0.6f * rnd())}); }
}
void hear(const std::vector<Event> &events) {
  static const int scale[8] = {67, 71, 74, 79, 83, 86, 91, 95};
  const float g = demo ? 0.4f : 1;
  int lit = 0;
  for (const Event &e : events) switch (e.kind) {
    case Event::Lit: sound::note(sound::Bell, scale[std::min(7, std::max(0, e.index) % 8)], g * 0.5f, pan(e.at), 0.10f * lit++), burst(e.at - P{0, 0.6f}, 26, {1.5f, 1.0f, 0.4f}, 2.6f, 1.2f, 3), lost = 0, points++, buzz = std::max(buzz, 0.4f); break;
    case Event::Closed: sound::play(sound::Whoosh, g * 0.6f, pan(e.at)); break;
    case Event::Swan: sound::play(sound::Honk, g * 0.6f, pan(e.at)), sound::play(sound::Honk, g * 0.5f, pan(e.at), 0, 0.38f), woke = true; break;
    case Event::Join: sound::play(sound::Click, g * 0.4f, pan(e.at), 880), sound::play(sound::Click, g * 0.4f, pan(e.at), 1320, 0.07f), buzz = std::max(buzz, 0.25f); break;
    case Event::Part: sound::play(sound::Whoosh, g * 0.35f * e.power, pan(e.at)); break;
    case Event::Crack: sound::play(sound::Crack, g * (0.35f + 0.5f * e.power), pan(e.at)), buzz = std::max(buzz, 0.3f + 0.4f * e.power); break;
    case Event::Splash: sound::play(sound::Splash, g, pan(e.at)), burst(e.at, 40, {0.6f, 0.85f, 1.1f}, 3.5f, 0.9f, 4), buzz = 1; break;
    case Event::Bump: sound::play(sound::Soft, g * e.power, pan(e.at)), burst(e.at, 12, {0.9f, 0.95f, 1.0f}, 1.8f, 0.6f, 3), buzz = std::max(buzz, 0.3f * e.power); break;
    case Event::Done: break;
  }
}

// ---- the picture
C mul(C c, float k, float a = 1) { return {c.r * k, c.g * k, c.b * k, c.a * a}; }
// one skater, standing on the ice at x, y. up = -1 draws the reflection
void figure(int i, float x, float y, float up, float a) {
  const Skater &s = game.skater[i];
  const float v = len(s.vel) / kTop, f = s.face, step = std::sin(s.push * 2.1f), lean = s.lean * 9, sq = up < 0 ? 0.86f : 1.0f;
  const C coat = i ? C{0.13f, 0.34f, 0.66f} : C{0.74f, 0.13f, 0.13f}, trim = i ? C{0.85f, 0.92f, 1.0f} : C{0.98f, 0.86f, 0.62f}, skin = {0.93f, 0.70f, 0.56f}, dark = {0.09f, 0.10f, 0.16f};
  auto X = [&](float dx, float h) { return x + dx + lean * h / 50; };
  auto Y = [&](float h) { return y - up * h * sq; };
  auto col = [&](C c) { return C{c.r, c.g, c.b, a}; };
  render::zoom(x, y, 1.45f);
  // legs: one carries, one pushes off behind
  const float back = (5 + 9 * v) * std::max(0.0f, step), back2 = (5 + 9 * v) * std::max(0.0f, -step);
  for (int k = 0; k < 2; k++) {
    const float b = k ? back2 : back, foot = (k ? 4 : -4) - f * b;
    render::line(X(k ? 3 : -3, 20), Y(20), X(foot, 3) - lean * 0.06f, Y(3 + b * 0.35f), 6.5f, col(dark)), render::line(X(foot - 5, 0), Y(b * 0.35f), X(foot + 6, 0), Y(b * 0.35f), 2, col({0.85f, 0.92f, 1.0f}));
  }
  // coat with a skirt to it, arms, head, hat
  render::box(X(0, 28), Y(27), 21, 24, 8, col(coat), up * lean * 0.012f), render::box(X(-f * 2 * v, 18), Y(17), 27, 11, 5, col(coat), up * lean * 0.012f), render::box(X(-f * 2 * v, 13), Y(12.5f), 28, 4, 2, col(trim), up * lean * 0.012f);
  if (game.joined) {
    const P o = game.skater[1 - i].at;
    const float mx = (sx(o.x) - x) / 2.9f, my = (sy(o.y) - (up > 0 ? y : y - 2)) / 2.9f;
    render::line(X(0, 34), Y(33), x + mx, y + my - up * 30 * sq, 5.5f, col(mul(coat, 1.15f))), render::dot(x + mx, y + my - up * 30 * sq, 4, 4, 0, col(skin));
  }
  const float sw = 9 * step * v;
  for (int k = -1; k <= 1; k += 2) {
    if (game.joined && k > 0) continue;
    render::line(X(8 * k, 35), Y(35), X((14 + 5 * v) * k, 24), Y(23 + sw * k + 5 * v), 5.5f, col(mul(coat, 1.15f))), render::dot(X((14 + 5 * v) * k, 24), Y(23 + sw * k + 5 * v), 3.4f, 3.4f, 0, col(trim));
  }
  render::dot(X(0, 47), Y(47), 9, 9.5f, 0, col(skin));
  render::dot(X(3.5f * f, 47), Y(48), 1.4f, 1.6f, 0, col(dark)), render::dot(X(6.5f * f, 45), Y(44.5f), 1.6f, 1.2f, 0, col({0.9f, 0.45f, 0.4f}));
  if (i) render::box(X(0, 54), Y(53.5f), 19, 9, 4, col(coat)), render::box(X(0, 51), Y(50.5f), 21, 4, 2, col(trim)), render::dot(X(-f * 1, 60), Y(60), 4.2f, 4.2f, 0, col(trim));
  else render::dot(X(-f * 2, 51), Y(51), 10.5f, 8, 0, col({0.30f, 0.15f, 0.09f})), render::dot(X(-f * 9, 46), Y(45), 4.5f, 6, 0, col({0.30f, 0.15f, 0.09f})), render::box(X(-f, 53), Y(53), 20, 4, 2, col(coat)), render::dot(X(3.5f * f, 47), Y(48), 1.4f, 1.6f, 0, col(dark));
  render::box(X(0, 39), Y(38.5f), 15, 5.5f, 2.5f, col(trim));
  P last = {X(-f * 5, 38), Y(38)};
  for (int k = 1; k < 7; k++) { const P q = {x + (scarf[i][k].x - s.at.x) * 60 * 0.6f, Y(38 - k * 1.6f) + (scarf[i][k].y - s.at.y) * 26 * up}; render::line(last.x, last.y, q.x, q.y, 5.5f - 0.3f * k, col(k & 1 ? trim : mul(trim, 0.72f))), last = q; }
  render::zoom(0, 0, 1);
}
constexpr float kBig = 1.45f;  // people and lanterns, drawn larger than life
void lantern(const Lamp &l, float x, float y, float up, float a) {
  render::zoom(x, y, 1.3f);
  const C c = kLamp[l.group % 3];
  const float on = l.lit ? std::min(1.0f, l.since * 3) : 0, fl = 0.92f + 0.08f * std::sin(now * 9 + x), k = 0.34f + on * 1.5f * fl;
  auto Y = [&](float h) { return y - up * h; };
  const C wood = {0.16f, 0.11f, 0.08f, a}, glass = {c.r * k, c.g * k, c.b * k, a};
  render::box(x, Y(2), 22, 5, 2, wood);
  if (l.group == 1) render::dot(x, Y(21), 14, 15, 0, glass), render::box(x, Y(37), 14, 5, 2, wood);                         // a round one
  else if (l.group == 2) render::box(x, Y(24), 15, 38, 7, glass), render::box(x, Y(45), 17, 5, 2, wood);                     // a tall one
  else render::box(x, Y(18), 22, 26, 3, glass), render::line(x - 11, Y(5), x - 11, Y(32), 2.5f, wood), render::line(x + 11, Y(5), x + 11, Y(32), 2.5f, wood), render::box(x, Y(34), 27, 5, 2, wood), render::box(x, Y(38), 12, 5, 2, wood);
  if (on > 0) render::dot(x, Y(16), 4, 7 * fl, 0, {2.2f, 1.7f, 0.9f, a * on}, 0.6f);
  else if (up > 0) { const float p = 0.5f + 0.5f * std::sin(now * 2.4f + x * 0.01f); render::glow(x, Y(18), 62 + 20 * p, {c.r * 0.34f, c.g * 0.34f, c.b * 0.34f}); }
  render::zoom(0, 0, 1);
}
void swan(const Swan &s) {
  const float x = sx(s.at.x), y = sy(s.at.y), up = std::min(1.0f, s.awake * 2), br = std::sin(now * 1.4f + x);
  const C w = {0.84f, 0.89f, 0.98f}, sh = {0.60f, 0.68f, 0.82f};
  render::zoom(x, y, 1.4f);
  render::dot(x, y + 3, 32, 9, 0, {0.04f, 0.07f, 0.12f, 0.45f}, 0.5f), render::dot(x, y - 9, 27, 13 + 0.6f * br, 0, w, 0.12f), render::dot(x - 24, y - 14, 10, 6, 0.5f, w), render::dot(x - 5, y - 11, 18, 8 + 5 * up, -0.12f - 0.5f * up, sh, 0.2f);
  if (up > 0.05f) render::line(x + 18, y - 12, x + 24, y - 34, 7, w), render::line(x + 24, y - 34, x + 21, y - 44, 7, w), render::dot(x + 25, y - 47, 7.5f, 6, 0.1f, w), render::line(x + 31, y - 46, x + 38, y - 44, 4, {1.0f, 0.55f, 0.15f}), render::dot(x + 27, y - 48, 1.4f, 1.4f, 0, {0, 0, 0}), render::text("!", x + 30, y - 62, 34, kRed);
  else render::line(x + 18, y - 12, x + 22, y - 20, 7, w), render::line(x + 22, y - 20, x + 6, y - 20, 7, w), render::dot(x + 3, y - 18, 7, 5.5f, 0.2f, w), render::text("z", x + 26, y - 34 - 3 * br, 20, {kCold.r, kCold.g, kCold.b, 0.7f});
  render::zoom(0, 0, 1);
}
void child(const Child &c, float up, float a) {
  const float x = sx(c.at.x), y = sy(c.at.y), st = std::sin(now * 7);
  auto Y = [&](float h) { return y - up * h; };
  render::zoom(x, y, 1.35f);
  const C coat = {0.25f, 0.55f, 0.24f, a};
  for (int k = -1; k <= 1; k += 2) render::line(x + 3 * k, Y(12), x + 4 * k - 2 * st * k, Y(1), 5, {0.10f, 0.10f, 0.16f, a});
  render::box(x, Y(18), 19, 18, 8, coat), render::dot(x, Y(33), 9, 9, 0, {0.95f, 0.74f, 0.60f, a}), render::box(x, Y(39), 19, 8, 4, coat), render::dot(x, Y(45), 4, 4, 0, {0.95f, 0.95f, 1.0f, a});
  render::dot(x + (c.dir.x >= 0 ? 3.0f : -3.0f), Y(33), 1.4f, 1.6f, 0, {0.05f, 0.05f, 0.1f, a}), render::line(x, Y(24), x + 14, Y(27), 4.5f, coat);
  render::zoom(0, 0, 1);
}
void pine(float x, float y, float h, float shade) {
  const C d = {0.06f * shade, 0.135f * shade, 0.14f * shade}, s = {0.52f * shade, 0.62f * shade, 0.80f * shade};
  render::dot(x, y + 4, h * 0.36f, h * 0.08f, 0, {0.1f, 0.14f, 0.24f, 0.35f}, 0.6f);
  for (int i = 0; i < 9; i++) render::dot(x, y - h * (0.06f + 0.095f * i), h * (0.26f - 0.027f * i), h * 0.085f, 0, {0.05f * shade, 0.115f * shade, 0.125f * shade}, 0.1f);
  for (int i = 0; i < 5; i++) {
    const float w = h * (0.34f - 0.058f * i), yy = y - h * (0.10f + 0.18f * i);
    for (int k = -1; k <= 1; k += 2) render::line(x, yy - h * 0.12f, x + w * k, yy + h * 0.05f, h * 0.10f, d), render::line(x + w * 0.35f * k, yy - h * 0.075f, x + w * 0.95f * k, yy + h * 0.022f, h * 0.036f, s);
  }
}

void drawPond(float dim) {
  render::View v;
  v.time = (float)now, v.aurora = aurora;
  auto light = [&](float x, float y, float r, C c, float k) { if (v.lights.size() < 16) v.lights.push_back({960 + (x - camx) * camk, 540 + (y - camy) * camk, r * camk, {c.r, c.g, c.b, k}}); };
  for (const Lamp &l : game.lamps) if (l.lit) light(sx(l.at.x), sy(l.at.y), 420, kLamp[l.group % 3], 0.85f * std::min(1.0f, l.since * 2) * dim);
  for (int i = 0; i < 2; i++) light(sx(game.skater[i].at.x), sy(game.skater[i].at.y), 210, i ? C{0.6f, 0.8f, 1.0f} : C{1.0f, 0.75f, 0.55f}, 0.55f * dim);
  for (const Disc &t : game.thin) v.thin.push_back({sx(t.at.x), sy(t.at.y), t.r * 60, {}});
  render::camera(camx, camy, camk);
  render::pond(game, v);
  if (dim > 0.4f) for (int i = 0; i < 2; i++) {  // the lines: a wide faint one, a thin bright one
    const auto &m = game.skater[i].line;
    for (int pass = 0; pass < 2; pass++)
      for (size_t k = 1; k <= m.size(); k++) {
        if (k < m.size() && !m[k].pen) continue;
        const Mark &a = m[k - 1];
        const P b = k < m.size() ? m[k].at : game.skater[i].at;
        if (k == m.size() && game.skater[i].wet > 0) continue;
        const float left = 1 - a.age / game.life, g = std::min(1.0f, left * 3.5f) * dim;
        if (g <= 0) continue;
        render::line(sx(a.at.x), sy(a.at.y), sx(b.x), sy(b.y), pass ? 4 : 15, pass ? C{kLine[i].r, kLine[i].g, kLine[i].b, g} : C{kLine[i].r, kLine[i].g, kLine[i].b, 0.10f * g});
      }
  }
  // reflections first, then everything that stands, from the back to the front
  for (const Lamp &l : game.lamps) if (l.child < 0) lantern(l, sx(l.at.x), sy(l.at.y) + 3, -1, 0.22f);
  for (int i = 0; i < 2; i++) if (game.skater[i].wet <= 0) figure(i, sx(game.skater[i].at.x), sy(game.skater[i].at.y) + 2, -1, 0.20f);
  for (const Child &c : game.children) child(c, -1, 0.2f);
  std::vector<std::pair<float, std::function<void()>>> all;
  for (const Lamp &l : game.lamps) all.push_back({l.at.y, [&l] { if (l.child >= 0) lantern(l, sx(l.at.x) + 34, sy(l.at.y) - 18, 1, 1); else lantern(l, sx(l.at.x), sy(l.at.y), 1, 1); }});
  for (const Swan &s : game.swans) all.push_back({s.at.y, [&s] { swan(s); }});
  for (const Child &c : game.children) all.push_back({c.at.y - 0.01f, [&c] { child(c, 1, 1); }});
  for (const Disc &r : game.rocks) all.push_back({r.at.y + r.r * 0.5f, [&r] {
    const float x = sx(r.at.x), y = sy(r.at.y), q = r.r * 60;
    render::dot(x, y + q * 0.25f, q * 1.15f, q * 0.9f, 0, {0.03f, 0.05f, 0.10f, 0.5f}, 0.4f), render::dot(x, y, q, q * 0.88f, 0, {0.20f, 0.23f, 0.30f}, 0.08f), render::dot(x - q * 0.08f, y - q * 0.26f, q * 0.86f, q * 0.60f, -0.1f, {0.66f, 0.73f, 0.86f}, 0.15f);
  }});
  for (int i = 0; i < 2; i++) all.push_back({game.skater[i].at.y, [i] {
    const Skater &s = game.skater[i];
    const float x = sx(s.at.x), y = sy(s.at.y);
    if (s.wet > 0) { render::dot(x, y, 40, 26, 0, {0.02f, 0.05f, 0.10f, 0.9f}, 0.2f), render::dot(x, y - 6 + 3 * std::sin(now * 20), 9, 9, 0, {0.93f, 0.70f, 0.56f}), render::text("brrr!", x + 44, y - 30, 30, kCold); return; }
    render::dot(x, y + 2, 20, 6, 0, {0.02f, 0.04f, 0.08f, 0.4f}, 0.6f);
    figure(i, x, y, 1, 1);
    if (s.slow > 0.3f) for (int k = 0; k < 5; k++) { const float a = k * 1.2566f + 0.4f, q = 60 * std::min(1.0f, s.slow / 2); render::line(x, y, x + q * std::cos(a), y + q * 0.6f * std::sin(a), 2.5f, {0.85f, 0.95f, 1.0f, 0.9f}); }
  }});
  std::stable_sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
  for (auto &d : all) d.second();
  for (const Lamp &l : game.lamps) if (l.lit) { const C c = kLamp[l.group % 3]; const float x = sx(l.at.x) + (l.child >= 0 ? 34 : 0), k = (l.child >= 0 ? 0.14f : 0.26f) * dim * std::min(1.0f, l.since * 2); render::glow(x, sy(l.at.y) - 18, 150, mul(c, k)); }
  for (const Bit &b : bits) { const float k = 1 - b.age / b.life; render::dot(sx(b.at.x), sy(b.at.y), b.r * k + 0.5f, b.r * k + 0.5f, 0, {b.c.r, b.c.g, b.c.b, k}); }
  // the wood round the pond
  static const float trees[][3] = {{40, 210, 200}, {130, 120, 150}, {1880, 220, 210}, {1790, 118, 150}, {250, 66, 110}, {1680, 62, 110}, {24, 420, 150}, {1900, 440, 160}, {470, 40, 80}, {1450, 38, 80}, {30, 900, 230}, {1890, 930, 240}, {120, 1050, 210}, {1800, 1065, 210}, {270, 1078, 130}, {1650, 1080, 130}};
  for (const auto &t : trees) pine(t[0], t[1], t[2], (0.8f + 0.4f * t[2] / 240) * (0.6f + 0.4f * dim));
  for (const Disc &d : game.snow) for (int i = 0; i < 60; i++) {
    const float a = i * 2.39996f, q = d.r * std::sqrt((i + 0.5f) / 60) * 60, f = std::fmod(now * 0.7f + i * 0.37f, 1.0f);
    render::dot(sx(d.at.x) + q * std::cos(a) + 12 * std::sin(now + i), sy(d.at.y) + q * std::sin(a) - 120 * (1 - f), 3.2f, 3.2f, 0, {0.95f, 0.98f, 1.0f, 0.85f * std::sin(f * 3.14159f)});
  }
  render::camera(960, 540, 1);
  for (const Flake &f : flakes) render::dot(f.x, f.y, 1.4f + 2.2f * f.z, 1.4f + 2.2f * f.z, 0, {0.92f, 0.96f, 1.0f, (0.25f + 0.45f * f.z) * (0.5f + 0.5f * dim)}, 0.7f);
}
void drawHint() {
  const Level &l = here();
  const float after = room == 0 ? 6.0f : 20.0f, a = std::clamp((lost - after) / 2, 0.0f, 1.0f);
  if (a <= 0) return;
  for (const Ring &r : l.rings) if (!Bot::solved(game, r)) {
    const P c = Bot::centre(game, r);
    const int n = (int)((r.rx + r.ry) * 5);
    for (int i = 0; i < n; i++) { const float t = 6.28319f * i / n, on = a * (0.35f + 0.65f * std::pow(0.5f + 0.5f * std::sin(t * 2 - now * 4), 2.0f)); render::dot(sx(c.x + r.rx * std::cos(t)), sy(c.y + r.ry * std::sin(t)), 7, 7, 0, {1.5f, 1.3f, 0.8f, on}), render::glow(sx(c.x + r.rx * std::cos(t)), sy(c.y + r.ry * std::sin(t)), 26, {0.5f * on, 0.42f * on, 0.22f * on}); }
    return;
  }
}

// ---- screens
void shade(float a) { render::box(960, 540, 1922, 1082, 0, {0.015f, 0.03f, 0.075f, a}); }
void plate(float y, float w, float h, float a) { render::box(960, y, w, h, h / 2, {0.015f, 0.03f, 0.075f, 0.62f * a}); }
void heading(const std::string &s, float y, float em, C c) { render::text(s, 960, y, em, c); }
void menu(const std::vector<std::string> &items, float y, float em, float step) {
  for (size_t i = 0; i < items.size(); i++) {
    const bool on = (int)i == cursor;
    const float w = render::textWidth(items[i], em), yy = y + step * i;
    if (on) render::box(960, yy - em * 0.35f, w + 90, em * 1.45f, em * 0.7f, {0.42f, 0.24f, 0.08f, 0.75f}), render::dot(960 - w / 2 - 24, yy - em * 0.34f, 6, 6, 0, kLine[0]), render::dot(960 + w / 2 + 24, yy - em * 0.34f, 6, 6, 0, kLine[1]);
    render::text(items[i], 960, yy, em, on ? kWarm : kWhite);
  }
}
void star(float x, float y, bool on, float r) { for (int i = 0; i < 6; i++) { const float a = i * 1.0472f; render::line(x, y, x + r * std::cos(a), y + r * std::sin(a), r * 0.24f, on ? C{0.9f, 1.3f, 1.7f} : C{0.20f, 0.26f, 0.38f}); if (on) render::dot(x + r * 0.62f * std::cos(a), y + r * 0.62f * std::sin(a), r * 0.2f, r * 0.2f, 0, {0.9f, 1.3f, 1.7f}); } }
std::vector<std::string> optionRows() {
  static const char *lines[] = {"AS LONG AS A BREATH", "LONGER", "VERY LONG"}, *partner[] = {"HAS THE RIGHT STICK", "MIRRORS YOU"}, *toggle[] = {"HOLD THE BUTTON", "PRESS ONCE"};
  return {std::string("LINES GLOW   ") + lines[saved.lines], std::string("YOUR PARTNER   ") + partner[saved.partner], std::string("HOLDING HANDS   ") + toggle[saved.toggle], "SOUND   " + std::to_string(saved.volume), std::string("VIBRATION   ") + (saved.rumble ? "ON" : "OFF"), "BACK"};
}
const char *kOptionHelp[] = {"Longer lines give you more time to close a loop. It costs nothing.", "Mirrors you: one stick moves both, so one hand is enough.", "Press once: they hold on until you press again.", "", "", ""};
float ease(float t, float a, float b) { const float u = std::clamp((t - a) / (b - a), 0.0f, 1.0f); return u * u * (3 - 2 * u); }
float alpha(float t, float from, float to) { return std::clamp(std::min((t - from) / 0.8f, (to - t) / 0.8f), 0.0f, 1.0f); }

constexpr float kIntroEnd = 33;
void drawIntro() {
  const float t = since;
  // one, the other, both, the pond
  const P a = game.skater[0].at, b = game.skater[1].at, mid = (a + b) * 0.5f;
  const float u1 = ease(t, 8.0f, 10.5f), u2 = ease(t, 14.0f, 17), u3 = ease(t, 23, 26.5f);
  P c = a + (b - a) * u1;
  c = c + (P{mid.x, 0} - c) * u2, c = c + (P{0, 0} - c) * u3;
  camk = 2.5f + (1.5f - 2.5f) * u2 + (1 - 1.5f) * u3, camx = sx(c.x), camy = sy(c.y) - 20 * (1 - u3);
  const float hx = 960 - 960 / camk, hy = 540 - 540 / camk;
  camx = std::clamp(camx, 960 - hx, 960 + hx), camy = std::clamp(camy, 540 - hy, 540 + hy);
  drawPond(1);
  camx = 960, camy = 540, camk = 1;
  static const struct { const char *s; float from, to; } lines[] = {{"The pond froze over in the night.", 1.2f, 4.6f}, {"One of them could not sleep.", 5.0f, 8.4f}, {"Neither could the other.", 10.2f, 13.6f}};
  for (const auto &l : lines) if (const float k = alpha(t, l.from, l.to); k > 0) plate(903, render::textWidth(l.s, 54) + 90, 92, k), render::text(l.s, 960, 922, 54, {kWhite.r, kWhite.g, kWhite.b, k});
  const float k = std::clamp((t - 26.2f) / 1.4f, 0.0f, 1.0f);
  if (k > 0) shade(0.25f * k), render::text("HAND IN HAND", 960, 330, 170, {kWarm.r, kWarm.g, kWarm.b, k});
  const float black = std::max(1 - t / 1.2f, t - kIntroEnd + 1);
  if (black > 0) render::box(960, 540, 1922, 1082, 0, {0, 0, 0, std::min(1.0f, black)});
}
void draw() {
  char b[200];
  if (screen == Intro) return drawIntro();
  const Level &l = here();
  const bool on = screen == Skating || screen == Paused || screen == Lit || screen == Over || screen == Ending;
  drawPond(on ? 1.0f : 0.75f);
  if (screen == Title) {
    shade(0.32f), heading("HAND IN HAND", 330, 170, kWarm);
    heading("For two people and one controller. Or one person and two thumbs.", 405, 34, kCold);
    menu({saved.next() || (saved.stars[0] & 1) ? "CONTINUE" : "SKATE", "PONDS", "UNTIL MORNING", "FREE SKATING", "HOW TO SKATE", "OPTIONS", "QUIT"}, 520, 42, 68);
    render::text("An idea by Claude for the two of you, Christmas 2026", 960, 1050, 24, kDim);
  } else if (screen == Ponds) {
    shade(0.70f), heading("PONDS", 120, 72, kWhite);
    for (size_t i = 0; i < levels().size(); i++) {
      const float y = 205 + 66.0f * i;
      const bool at = (int)i == cursor, can = saved.open((int)i);
      if (at) render::box(960, y - 12, 1040, 60, 16, {0.42f, 0.24f, 0.08f, 0.75f});
      std::snprintf(b, sizeof b, "%zu", i + 1), render::text(b, 530, y, 36, kDim, 1), render::text(can ? levels()[i].name : "- - -", 560, y, 36, at ? kWarm : can ? kWhite : kDim, -1);
      for (int s = 0; s < 3; s++) star(1330 + 48.0f * s, y - 12, saved.stars[i] >> s & 1, 14);
    }
    heading("Snowflakes: all lit, nobody wet and no swan woken, and before the time was up", 1030, 26, kDim);
  } else if (screen == Options) {
    shade(0.70f), heading("OPTIONS", 200, 72, kWhite), menu(optionRows(), 350, 42, 84), heading(kOptionHelp[cursor], 920, 30, kCold);
  } else if (screen == How) {
    shade(0.78f), heading("HOW TO SKATE", 150, 72, kWhite);
    render::text("LEFT STICK: the red coat", 900, 250, 38, {1.0f, 0.55f, 0.42f}, 1), render::text("RIGHT STICK: the blue coat", 1020, 250, 38, {0.55f, 0.82f, 1.0f}, -1);
    static const char *lines[] = {"Share the controller, half each. Or play both. A second controller works too.", "", "Your skates leave lines that glow for a while.", "Close a loop around a lantern, and it lights. Your lines count together.", "",
                                  "Hold any shoulder button near each other to take hands. Swing round, let go, fly.", "", "Dark ice holds you while you move. Swans like to sleep.", "If you are stuck for a while, a dotted loop shows one way."};
    for (int i = 0; i < 9; i++) render::text(lines[i], 960, 340 + 62.0f * i, 34, kWhite);
    heading("CROSS or CIRCLE: back", 985, 30, kWarm);
  } else if (screen == Ending) {
    shade(std::min(0.30f, since * 0.1f));
    static const char *lines[] = {"Every lantern on the pond was lit,", "and nobody was tired any more.", "", "The ice will hold until morning.", "Stay as long as you like."};
    for (int i = 0; i < 5; i++) { const float a = std::clamp((since - 1.5f - 2.6f * i) / 1.6f, 0.0f, 1.0f); render::text(lines[i], 960, 250 + 66.0f * i, 46, {kWhite.r, kWhite.g, kWhite.b, a}); }
    const float a = std::clamp((since - 16) / 2, 0.0f, 1.0f);
    render::text("HAPPY CHRISTMAS", 960, 700, 100, {kWarm.r, kWarm.g, kWarm.b, a}), render::text("CROSS: skate on", 960, 1040, 28, {kWhite.r, kWhite.g, kWhite.b, a});
  } else {
    if (mode == Story) {
      plate(38, 1840, 56, 0.9f);
      std::snprintf(b, sizeof b, "%d  %s", room + 1, l.name), render::text(b, 80, 48, 30, kWhite, -1);
      const int all = (int)game.lamps.size();
      for (int i = 0; i < all; i++) render::box(1836 - 26.0f * (all - 1 - i), 38, 13, 20, 4, i < all - game.left ? C{1.6f, 1.1f, 0.45f} : C{0.26f, 0.30f, 0.40f});
      std::snprintf(b, sizeof b, "%d:%02d   LANTERNS", (int)game.clock / 60, (int)game.clock % 60), render::text(b, 1836 - 26.0f * all, 48, 28, game.clock < l.par ? kWhite : kDim, 1);
    } else if (mode == Endless) {
      plate(38, 1840, 56, 0.9f);
      std::snprintf(b, sizeof b, "LANTERNS LIT  %d", points), render::text(b, 80, 48, 30, kWarm, -1), std::snprintf(b, sizeof b, "BEST  %d", std::max(points, saved.best)), render::text(b, 1840, 48, 30, kWhite, 1);
      int dark = 0;
      for (const Lamp &q : game.lamps) dark += !q.lit;
      for (int i = 0; i < 6; i++) render::box(885 + 30.0f * i, 38, 15, 22, 4, i < dark ? C{1.0f, 0.30f, 0.22f} : C{0.24f, 0.28f, 0.38f});
      if (since < 7) plate(985, 1240, 60, alpha(since, 0, 7)), render::text("Lanterns keep coming. Do not let six of them stand dark.", 960, 996, 36, {kWhite.r, kWhite.g, kWhite.b, alpha(since, 0, 7)});
    }
    if (screen == Skating && mode == Story) {
      drawHint();
      const char *hint = lost > (room ? 21.0f : 7.0f) ? "THE DOTTED LOOP SHOWS ONE WAY" : l.hint;
      if (since < 9 || lost > (room ? 21.0f : 7.0f)) plate(1032, render::textWidth(hint, 32) + 80, 56, 1), render::text(hint, 960, 1043, 32, kWarm);
      if (room == 0) {  // whose stick is whose, over their heads
        const float a = std::clamp(9 - since, 0.0f, 1.0f);
        static const char *who[2][2] = {{"LEFT STICK", "RIGHT STICK"}, {"LEFT STICK", "MIRRORS YOU"}};
        for (int i = 0; i < 2; i++) { const P p = game.skater[i].at; render::text(who[saved.partner][i], sx(p.x) + (i ? 24 : -24), sy(p.y) - 112, 26, {kLine[i].r, kLine[i].g, kLine[i].b, a}, i ? -1 : 1); }
      }
      if (const float a = std::clamp(since < 1 ? since * 2 : 5.0f - since, 0.0f, 1.0f); a > 0) {
        static const char *big[] = {"SKATE A LOOP AROUND THE LANTERN", "LIGHT BOTH LANTERNS", "ONE LOOP AROUND BOTH"};
        const std::string s = room < 3 ? big[room] : game.lamps.size() > 1 ? "LIGHT ALL " + std::to_string(game.lamps.size()) + " LANTERNS" : "LIGHT THE LANTERN";
        plate(212, render::textWidth(s, 60) + 110, 104, a), render::text(s, 960, 233, 60, {kWarm.r, kWarm.g, kWarm.b, a});
      }
      if (room == 2 && since < 9) for (int i = 0; i < 1; i++) { const P m = (game.skater[0].at + game.skater[1].at) * 0.5f; if (len(game.skater[0].at - game.skater[1].at) < 3) plate(956, 760, 50, 1), render::text("HOLD R1 TO TAKE HANDS, LET GO TO FLY", 960, 966, 28, kCold); (void)m; }
    }
    if (screen == Skating && mode == Free && since < 6) plate(1032, 900, 56, alpha(since, 0, 6)), render::text("No clock. No end. Draw something.", 960, 1043, 32, {kWarm.r, kWarm.g, kWarm.b, alpha(since, 0, 6)});
    if (screen == Paused) shade(0.55f), heading("A BREATHER", 300, 100, kWhite), menu({"CARRY ON", "START AGAIN", "OPTIONS", "PONDS", "TITLE"}, 460, 46, 76);
    if (screen == Lit) {
      const float a = std::clamp(since - 1.2f, 0.0f, 1.0f);
      if (a > 0) {
        shade(0.45f * a), heading("ALL LIT", 300, 110, {kWarm.r, kWarm.g, kWarm.b, a});
        static const char *what[] = {"EVERY LANTERN", "NOBODY WET, NO SWAN WOKEN", "BEFORE THE TIME WAS UP"};
        for (int i = 0; i < 3; i++) { const bool e = earned >> i & 1; star(650, 392 + 62.0f * i, e && since > 1.6f + 0.35f * i, 18), render::text(what[i], 700, 405 + 62.0f * i, 36, {e ? kWhite.r : kDim.r, e ? kWhite.g : kDim.g, e ? kWhite.b : kDim.b, a}, -1); }
        menu({room + 1 < (int)levels().size() ? "NEXT POND" : "MORNING", "AGAIN", "PONDS"}, 700, 46, 76);
      }
    }
    if (screen == Over) shade(0.55f), std::snprintf(b, sizeof b, "%d LANTERNS", points), heading(b, 330, 110, kWarm), heading(points >= saved.best && points ? "The most so far." : "The night was longer than the light.", 410, 36, kCold), menu({"ONCE MORE", "TITLE"}, 580, 46, 76);
  }
}

// ---- input
struct Keys { uint32_t held = 0, hit = 0; float wait = 0; } keys;
void readKeys(const platform::Pad &p, float dt) {
  uint32_t b = p.buttons;
  if (p.ly < -0.6f) b |= platform::BTN_UP;
  if (p.ly > 0.6f) b |= platform::BTN_DOWN;
  if (p.lx < -0.6f) b |= platform::BTN_LEFT;
  if (p.lx > 0.6f) b |= platform::BTN_RIGHT;
  keys.hit = b & ~keys.held;
  const uint32_t ways = platform::BTN_UP | platform::BTN_DOWN | platform::BTN_LEFT | platform::BTN_RIGHT;
  if ((b & ways) && (b & ways) == (keys.held & ways)) { if ((keys.wait -= dt) < 0) keys.hit |= b & ways, keys.wait = 0.13f; } else keys.wait = 0.4f;
  keys.held = b;
}
bool hit(uint32_t b) { return keys.hit & b; }
Screen optionsFrom = Title;
void toTitle(int at = 0) { startDemo(), go(Title), cursor = at; }

void input() {
  if (screen == Intro) { if (since > 0.5f && keys.hit) toTitle(); return; }
  int items = 0;
  switch (screen) {
    case Title: items = 7; break;
    case Ponds: items = (int)levels().size(); break;
    case Options: items = 6; break;
    case Paused: items = 5; break;
    case Lit: items = 3; break;
    case Over: items = 2; break;
    default: break;
  }
  const int was = cursor;
  if (items && hit(platform::BTN_UP)) cursor = (cursor + items - 1) % items;
  if (items && hit(platform::BTN_DOWN)) cursor = (cursor + 1) % items;
  if (cursor != was) sound::play(sound::Click, 0.25f, 0, 900);
  const bool ok = hit(platform::BTN_CROSS), back = hit(platform::BTN_CIRCLE);
  if (items && ok) sound::play(sound::Click, 0.45f, 0, 1300);
  switch (screen) {
    case Title:
      if (!ok) break;
      if (cursor == 0) enter(Story, saved.next(), false), go(Skating);
      else if (cursor == 1) go(Ponds), cursor = saved.next();
      else if (cursor == 2) enter(Endless, 0, false), go(Skating);
      else if (cursor == 3) enter(Free, 0, false), go(Skating);
      else if (cursor == 4) go(How);
      else if (cursor == 5) optionsFrom = Title, go(Options);
      else quit = true;
      break;
    case Ponds: if (ok && saved.open(cursor)) enter(Story, cursor, false), go(Skating); else if (back) toTitle(1); break;
    case How: if (ok || back) go(Title), cursor = 4; break;
    case Options: {
      const int d = (hit(platform::BTN_RIGHT) || (ok && cursor < 5)) - hit(platform::BTN_LEFT);
      auto turn = [&](int &v, int n) { v = (v + n + d) % n; };
      if (d) {
        if (cursor == 0) turn(saved.lines, 3);
        if (cursor == 1) turn(saved.partner, 2);
        if (cursor == 2) turn(saved.toggle, 2);
        if (cursor == 3) saved.volume = ok ? (saved.volume + 1) % 11 : std::clamp(saved.volume + d, 0, 10);
        if (cursor == 4) turn(saved.rumble, 2);
        sound::volume(saved.volume / 10.0f), sound::note(sound::Box, 79, 0.4f, 0, 0);
        static const float life[3] = {9, 13, 18};
        if (optionsFrom == Paused) game.life = life[saved.lines];
      }
      if (back || (ok && cursor == 5)) saved.store(), go(optionsFrom), cursor = optionsFrom == Title ? 5 : 2;
      break;
    }
    case Skating: if (hit(platform::BTN_OPTIONS)) { const float t = since; go(Paused), since = t; } break;
    case Paused:
      if (back || hit(platform::BTN_OPTIONS) || (ok && cursor == 0)) screen = Skating;
      else if (ok && cursor == 1) enter(mode, room, false), go(Skating);
      else if (ok && cursor == 2) optionsFrom = Paused, go(Options);
      else if (ok && cursor == 3) toTitle(), go(Ponds), cursor = saved.next();
      else if (ok) toTitle();
      break;
    case Lit:
      if (since < 1.8f || !ok) break;
      if (cursor == 1) enter(Story, room, false), go(Skating);
      else if (cursor == 2) go(Ponds), cursor = room;
      else if (room + 1 < (int)levels().size()) enter(Story, room + 1, false), go(Skating);
      else go(Ending);
      break;
    case Over: if (since > 0.8f && ok) { if (cursor == 0) enter(Endless, 0, false), go(Skating); else toTitle(2); } break;
    case Ending: if (since > 6 && (ok || back)) enter(Free, 0, false), go(Skating); break;
    default: break;
  }
}
constexpr uint32_t kHands = platform::BTN_L1 | platform::BTN_R1 | platform::BTN_L2 | platform::BTN_R2 | platform::BTN_L3 | platform::BTN_R3 | platform::BTN_CROSS;

void step(float dt, const platform::Pad &pad, const platform::Pad &two, bool byBot) {
  static std::vector<Event> events;
  events.clear();
  P s[2];
  bool hands = false;
  const Level &l = here();
  if (screen == Intro) {
    const float t = since;
    auto to = [&](int i, P goal, float pace) { const P d = goal - game.skater[i].at - game.skater[i].vel * 0.25f; const float m = std::max(0.01f, len(d)); s[i] = d * (pace * std::min(1.0f, m) / m); };
    if (t < 13) to(0, {-6 + 2 * std::sin(t * 0.8f), 1 + 2 * std::cos(t * 0.8f)}, 0.45f); else to(0, {-1, 3.2f}, 0.6f);
    if (t > 7.5f) { if (t < 13) to(1, {7 + 1.5f * std::sin(t), 1.5f}, 0.45f); else to(1, {1, 3.2f}, 0.6f); }
    hands = t > 14.5f && t < 19.5f;
    if (t > 17 && t < 19.5f) {  // round each other
      const P d = game.skater[1].at - game.skater[0].at;
      const P n = {-d.y, d.x};
      s[0] = n * (-0.6f / kArms), s[1] = n * (0.6f / kArms);
    }
    if (t >= 19.5f) bot.sticks(game, l, dt, s);
    if (game.done) hands = true, to(0, {-0.75f + 5 * std::sin(t * 0.7f), 3.4f}, 0.5f), to(1, {0.75f + 5 * std::sin(t * 0.7f), 3.4f}, 0.5f);
  } else if (byBot) {
    if (mode == Endless) {  // the nearest dark lantern, until it is lit
      const Lamp *best = nullptr;
      const P c = (game.skater[0].at + game.skater[1].at) * 0.5f;
      const bool keep = !own.rings.empty() && !Bot::solved(game, own.rings[0]);
      for (const Lamp &q : game.lamps) if (!q.lit && (!best || len(q.at - c) < len(best->at - c))) best = &q;
      if (!keep) { own.rings.clear(), bot = Bot(); if (best) own.rings = {{best->at.x, best->at.y, 1.7f, 1.6f}}; }
      if (!own.rings.empty()) bot.sticks(game, own, dt, s);
    } else if (mode == Story && !game.done) bot.sticks(game, l, dt, s);
    else {  // hand in hand, slowly round
      const float t = (float)now * 0.45f;
      for (int i = 0; i < 2; i++) { const P goal = P{8 * std::cos(t) + (i ? 0.8f : -0.8f), 3.8f * std::sin(t)} - game.skater[i].at; const float m = std::max(0.01f, len(goal)); s[i] = goal * (0.6f * std::min(1.0f, m) / m); }
      hands = true;
    }
  } else if (screen == Skating) {
    auto put = [](float x, float y) { P p = {x, y}; const float n = len(p); return n < 0.16f ? P{} : p * (std::min(1.0f, (n - 0.16f) / 0.72f) / n); };
    s[0] = put(pad.lx, pad.ly), s[1] = put(pad.rx, pad.ry);
    if (pad.buttons & (platform::BTN_LEFT | platform::BTN_RIGHT | platform::BTN_UP | platform::BTN_DOWN)) s[0] = {(float)(!!(pad.buttons & platform::BTN_RIGHT) - !!(pad.buttons & platform::BTN_LEFT)), (float)(!!(pad.buttons & platform::BTN_DOWN) - !!(pad.buttons & platform::BTN_UP))};
    const P other = put(two.lx, two.ly);
    if (len(other) > len(s[1])) s[1] = other;
    if (saved.partner && len(s[1]) == 0) s[1] = game.joined ? s[0] : P{-s[0].x, s[0].y};
    const bool down = (pad.buttons & kHands) || (two.buttons & kHands) || pad.l2 > 0.4f || pad.r2 > 0.4f || two.l2 > 0.4f || two.r2 > 0.4f;
    static bool before = false;
    if (saved.toggle) { if (down && !before) hold = !hold; } else hold = down;
    before = down, hands = hold;
  }
  P was[2] = {game.skater[0].at, game.skater[1].at};
  const P old[2] = {game.skater[0].vel, game.skater[1].vel};
  std::fill(game.inside.begin(), game.inside.end(), 0);
  game.update(dt, s, hands, events);
  hear(events);
  for (int i = 0; i < 2; i++) {
    const Skater &k = game.skater[i];
    const float v = len(k.vel), turn = std::min(1.0f, len(k.vel - old[i]) / std::max(0.001f, dt) / 11);
    if (k.wet <= 0 && len(k.at - was[i]) < 0.6f) render::scratch(sx(was[i].x), sy(was[i].y), sx(k.at.x), sy(k.at.y), 0.35f + 0.5f * turn);
    if (k.wet <= 0 && turn > 0.55f && v > 2.5f && bits.size() < 600 && rnd() < dt * 60) bits.push_back({k.at, k.vel * 0.35f + P{rnd() - 0.5f, -0.6f - rnd()}, 0, 0.3f + 0.3f * rnd(), {0.95f, 1.0f, 1.1f}, 2.6f});  // shaved ice
    sound::skate(i, k.wet > 0 ? 0 : std::min(1.0f, v / kTop) * (demo ? 0.4f : 1), turn, pan(k.at));
    scarf[i][0] = k.at;
    for (int n = 1; n < 7; n++) { const P d = scarf[i][n] - scarf[i][n - 1]; const float m = len(d); if (m > 0.13f) scarf[i][n] = scarf[i][n - 1] + d * (0.13f / m); }
  }
  if (mode == Endless && screen == Skating) {
    int dark = 0;
    for (size_t i = 0; i < game.lamps.size();) { if (game.lamps[i].lit && game.lamps[i].since > 5) game.lamps.erase(game.lamps.begin() + i); else dark += !game.lamps[i].lit, i++; }
    if ((spawn -= dt) < 0 || !dark) {
      spawn = std::max(1.5f, 5.0f - points * 0.07f);
      for (int n = 0; n < 40; n++) {
        const P p = {rnd() * 26 - 13, rnd() * 12 - 6};
        bool ok = Pond::onIce(p, 2);
        for (const Lamp &q : game.lamps) ok &= len(q.at - p) > 2.6f;
        for (const Skater &k : game.skater) ok &= len(k.at - p) > 2;
        if (ok) { Lamp q; q.at = p, game.lamps.push_back(q), game.left++; sound::note(sound::Bell, 62, 0.15f, pan(p), 0); break; }
      }
    }
    if (dark >= 6) { if (!autoplay) saved.best = std::max(saved.best, points), saved.store(); platform::log("until morning: %d lanterns in %.0f s", points, game.clock), sound::note(sound::Bass, 38, 0.6f, 0, 0), go(Over); }
  }
  if (mode == Free) for (Lamp &q : game.lamps) if (q.lit && q.since > 30) q.lit = false, q.since = 0, game.left++;
}
void update(float dt, const platform::Pad &pad, const platform::Pad &two) {
  since += dt;
  const bool show = screen == Title || screen == Ponds || screen == How || (screen == Options && optionsFrom == Title);
  if (screen != Paused && !(screen == Options && optionsFrom == Paused) && screen != Over) step(dt, pad, two, show || screen == Lit || screen == Ending || (autoplay && screen == Skating)), lost += dt;
  else sound::skate(0, 0, 0, 0), sound::skate(1, 0, 0, 0);
  if (demo && game.done && since > 5 && show) startDemo();
  if (screen == Intro && since > kIntroEnd) toTitle();
  if (screen == Skating && mode == Story && game.done) {
    earned = 1 | (game.splashes || woke ? 0 : 2) | (game.clock <= levels()[room].par ? 4 : 0);
    if (!autoplay) saved.stars[room] |= earned, saved.store();
    platform::log("pond %d: lit in %.1f s, stars %d, splashes %d, swan %d, loops %d", room + 1, game.clock, earned, game.splashes, woke, game.loops);
    go(Lit), sound::note(sound::Bell, 67, 0.4f, -0.3f, 0.7f), sound::note(sound::Bell, 71, 0.4f, 0, 0.85f), sound::note(sound::Bell, 74, 0.4f, 0.2f, 1.0f), sound::note(sound::Bell, 79, 0.5f, 0, 1.15f);
  }
  const float all = (float)std::max<size_t>(1, game.lamps.size()), share = mode == Endless ? std::min(1.0f, points / 12.0f) : mode == Free ? 1 : 1 - game.left / all;
  band.update(dt, screen == Intro ? (since < 14 ? 0.0f : since < 20 ? 0.3f : game.done ? 1 : 0.5f) : show ? 0.6f : screen == Ending ? 1 : 0.25f + 0.75f * share, screen == Paused ? 0.25f : show ? 0.55f : 0.8f);
  const float sky = screen == Ending ? 1.0f : screen == Intro ? (game.done ? 0.8f : 0.0f) : mode == Free ? 0.75f : mode == Endless ? std::min(1.0f, points / 25.0f) : game.done ? 0.8f : 0.06f * room * share;
  aurora += (sky - aurora) * std::min(1.0f, dt * 0.7f);
  buzz = std::max(0.0f, buzz - dt * 2.2f);
  platform::rumble(saved.rumble && !demo && !muted ? buzz * 0.8f : 0, 0);
  for (Bit &b : bits) b.age += dt, b.at = b.at + b.v * dt, b.v.y += 2.2f * dt;
  bits.erase(std::remove_if(bits.begin(), bits.end(), [](const Bit &b) { return b.age >= b.life; }), bits.end());
  while (flakes.size() < 90) flakes.push_back({rnd() * 1920, rnd() * 1080, rnd(), rnd() * 6});
  for (Flake &f : flakes) { f.y += dt * (24 + 50 * f.z), f.x += dt * (14 * std::sin((float)now * 0.6f + f.w) - 8); if (f.y > 1086) f.y = -6, f.x = rnd() * 1920; if (f.x < -6) f.x += 1930; }
}
void fill(float *out, int frames) { sound::fill(out, frames); if (muted) std::memset(out, 0, sizeof(float) * 2 * frames); }

#ifndef PULSE_RELEASE
// Self-test on the console, silent: a file auto.txt in assets/. The bot skates the opening, every pond, both other modes, and quits. Saves nothing.
struct Auto {
  bool on = false;
  int at = -2;
  float t = 0;
  void begin() { if (FILE *f = std::fopen(ASSETS "auto.txt", "r")) std::fclose(f), on = muted = autoplay = true, platform::log("auto: started"); }
  void tick(float dt) {
    if (!on) return;
    t += dt;
    const int n = (int)levels().size();
    if (at == -2) { if (t > kIntroEnd + 4) at = 0, t = 0, enter(Story, 0, false), go(Skating); return; }
    const bool next = at < n ? (screen == Lit && since > 2.5f) || t > 40 : t > 14;
    if (!next) return;
    if (at < n && screen != Lit) platform::log("auto: pond %d NOT DONE", at + 1);
    at++, t = 0;
    if (at < n) enter(Story, at, false), go(Skating);
    else if (at == n) enter(Endless, 0, false), go(Skating);
    else if (at == n + 1) enter(Free, 0, false), go(Skating);
    else platform::log("auto: done"), quit = true;
  }
} selftest;
#endif
}  // namespace

int main(int argc, char **argv) {
  int w = 1920, h = 1080, start = -1;
  double shotAt = -1;
  const char *shot = nullptr, *video = nullptr;
  double filmFor = 0;
  std::string want;
  float cam[3] = {0, 0, 1};
  int bare = 0;
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--pond" && i + 1 < argc) start = std::atoi(argv[++i]) - 1;
    else if (a == "--shot" && i + 2 < argc) shotAt = std::atof(argv[i + 1]), shot = argv[i + 2], i += 2;
    else if (a == "--video" && i + 3 < argc) video = shot = argv[i + 1], shotAt = std::atof(argv[i + 2]), filmFor = std::atof(argv[i + 3]), i += 3;  // out.mp4 FROM SECONDS, with sound
    else if (a == "--size" && i + 2 < argc) w = std::atoi(argv[i + 1]), h = std::atoi(argv[i + 2]), i += 2;
    else if (a == "--screen" && i + 1 < argc) want = argv[++i];
    else if (a == "--camera" && i + 3 < argc) { for (float &c : cam) c = (float)std::atof(argv[++i]); }
    else if (a == "--bare") bare = 1;
    else if (a == "--cover") bare = 2;
    else if (a == "--bot") autoplay = true;
  }
  if (!platform::init("Hand in Hand", w, h, shot != nullptr) || !render::init()) return 1;
  saved.load(), sound::volume(saved.volume / 10.0f);
#ifndef PULSE_RELEASE
  if (!shot) selftest.begin();
#endif
  if (!shot) platform::startAudio(fill, sound::kRate);
  if (start >= 0 && start < (int)levels().size()) enter(Story, start, false), go(Skating); else startIntro();
  if (want == "endless") enter(Endless, 0, false), go(Skating);
  if (want == "free") enter(Free, 0, false), go(Skating);
  if (want == "title" || want == "ponds" || want == "options" || want == "how") toTitle();
  if (want == "ponds") go(Ponds);
  if (want == "options") go(Options);
  if (want == "how") go(How);
  if (want == "icon") {  // the two inside a heart they have drawn, a lamp between them
    enter(Story, 0, false), screen = Paused, game.lamps[0].at = {0, -1.3f}, game.lamps[0].lit = true, game.lamps[0].since = 9;
    for (int i = 0; i < 2; i++) {
      Skater &s = game.skater[i];
      s.line.clear(), s.at = {i ? 0.75f : -0.75f, 1.5f}, s.face = i ? -1.0f : 1.0f;
      for (int k = 0; k <= 60; k++) { const float t = 3.14159f * k / 60, x = 3.6f * std::pow(std::sin(t), 3.0f), y = -(2.95f * std::cos(t) - 1.13f * std::cos(2 * t) - 0.45f * std::cos(3 * t) - 0.23f * std::cos(4 * t)); s.line.push_back({{i ? x : -x, y}, 0, k > 0}); }
      s.line.push_back({s.at, 99, false});
      for (P &p : scarf[i]) p = s.at;
    }
    game.joined = true;
  }
  if (want == "ending") enter(Story, (int)levels().size() - 1, false), go(Ending);
  double last = platform::seconds(), logged = last, busy = 0, worst = 0;
  int frames = 0;
#ifndef PLATFORM_PS5
  if (video) {
    platform::poll();
    const int W = platform::width(), H = platform::height();
    const std::string out = video, raw = out + ".f32", pic = out + ".v.mp4";
    char cmd[1024];
    std::snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -r 60 -i - -vf vflip -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p '%s'", W, H, pic.c_str());
    FILE *v = popen(cmd, "w"), *snd = std::fopen(raw.c_str(), "wb");
    if (!v || !snd) return 1;
    std::vector<unsigned char> px((size_t)W * H * 3);
    std::vector<float> au(1600);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    for (double t = 0; t < shotAt + filmFor && !quit; t += 1 / 60.0) {
      now = t, update(1 / 60.0f, {}, {}), fill(au.data(), 800);
      if (t < shotAt) continue;
      render::begin(W, H), draw(), render::end();
      glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, px.data());
      std::fwrite(px.data(), 1, px.size(), v), std::fwrite(au.data(), 4, 1600, snd);
    }
    std::fclose(snd);
    if (pclose(v)) return 1;
    std::snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -i '%s' -f f32le -ar 48000 -ac 2 -i '%s' -c:v copy -c:a aac -b:a 256k -shortest '%s' && rm '%s' '%s'", pic.c_str(), raw.c_str(), video, pic.c_str(), raw.c_str());
    return std::system(cmd) ? 1 : 0;
  }
#endif
  if (shot) for (double t = 0; t < shotAt; t += 1 / 60.0) now = t, update(1 / 60.0f, {}, {});
  while (platform::poll() && !quit) {
    const double t0 = platform::seconds();
    const float dt = (float)std::min(0.05, t0 - last);
    last = t0, now += dt;
    const platform::Pad pad = platform::pad();
    platform::Pad two{};
    platform::pad2(two);
    if (!shot) {
      readKeys(pad, dt), input(), update(dt, pad, two);
#ifndef PULSE_RELEASE
      selftest.tick(dt);
#endif
    }
    render::begin(platform::width(), platform::height());
    if (bare) {
      camx = sx(cam[0]), camy = sy(cam[1]), camk = cam[2], drawPond(1);
      if (bare == 2) render::text("HAND IN HAND", 960, 420, 190, kWarm);
    } else draw();
    render::end();
    if (shot) {
      const int W = platform::width(), H = platform::height();
      std::vector<unsigned char> px(W * H * 3);
      glPixelStorei(GL_PACK_ALIGNMENT, 1), glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, px.data());
      if (FILE *f = std::fopen(shot, "wb")) {
        std::fprintf(f, "P6\n%d %d\n255\n", W, H);
        for (int y = H - 1; y >= 0; y--) std::fwrite(&px[y * W * 3], 1, W * 3, f);
        std::fclose(f);
      }
      break;
    }
    const double work = platform::seconds() - t0;
    busy += work, worst = std::max(worst, work), frames++;
    platform::swap();
    if (t0 > logged + 5) platform::log("perf: %.1f fps, work %.1f ms, slowest %.1f, pond %d, screen %d mode %d", frames / (t0 - logged), 1000 * busy / frames, 1000 * worst, room + 1, screen, mode), logged = t0, busy = worst = 0, frames = 0;
  }
  if (!autoplay) saved.store();
  platform::rumble(0, 0);
  platform::shutdown();
}
