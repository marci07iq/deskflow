/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTemporaryDir>
#include <QTest>

class GuiServerConfigTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void init();
  void grid_isConverted();
  void positions_areSavedAndLoaded();
  void output_hasLayoutInsteadOfLinks();
  void ensureServer_isAddedOnce();
  void addNextToServer_usesEverySide();
  void updateMonitors_firstTime_growsAwayFromServer();
  void updateMonitors_server_pushesOthers();
  void updateMonitors_withoutOverlap_changesNothing();
  void updateMonitors_unknownComputer_isIgnored();

private:
  QTemporaryDir m_dir;
  int m_run = 0;
};
