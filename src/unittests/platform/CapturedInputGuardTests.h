/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class CapturedInputGuardTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void strayInput_isReleased();
  void strayInput_releasesAreSpacedOut();
  void inputJustAfterRelease_isIgnored();
  void continuingStrayInput_restartsSession();
  void restarts_areSpacedOut();
  void pause_startsNewRun();
  void inputJustAfterCaptureStarts_isIgnored();
  void captureStart_startsNewRun();
};
