/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/MonitorTypes.h"

#include <cstdint>
#include <utility>

namespace deskflow {

//! Choose the monitor sides that need a pointer barrier to cover the given edges
/*!
Portals only accept a barrier that covers a whole side of one monitor, and that
isn't touched by any other monitor. Sides that don't qualify are left out, even
if a part of them leads to another computer.
*/
MonitorEdgeList selectPointerBarriers(const MonitorList &zones, const MonitorEdgeList &edges);

//! Move a position reported for an activated barrier to the pixel next to that barrier
/*!
Not every portal tells which barrier was hit, so this takes the closest one. The
position can be well past the barrier if the pointer was fast.
*/
std::pair<int32_t, int32_t>
snapToPointerBarrier(const MonitorList &zones, const MonitorEdgeList &barriers, double x, double y);

//! Find a position on a monitor that doesn't touch any of the barriers
std::pair<int32_t, int32_t>
avoidPointerBarriers(const MonitorList &zones, const MonitorEdgeList &barriers, double x, double y);

} // namespace deskflow
