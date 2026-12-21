/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class MonitorLayoutTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void clamp_hole_movesToNearestMonitor();
  void neighbor_edgeInsideBoundingBox_isFound();
  void neighbor_ownMonitorInTheWay_isNotCrossed();
  void neighbor_gap_isSkipped();
  void neighbor_missingComputer_isSkipped();
  void neighbor_offsetsAndNegativeOrigins_areApplied();
  void neighbor_nothingThere();
  void move_insideOwnMonitors();
  void move_intoHole_slidesAlongEdge();
  void move_fastDiagonal_crossesAtEdge();
  void move_keepsRemainingMotion_onEnteredMonitor();
  void move_crossingDisallowed_staysOnEdge();
  void move_passesThroughOwnMonitorFirst();
  void move_fromOutside_startsOnMonitor();
  void avoidEdges_returnDoesNotBounce();
  void avoidEdges_edgeWithoutNeighbor_isKept();
  void edges_onlyFacingParts();
  void edges_sharedEdgeIsExcluded();
  void edges_matchNeighborEverywhere();
  void setComputer_withoutMonitors_isIgnored();
  void isAtEdge_onlyWhereItLeadsSomewhere();
  void contains_hole_isOutside();
  void closestComputer_looksPastOwnMonitors();
  void closestComputer_prefersStraightAhead();
};
