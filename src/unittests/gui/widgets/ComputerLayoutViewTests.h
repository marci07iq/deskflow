/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTemporaryDir>
#include <QTest>

class ComputerLayoutViewTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void drag_movesAllMonitorsTogether();
  void drag_snapsToEdges();
  void drag_ontoOther_isSeparated();
  void drag_server_keepsServerAtOrigin();
  void click_changesNothing();
  void remove_neverRemovesServer();

private:
  QTemporaryDir m_dir;
};
