/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ServerConfig.h"

#include "common/Hotkey.h"
#include "common/Settings.h"

#include <algorithm>
#include <iterator>

using enum ComputerConfig::SwitchCorner;
using enum ComputerConfig::Fix;

namespace layout = deskflow::gui::layout;

ServerConfig::ServerConfig()
{
  recall();
}

bool ServerConfig::save(const QString &fileName) const
{
  QFile file(fileName);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    return false;

  save(file);
  file.close();

  return true;
}

bool ServerConfig::operator==(const ServerConfig &sc) const
{
  return m_computers == sc.m_computers && //
         m_Hotkeys == sc.m_Hotkeys;       //
}

void ServerConfig::save(QFile &file) const
{
  QTextStream outStream(&file);
  outStream << *this;
}

void ServerConfig::commit()
{
  qDebug("committing server config");

  settings().beginGroup("internalConfig");
  settings().remove("");

  settings().beginWriteArray("screens");
  for (int i = 0; i < computers().size(); i++) {
    settings().setArrayIndex(i);
    const auto &computer = computers()[i];
    computer.saveSettings(settings());
    auto computerName = Settings::value(Settings::Core::ComputerName).toString();
    if (computer.isServer() && computerName != computer.name()) {
      Settings::setValue(Settings::Core::ComputerName, computer.name());
    }
  }
  settings().endArray();

  settings().beginWriteArray("hotkeys");
  for (int i = 0; i < hotkeys().size(); i++) {
    settings().setArrayIndex(i);
    hotkeys()[i].saveSettings(settings().get());
  }
  settings().endArray();

  settings().endGroup();
}

void ServerConfig::recall()
{
  qDebug("recalling server config");

  settings().beginGroup("internalConfig");

  computers().clear();
  hotkeys().clear();

  const int numComputers = settings().beginReadArray("screens");
  for (int i = 0; i < numComputers; i++) {
    settings().setArrayIndex(i);
    Computer computer;
    computer.loadSettings(settings());
    if (getServerName() == computer.name()) {
      computer.markAsServer();
    }
    computers().append(computer);
  }
  settings().endArray();

  int numHotkeys = settings().beginReadArray("hotkeys");
  for (int i = 0; i < numHotkeys; i++) {
    settings().setArrayIndex(i);
    Hotkey h;
    h.loadSettings(settings().get());
    hotkeys().append(h);
  }
  settings().endArray();

  settings().endGroup();

  convertGrid(Settings::value(Settings::Server::GridWidth).toInt());
}

void ServerConfig::convertGrid(int columns)
{
  // a grid has an entry for every cell, without a name if it is empty
  const bool isGrid = std::ranges::none_of(computers(), &Computer::hasPosition);
  if (isGrid && !computers().isEmpty()) {
    QList<layout::Monitors> cells;
    for (const auto &computer : std::as_const(m_computers)) {
      cells.append(computer.isNull() ? layout::Monitors() : computer.monitors());
    }
    const auto positions = layout::gridPositions(cells, columns);
    for (int i = 0; i < positions.size(); i++) {
      computers()[i].setPosition(positions[i]);
    }
  }
  computers().removeIf([](const Computer &computer) { return computer.isNull(); });

  ComputerList unplaced;
  std::ranges::copy_if(computers(), std::back_inserter(unplaced), [](const Computer &computer) {
    return !computer.hasPosition();
  });
  computers().removeIf([](const Computer &computer) { return !computer.hasPosition(); });
  for (const auto &computer : std::as_const(unplaced)) {
    computers().addNextToServer(computer);
  }
  computers().alignToServer();
}

QTextStream &operator<<(QTextStream &outStream, const ServerConfig &config)
{
  outStream << "section: layout" << Qt::endl;

  for (const auto &computer : config.computers()) {
    const auto position = computer.position();
    outStream << "\t" << computer.name() << " = " << position.x() << "," << position.y() << Qt::endl;
  }

  outStream << "end" << Qt::endl << Qt::endl;

  outStream << "section: options" << Qt::endl;

  for (const Hotkey &hotkey : config.hotkeys())
    outStream << hotkey;

  outStream << "end" << Qt::endl << Qt::endl;

  return outStream;
}

int ServerConfig::numComputers() const
{
  int rval = 0;

  for (const Computer &s : computers()) {
    if (!s.isNull())
      rval++;
  }

  return rval;
}

QString ServerConfig::getServerName() const
{
  return Settings::value(Settings::Core::ComputerName).toString();
}

void ServerConfig::updateServerName()
{
  for (auto &computer : computers()) {
    if (computer.isServer()) {
      computer.setName(Settings::value(Settings::Core::ComputerName).toString());
      break;
    }
  }
}

QString ServerConfig::configFile() const
{
  return Settings::value(Settings::Server::ExternalConfigFile).toString();
}

bool ServerConfig::useExternalConfig() const
{
  return Settings::value(Settings::Server::ExternalConfig).toBool();
}

bool ServerConfig::computerExists(const QString &computerName) const
{
  bool isExists = false;

  for (const auto &computer : computers()) {
    if (!computer.isNull() && computer.name() == computerName) {
      isExists = true;
      break;
    }
  }

  return isExists;
}

void ServerConfig::ensureServer()
{
  const auto name = getServerName();
  for (auto &computer : computers()) {
    if (computer.name() == name) {
      computer.markAsServer();
      return;
    }
  }

  Computer server(name);
  server.markAsServer();
  server.setPosition({});
  computers().append(server);
  computers().separate();
}

bool ServerConfig::updateMonitors(const QString &name, const layout::Monitors &monitors)
{
  const auto computer = std::ranges::find(computers(), name, &Computer::name);
  if (computer == computers().end()) {
    // the server is only part of the list once there is something to arrange
    if (name == getServerName()) {
      Computer(name).setKnownMonitors(monitors);
    }
    return false;
  }

  const bool wasKnown = computer->hasKnownMonitors();
  const auto before = computer->monitors();
  if (wasKnown && before == monitors) {
    computer->setKnownMonitors(monitors);
    return false;
  }
  computer->setKnownMonitors(monitors);

  const auto oldPosition = computer->position();
  if (!wasKnown) {
    computer->setPosition(layout::anchoredPosition(oldPosition, before, monitors, computers().otherMonitors(name)));
  }
  const bool hasMoved = computer->position() != oldPosition;
  return computers().separate(name) || hasMoved;
}

void ServerConfig::setConfigFile(const QString &configFile) const
{
  Settings::setValue(Settings::Server::ExternalConfigFile, configFile);
}

void ServerConfig::setUseExternalConfig(bool useExternalConfig) const
{
  Settings::setValue(Settings::Server::ExternalConfig, useExternalConfig);
}

QSettingsProxy &ServerConfig::settings()
{
  return Settings::proxy();
}
