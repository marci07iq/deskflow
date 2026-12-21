/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/DirectionTypes.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace deskflow {

//! A single monitor, in the coordinates of the computer it belongs to
struct MonitorRect
{
  int32_t x = 0;
  int32_t y = 0;
  int32_t w = 0;
  int32_t h = 0;

  //! First column to the right of the monitor
  int32_t right() const
  {
    return x + w;
  }

  //! First row below the monitor
  int32_t bottom() const
  {
    return y + h;
  }

  bool contains(int32_t px, int32_t py) const
  {
    return px >= x && px < right() && py >= y && py < bottom();
  }

  bool operator==(const MonitorRect &) const = default;
};

using MonitorList = std::vector<MonitorRect>;

//! Get the position on the monitor that is closest to the given one
inline std::pair<int32_t, int32_t> closestPosition(const MonitorRect &rect, int32_t px, int32_t py)
{
  if (rect.w <= 0 || rect.h <= 0) {
    return {px, py};
  }
  return {std::clamp(px, rect.x, rect.right() - 1), std::clamp(py, rect.y, rect.bottom() - 1)};
}

//! Get the monitor at, or closest to, the given position
inline MonitorRect closestMonitor(const MonitorList &monitors, int32_t px, int32_t py)
{
  MonitorRect best;
  auto bestDistance = std::numeric_limits<int64_t>::max();
  for (const auto &monitor : monitors) {
    const auto [x, y] = closestPosition(monitor, px, py);
    const auto dx = int64_t{x} - px;
    const auto dy = int64_t{y} - py;
    if (const auto distance = dx * dx + dy * dy; distance < bestDistance) {
      best = monitor;
      bestDistance = distance;
    }
  }
  return best;
}

//! Get the smallest rectangle that has all monitors in it
inline MonitorRect boundingBox(const MonitorList &monitors)
{
  if (monitors.empty()) {
    return {};
  }
  auto left = monitors.front().x;
  auto top = monitors.front().y;
  auto right = monitors.front().right();
  auto bottom = monitors.front().bottom();
  for (const auto &monitor : monitors) {
    left = std::min(left, monitor.x);
    top = std::min(top, monitor.y);
    right = std::max(right, monitor.right());
    bottom = std::max(bottom, monitor.bottom());
  }
  return {left, top, right - left, bottom - top};
}

//! Part of a monitor's edge that leads to another computer
/*!
\c start (inclusive) and \c end (exclusive) are rows for the left and right
sides, and columns for the top and bottom sides.
*/
struct MonitorEdge
{
  MonitorRect monitor;
  Direction side = Direction::NoDirection;
  int32_t start = 0;
  int32_t end = 0;

  //! Test if a position is on this edge, or within \p depth pixels of it
  bool contains(int32_t px, int32_t py, int32_t depth) const
  {
    if (!monitor.contains(px, py)) {
      return false;
    }

    switch (side) {
      using enum Direction;
    case Left:
      return px < monitor.x + depth && py >= start && py < end;
    case Right:
      return px >= monitor.right() - depth && py >= start && py < end;
    case Top:
      return py < monitor.y + depth && px >= start && px < end;
    case Bottom:
      return py >= monitor.bottom() - depth && px >= start && px < end;
    default:
      return false;
    }
  }

  bool operator==(const MonitorEdge &) const = default;
};

using MonitorEdgeList = std::vector<MonitorEdge>;

} // namespace deskflow
