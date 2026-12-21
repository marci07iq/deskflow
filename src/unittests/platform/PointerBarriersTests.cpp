/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PointerBarriersTests.h"

#include "base/Log.h"
#include "platform/PointerBarriers.h"

using namespace deskflow;
using enum Direction;
using Position = std::pair<int32_t, int32_t>;

namespace {

// the tops don't line up, the left side of the right monitor is partly exposed
const MonitorRect kLeft{0, 120, 1920, 1080};
const MonitorRect kRight{1920, 0, 1920, 1200};
const MonitorList kZones = {kLeft, kRight};

const MonitorEdge kLeftTop{kLeft, Top, 0, 1920};
const MonitorEdge kRightRight{kRight, Right, 0, 1200};

} // namespace

void PointerBarriersTests::select_edgeInsideBoundingBox_isAccepted()
{
  // only a part leads somewhere, but barriers always cover the whole side
  const MonitorEdgeList edges = {{kLeft, Top, 300, 500}};
  QCOMPARE(selectPointerBarriers(kZones, edges), (MonitorEdgeList{kLeftTop}));
}

void PointerBarriersTests::select_partlyCoveredSide_isSkipped()
{
  const MonitorEdgeList edges = {{kLeft, Top, 0, 1920}, {kRight, Left, 0, 120}};
  QCOMPARE(selectPointerBarriers(kZones, edges), (MonitorEdgeList{kLeftTop}));
}

void PointerBarriersTests::select_sideSharedByAlignedMonitors()
{
  // two monitors next to each other have tops on the same line, that is fine
  const MonitorList zones = {{0, 0, 100, 100}, {100, 0, 100, 100}};
  const MonitorEdgeList edges = {{zones[0], Top, 0, 100}, {zones[1], Top, 100, 200}};
  QCOMPARE(selectPointerBarriers(zones, edges), edges);
}

void PointerBarriersTests::select_boundingBoxEdges_matchOuterMonitors()
{
  // configurations with links use the sides of the box around all monitors
  const MonitorRect box{0, 0, 3840, 1200};
  const MonitorEdgeList edges = {
      {box, Left, 0, 1200}, {box, Right, 0, 1200}, {box, Top, 0, 3840}, {box, Bottom, 0, 3840}
  };
  const MonitorEdgeList expected = {
      {kLeft, Left, 120, 1200},
      {kLeft, Bottom, 0, 1920},
      kRightRight,
      {kRight, Top, 1920, 3840},
      {kRight, Bottom, 1920, 3840}
  };
  QCOMPARE(selectPointerBarriers(kZones, edges), expected);
}

void PointerBarriersTests::select_noEdges_noBarriers()
{
  QVERIFY(selectPointerBarriers(kZones, {}).empty());
  QVERIFY(selectPointerBarriers({}, {kLeftTop}).empty());
}

void PointerBarriersTests::select_neverBreaksPortalRules()
{
  // the check that KDE does, in terms of the line each barrier is on
  const MonitorList zones = {
      {0, 0, 1920, 1080}, {1920, 200, 2560, 1440}, {0, 1080, 1920, 1080}, {-1080, 0, 1080, 1920}, {600, 2160, 800, 600}
  };
  MonitorEdgeList edges;
  for (const auto &zone : zones) {
    edges.push_back({zone, Left, zone.y, zone.bottom()});
    edges.push_back({zone, Right, zone.y, zone.bottom()});
    edges.push_back({zone, Top, zone.x, zone.right()});
    edges.push_back({zone, Bottom, zone.x, zone.right()});
  }

  const auto barriers = selectPointerBarriers(zones, edges);
  QVERIFY(!barriers.empty());
  for (const auto &barrier : barriers) {
    const bool vertical = (barrier.side == Left || barrier.side == Right);
    int line = 0;
    switch (barrier.side) {
    case Left:
      line = barrier.monitor.x;
      break;
    case Right:
      line = barrier.monitor.right();
      break;
    case Top:
      line = barrier.monitor.y;
      break;
    default:
      line = barrier.monitor.bottom();
      break;
    }
    int sides = 0;
    for (const auto &zone : zones) {
      const auto start = vertical ? zone.y : zone.x;
      const auto end = vertical ? zone.bottom() : zone.right();
      if (barrier.start >= end || start >= barrier.end) {
        continue;
      }
      if (line == (vertical ? zone.x : zone.y) || line == (vertical ? zone.right() : zone.bottom())) {
        ++sides;
        QCOMPARE(barrier.start, start);
        QCOMPARE(barrier.end, end);
      }
    }
    QCOMPARE(sides, 1);
  }
}

void PointerBarriersTests::snap_reportedJustOutside()
{
  const MonitorEdgeList barriers = {kLeftTop, kRightRight};
  QCOMPARE(snapToPointerBarrier(kZones, barriers, 500.7, 119.2), (Position{500, 120}));
  QCOMPARE(snapToPointerBarrier(kZones, barriers, 500.7, 121.9), (Position{500, 120}));
  QCOMPARE(snapToPointerBarrier(kZones, barriers, 3840.0, 700.5), (Position{3839, 700}));
  QCOMPARE(snapToPointerBarrier(kZones, barriers, 3838.9, 700.5), (Position{3839, 700}));
}

void PointerBarriersTests::snap_fastPointer_nextToOtherMonitor()
{
  // the right monitor is closer, but there is no barrier
  QCOMPARE(snapToPointerBarrier(kZones, {kLeftTop, kRightRight}, 1910, 20), (Position{1910, 120}));
  QCOMPARE(snapToPointerBarrier(kZones, {kLeftTop, kRightRight}, 3990, 700), (Position{3839, 700}));
}

void PointerBarriersTests::snap_withoutBarriers_staysOnMonitor()
{
  QCOMPARE(snapToPointerBarrier(kZones, {}, 500, 600), (Position{500, 600}));
  QCOMPARE(snapToPointerBarrier(kZones, {}, 500, 100), (Position{500, 120}));
}

void PointerBarriersTests::avoid_movesOffBarrier()
{
  const MonitorEdgeList barriers = {kLeftTop, kRightRight};
  QCOMPARE(avoidPointerBarriers(kZones, barriers, 500, 120), (Position{500, 121}));
  QCOMPARE(avoidPointerBarriers(kZones, barriers, 3839, 10), (Position{3838, 10}));
  QCOMPARE(avoidPointerBarriers(kZones, barriers, 0, 500), (Position{0, 500}));
}

void PointerBarriersTests::avoid_hole_movesToMonitor()
{
  QCOMPARE(avoidPointerBarriers(kZones, {}, 500, 50), (Position{500, 120}));
}

int main(int argc, char **argv)
{
  QCoreApplication app(argc, argv);
  Log log;
  PointerBarriersTests tests;
  return QTest::qExec(&tests, argc, argv);
}
