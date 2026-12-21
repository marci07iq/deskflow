/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "GuiServerConfigTests.h"

#include "common/Settings.h"
#include "gui/config/ServerConfig.h"

#include <QTextStream>

namespace layout = deskflow::gui::layout;

namespace {

const QString kServerMonitors = QStringLiteral("0,0,1920,1080");

//! Write the list of computers as it was saved for a grid
void writeGrid(const QStringList &cells, int columns)
{
  Settings::setValue(Settings::Server::GridWidth, columns);
  auto &proxy = Settings::proxy();
  proxy.beginGroup("internalConfig");
  proxy.beginWriteArray("screens");
  for (int i = 0; i < cells.size(); ++i) {
    proxy.setArrayIndex(i);
    proxy.setValue("name", cells[i]);
    if (!cells[i].isEmpty()) {
      Settings::setValue(Settings::Computer::Name.arg(cells[i]), cells[i]);
    }
  }
  proxy.endArray();
  proxy.endGroup();
}

QPoint positionOf(const ServerConfig &config, const QString &name)
{
  for (const auto &computer : config.computers()) {
    if (computer.name() == name) {
      return computer.position();
    }
  }
  return {-1, -1};
}

} // namespace

void GuiServerConfigTests::init()
{
  QVERIFY(m_dir.isValid());
  const auto name = QString::number(++m_run);
  Settings::setSettingsFile(m_dir.filePath(name + ".conf"));
  Settings::setStateFile(m_dir.filePath(name + ".state"));
  Settings::setValue(Settings::Core::ComputerName, "server");
  Settings::setValue(Settings::Computer::Monitors.arg("server"), kServerMonitors);
}

void GuiServerConfigTests::grid_isConverted()
{
  Settings::setValue(Settings::Computer::Monitors.arg("above"), "0,0,2560,1440");
  writeGrid({"", "above", "", "left", "server", "right"}, 3);

  const ServerConfig config;
  QCOMPARE(config.computers().size(), 4);
  QCOMPARE(positionOf(config, "server"), QPoint(0, 0));
  QCOMPARE(positionOf(config, "above"), QPoint(0, -1440));
  QCOMPARE(positionOf(config, "left"), QPoint(-1920, 0));
  // the column is as wide as the widest computer in it
  QCOMPARE(positionOf(config, "right"), QPoint(2560, 0));
}

void GuiServerConfigTests::positions_areSavedAndLoaded()
{
  writeGrid({"left", "server"}, 2);
  ServerConfig config;
  config.commit();

  // the grid no longer matters
  Settings::setValue(Settings::Server::GridWidth, 1);
  const ServerConfig copy;
  QCOMPARE(positionOf(copy, "left"), QPoint(-1920, 0));
  QVERIFY(copy == config);
}

void GuiServerConfigTests::output_hasLayoutInsteadOfLinks()
{
  writeGrid({"left", "", "server", ""}, 4);
  QString text;
  QTextStream stream(&text);
  stream << ServerConfig();
  QVERIFY(text.startsWith("section: layout\n\tleft = -1920,0\n\tserver = 0,0\nend\n"));
  QVERIFY(!text.contains("links"));
}

void GuiServerConfigTests::ensureServer_isAddedOnce()
{
  ServerConfig config;
  QVERIFY(!config.computerExists("server"));
  config.ensureServer();
  config.ensureServer();
  QCOMPARE(config.numComputers(), 1);
  QVERIFY(std::as_const(config).computers().first().isServer());
}

void GuiServerConfigTests::addNextToServer_usesEverySide()
{
  ServerConfig config;
  config.ensureServer();
  auto computers = std::as_const(config).computers();
  for (const auto *name : {"a", "b", "c", "d", "e"}) {
    computers.addNextToServer(Computer(name));
  }
  QCOMPARE(computers[1].position(), QPoint(-1920, 0));
  QCOMPARE(computers[2].position(), QPoint(1920, 0));
  QCOMPARE(computers[3].position(), QPoint(0, -1080));
  QCOMPARE(computers[4].position(), QPoint(0, 1080));
  QCOMPARE(computers[5].position(), QPoint(3840, 0));
  QVERIFY(!computers.separate());
}

void GuiServerConfigTests::updateMonitors_firstTime_growsAwayFromServer()
{
  writeGrid({"left", "server"}, 2);
  ServerConfig config;
  QVERIFY(config.updateMonitors("left", {QRect(0, 0, 2560, 1440)}));
  QCOMPARE(positionOf(config, "left"), QPoint(-2560, 0));

  // nothing new
  QVERIFY(!config.updateMonitors("left", {QRect(0, 0, 2560, 1440)}));
}

void GuiServerConfigTests::updateMonitors_server_pushesOthers()
{
  writeGrid({"server", "right"}, 2);
  ServerConfig config;
  QVERIFY(config.updateMonitors("server", {QRect(0, 0, 2000, 1080)}));
  QCOMPARE(positionOf(config, "server"), QPoint(0, 0));
  QCOMPARE(positionOf(config, "right"), QPoint(2000, 0));
}

void GuiServerConfigTests::updateMonitors_withoutOverlap_changesNothing()
{
  writeGrid({"server", "right"}, 2);
  ServerConfig config;
  QVERIFY(!config.updateMonitors("right", {QRect(0, 0, 1280, 720)}));
  QCOMPARE(positionOf(config, "right"), QPoint(1920, 0));
  QCOMPARE(Settings::value(Settings::Computer::Monitors.arg("right")).toString(), QStringLiteral("0,0,1280,720"));
}

void GuiServerConfigTests::updateMonitors_unknownComputer_isIgnored()
{
  ServerConfig config;
  QVERIFY(!config.updateMonitors("other", {QRect(0, 0, 1280, 720)}));
  QVERIFY(!Settings::value(Settings::Computer::Monitors.arg("other")).isValid());
}

QTEST_MAIN(GuiServerConfigTests)
