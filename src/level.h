#pragma once
#include <QImage>
#include <QJsonObject>
#include <vector>

// Reads a picture of the screen once and plans a level from it, for Snow and Rain:
// what stands out (words, lines of text, icons, panels) is boxed as sections, one
// section or edge per slot becomes a platform, and the screen is painted once more with
// all of that taken away. Everything is in cells, 4 px of the screen each.
namespace level {
constexpr int Cell = 4;
struct Box { int x0, y0, x1, y1; };
struct Platform { int y, x0, x1, section; };   // section: index into sections, or -1
struct Level {
  int gw = 0, gh = 0;
  std::vector<Box> sections;
  std::vector<Platform> platforms;
  QImage plain;   // gw x gh, everything that stands out painted out
  QImage fog;     // averaged over 48 px: too coarse to read anything in
  QJsonObject json() const;   // what the scenes take
};
// `cells` is the screen at one pixel a cell. byColour: go by colour, not only by
// brightness, so faint and coloured writing counts too (Rain). top: rows a bar at the top
// of the screen takes, left out.
Level plan(const QImage &cells, bool byColour, int top);
}
