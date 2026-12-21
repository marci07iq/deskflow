/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerLayoutViewTests.h"

#include "common/Settings.h"
#include "gui/config/ComputerList.h"
#include "gui/widgets/ComputerLayoutView.h"

#include <QSignalSpy>

namespace {

struct Fixture
{
  ComputerList computers;
  ComputerLayoutView view;
  QSignalSpy changed{&view, &ComputerLayoutView::computersChanged};

  Fixture()
  {
    Computer server("server");
    server.markAsServer();
    server.setPosition({0, 0});
    Computer client("client");
    client.setPosition({0, -1080});
    computers = {server, client};

    view.resize(800, 600);
    view.show();
    view.setComputers(&computers);
  }

  //! Drag from one position on the shared plane to another
  void drag(QPoint from, QPoint to)
  {
    auto *viewport = view.viewport();
    // the view is scaled after the drag, so find both positions first
    const auto start = view.mapFromScene(from);
    const auto end = view.mapFromScene(to);
    QTest::mousePress(viewport, Qt::LeftButton, {}, start);
    for (int step = 1; step <= 10; ++step) {
      const auto position = start + (end - start) * step / 10;
      QMouseEvent move(
          QEvent::MouseMove, position, viewport->mapToGlobal(position), Qt::NoButton, Qt::LeftButton, Qt::NoModifier
      );
      QApplication::sendEvent(viewport, &move);
    }
    QTest::mouseRelease(viewport, Qt::LeftButton, {}, end);
  }

  deskflow::gui::layout::Monitors clientMonitors() const
  {
    return deskflow::gui::layout::translated(computers[1].monitors(), computers[1].position());
  }
};

} // namespace

void ComputerLayoutViewTests::initTestCase()
{
  QVERIFY(m_dir.isValid());
  Settings::setSettingsFile(m_dir.filePath("Deskflow.conf"));
  Settings::setStateFile(m_dir.filePath("Deskflow.state"));
  // the tops don't line up, which leaves a hole above the left monitor
  Settings::setValue(Settings::Computer::Monitors.arg("server"), "0,120,1920,1080;1920,0,1920,1200");
  Settings::setValue(Settings::Computer::Monitors.arg("client"), "0,0,1000,1080;1000,0,800,600");
}

void ComputerLayoutViewTests::drag_movesAllMonitorsTogether()
{
  Fixture f;
  // only the second monitor is grabbed
  f.drag({1400, -800}, {1400 + 600, -800 - 700});
  QCOMPARE(f.changed.count(), 1);

  const auto position = f.computers[1].position();
  // the mouse moves in whole pixels of the widget
  QVERIFY2(
      std::abs(position.x() - 600) < 30 && std::abs(position.y() + 1780) < 30,
      qPrintable(QString("%1,%2").arg(position.x()).arg(position.y()))
  );
  QCOMPARE(f.computers[0].position(), QPoint(0, 0));
}

void ComputerLayoutViewTests::drag_snapsToEdges()
{
  Fixture f;
  // almost touching the top of the left monitor, which is below the top of the right one
  f.drag({500, -500}, {500 + 15, -500 + 100});
  QCOMPARE(f.computers[1].position(), QPoint(0, 120 - 1080));
}

void ComputerLayoutViewTests::drag_ontoOther_isSeparated()
{
  Fixture f;
  f.drag({500, -500}, {500, 600});
  QVERIFY(!deskflow::gui::layout::overlaps(f.clientMonitors(), f.computers[0].monitors()));
}

void ComputerLayoutViewTests::drag_server_keepsServerAtOrigin()
{
  Fixture f;
  f.drag({500, 800}, {500, 1500});
  QCOMPARE(f.changed.count(), 1);
  QCOMPARE(f.computers[0].position(), QPoint(0, 0));
  const auto y = f.computers[1].position().y();
  QVERIFY2(std::abs(y + 1780) < 30, qPrintable(QString::number(y)));
}

void ComputerLayoutViewTests::click_changesNothing()
{
  Fixture f;
  QTest::mouseClick(f.view.viewport(), Qt::LeftButton, {}, f.view.mapFromScene(QPoint(500, -500)));
  QCOMPARE(f.changed.count(), 0);
  QVERIFY(f.view.hasSelection());
  QVERIFY(f.view.canRemoveSelected());
}

void ComputerLayoutViewTests::remove_neverRemovesServer()
{
  Fixture f;
  f.view.select("server");
  QVERIFY(f.view.hasSelection());
  QVERIFY(!f.view.canRemoveSelected());
  QTest::keyClick(&f.view, Qt::Key_Delete);
  QCOMPARE(f.computers.size(), 2);

  f.view.select("client");
  QTest::keyClick(&f.view, Qt::Key_Delete);
  QCOMPARE(f.computers.size(), 1);
  QCOMPARE(f.computers[0].name(), QStringLiteral("server"));
  QVERIFY(!f.view.hasSelection());
}

QTEST_MAIN(ComputerLayoutViewTests)
