#pragma once
// Two passes into an HDR picture, then bloom (post.cpp): the pond (one full-screen shader) and everything on it (one batch, one draw call: the console's
// driver is slow per call). U: a virtual screen of 1920 x 1080, y down; 60 to the metre.
#include <string>
#include <vector>

#include "../core/pond.h"
namespace render {
constexpr float kMetre = 60;
struct C { float r, g, b, a = 1; };
struct Light { float x, y, r; C c; };  // screen units; at most 16 are used
struct View { float time = 0, aurora = 0, snow = 0; std::vector<Light> lights; std::vector<Light> thin; };
bool init();
void begin(int w, int h);
void scratch(float x0, float y0, float x1, float y1, float deep);  // a cut that stays in the ice, screen units
void freshIce();
void pond(const pond::Pond &p, const View &v);
// shapes, drawn in the order given at end()
void dot(float x, float y, float rx, float ry, float turn, C c, float soft = 0);  // ellipse
void glow(float x, float y, float r, C c);                                         // light: adds
void box(float x, float y, float w, float h, float round, C c, float turn = 0);    // x, y: the middle
void line(float x0, float y0, float x1, float y1, float wide, C c);
void text(const std::string &s, float x, float y, float em, C c, int align = 0);   // y: baseline. align: -1 left, 0 middle, 1 right
float textWidth(const std::string &s, float em);
void zoom(float x, float y, float k);  // everything after this is k times as big about x, y; k = 1 ends it
void camera(float x, float y, float k);  // all shapes after this: screen point x, y in the middle, k times as big. (960, 540, 1) = none
void end();
}  // namespace render
