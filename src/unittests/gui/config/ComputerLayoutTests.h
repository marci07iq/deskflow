/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class ComputerLayoutTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void monitors_roundTrip();
  void monitors_invalid_data();
  void monitors_invalid();
  void overlaps_touchingIsFine();
  void snap_closestEdgeWins();
  void snap_outOfReach();
  void separation_takesShortestWay();
  void separation_fitsIntoUnevenLayout();
  void separation_neverOverlaps();
  void anchored_keepsTouchingSide();
  void anchored_originChanged();
  void grid_usesLargestInRowAndColumn();
  void grid_emptyColumnsCollapse();
};
