/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class PointerBarriersTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void select_edgeInsideBoundingBox_isAccepted();
  void select_partlyCoveredSide_isSkipped();
  void select_sideSharedByAlignedMonitors();
  void select_boundingBoxEdges_matchOuterMonitors();
  void select_noEdges_noBarriers();
  void select_neverBreaksPortalRules();
  void snap_reportedJustOutside();
  void snap_fastPointer_nextToOtherMonitor();
  void snap_withoutBarriers_staysOnMonitor();
  void avoid_movesOffBarrier();
  void avoid_hole_movesToMonitor();
};
