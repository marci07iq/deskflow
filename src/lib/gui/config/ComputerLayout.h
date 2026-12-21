/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QList>
#include <QPoint>
#include <QRect>
#include <QString>

//! Geometry for arranging the monitors of several computers
namespace deskflow::gui::layout {

//! The monitors of one computer, either in its own coordinates or on the shared plane
using Monitors = QList<QRect>;

//! Read monitors written as `x,y,width,height;...`. The result is empty if any of them is invalid.
Monitors parseMonitors(const QString &text);
QString formatMonitors(const Monitors &monitors);

//! Stands in for a computer whose monitors are not known yet
Monitors placeholderMonitors();

Monitors translated(const Monitors &monitors, QPoint offset);
QRect boundingRect(const Monitors &monitors);
bool overlaps(const Monitors &a, const Monitors &b);

//! Line up edges that are at most \p distance apart
/*!
Returns the offset to add to \p moving. Both axes are handled on their own.
*/
QPoint snapOffset(const Monitors &moving, const Monitors &others, int distance);

//! Find the shortest way to move \p moving so that it doesn't overlap \p others
QPoint separationOffset(const Monitors &moving, const Monitors &others);

//! Adjust the position of a computer whose monitors changed from \p before to \p after
/*!
All monitors are in the computer's own coordinates. Sides that touch another
computer stay where they are, so the computer grows away from its neighbor.
*/
QPoint anchoredPosition(QPoint position, const Monitors &before, const Monitors &after, const Monitors &others);

//! Convert the old grid to positions
/*!
\p cells has the monitors for each cell, row by row. Empty cells have no
monitors, and get a position that has no meaning.
*/
QList<QPoint> gridPositions(const QList<Monitors> &cells, int columns);

} // namespace deskflow::gui::layout
