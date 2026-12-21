/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "MonitorLayoutTests.h"

#include "server/MonitorLayout.h"

#include <algorithm>

using namespace deskflow;
using namespace deskflow::server;
using enum Direction;
using Point = MonitorLayout::Point;

namespace {

// a laptop panel next to a shorter monitor. the tops don't line up, which
// leaves a hole above the left monitor:
//
//             +-----------+
// +-----------+           |
// |   left    |   right   |
// +-----------+-----------+
const MonitorRect kLeft{0, 120, 1920, 1080};
const MonitorRect kRight{1920, 0, 1920, 1200};
const MonitorRect kFullHd{0, 0, 1920, 1080};

MonitorLayout makeLayout()
{
  MonitorLayout layout;
  layout.setComputer("server", {0, 0}, {kLeft, kRight});
  // directly above the left monitor, with its bottom at y=120
  layout.setComputer("above", {0, 120 - 1080}, {kFullHd});
  return layout;
}

} // namespace

void MonitorLayoutTests::clamp_hole_movesToNearestMonitor()
{
  const auto layout = makeLayout();
  QCOMPARE(layout.clamp("server", {500, 100}), (Point{500, 120}));
  QCOMPARE(layout.clamp("server", {1919, 10}), (Point{1920, 10}));
  QCOMPARE(layout.clamp("server", {5000, 5000}), (Point{3839, 1199}));
  QCOMPARE(layout.clamp("server", {700, 700}), (Point{700, 700}));
}

void MonitorLayoutTests::neighbor_edgeInsideBoundingBox_isFound()
{
  const auto layout = makeLayout();

  const auto up = layout.neighbor("server", Top, {500, 120});
  QVERIFY(up.has_value());
  QCOMPARE(up->computer, "above");
  QCOMPARE(up->exit, (Point{500, 120}));
  QCOMPARE(up->entry, (Point{500, 1079}));

  const auto down = layout.neighbor("above", Bottom, {500, 1079});
  QVERIFY(down.has_value());
  QCOMPARE(down->computer, "server");
  QCOMPARE(down->entry, (Point{500, 120}));
}

void MonitorLayoutTests::neighbor_ownMonitorInTheWay_isNotCrossed()
{
  auto layout = makeLayout();
  layout.setComputer("right", {3840, 0}, {kFullHd});
  QVERIFY(!layout.neighbor("server", Right, {1919, 600}));
  QVERIFY(layout.neighbor("server", Right, {3839, 600}));
}

void MonitorLayoutTests::neighbor_gap_isSkipped()
{
  MonitorLayout layout;
  layout.setComputer("a", {0, 0}, {kFullHd});
  layout.setComputer("b", {2000, 0}, {kFullHd});

  const auto crossing = layout.neighbor("a", Right, {1919, 300});
  QVERIFY(crossing.has_value());
  QCOMPARE(crossing->entry, (Point{0, 300}));
}

void MonitorLayoutTests::neighbor_missingComputer_isSkipped()
{
  MonitorLayout layout;
  layout.setComputer("a", {0, 0}, {kFullHd});
  layout.setComputer("b", {1920, 0}, {kFullHd});
  layout.setComputer("c", {3840, 0}, {kFullHd});
  QCOMPARE(layout.neighbor("a", Right, {1919, 300})->computer, "b");

  layout.setComputer("b", {1920, 0}, {});
  QCOMPARE(layout.neighbor("a", Right, {1919, 300})->computer, "c");
}

void MonitorLayoutTests::neighbor_offsetsAndNegativeOrigins_areApplied()
{
  MonitorLayout layout;
  layout.setComputer("a", {100, 100}, {kFullHd});
  // occupies x 2020 to 4580 and y 0 to 1440 on the shared plane
  layout.setComputer("b", {4580, 500}, {{-2560, -500, 2560, 1440}});

  const auto there = layout.neighbor("a", Right, {1919, 200});
  QVERIFY(there.has_value());
  QCOMPARE(there->entry, (Point{-2560, -200}));

  const auto back = layout.neighbor("b", Left, there->entry);
  QVERIFY(back.has_value());
  QCOMPARE(back->entry, (Point{1919, 200}));
}

void MonitorLayoutTests::neighbor_nothingThere()
{
  const auto layout = makeLayout();
  QVERIFY(!layout.neighbor("server", Bottom, {500, 1199}));
  QVERIFY(!layout.neighbor("server", Top, {2500, 0}));
  QVERIFY(!layout.neighbor("unknown", Top, {0, 0}));
  QVERIFY(!layout.neighbor("server", NoDirection, {500, 120}));
}

void MonitorLayoutTests::move_insideOwnMonitors()
{
  const auto layout = makeLayout();
  const auto move = layout.move("server", {1900, 600}, {1950, 610});
  QVERIFY(!move.crossing);
  QCOMPARE(move.position, (Point{1950, 610}));
}

void MonitorLayoutTests::move_intoHole_slidesAlongEdge()
{
  MonitorLayout layout;
  layout.setComputer("server", {0, 0}, {kLeft, kRight});

  // up into the hole above the left monitor
  QCOMPARE(layout.move("server", {500, 130}, {520, 50}).position, (Point{520, 120}));
  // left into the hole from the right monitor
  QCOMPARE(layout.move("server", {1925, 50}, {1900, 60}).position, (Point{1920, 60}));
}

void MonitorLayoutTests::move_fastDiagonal_crossesAtEdge()
{
  const auto layout = makeLayout();
  const auto move = layout.move("server", {500, 220}, {700, 20});
  QVERIFY(move.crossing.has_value());
  QCOMPARE(move.crossing->computer, "above");
  QCOMPARE(move.crossing->direction, Top);
  QCOMPARE(move.crossing->exit, (Point{600, 120}));
  QCOMPARE(move.crossing->entry, (Point{700, 980}));
}

void MonitorLayoutTests::move_keepsRemainingMotion_onEnteredMonitor()
{
  const auto layout = makeLayout();
  const auto move = layout.move("server", {500, 120}, {500, -9000});
  QVERIFY(move.crossing.has_value());
  QCOMPARE(move.crossing->entry, (Point{500, 0}));
}

void MonitorLayoutTests::move_crossingDisallowed_staysOnEdge()
{
  const auto layout = makeLayout();
  const auto move = layout.move("server", {500, 130}, {540, 50}, false);
  QVERIFY(!move.crossing);
  QCOMPARE(move.position, (Point{540, 120}));
}

void MonitorLayoutTests::move_passesThroughOwnMonitorFirst()
{
  auto layout = makeLayout();
  layout.setComputer("right", {3840, 0}, {kFullHd});
  const auto move = layout.move("server", {1000, 600}, {3900, 600});
  QVERIFY(move.crossing.has_value());
  QCOMPARE(move.crossing->computer, "right");
  QCOMPARE(move.crossing->exit, (Point{3839, 600}));
  QCOMPARE(move.crossing->entry, (Point{60, 600}));
}

void MonitorLayoutTests::move_fromOutside_startsOnMonitor()
{
  MonitorLayout layout;
  layout.setComputer("server", {0, 0}, {kLeft, kRight});
  QCOMPARE(layout.move("server", {500, 0}, {500, 0}).position, (Point{500, 120}));
}

void MonitorLayoutTests::avoidEdges_returnDoesNotBounce()
{
  const auto layout = makeLayout();
  const auto entered = layout.neighbor("above", Bottom, {500, 1079})->entry;
  const auto safe = layout.avoidEdges("server", entered, 1);
  QCOMPARE(safe, (Point{500, 121}));
  for (const auto &edge : layout.edges("server")) {
    QVERIFY(!edge.contains(safe.x, safe.y, 1));
  }
}

void MonitorLayoutTests::avoidEdges_edgeWithoutNeighbor_isKept()
{
  const auto layout = makeLayout();
  QCOMPARE(layout.avoidEdges("server", {500, 1199}, 1), (Point{500, 1199}));
}

void MonitorLayoutTests::edges_onlyFacingParts()
{
  MonitorLayout layout;
  layout.setComputer("a", {0, 0}, {kFullHd});
  layout.setComputer("b", {1920, 500}, {{0, 0, 800, 600}});

  const MonitorEdgeList expected = {{kFullHd, Right, 500, 1080}};
  QCOMPARE(layout.edges("a"), expected);
}

void MonitorLayoutTests::edges_sharedEdgeIsExcluded()
{
  auto layout = makeLayout();
  MonitorEdgeList expected = {{kLeft, Top, 0, 1920}};
  // looking left from the strip above the left monitor also finds the other computer
  expected.push_back({kRight, Left, 0, 120});
  QCOMPARE(layout.edges("server"), expected);
}

void MonitorLayoutTests::edges_matchNeighborEverywhere()
{
  auto layout = makeLayout();
  layout.setComputer("far", {4000, -300}, {{0, 0, 1000, 700}, {-200, 700, 1200, 900}});
  layout.setComputer("below", {1000, 1200}, {{0, 0, 1600, 900}});

  for (const auto *name : {"server", "above", "far", "below"}) {
    const auto edges = layout.edges(name);
    for (const auto &monitor : {kLeft, kRight}) {
      for (const auto side : {Left, Right, Top, Bottom}) {
        const bool vertical = (side == Left || side == Right);
        const auto first = vertical ? monitor.y : monitor.x;
        const auto last = vertical ? monitor.bottom() : monitor.right();
        for (auto i = first; i < last; ++i) {
          const Point p = {
              vertical ? (side == Left ? monitor.x : monitor.right() - 1) : i,
              vertical ? i : (side == Top ? monitor.y : monitor.bottom() - 1)
          };
          if (layout.monitorAt(name, p) != monitor) {
            continue;
          }
          const bool inEdges = std::ranges::any_of(edges, [&](const auto &edge) {
            return edge.side == side && edge.contains(p.x, p.y, 1);
          });
          QCOMPARE(inEdges, layout.neighbor(name, side, p).has_value());
        }
      }
    }
  }
}

void MonitorLayoutTests::setComputer_withoutMonitors_isIgnored()
{
  MonitorLayout layout;
  layout.setComputer("a", {0, 0}, {{0, 0, 0, 100}});
  QVERIFY(!layout.hasComputer("a"));
  QCOMPARE(layout.clamp("a", {5, 6}), (Point{5, 6}));
  QVERIFY(layout.edges("a").empty());
}

void MonitorLayoutTests::isAtEdge_onlyWhereItLeadsSomewhere()
{
  const auto layout = makeLayout();
  QVERIFY(layout.isAtEdge("server", Top, {500, 120}, 1));
  QVERIFY(!layout.isAtEdge("server", Top, {500, 121}, 1));
  QVERIFY(layout.isAtEdge("server", Top, {500, 121}, 2));
  // nothing is above the right monitor, or left of the left one
  QVERIFY(!layout.isAtEdge("server", Top, {2500, 0}, 1));
  QVERIFY(!layout.isAtEdge("server", Left, {0, 500}, 1));
  QVERIFY(!layout.isAtEdge("missing", Left, {0, 500}, 1));
}

void MonitorLayoutTests::contains_hole_isOutside()
{
  const auto layout = makeLayout();
  QVERIFY(layout.contains("server", {500, 120}));
  QVERIFY(!layout.contains("server", {500, 119}));
  QVERIFY(layout.contains("server", {1920, 0}));
  QVERIFY(!layout.contains("missing", {500, 120}));
}

void MonitorLayoutTests::closestComputer_looksPastOwnMonitors()
{
  MonitorLayout layout;
  layout.setComputer("server", {0, 0}, {kLeft, kRight});
  layout.setComputer("other", {3840, 0}, {kFullHd});
  // the server's right monitor is in the way
  QVERIFY(!layout.neighbor("server", Right, {100, 500}).has_value());
  QCOMPARE(layout.closestComputer("server", Right, {100, 500}), std::string("other"));
  QCOMPARE(layout.closestComputer("server", Left, {100, 500}), std::string());
}

void MonitorLayoutTests::closestComputer_prefersStraightAhead()
{
  MonitorLayout layout;
  layout.setComputer("a", {0, 0}, {kFullHd});
  layout.setComputer("ahead", {5000, 0}, {kFullHd});
  layout.setComputer("aside", {1920, 1100}, {kFullHd});
  QCOMPARE(layout.closestComputer("a", Right, {100, 500}), std::string("ahead"));
  layout.setComputer("ahead", {0, 0}, {});
  QCOMPARE(layout.closestComputer("a", Right, {100, 500}), std::string("aside"));
}

QTEST_MAIN(MonitorLayoutTests)
