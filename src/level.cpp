#include "level.h"
#include <QJsonArray>
#include <algorithm>
#include <array>
#include <cmath>

namespace level {
namespace {
constexpr int Tile = 12;     // cells: the usual colour is worked out once per 48 px
constexpr int Rim = 4;       // how deep the top edge of a big shape counts
constexpr int Band = 24;     // rows between platform tiers: 96 px, inside every character's jump
constexpr int Sector = 110;  // columns per platform slot across a tier

struct Run { int y, x0, x1, strength; };
struct Tone { int c[3]; double even; };   // even: how much of the neighbourhood is close to it
using Mask = std::vector<std::vector<uchar>>;

struct Pic {
  int w, h;
  std::vector<uchar> px;   // rgb, rows packed tight
  const uchar *at(int x, int y) const { return &px[(size_t(y) * w + x) * 3]; }
  uchar *at(int x, int y) { return &px[(size_t(y) * w + x) * 3]; }
};

Pic take(const QImage &im) {
  const QImage s = im.convertToFormat(QImage::Format_RGB888);
  Pic p{s.width(), s.height(), std::vector<uchar>(size_t(s.width()) * s.height() * 3)};
  for (int y = 0; y < p.h; y++) memcpy(p.at(0, y), s.constScanLine(y), size_t(p.w) * 3);
  return p;
}
QImage give(const Pic &p) { return QImage(p.px.data(), p.w, p.h, p.w * 3, QImage::Format_RGB888).copy(); }

// The usual colour round each tile (the median over it and its neighbours): the paper
// under a line of text, the sky behind a roof.
std::vector<std::vector<Tone>> localTones(const Pic &p) {
  const int tw = (p.w + Tile - 1) / Tile, th = (p.h + Tile - 1) / Tile;
  std::vector<std::vector<Tone>> tones(th, std::vector<Tone>(tw));
  std::vector<uchar> near;
  for (int ty = 0; ty < th; ty++)
    for (int tx = 0; tx < tw; tx++) {
      Tone &t = tones[ty][tx];
      t.even = 1;
      const int x0 = std::max(0, tx * Tile - Tile) / 2 * 2, x1 = std::min(p.w, (tx * Tile + 2 * Tile) / 2 * 2);
      for (int c = 0; c < 3; c++) {
        near.clear();
        for (int y = std::max(0, ty * Tile - Tile); y < std::min(p.h, ty * Tile + 2 * Tile); y += 3)
          for (int x = x0; x < x1; x += 2) near.push_back(p.at(x, y)[c]);
        const auto middle = near.begin() + near.size() / 2;
        std::nth_element(near.begin(), middle, near.end());
        const int mid = *middle;
        t.c[c] = mid;
        const auto like = std::count_if(near.begin(), near.end(), [&](uchar v) { return v >= mid - 8 && v <= mid + 8; });
        t.even = std::min(t.even, double(like) / double(near.size()));
      }
    }
  return tones;
}

// Horizontal runs where the picture changes sharply from one row to the next.
std::vector<Run> edgeRuns(const Pic &p, int threshold, int least) {
  std::vector<int> lum(size_t(p.w) * p.h), grad(size_t(p.w) * p.h);
  for (size_t i = 0; i < lum.size(); i++) lum[i] = (3 * p.px[i * 3] + 6 * p.px[i * 3 + 1] + p.px[i * 3 + 2]) / 10;
  const size_t w = p.w;
  for (int y = 1; y < p.h - 1; y++)
    for (size_t x = 0; x < w; x++) grad[y * w + x] = std::abs(lum[(y - 1) * w + x] - lum[(y + 1) * w + x]);
  std::vector<Run> runs;
  for (int y = 3; y < p.h - 3; y++) {
    const int *g = &grad[y * w], *up = g - w, *down = g + w;
    int start = -1;
    for (int x = 0; x <= p.w; x++) {
      const bool on = x < p.w && g[x] > threshold && g[x] >= up[x] && g[x] > down[x];
      if (on && start < 0) start = x;
      else if (!on && start >= 0) {
        if (x - start >= least) {
          int sum = 0;
          for (int k = start; k < x; k++) sum += g[k];
          runs.push_back({y, start, x - 1, sum / (x - start)});
        }
        start = -1;
      }
    }
  }
  return runs;
}

// The screen with everything small taken away: the tile tones, blended from tile to tile.
// On a mostly plain screen a big even panel (a window) goes too, leaving the plain.
Pic paper(const Pic &p, const std::vector<std::vector<Tone>> &tones, const int usual[3]) {
  const int th = int(tones.size()), tw = int(tones[0].size());
  auto off = [](const int *a, const int *b) { return std::max({std::abs(a[0] - b[0]), std::abs(a[1] - b[1]), std::abs(a[2] - b[2])}); };
  std::vector<std::vector<std::array<int, 3>>> flat(th, std::vector<std::array<int, 3>>(tw));
  int plain = 0;
  for (int y = 0; y < th; y++)
    for (int x = 0; x < tw; x++) {
      const Tone &t = tones[y][x];
      flat[y][x] = {t.c[0], t.c[1], t.c[2]};
      plain += t.even > 0.5 && off(t.c, usual) < 12;
    }
  if (plain > 0.3 * (th * tw)) {
    std::vector<std::vector<uchar>> panel(th, std::vector<uchar>(tw));
    for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) panel[y][x] = tones[y][x].even > 0.5 && off(tones[y][x].c, usual) > 45;
    for (int y = 0; y < th; y++)
      for (int x = 0; x < tw; x++) {
        if (off(tones[y][x].c, usual) <= 45) continue;
        // with its fringe, but not a lone even patch in a picture
        int near = 0;
        bool big = false;
        for (int j = std::max(0, y - 1); j < std::min(th, y + 2); j++)
          for (int i = std::max(0, x - 1); i < std::min(tw, x + 2); i++) {
            if ((j == y && i == x) || !panel[j][i] || off(tones[y][x].c, tones[j][i].c) >= 130) continue;
            near++;
            int round = 0;
            for (int n = std::max(0, j - 1); n < std::min(th, j + 2); n++)
              for (int m = std::max(0, i - 1); m < std::min(tw, i + 2); m++) round += panel[n][m];
            big |= round > 3;
          }
        if (near >= (panel[y][x] ? 3 : 1) && big) flat[y][x] = {usual[0], usual[1], usual[2]};
      }
  }
  auto place = [](int at, int n, int &i, int &k) {
    const double f = std::max(0.0, std::min(n - 1.0, (at + 0.5) / Tile - 0.5));
    i = std::min(int(f), std::max(0, n - 2));
    k = std::min(i + 1, n - 1);
    return f - i;
  };
  Pic out{p.w, p.h, std::vector<uchar>(p.px.size())};
  std::vector<double> line(tw);
  for (int y = 0; y < p.h; y++) {
    int j, j1;
    const double f = place(y, th, j, j1);
    for (int c = 0; c < 3; c++) {
      for (int x = 0; x < tw; x++) line[x] = flat[j][x][c] + (flat[j1][x][c] - flat[j][x][c]) * f;
      for (int x = 0; x < p.w; x++) {
        int i, k;
        const double g = place(x, tw, i, k);
        out.at(x, y)[c] = uchar(int(line[i] + (line[k] - line[i]) * g));
      }
    }
  }
  return out;
}

// What stands out from what is round it, one byte a cell, and the picture with those
// cells painted out. Detail counts (letters, icons, the lines of a drawing), and the top
// rim of any bigger shape, which otherwise keeps its body.
Mask standsOut(const Pic &p, const std::vector<Run> &runs, bool byColour, Pic &bg) {
  const int w = p.w, h = p.h;
  int usual[3];
  for (int c = 0; c < 3; c++) {
    std::vector<uchar> some;
    for (size_t i = 0; i < size_t(w) * h; i += 16) some.push_back(p.px[i * 3 + c]);
    std::sort(some.begin(), some.end());
    usual[c] = some[std::min(some.size() - 1, p.px.size() / 96)];
  }
  const int limit = byColour ? 26 : 30;
  const Pic under = paper(p, localTones(p), usual);
  Mask mask(h, std::vector<uchar>(w));
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const uchar *a = p.at(x, y), *b = under.at(x, y);
      const int r = a[0] - b[0], g = a[1] - b[1], q = a[2] - b[2];
      mask[y][x] = byColour ? std::abs(r) > limit || std::abs(g) > limit || std::abs(q) > limit : std::abs(3 * r + 6 * g + q) > limit * 10;
    }
  // painted out a cell wider all round, to take the soft edges of letters along
  bg = p;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if (mask[y][x] || (x && mask[y][x - 1]) || (x < w - 1 && mask[y][x + 1]) || (y && mask[y - 1][x]) || (y < h - 1 && mask[y + 1][x]))
        memcpy(bg.at(x, y), under.at(x, y), 3);
  // rims: the shape is the side further from the screen's usual tone, and only an edge
  // it has on top can carry anything
  for (const Run &e : runs) {
    if (e.x1 - e.x0 < 14 || e.strength <= limit || e.y < 3 || e.y + Rim >= h) continue;
    const int mid = (e.x0 + e.x1) / 2;
    int far[2] = {};
    for (int c = 0; c < 3; c++) {
      far[0] += std::abs(p.at(mid, e.y - 2)[c] - usual[c]);
      far[1] += std::abs(p.at(mid, e.y + 2)[c] - usual[c]);
    }
    if (far[1] <= far[0]) continue;
    int on = 0;
    for (int x = e.x0; x <= e.x1; x++) on += mask[e.y + 2][x];
    if (on * 2 > e.x1 - e.x0) continue;
    for (int r = e.y; r < e.y + Rim; r++) {
      std::fill(mask[r].begin() + e.x0, mask[r].begin() + e.x1 + 1, 1);
      memcpy(bg.at(e.x0, r), p.at(e.x0, e.y - 2), size_t(e.x1 - e.x0 + 1) * 3);
    }
  }
  return mask;
}

// Box what stands out: words, lines of text, icons, pieces of an outline. Biggest first.
std::vector<Box> findSections(const Mask &mask, int w, int h, int top) {
  std::vector<Box> boxes;
  std::vector<int> open, still;
  for (int y = std::max(0, top + 2); y < h - 3; y++) {
    const auto &row = mask[y];
    std::vector<std::pair<int, int>> runs;
    for (int x = 0; x < w;) {
      if (!row[x]) { x++; continue; }
      // gaps of a cell or two are the space between letters
      int end = x, last = x;
      for (; end < w && end - last <= 3; end++) if (row[end]) last = end;
      end = last + 1;
      for (int start = x; end - 1 - start >= 1;) {
        const int cut = std::min(end - 1, start + 47);
        runs.push_back({start, cut});
        start = cut + 1;
      }
      x = end;
    }
    still.clear();
    for (const auto &[x0, x1] : runs) {
      int home = -1;
      for (int k : open) {
        const Box &b = boxes[k];
        if (b.y1 != y - 1 || b.y1 - b.y0 >= 5) continue;
        const int over = std::min(x1, b.x1) - std::max(x0, b.x0) + 1;
        if (over * 2 >= std::min(x1 - x0, b.x1 - b.x0) + 1 && std::max(x1, b.x1) - std::min(x0, b.x0) < 64) { home = k; break; }
      }
      if (home >= 0) {
        Box &b = boxes[home];
        b = {std::min(x0, b.x0), b.y0, std::max(x1, b.x1), y};
      } else {
        home = int(boxes.size());
        boxes.push_back({x0, y, x1, y});
      }
      still.push_back(home);
    }
    open = still;
  }
  auto area = [](const Box &b) { return (b.x1 - b.x0 + 1) * (b.y1 - b.y0 + 1); };
  std::stable_sort(boxes.begin(), boxes.end(), [&](const Box &a, const Box &b) { return area(a) > area(b); });
  if (boxes.size() > 6000) boxes.resize(6000);
  return boxes;
}

Pic fog(const Pic &p) {
  constexpr int Block = 12;
  const int fw = std::max(1, p.w / Block), fh = std::max(1, p.h / Block);
  std::vector<std::array<double, 3>> grid(size_t(fw) * fh);
  for (int by = 0; by < fh; by++)
    for (int bx = 0; bx < fw; bx++) {
      const int y0 = by * p.h / fh, y1 = (by + 1) * p.h / fh, x0 = bx * p.w / fw, x1 = (bx + 1) * p.w / fw;
      for (int c = 0; c < 3; c++) {
        qint64 sum = 0;
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) sum += p.at(x, y)[c];
        grid[by * fw + bx][c] = double(sum) / ((x1 - x0) * (y1 - y0));
      }
    }
  Pic out{fw, fh, std::vector<uchar>(size_t(fw) * fh * 3)};
  for (int y = 0; y < fh; y++)
    for (int x = 0; x < fw; x++)
      for (int c = 0; c < 3; c++) {
        double sum = 0;
        int n = 0;
        for (int j = std::max(0, y - 1); j < std::min(fh, y + 2); j++)
          for (int i = std::max(0, x - 1); i < std::min(fw, x + 2); i++, n++) sum += grid[j * fw + i][c];
        out.at(x, y)[c] = uchar(std::nearbyint(sum / n));
      }
  return out;
}

// Pick the platforms: tier by tier from the bottom, one per slot across the screen, slots
// offset on alternate tiers so the way up zigzags. A platform is the widest section in its
// slot (a line of text, a button); where a slot has none, the strongest edge there, or a
// broken outline.
std::vector<Platform> planLevel(int w, int h, const std::vector<Box> &boxes, const std::vector<Run> &strong, int top) {
  std::vector<Platform> chosen;
  auto clear = [&](int y, int x0, int x1) {
    return std::none_of(chosen.begin(), chosen.end(), [&](const Platform &c) { return std::abs(y - c.y) < 14 && x0 <= c.x1 + 6 && x1 >= c.x0 - 6; });
  };
  const int lowest = h - 14;
  for (int tier = 0; lowest - Band * (tier + 1) > top + 6; tier++) {
    const int yHi = lowest - Band * tier, yLo = yHi - Band, offset = tier % 2 * Sector / 2;
    for (int slot = -1; slot * Sector + offset < w; slot++) {
      const int s0 = slot * Sector + offset, s1 = s0 + Sector;
      auto here = [&](int y, int mid) { return yLo < y && y <= yHi && s0 <= mid && mid < s1; };
      Platform best{0, 0, 0, -1};
      bool got = false;
      for (size_t i = 0; i < boxes.size(); i++) {
        const Box &b = boxes[i];
        if (b.x1 - b.x0 < 11 || !here(b.y0, (b.x0 + b.x1) / 2)) continue;
        if (clear(b.y0, b.x0, b.x1) && (!got || b.x1 - b.x0 > best.x1 - best.x0)) { best = {b.y0, b.x0, b.x1, int(i)}; got = true; }
      }
      if (!got) {
        int score = 0;
        for (const Run &e : strong) {
          const int mid = (e.x0 + e.x1) / 2, worth = e.strength * std::min(e.x1 - e.x0, 60);
          if (!here(e.y, mid) || e.x1 - e.x0 < 12 || worth <= score || !clear(e.y, e.x0, e.x1)) continue;
          score = worth;
          best = {e.y, std::max(e.x0, mid - 35), std::min(e.x1, mid + 35), -1};
          got = true;
        }
      }
      if (!got) {
        // nothing long enough: bits of an outline that nearly line up
        std::vector<Box> bits;
        for (const Box &b : boxes) if (b.x1 - b.x0 < 11 && here(b.y0, b.x0)) bits.push_back(b);
        int most = 13;
        for (const Box &a : bits) {
          int sum = 0, end = 0;
          for (const Box &b : bits)
            if (std::abs(b.y0 - a.y0) <= 2 && a.x0 <= b.x0 && b.x0 <= a.x0 + 26) { sum += b.x1 - b.x0 + 1; end = std::max(end, b.x1); }
          if (sum > most && clear(a.y0, a.x0, end)) { most = sum; best = {a.y0, a.x0, end, -1}; got = true; }
        }
      }
      if (got) chosen.push_back(best);
    }
  }
  return chosen;
}
}  // namespace

Level plan(const QImage &cells, bool byColour, int top) {
  Level out;
  if (cells.width() < 24 || cells.height() < 24) return out;
  const Pic p = take(cells);
  out.gw = p.w;
  out.gh = p.h;
  const auto strong = edgeRuns(p, 30, 10);
  Pic bg;
  const Mask mask = standsOut(p, strong, byColour, bg);
  out.sections = findSections(mask, p.w, p.h, top);
  out.platforms = planLevel(p.w, p.h, out.sections, strong, top);
  out.plain = give(bg);
  out.fog = give(fog(bg));
  return out;
}

QJsonObject Level::json() const {
  QJsonArray secs, plats;
  for (const Box &b : sections) secs.append(QJsonArray{b.x0, b.y0, b.x1, b.y1});
  for (const Platform &p : platforms) plats.append(QJsonArray{p.y, p.x0, p.x1, p.section});
  return {{"gw", gw}, {"gh", gh}, {"sections", secs}, {"platforms", plats}};
}
}  // namespace level
