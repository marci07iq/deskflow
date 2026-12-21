/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/MonitorTypes.h"

#include <map>
#include <optional>
#include <string>

namespace deskflow::server {

//! Arrangement of every monitor of every computer
/*!
The monitors of one computer keep the arrangement they have on that computer,
and are placed on a shared plane by a single offset. Positions passed in and
returned are always in the coordinates of the computer they refer to.
*/
class MonitorLayout
{
public:
  struct Point
  {
    int32_t x = 0;
    int32_t y = 0;

    bool operator==(const Point &) const = default;
  };

  //! Position on a computer reached by leaving another one
  struct Crossing
  {
    std::string computer;
    Direction direction = Direction::NoDirection;

    //! Where the first computer was left, on its edge
    Point exit;

    //! Where the other computer is entered
    Point entry;
  };

  //! Result of moving the cursor
  struct Move
  {
    //! Set if the cursor reached another computer
    std::optional<Crossing> crossing;

    //! Final position if the cursor stayed on the same computer
    Point position;
  };

  //! Add or replace a computer. Computers without monitors are ignored.
  void setComputer(const std::string &name, Point offset, const MonitorList &monitors);
  void clear();
  bool hasComputer(const std::string &name) const;

  //! Move \p position to the closest point that is on a monitor
  Point clamp(const std::string &name, Point position) const;

  //! Get the monitor at, or closest to, \p position
  MonitorRect monitorAt(const std::string &name, Point position) const;

  //! Look straight out of the monitor at \p position
  /*!
  Finds the closest monitor in the given direction. There is no crossing if
  that monitor belongs to the same computer, or if there is no monitor.
  */
  std::optional<Crossing> neighbor(const std::string &name, Direction direction, Point position) const;

  //! Follow the cursor from one position to another
  /*!
  The cursor travels freely between touching monitors of the same computer and
  slides along edges that lead nowhere. If \p canCross is false then edges that
  lead to other computers also stop the cursor.
  */
  Move move(const std::string &name, Point from, Point to, bool canCross = true) const;

  //! Test if \p position is within \p depth pixels of an edge that leads to another computer
  bool isAtEdge(const std::string &name, Direction direction, Point position, int32_t depth) const;

  //! Test if \p position is on one of the computer's monitors
  bool contains(const std::string &name, Point position) const;

  //! Find the computer that is closest in the given direction
  /*!
  Unlike neighbor(), this looks past the computer's own monitors and settles for
  a computer that isn't straight ahead. The result is empty if there is none.
  */
  std::string closestComputer(const std::string &name, Direction direction, Point position) const;

  //! Move \p position away from edges that lead to another computer
  Point avoidEdges(const std::string &name, Point position, int32_t depth) const;

  //! Get every part of the computer's monitor edges that leads to another computer
  MonitorEdgeList edges(const std::string &name) const;

private:
  struct Computer
  {
    Point offset;
    MonitorList monitors;
  };

  const MonitorRect *nearest(const Computer &computer, Point position) const;

  std::map<std::string, Computer> m_computers;
};

} // namespace deskflow::server
