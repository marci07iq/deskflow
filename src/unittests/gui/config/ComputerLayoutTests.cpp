/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerLayoutTests.h"

#include "gui/config/ComputerLayout.h"

#include <QRandomGenerator>

using namespace deskflow::gui::layout;

namespace {

const QRect kFullHd(0, 0, 1920, 1080);
// the tops don't line up, which leaves a hole above the left monitor
const Monitors kUneven = {QRect(0, 120, 1920, 1080), QRect(1920, 0, 1920, 1200)};

} // namespace

void ComputerLayoutTests::monitors_roundTrip()
{
  const auto text = QStringLiteral("0,120,1920,1080;-1920,0,1920,1200");
  const auto monitors = parseMonitors(text);
  QCOMPARE(monitors, (Monitors{QRect(0, 120, 1920, 1080), QRect(-1920, 0, 1920, 1200)}));
  QCOMPARE(formatMonitors(monitors), text);
}

void ComputerLayoutTests::monitors_invalid_data()
{
  QTest::addColumn<QString>("text");
  QTest::newRow("empty") << "";
  QTest::newRow("missing field") << "0,0,1920";
  QTest::newRow("extra field") << "0,0,1920,1080,1";
  QTest::newRow("not a number") << "0,0,a,1080";
  QTest::newRow("no size") << "0,0,0,1080";
  QTest::newRow("negative size") << "0,0,1920,-1";
  QTest::newRow("too far") << "100000,0,1920,1080";
  QTest::newRow("one of two") << "0,0,1920,1080;5";
}

void ComputerLayoutTests::monitors_invalid()
{
  QFETCH(QString, text);
  QVERIFY(parseMonitors(text).isEmpty());
}

void ComputerLayoutTests::overlaps_touchingIsFine()
{
  QVERIFY(!overlaps({kFullHd}, {kFullHd.translated(1920, 0)}));
  QVERIFY(overlaps({kFullHd}, {kFullHd.translated(1919, 0)}));
  QVERIFY(!overlaps({}, {kFullHd}));
  // fits into the hole above the left monitor
  QVERIFY(!overlaps({QRect(100, 0, 500, 120)}, kUneven));
}

void ComputerLayoutTests::snap_closestEdgeWins()
{
  QCOMPARE(snapOffset({kFullHd.translated(1930, 5)}, {kFullHd}, 20), QPoint(-10, -5));
  // sides of different monitors can be used for each axis
  QCOMPARE(snapOffset({kFullHd.translated(8, -965)}, kUneven, 20), QPoint(-8, 5));
}

void ComputerLayoutTests::snap_outOfReach()
{
  QCOMPARE(snapOffset({kFullHd.translated(1950, 300)}, {kFullHd}, 20), QPoint());
  QCOMPARE(snapOffset({kFullHd}, {}, 20), QPoint());
}

void ComputerLayoutTests::separation_takesShortestWay()
{
  QCOMPARE(separationOffset({kFullHd.translated(1800, 0)}, {kFullHd}), QPoint(120, 0));
  QCOMPARE(separationOffset({kFullHd.translated(100, -1000)}, {kFullHd}), QPoint(0, -80));
  QCOMPARE(separationOffset({kFullHd.translated(1920, 0)}, {kFullHd}), QPoint());
}

void ComputerLayoutTests::separation_fitsIntoUnevenLayout()
{
  // the bottom may go down to the top of the left monitor, not just to the top of the bounding box
  QCOMPARE(separationOffset({kFullHd.translated(0, -900)}, kUneven), QPoint(0, -60));
}

void ComputerLayoutTests::separation_neverOverlaps()
{
  QRandomGenerator random(1);
  const auto rect = [&random] {
    return QRect(
        random.bounded(-3000, 3000), random.bounded(-3000, 3000), random.bounded(1, 3000), random.bounded(1, 3000)
    );
  };
  for (int i = 0; i < 200; ++i) {
    const Monitors others = {rect(), rect(), rect(), rect()};
    const Monitors moving = {rect(), rect()};
    QVERIFY(!overlaps(translated(moving, separationOffset(moving, others)), others));
  }
}

void ComputerLayoutTests::anchored_keepsTouchingSide()
{
  const Monitors larger = {QRect(0, 0, 2560, 1440)};
  const Monitors others = {kFullHd};
  // left of the other computer, so it grows to the left
  QCOMPARE(anchoredPosition({-1920, 0}, {kFullHd}, larger, others), QPoint(-2560, 0));
  QCOMPARE(anchoredPosition({1920, 0}, {kFullHd}, larger, others), QPoint(1920, 0));
  QCOMPARE(anchoredPosition({0, -1080}, {kFullHd}, larger, others), QPoint(0, -1440));
  QCOMPARE(anchoredPosition({0, 1080}, {kFullHd}, larger, others), QPoint(0, 1080));
}

void ComputerLayoutTests::anchored_originChanged()
{
  // the primary monitor is on the right, so the left one has negative coordinates
  const Monitors after = {QRect(-1920, 0, 1920, 1080), kFullHd};
  const auto position = anchoredPosition({1920, 0}, {kFullHd}, after, {kFullHd});
  QCOMPARE(boundingRect(translated(after, position)).topLeft(), QPoint(1920, 0));
}

void ComputerLayoutTests::grid_usesLargestInRowAndColumn()
{
  // clang-format off
  const QList<Monitors> cells = {
      {},        {QRect(0, 0, 2560, 1440)}, {},
      {kFullHd}, kUneven,                   {QRect(-100, 0, 800, 600)},
  };
  // clang-format on
  const auto positions = gridPositions(cells, 3);
  QCOMPARE(positions.size(), cells.size());
  QCOMPARE(positions[1], QPoint(1920, 0));
  QCOMPARE(positions[3], QPoint(0, 1440));
  QCOMPARE(positions[4], QPoint(1920, 1440));
  QCOMPARE(positions[5], QPoint(1920 + 3840 + 100, 1440));
}

void ComputerLayoutTests::grid_emptyColumnsCollapse()
{
  const auto positions = gridPositions({{}, {kFullHd}, {}, {kFullHd}, {}}, 5);
  QCOMPARE(positions[1], QPoint(0, 0));
  QCOMPARE(positions[3], QPoint(1920, 0));
}

QTEST_MAIN(ComputerLayoutTests)
