/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerLayout.h"

#include <QStringList>

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <numeric>

namespace deskflow::gui::layout {

namespace {

int right(const QRect &rect)
{
  return rect.x() + rect.width();
}

int bottom(const QRect &rect)
{
  return rect.y() + rect.height();
}

//! Keep whichever offset is shorter, as long as it is within the limit
void keepShortest(int &best, int candidate, int limit)
{
  if (std::abs(candidate) <= limit && std::abs(candidate) < std::abs(best)) {
    best = candidate;
  }
}

} // namespace

Monitors parseMonitors(const QString &text)
{
  // the same limits as for the protocol, anything beyond is damaged data
  static const int s_maxCoordinate = std::numeric_limits<int16_t>::max();

  Monitors monitors;
  const auto parts = text.split(';', Qt::SkipEmptyParts);
  for (const auto &part : parts) {
    const auto fields = part.split(',');
    QList<int> values;
    for (const auto &field : fields) {
      bool ok = false;
      const auto value = field.toInt(&ok);
      if (!ok || std::abs(value) > s_maxCoordinate) {
        return {};
      }
      values.append(value);
    }
    if (values.size() != 4 || values[2] <= 0 || values[3] <= 0) {
      return {};
    }
    monitors.append(QRect(values[0], values[1], values[2], values[3]));
  }
  return monitors;
}

QString formatMonitors(const Monitors &monitors)
{
  QStringList parts;
  for (const auto &rect : monitors) {
    parts.append(QStringLiteral("%1,%2,%3,%4").arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height()));
  }
  return parts.join(';');
}

Monitors placeholderMonitors()
{
  return {QRect(0, 0, 1920, 1080)};
}

Monitors translated(const Monitors &monitors, QPoint offset)
{
  Monitors result;
  for (const auto &rect : monitors) {
    result.append(rect.translated(offset));
  }
  return result;
}

QRect boundingRect(const Monitors &monitors)
{
  QRect result;
  for (const auto &rect : monitors) {
    result = result.united(rect);
  }
  return result;
}

bool overlaps(const Monitors &a, const Monitors &b)
{
  return std::ranges::any_of(a, [&b](const auto &rect) {
    return std::ranges::any_of(b, [&rect](const auto &other) { return rect.intersects(other); });
  });
}

QPoint snapOffset(const Monitors &moving, const Monitors &others, int distance)
{
  const auto unset = std::numeric_limits<int>::max();
  int dx = unset;
  int dy = unset;
  for (const auto &rect : moving) {
    for (const auto &other : others) {
      keepShortest(dx, other.x() - rect.x(), distance);
      keepShortest(dx, other.x() - right(rect), distance);
      keepShortest(dx, right(other) - rect.x(), distance);
      keepShortest(dx, right(other) - right(rect), distance);
      keepShortest(dy, other.y() - rect.y(), distance);
      keepShortest(dy, other.y() - bottom(rect), distance);
      keepShortest(dy, bottom(other) - rect.y(), distance);
      keepShortest(dy, bottom(other) - bottom(rect), distance);
    }
  }
  return {dx == unset ? 0 : dx, dy == unset ? 0 : dy};
}

QPoint separationOffset(const Monitors &moving, const Monitors &others)
{
  if (!overlaps(moving, others)) {
    return {};
  }

  // the shortest way out always ends with two monitors touching on each axis that moved
  QList<int> horizontal = {0};
  QList<int> vertical = {0};
  for (const auto &rect : moving) {
    for (const auto &other : others) {
      horizontal << other.x() - right(rect) << right(other) - rect.x();
      vertical << other.y() - bottom(rect) << bottom(other) - rect.y();
    }
  }
  for (auto *offsets : {&horizontal, &vertical}) {
    std::ranges::sort(*offsets, {}, [](int offset) { return std::abs(offset); });
    offsets->erase(std::ranges::unique(*offsets).begin(), offsets->end());
  }

  QPoint best;
  auto bestDistance = std::numeric_limits<qint64>::max();
  for (const auto dx : std::as_const(horizontal)) {
    for (const auto dy : std::as_const(vertical)) {
      const auto distance = qint64{dx} * dx + qint64{dy} * dy;
      if (distance >= bestDistance) {
        break; // the rest are further away
      }
      if (!overlaps(translated(moving, {dx, dy}), others)) {
        best = {dx, dy};
        bestDistance = distance;
      }
    }
  }
  return best;
}

QPoint anchoredPosition(QPoint position, const Monitors &before, const Monitors &after, const Monitors &others)
{
  const auto from = boundingRect(before).translated(position);
  const auto to = boundingRect(after);

  const auto touches = [&others, &from](bool horizontal) {
    return std::ranges::any_of(others, [&](const auto &other) {
      if (horizontal) {
        return other.x() == right(from) && other.y() < bottom(from) && bottom(other) > from.y();
      }
      return other.y() == bottom(from) && other.x() < right(from) && right(other) > from.x();
    });
  };

  return {
      touches(true) ? right(from) - right(to) : from.x() - to.x(),
      touches(false) ? bottom(from) - bottom(to) : from.y() - to.y()
  };
}

QList<QPoint> gridPositions(const QList<Monitors> &cells, int columns)
{
  columns = std::max(columns, 1);
  const int rows = (static_cast<int>(cells.size()) + columns - 1) / columns;

  QList<int> widths(columns, 0);
  QList<int> heights(rows, 0);
  for (int i = 0; i < cells.size(); ++i) {
    const auto size = boundingRect(cells[i]).size();
    widths[i % columns] = std::max(widths[i % columns], size.width());
    heights[i / columns] = std::max(heights[i / columns], size.height());
  }

  QList<QPoint> positions;
  for (int i = 0; i < cells.size(); ++i) {
    const auto left = std::accumulate(widths.begin(), widths.begin() + i % columns, 0);
    const auto top = std::accumulate(heights.begin(), heights.begin() + i / columns, 0);
    positions.append(QPoint(left, top) - boundingRect(cells[i]).topLeft());
  }
  return positions;
}

} // namespace deskflow::gui::layout
