#include "render.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "../platform/gl.h"
#include "../platform/platform.h"
#include "fontatlas.h"
#include "gfx.h"

namespace render {
bool postBegin(int w, int h);
void postEnd();

unsigned program(const char *vs, const char *fs) {
  const unsigned p = glCreateProgram();
  for (int i = 0; i < 2; i++) {
    const unsigned s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
    const char *src = i ? fs : vs;
    glShaderSource(s, 1, &src, nullptr), glCompileShader(s);
    int ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char msg[600] = ""; glGetShaderInfoLog(s, sizeof msg, nullptr, msg); platform::log("shader error: %s", msg); }
    glAttachShader(p, s), glDeleteShader(s);
  }
  glLinkProgram(p);
  return p;
}
namespace {
const char *kPondVs = R"(#version 460 core
out vec2 p;  // screen units
void main() { vec2 q = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); gl_Position = vec4(q * 2.0 - 1.0, 0.0, 1.0); p = vec2(q.x * 1920.0, 1080.0 - q.y * 1080.0); })";
// cuts: r = scratches that stay, on 960 x 540; aura: r = where a loop has closed, fading, on 320 x 180
const char *kPondFs = R"(#version 460 core
in vec2 p;
out vec4 o;
uniform sampler2D cuts, aura;
uniform vec4 look;  // time, aurora, lights, thin places
uniform vec3 cam;
uniform vec4 lamp[16];   // x, y, reach
uniform vec4 lampc[16];
uniform vec4 thin[8];    // x, y, r
float hash(vec2 q) { q = fract(q * vec2(0.1031, 0.1030)); q += dot(q, q.yx + 33.33); return fract((q.x + q.y) * q.x); }
float noise(vec2 q) { vec2 i = floor(q), f = fract(q); f = f * f * (3.0 - 2.0 * f); return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y); }
void main() {
  vec2 w = (p - vec2(960.0, 540.0)) / cam.z + cam.xy;  // the place on the pond this pixel shows
  vec2 m = (w - vec2(960.0, 540.0)) / 60.0;
  vec2 e = vec2(m.x / 14.9, (m.y - 0.4) / 7.5);
  float wob = 0.03 * noise(m * 0.8) + 0.02 * noise(m * 2.3);
  float edge = pow(e.x * e.x * e.x * e.x + e.y * e.y * e.y * e.y, 0.25) - 1.0 + wob - 0.025;  // < 0: ice
  vec3 light = vec3(0.0);
  for (int i = 0; i < int(look.z); i++) { vec2 d = (p - lamp[i].xy) / lamp[i].z; float a = 1.0 / (1.0 + 7.0 * dot(d, d)); light += lampc[i].rgb * a * a * lampc[i].a; }
  vec3 night = vec3(0.24, 0.33, 0.54) * (1.0 - 0.35 * length(m / vec2(18.0, 11.0)));
  vec3 col;
  if (edge < 0.0) {
    float cloud = noise(m * 0.45 + 7.0) * 0.6 + noise(m * 1.3) * 0.4;
    vec3 ice = mix(vec3(0.27, 0.45, 0.60), vec3(0.62, 0.82, 0.92), cloud);
    float vein = smoothstep(0.035, 0.0, abs(noise(m * 0.7 + 3.0) - 0.5)) * 0.10 * noise(m * 0.9 + 60.0) + smoothstep(0.02, 0.0, abs(noise(m * 1.9 + 40.0) - 0.5)) * 0.05;
    ice += vein;
    for (int i = 0; i < int(look.w); i++) {
      float d = length(w - thin[i].xy) / thin[i].z + 0.10 * noise(m * 2.0 + float(i) * 9.0) - 0.05;
      float in_ = smoothstep(1.0, 0.86, d);
      vec3 black = vec3(0.03, 0.07, 0.12) + 0.10 * smoothstep(0.03, 0.0, abs(noise(m * 3.0 + 11.0) - 0.5));
      ice = mix(ice, black, 0.86 * in_) + vec3(0.30, 0.42, 0.52) * smoothstep(0.05, 0.0, abs(d - 0.95));
    }
    float cut = texture(cuts, w / vec2(1920.0, 1080.0)).r;
    ice = mix(ice, vec3(0.86, 0.93, 1.0), cut * 0.42);
    col = ice * (night + light);
    // what stands in the sky lies in the ice: the northern light, a few stars
    float band = noise(vec2(m.x * 0.35 + look.x * 0.05, look.x * 0.07)) * 5.0 - 2.5;
    float curtain = exp(-pow((m.y - band) * 0.42, 2.0)) * (0.55 + 0.45 * noise(vec2(m.x * 3.0 + look.x * 0.3, 2.0)));
    col += look.y * curtain * mix(vec3(0.05, 0.42, 0.26), vec3(0.32, 0.12, 0.46), smoothstep(-1.5, 1.8, m.y - band)) * 0.55;
    vec2 s = floor(p / 26.0);
    float st = hash(s + 5.0);
    if (st > 0.985) col += vec3(0.5, 0.6, 0.8) * smoothstep(2.2, 0.4, length(fract(p / 26.0) * 26.0 - 13.0)) * (0.5 + 0.5 * sin(look.x * 1.5 + st * 900.0));
    float au = texture(aura, w / vec2(1920.0, 1080.0)).r;
    col += vec3(1.0, 0.70, 0.32) * au * au * 0.55;
    col *= 0.72 + 0.28 * smoothstep(0.0, 0.05, -edge);
  } else {  // snow, piled a little at the brink
    float d = noise(m * 1.1) * 0.6 + noise(m * 4.0) * 0.25 + noise(m * 14.0) * 0.15;
    vec3 snow = vec3(0.72, 0.79, 0.92) * (0.72 + 0.35 * d);
    snow *= 0.62 + 0.38 * smoothstep(0.0, 0.045, edge);
    snow += 0.5 * step(0.997, hash(floor(p / 3.0))) * (0.5 + 0.5 * sin(look.x * 2.0 + p.x));
    col = snow * (night * 1.5 + light * 0.8);
  }
  o = vec4(col, 1.0);
})";
const char *kShapeVs = R"(#version 460 core
layout(location = 0) in vec2 at;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 kind;
layout(location = 3) in vec4 colour;
out vec2 q;
flat out vec4 k;
out vec4 c;
void main() { q = uv; k = kind; c = colour; gl_Position = vec4(at.x / 960.0 - 1.0, 1.0 - at.y / 540.0, 0.0, 1.0); })";
// k.x: 0 letter, 1 ellipse (k.y = width of its edge), 2 light, 3 rounded box (k.yz half size, k.w radius; q in pixels)
const char *kShapeFs = R"(#version 460 core
in vec2 q;
flat in vec4 k;
in vec4 c;
out vec4 o;
uniform sampler2D atlas;
void main() {
  float a;
  if (k.x < 0.5) a = texture(atlas, q).r;
  else if (k.x < 1.5) a = 1.0 - smoothstep(1.0 - k.y, 1.0, length(q));
  else if (k.x < 2.5) { float d = max(0.0, 1.0 - dot(q, q)); o = vec4(c.rgb * c.a * d * d * d, 0.0); return; }
  else { vec2 d = abs(q) - k.yz + k.w; a = clamp(0.5 - (length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - k.w), 0.0, 1.0); }
  a *= c.a;
  o = vec4(c.rgb * a, a);
})";

struct Vert { float x, y, u, v, k[4]; C c; };
constexpr size_t kMost = 90000;
std::vector<Vert> verts;
float zx = 0, zy = 0, zk = 1, cx = 960, cy = 540, ck = 1;
unsigned pondProg, shapeProg, cutTex, auraTex, atlas, emptyVao, vao, vbo;
int uCam, uCuts, uAura, uLook, uLamp, uLampC, uThin, uAtlas;
std::vector<uint8_t> cut(960 * 540);
int dirty0 = 0, dirty1 = 540;
std::vector<float> auraNow(pond::kGw * pond::kGh);

void quad(const float (&x)[4], const float (&y)[4], float u0, float v0, float u1, float v1, float k0, float k1, float k2, float k3, C c) {
  if (verts.size() + 6 > kMost) return;
  const Vert a = {x[0], y[0], u0, v0, {k0, k1, k2, k3}, c}, b = {x[1], y[1], u1, v0, {k0, k1, k2, k3}, c}, d = {x[2], y[2], u1, v1, {k0, k1, k2, k3}, c}, e = {x[3], y[3], u0, v1, {k0, k1, k2, k3}, c};
  for (Vert v : {a, b, d, a, d, e}) v.x = zx + (v.x - zx) * zk, v.y = zy + (v.y - zy) * zk, v.x = 960 + (v.x - cx) * ck, v.y = 540 + (v.y - cy) * ck, verts.push_back(v);
}
void turned(float x, float y, float hx, float hy, float turn, float u, float v, float k0, float k1, float k2, float k3, C c) {
  const float s = std::sin(turn), o = std::cos(turn), sx[4] = {-hx, hx, hx, -hx}, sy[4] = {-hy, -hy, hy, hy};
  float X[4], Y[4];
  for (int i = 0; i < 4; i++) X[i] = x + sx[i] * o - sy[i] * s, Y[i] = y + sx[i] * s + sy[i] * o;
  quad(X, Y, -u, -v, u, v, k0, k1, k2, k3, c);
}
int glyph(unsigned char c) { return c >= 32 && c < 127 ? c - 32 : '?' - 32; }
void linear(unsigned t, int f) {
  for (int p : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTextureParameteri(t, p, f);
  for (int p : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTextureParameteri(t, p, GL_CLAMP_TO_EDGE);
}
}  // namespace

bool init() {
  pondProg = program(kPondVs, kPondFs), shapeProg = program(kShapeVs, kShapeFs);
  uCam = glGetUniformLocation(pondProg, "cam"), uCuts = glGetUniformLocation(pondProg, "cuts"), uAura = glGetUniformLocation(pondProg, "aura"), uLook = glGetUniformLocation(pondProg, "look"), uLamp = glGetUniformLocation(pondProg, "lamp"), uLampC = glGetUniformLocation(pondProg, "lampc"), uThin = glGetUniformLocation(pondProg, "thin"), uAtlas = glGetUniformLocation(shapeProg, "atlas");
  glCreateVertexArrays(1, &emptyVao);
  glCreateTextures(GL_TEXTURE_2D, 1, &cutTex), glTextureStorage2D(cutTex, 1, GL_R8, 960, 540), linear(cutTex, GL_LINEAR);
  glCreateTextures(GL_TEXTURE_2D, 1, &auraTex), glTextureStorage2D(auraTex, 1, GL_R8, pond::kGw, pond::kGh), linear(auraTex, GL_LINEAR);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glCreateTextures(GL_TEXTURE_2D, 1, &atlas), glTextureStorage2D(atlas, 1, GL_R8, fontatlas::kW, fontatlas::kH);
  glTextureSubImage2D(atlas, 0, 0, 0, fontatlas::kW, fontatlas::kH, GL_RED, GL_UNSIGNED_BYTE, fontatlas::kPixels), linear(atlas, GL_LINEAR);
  glCreateBuffers(1, &vbo), glNamedBufferStorage(vbo, kMost * sizeof(Vert), nullptr, GL_DYNAMIC_STORAGE_BIT);
  glCreateVertexArrays(1, &vao), glVertexArrayVertexBuffer(vao, 0, vbo, 0, sizeof(Vert));
  const int size[4] = {2, 2, 4, 4}, at[4] = {0, 8, 16, 32};
  for (int i = 0; i < 4; i++) glEnableVertexArrayAttrib(vao, i), glVertexArrayAttribFormat(vao, i, size[i], GL_FLOAT, GL_FALSE, at[i]), glVertexArrayAttribBinding(vao, i, 0);
  initPost();
  return true;
}
void begin(int w, int h) {
  postBegin(w, h);
  glDisable(GL_DEPTH_TEST), glDisable(GL_BLEND);
  glClearColor(0, 0, 0, 1), glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  verts.clear();
}
void freshIce() { std::fill(cut.begin(), cut.end(), 0), std::fill(auraNow.begin(), auraNow.end(), 0), dirty0 = 0, dirty1 = 540; }
void scratch(float x0, float y0, float x1, float y1, float deep) {
  const int n = std::max(1, (int)(std::hypot(x1 - x0, y1 - y0) / 1.5f));
  for (int i = 0; i < n; i++) {
    const float x = (x0 + (x1 - x0) * i / n) / 2, y = (y0 + (y1 - y0) * i / n) / 2;
    const int ix = (int)x, iy = (int)y;
    if (ix < 1 || iy < 1 || ix >= 958 || iy >= 538) continue;
    for (int k = 0; k < 4; k++) {
      const int dx = k & 1, dy = k >> 1;
      const float w = (dx ? x - ix : 1 - x + ix) * (dy ? y - iy : 1 - y + iy);
      uint8_t &c = cut[(iy + dy) * 960 + ix + dx];
      c = (uint8_t)std::min(255.0f, c + 90 * w * deep);
    }
    dirty0 = std::min(dirty0, iy), dirty1 = std::max(dirty1, iy + 2);
  }
}
void pond(const pond::Pond &p, const View &v) {
  static std::vector<uint8_t> au(pond::kGw * pond::kGh);
  for (size_t i = 0; i < au.size(); i++) auraNow[i] = std::max(auraNow[i] * 0.985f, p.inside.empty() ? 0.0f : (float)p.inside[i]), au[i] = (uint8_t)auraNow[i];
  if (dirty1 > dirty0) glTextureSubImage2D(cutTex, 0, 0, dirty0, 960, dirty1 - dirty0, GL_RED, GL_UNSIGNED_BYTE, &cut[dirty0 * 960]);
  dirty0 = 540, dirty1 = 0;
  glTextureSubImage2D(auraTex, 0, 0, 0, pond::kGw, pond::kGh, GL_RED, GL_UNSIGNED_BYTE, au.data());
  float l[16][4] = {}, c[16][4] = {}, t[8][4] = {};
  const int nl = std::min<int>(16, (int)v.lights.size()), nt = std::min<int>(8, (int)v.thin.size());
  for (int i = 0; i < nl; i++) l[i][0] = v.lights[i].x, l[i][1] = v.lights[i].y, l[i][2] = v.lights[i].r, c[i][0] = v.lights[i].c.r, c[i][1] = v.lights[i].c.g, c[i][2] = v.lights[i].c.b, c[i][3] = v.lights[i].c.a;
  for (int i = 0; i < nt; i++) t[i][0] = v.thin[i].x, t[i][1] = v.thin[i].y, t[i][2] = v.thin[i].r;
  glUseProgram(pondProg);
  glUniform3f(uCam, cx, cy, ck), glUniform1i(uCuts, 0), glUniform1i(uAura, 1), glUniform4f(uLook, v.time, v.aurora, (float)nl, (float)nt);
  glUniform4fv(uLamp, 16, l[0]), glUniform4fv(uLampC, 16, c[0]), glUniform4fv(uThin, 8, t[0]);
  glBindTextureUnit(0, cutTex), glBindTextureUnit(1, auraTex);
  glBindVertexArray(emptyVao), glDrawArrays(GL_TRIANGLES, 0, 3);
}
void dot(float x, float y, float rx, float ry, float turn, C c, float soft) { turned(x, y, rx, ry, turn, 1, 1, 1, std::max(soft, 1.5f / std::max(1.0f, std::min(rx, ry))), 0, 0, c); }
void glow(float x, float y, float r, C c) { turned(x, y, r, r, 0, 1, 1, 2, 0, 0, 0, c); }
void box(float x, float y, float w, float h, float round, C c, float turn) { turned(x, y, w / 2 + 1, h / 2 + 1, turn, w / 2 + 1, h / 2 + 1, 3, w / 2, h / 2, std::min(round, std::min(w, h) / 2), c); }
void line(float x0, float y0, float x1, float y1, float wide, C c) { box((x0 + x1) / 2, (y0 + y1) / 2, std::hypot(x1 - x0, y1 - y0) + wide, wide, wide / 2, c, std::atan2(y1 - y0, x1 - x0)); }
float textWidth(const std::string &s, float em) {
  float w = 0;
  for (unsigned char c : s) w += fontatlas::kAdvance[glyph(c)];
  return w * em / fontatlas::kEm;
}
void text(const std::string &s, float x, float y, float em, C c, int align) {
  using namespace fontatlas;
  const float k = em / kEm;
  x -= textWidth(s, em) * (align + 1) / 2;
  for (unsigned char ch : s) {
    const int g = glyph(ch);
    const float u = (float)(g % kCols * kCellW), v = (float)(g / kCols * kCellH), x0 = x - kPad * k, y0 = y - kBase * k;
    const float X[4] = {x0, x0 + kCellW * k, x0 + kCellW * k, x0}, Y[4] = {y0, y0, y0 + kCellH * k, y0 + kCellH * k};
    if (ch != ' ') quad(X, Y, u / kW, v / kH, (u + kCellW) / kW, (v + kCellH) / kH, 0, 0, 0, 0, c);
    x += kAdvance[g] * k;
  }
}
void camera(float x, float y, float k) { cx = x, cy = y, ck = k; }
void zoom(float x, float y, float k) { zx = x, zy = y, zk = k; }
void end() {
  if (!verts.empty()) {
    glNamedBufferSubData(vbo, 0, verts.size() * sizeof(Vert), verts.data());
    glEnable(GL_BLEND), glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(shapeProg), glUniform1i(uAtlas, 0), glBindTextureUnit(0, atlas);
    glBindVertexArray(vao), glDrawArrays(GL_TRIANGLES, 0, (int)verts.size());
    glDisable(GL_BLEND);
  }
  postEnd();
}
}  // namespace render
