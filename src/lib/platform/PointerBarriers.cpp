/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/PointerBarriers.h"

#include "base/Log.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace deskflow {

namespace {

bool isVertical(Direction side)
{
  return side == Direction::Left || side == Direction::Right;
}

//! Get the coordinate of the line that the side is on, just past the monitor for right and bottom
int32_t lineOf(const MonitorRect &rect, Direction side)
{
  switch (side) {
    using enum Direction;
  case Left:
    return rect.x;
  case Right:
    return rect.right();
  case Top:
    return rect.y;
  default:
    return rect.bottom();
  }
}

MonitorEdge wholeSide(const MonitorRect &rect, Direction side)
{
  return isVertical(side) ? MonitorEdge{rect, side, rect.y, rect.bottom()}
                          : MonitorEdge{rect, side, rect.x, rect.right()};
}

bool overlaps(const MonitorEdge &a, const MonitorEdge &b)
{
  return a.start < b.end && b.start < a.end;
}

//! Test if the other monitor has a side on the same line, next to this one
bool touches(const MonitorRect &other, const MonitorEdge &barrier)
{
  using enum Direction;
  const auto line = lineOf(barrier.monitor, barrier.side);
  const auto near = isVertical(barrier.side) ? Left : Top;
  const auto far = isVertical(barrier.side) ? Right : Bottom;
  return overlaps(wholeSide(other, near), barrier) && (lineOf(other, near) == line || lineOf(other, far) == line);
}

} // namespace

MonitorEdgeList selectPointerBarriers(const MonitorList &zones, const MonitorEdgeList &edges)
{
  MonitorEdgeList barriers;
  for (const auto &zone : zones) {
    using enum Direction;
    for (const auto side : {Left, Right, Top, Bottom}) {
      const auto barrier = wholeSide(zone, side);
      const bool isNeeded = std::ranges::any_of(edges, [&barrier](const auto &edge) {
        return edge.side == barrier.side && lineOf(edge.monitor, edge.side) == lineOf(barrier.monitor, barrier.side) &&
               overlaps(edge, barrier);
      });
      if (!isNeeded) {
        continue;
      }

      const bool isTouched = std::ranges::any_of(zones, [&zone, &barrier](const auto &other) {
        return other != zone && touches(other, barrier);
      });
      if (isTouched) {
        LOG_WARN(
            "the cursor can't leave through the side of the %dx%d@%d,%d monitor that is partly covered by another one",
            zone.w, zone.h, zone.x, zone.y
        );
        continue;
      }
      barriers.push_back(barrier);
    }
  }
  return barriers;
}

std::pair<int32_t, int32_t>
snapToPointerBarrier(const MonitorList &zones, const MonitorEdgeList &barriers, double x, double y)
{
  const auto px = static_cast<int32_t>(std::floor(x));
  const auto py = static_cast<int32_t>(std::floor(y));

  const MonitorEdge *best = nullptr;
  auto bestDistance = std::numeric_limits<int32_t>::max();
  for (const auto &barrier : barriers) {
    const auto position = closestPosition(barrier.monitor, px, py);
    const auto outside = std::abs(position.first - px) + std::abs(position.second - py);
    auto line = lineOf(barrier.monitor, barrier.side);
    if (barrier.side == Direction::Right || barrier.side == Direction::Bottom) {
      --line;
    }
    const auto distance = outside + std::abs((isVertical(barrier.side) ? position.first : position.second) - line);
    if (distance < bestDistance) {
      best = &barrier;
      bestDistance = distance;
    }
  }

  if (best == nullptr) {
    return closestPosition(closestMonitor(zones, px, py), px, py);
  }

  auto result = closestPosition(best->monitor, px, py);
  switch (best->side) {
    using enum Direction;
  case Left:
    result.first = best->monitor.x;
    break;
  case Right:
    result.first = best->monitor.right() - 1;
    break;
  case Top:
    result.second = best->monitor.y;
    break;
  default:
    result.second = best->monitor.bottom() - 1;
    break;
  }
  return result;
}

std::pair<int32_t, int32_t>
avoidPointerBarriers(const MonitorList &zones, const MonitorEdgeList &barriers, double x, double y)
{
  const auto px = static_cast<int32_t>(std::floor(x));
  const auto py = static_cast<int32_t>(std::floor(y));
  auto result = closestPosition(closestMonitor(zones, px, py), px, py);
  for (const auto &barrier : barriers) {
    if (!barrier.contains(result.first, result.second, 1)) {
      continue;
    }
    switch (barrier.side) {
      using enum Direction;
    case Left:
      ++result.first;
      break;
    case Right:
      --result.first;
      break;
    case Top:
      ++result.second;
      break;
    default:
      --result.second;
      break;
    }
  }
  return result;
}

} // namespace deskflow
