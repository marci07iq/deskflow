/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class BounceGuardTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void nothingReturned_doesNotBlock();
  void returnJustNow_blocksThatComputer();
  void returnJustNow_doesNotBlockOtherComputers();
  void afterDuration_doesNotBlock();
  void blockedAttempt_keepsBlocking();
  void laterReturn_replacesEarlierOne();
};
