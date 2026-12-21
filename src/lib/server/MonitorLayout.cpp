/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/MonitorLayout.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <vector>

namespace deskflow::server {

namespace {

using Point = MonitorLayout::Point;

bool isHorizontal(Direction direction)
{
  return direction == Direction::Left || direction == Direction::Right;
}

Point clampTo(const MonitorRect &rect, Point p)
{
  const auto [x, y] = closestPosition(rect, p.x, p.y);
  return {x, y};
}

Point operator+(Point a, Point b)
{
  return {a.x + b.x, a.y + b.y};
}

Point operator-(Point a, Point b)
{
  return {a.x - b.x, a.y - b.y};
}

MonitorRect translated(const MonitorRect &rect, Point offset)
{
  return {rect.x + offset.x, rect.y + offset.y, rect.w, rect.h};
}

//! Move a position on the monitor to the pixel on the given side
Point onSide(const MonitorRect &rect, Direction side, Point p)
{
  switch (side) {
    using enum Direction;
  case Left:
    p.x = rect.x;
    break;
  case Right:
    p.x = rect.right() - 1;
    break;
  case Top:
    p.y = rect.y;
    break;
  case Bottom:
    p.y = rect.bottom() - 1;
    break;
  default:
    break;
  }
  return p;
}

//! Get the next pixel in the given direction
Point step(Direction direction, Point p)
{
  switch (direction) {
    using enum Direction;
  case Left:
    return {p.x - 1, p.y};
  case Right:
    return {p.x + 1, p.y};
  case Top:
    return {p.x, p.y - 1};
  case Bottom:
    return {p.x, p.y + 1};
  default:
    return p;
  }
}

//! Get how far \p p has to travel to reach the rect, or -1 if it never does
int64_t distanceTo(const MonitorRect &rect, Direction direction, Point p)
{
  if (isHorizontal(direction) ? (p.y < rect.y || p.y >= rect.bottom()) : (p.x < rect.x || p.x >= rect.right())) {
    return -1;
  }

  int64_t toNearSide = 0;
  int64_t toFarSide = 0;
  switch (direction) {
    using enum Direction;
  case Left:
    toNearSide = int64_t{p.x} - (rect.right() - 1);
    toFarSide = int64_t{p.x} - rect.x;
    break;
  case Right:
    toNearSide = int64_t{rect.x} - p.x;
    toFarSide = int64_t{rect.right()} - 1 - p.x;
    break;
  case Top:
    toNearSide = int64_t{p.y} - (rect.bottom() - 1);
    toFarSide = int64_t{p.y} - rect.y;
    break;
  case Bottom:
    toNearSide = int64_t{rect.y} - p.y;
    toFarSide = int64_t{rect.bottom()} - 1 - p.y;
    break;
  default:
    return -1;
  }
  return toFarSide < 0 ? -1 : std::max<int64_t>(toNearSide, 0);
}

//! Find which side of the rect is crossed first when going from a point inside to one outside
Direction exitSide(const MonitorRect &rect, Point from, Point to)
{
  using enum Direction;
  auto horizontal = NoDirection;
  auto vertical = NoDirection;
  double horizontalTime = std::numeric_limits<double>::max();
  double verticalTime = std::numeric_limits<double>::max();

  if (to.x < rect.x) {
    horizontal = Left;
    horizontalTime = static_cast<double>(from.x - rect.x) / (from.x - to.x);
  } else if (to.x >= rect.right()) {
    horizontal = Right;
    horizontalTime = static_cast<double>(rect.right() - 1 - from.x) / (to.x - from.x);
  }
  if (to.y < rect.y) {
    vertical = Top;
    verticalTime = static_cast<double>(from.y - rect.y) / (from.y - to.y);
  } else if (to.y >= rect.bottom()) {
    vertical = Bottom;
    verticalTime = static_cast<double>(rect.bottom() - 1 - from.y) / (to.y - from.y);
  }
  return horizontalTime <= verticalTime ? horizontal : vertical;
}

//! Find where the line between two points meets the given side of the rect
Point exitPoint(const MonitorRect &rect, Direction side, Point from, Point to)
{
  auto exit = onSide(rect, side, from);
  if (isHorizontal(side)) {
    const auto time = static_cast<double>(exit.x - from.x) / (to.x - from.x);
    exit.y = from.y + static_cast<int32_t>(std::lround(time * (to.y - from.y)));
  } else {
    const auto time = static_cast<double>(exit.y - from.y) / (to.y - from.y);
    exit.x = from.x + static_cast<int32_t>(std::lround(time * (to.x - from.x)));
  }
  return clampTo(rect, exit);
}

} // namespace

void MonitorLayout::setComputer(const std::string &name, Point offset, const MonitorList &monitors)
{
  Computer computer{offset, {}};
  std::ranges::copy_if(monitors, std::back_inserter(computer.monitors), [](const auto &monitor) {
    return monitor.w > 0 && monitor.h > 0;
  });

  if (computer.monitors.empty()) {
    m_computers.erase(name);
  } else {
    m_computers.insert_or_assign(name, std::move(computer));
  }
}

void MonitorLayout::clear()
{
  m_computers.clear();
}

bool MonitorLayout::hasComputer(const std::string &name) const
{
  return m_computers.contains(name);
}

const MonitorRect *MonitorLayout::nearest(const Computer &computer, Point position) const
{
  const MonitorRect *best = nullptr;
  auto bestDistance = std::numeric_limits<int64_t>::max();
  for (const auto &monitor : computer.monitors) {
    const auto delta = clampTo(monitor, position) - position;
    const auto distance = int64_t{delta.x} * delta.x + int64_t{delta.y} * delta.y;
    if (distance < bestDistance) {
      best = &monitor;
      bestDistance = distance;
    }
  }
  return best;
}

MonitorRect MonitorLayout::monitorAt(const std::string &name, Point position) const
{
  const auto it = m_computers.find(name);
  return it == m_computers.end() ? MonitorRect{} : *nearest(it->second, position);
}

MonitorLayout::Point MonitorLayout::clamp(const std::string &name, Point position) const
{
  const auto it = m_computers.find(name);
  return it == m_computers.end() ? position : clampTo(*nearest(it->second, position), position);
}

std::optional<MonitorLayout::Crossing>
MonitorLayout::neighbor(const std::string &name, Direction direction, Point position) const
{
  const auto source = m_computers.find(name);
  if (source == m_computers.end() || direction == Direction::NoDirection) {
    return std::nullopt;
  }

  const auto &monitor = *nearest(source->second, position);
  const auto exit = onSide(monitor, direction, clampTo(monitor, position));
  const auto outside = step(direction, exit) + source->second.offset;

  const std::string *bestName = nullptr;
  const Computer *bestComputer = nullptr;
  MonitorRect bestRect;
  auto bestDistance = std::numeric_limits<int64_t>::max();
  for (const auto &[otherName, other] : m_computers) {
    const bool isSource = (&other == &source->second);
    for (const auto &candidate : other.monitors) {
      const auto rect = translated(candidate, other.offset);
      const auto distance = distanceTo(rect, direction, outside);
      if (distance < 0) {
        continue;
      }
      // the computer's own monitors win when monitors overlap
      if (distance < bestDistance || (distance == bestDistance && isSource)) {
        bestName = &otherName;
        bestComputer = &other;
        bestRect = rect;
        bestDistance = distance;
      }
    }
  }

  if (bestComputer == nullptr || bestComputer == &source->second) {
    return std::nullopt;
  }
  return Crossing{*bestName, direction, exit, clampTo(bestRect, outside) - bestComputer->offset};
}

MonitorLayout::Move MonitorLayout::move(const std::string &name, Point from, Point to, bool canCross) const
{
  const auto it = m_computers.find(name);
  if (it == m_computers.end()) {
    return {std::nullopt, to};
  }

  const auto &monitors = it->second.monitors;
  const auto *monitor = nearest(it->second, from);
  auto current = clampTo(*monitor, from);

  // each pass either enters another monitor or stops one axis at an edge, so
  // this ends long before the limit unless monitors overlap in a strange way
  const auto maxPasses = 4 * monitors.size() + 4;
  for (size_t pass = 0; pass < maxPasses && !monitor->contains(to.x, to.y); ++pass) {
    const auto side = exitSide(*monitor, current, to);
    const auto exit = exitPoint(*monitor, side, current, to);
    const auto outside = step(side, exit);

    const auto next = std::ranges::find_if(monitors, [&outside](const auto &candidate) {
      return candidate.contains(outside.x, outside.y);
    });
    if (next != monitors.end()) {
      monitor = &*next;
      current = outside;
      continue;
    }

    if (canCross) {
      if (auto crossing = neighbor(name, side, exit)) {
        // keep the rest of the motion, but don't leave the monitor being entered
        const auto target = crossing->entry + (to - outside);
        crossing->entry = clampTo(monitorAt(crossing->computer, crossing->entry), target);
        return {crossing, exit};
      }
    }

    // nothing there, slide along the edge
    current = exit;
    to = isHorizontal(side) ? Point{exit.x, to.y} : Point{to.x, exit.y};
  }

  return {std::nullopt, clampTo(*monitor, to)};
}

bool MonitorLayout::isAtEdge(const std::string &name, Direction direction, Point position, int32_t depth) const
{
  if (!hasComputer(name)) {
    return false;
  }

  const auto monitor = monitorAt(name, position);
  const auto inside = clampTo(monitor, position);
  const auto toEdge = onSide(monitor, direction, inside) - inside;
  return std::abs(toEdge.x) + std::abs(toEdge.y) < depth && neighbor(name, direction, inside).has_value();
}

bool MonitorLayout::contains(const std::string &name, Point position) const
{
  const auto it = m_computers.find(name);
  return it != m_computers.end() && std::ranges::any_of(it->second.monitors, [&position](const auto &monitor) {
           return monitor.contains(position.x, position.y);
         });
}

std::string MonitorLayout::closestComputer(const std::string &name, Direction direction, Point position) const
{
  const auto source = m_computers.find(name);
  if (source == m_computers.end() || direction == Direction::NoDirection) {
    return {};
  }

  const auto &monitor = *nearest(source->second, position);
  const auto outside = step(direction, onSide(monitor, direction, clampTo(monitor, position))) + source->second.offset;

  std::string best;
  auto bestDistance = std::numeric_limits<int64_t>::max();
  bool bestIsAhead = false;
  for (const auto &[otherName, other] : m_computers) {
    if (&other == &source->second) {
      continue;
    }
    for (const auto &candidate : other.monitors) {
      const auto rect = translated(candidate, other.offset);
      // move sideways until the monitor is straight ahead
      const auto aside = clampTo(rect, outside);
      const auto start = isHorizontal(direction) ? Point{outside.x, aside.y} : Point{aside.x, outside.y};
      const auto ahead = distanceTo(rect, direction, start);
      if (ahead < 0) {
        continue;
      }
      const bool isAhead = (start == outside);
      const auto distance = ahead + std::abs(int64_t{start.x} - outside.x) + std::abs(int64_t{start.y} - outside.y);
      if ((isAhead && !bestIsAhead) || (isAhead == bestIsAhead && distance < bestDistance)) {
        best = otherName;
        bestDistance = distance;
        bestIsAhead = isAhead;
      }
    }
  }
  return best;
}

MonitorLayout::Point MonitorLayout::avoidEdges(const std::string &name, Point position, int32_t depth) const
{
  const auto monitor = monitorAt(name, position);
  auto result = clamp(name, position);
  if (depth <= 0 || monitor.w <= 2 * depth || monitor.h <= 2 * depth) {
    return result;
  }

  using enum Direction;
  if (result.x < monitor.x + depth && neighbor(name, Left, result)) {
    result.x = monitor.x + depth;
  } else if (result.x >= monitor.right() - depth && neighbor(name, Right, result)) {
    result.x = monitor.right() - 1 - depth;
  }
  if (result.y < monitor.y + depth && neighbor(name, Top, result)) {
    result.y = monitor.y + depth;
  } else if (result.y >= monitor.bottom() - depth && neighbor(name, Bottom, result)) {
    result.y = monitor.bottom() - 1 - depth;
  }
  return result;
}

MonitorEdgeList MonitorLayout::edges(const std::string &name) const
{
  MonitorEdgeList result;
  const auto it = m_computers.find(name);
  if (it == m_computers.end()) {
    return result;
  }

  const auto &source = it->second;
  for (const auto &monitor : source.monitors) {
    using enum Direction;
    for (const auto side : {Left, Right, Top, Bottom}) {
      const bool horizontal = isHorizontal(side);
      const auto first = horizontal ? monitor.y : monitor.x;
      const auto last = horizontal ? monitor.bottom() : monitor.right();

      // what lies beyond the edge can only change where some monitor starts or ends
      std::vector<int32_t> stops = {first, last};
      for (const auto &[_, other] : m_computers) {
        for (const auto &candidate : other.monitors) {
          const auto rect = translated(candidate, other.offset - source.offset);
          for (const auto stop : {horizontal ? rect.y : rect.x, horizontal ? rect.bottom() : rect.right()}) {
            if (stop > first && stop < last) {
              stops.push_back(stop);
            }
          }
        }
      }
      std::ranges::sort(stops);
      const auto duplicates = std::ranges::unique(stops);
      stops.erase(duplicates.begin(), duplicates.end());

      const auto firstOfSide = result.size();
      for (size_t i = 0; i + 1 < stops.size(); ++i) {
        const auto position = horizontal ? Point{monitor.x, stops[i]} : Point{stops[i], monitor.y};
        // with overlapping monitors the position may resolve to a different monitor
        if (*nearest(source, onSide(monitor, side, position)) != monitor ||
            !neighbor(name, side, onSide(monitor, side, position))) {
          continue;
        }
        if (result.size() > firstOfSide && result.back().end == stops[i]) {
          result.back().end = stops[i + 1];
        } else {
          result.push_back({monitor, side, stops[i], stops[i + 1]});
        }
      }
    }
  }
  return result;
}

} // namespace deskflow::server
