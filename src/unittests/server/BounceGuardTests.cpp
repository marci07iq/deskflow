/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "BounceGuardTests.h"

#include "server/BounceGuard.h"

using deskflow::server::BounceGuard;
using namespace std::chrono_literals;

namespace {

const BounceGuard::Clock::time_point kStart{1000s};

} // namespace

void BounceGuardTests::nothingReturned_doesNotBlock()
{
  BounceGuard guard;
  QVERIFY(!guard.blocks("laptop", kStart));
}

void BounceGuardTests::returnJustNow_blocksThatComputer()
{
  BounceGuard guard;
  guard.returned("laptop", kStart);
  QVERIFY(guard.blocks("laptop", kStart));
  QVERIFY(guard.blocks("laptop", kStart + 100ms));
}

void BounceGuardTests::returnJustNow_doesNotBlockOtherComputers()
{
  BounceGuard guard;
  guard.returned("laptop", kStart);
  QVERIFY(!guard.blocks("desktop", kStart + 100ms));
}

void BounceGuardTests::afterDuration_doesNotBlock()
{
  BounceGuard guard;
  guard.returned("laptop", kStart);
  QVERIFY(!guard.blocks("laptop", kStart + BounceGuard::kDuration));
}

void BounceGuardTests::blockedAttempt_keepsBlocking()
{
  BounceGuard guard;
  guard.returned("laptop", kStart);

  // pushing against the edge every 100 ms keeps it closed
  auto t = kStart;
  for (int i = 0; i < 20; ++i) {
    t += 100ms;
    QVERIFY(guard.blocks("laptop", t));
  }

  // after a pause it opens
  QVERIFY(guard.blocks("laptop", t + BounceGuard::kDuration - 1ms));
  t += BounceGuard::kDuration - 1ms;
  QVERIFY(!guard.blocks("laptop", t + BounceGuard::kDuration));
}

void BounceGuardTests::laterReturn_replacesEarlierOne()
{
  BounceGuard guard;
  guard.returned("laptop", kStart);
  guard.returned("desktop", kStart + 100ms);
  QVERIFY(!guard.blocks("laptop", kStart + 200ms));
  QVERIFY(guard.blocks("desktop", kStart + 200ms));
}

QTEST_MAIN(BounceGuardTests)
