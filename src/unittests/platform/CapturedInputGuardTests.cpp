/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "CapturedInputGuardTests.h"

#include "platform/CapturedInputGuard.h"

using deskflow::CapturedInputGuard;
using enum CapturedInputGuard::Action;
using namespace std::chrono_literals;

namespace {

const CapturedInputGuard::Clock::time_point kStart{1000s};

//! Stray input every 10 ms from `from` until `to`, returning what was asked for
QList<CapturedInputGuard::Action> feed(
    CapturedInputGuard &guard, std::chrono::milliseconds from, std::chrono::milliseconds to,
    CapturedInputGuard::Action wanted
)
{
  QList<CapturedInputGuard::Action> found;
  for (auto t = from; t < to; t += 10ms) {
    if (const auto action = guard.strayInput(kStart + t); action == wanted) {
      found.append(action);
    }
  }
  return found;
}

} // namespace

void CapturedInputGuardTests::strayInput_isReleased()
{
  CapturedInputGuard guard;
  QCOMPARE(guard.strayInput(kStart), Release);
}

void CapturedInputGuardTests::strayInput_releasesAreSpacedOut()
{
  CapturedInputGuard guard;
  QCOMPARE(guard.strayInput(kStart), Release);
  QCOMPARE(guard.strayInput(kStart + 100ms), None);
  QCOMPARE(guard.strayInput(kStart + CapturedInputGuard::kReleaseInterval), Release);
}

void CapturedInputGuardTests::inputJustAfterRelease_isIgnored()
{
  // input that was on its way when the capture ended is normal
  CapturedInputGuard guard;
  guard.released(kStart);
  QCOMPARE(guard.strayInput(kStart + 50ms), None);
  QCOMPARE(guard.strayInput(kStart + CapturedInputGuard::kGrace), Release);
}

void CapturedInputGuardTests::continuingStrayInput_restartsSession()
{
  CapturedInputGuard guard;
  QVERIFY(feed(guard, 0ms, 990ms, Restart).isEmpty());
  QCOMPARE(guard.strayInput(kStart + CapturedInputGuard::kRestartAfter), Restart);
}

void CapturedInputGuardTests::restarts_areSpacedOut()
{
  CapturedInputGuard guard;
  QCOMPARE(feed(guard, 0ms, 1010ms, Restart).size(), 1);
  QVERIFY(feed(guard, 1010ms, 6000ms, Restart).isEmpty());
  QCOMPARE(feed(guard, 6000ms, 6100ms, Restart).size(), 1);
}

void CapturedInputGuardTests::pause_startsNewRun()
{
  // stray input now and then, with long pauses, is released but never restarts the session
  CapturedInputGuard guard;
  for (auto t = 0ms; t < 20000ms; t += 900ms + CapturedInputGuard::kQuietGap) {
    QVERIFY(feed(guard, t, t + 900ms, Restart).isEmpty());
  }
}

void CapturedInputGuardTests::inputJustAfterCaptureStarts_isIgnored()
{
  // the input of a new capture can arrive before the portal reports the activation
  CapturedInputGuard guard;
  guard.captureStarted(kStart);
  QCOMPARE(feed(guard, 0ms, 990ms, Release).size(), 0);
  QCOMPARE(guard.strayInput(kStart + CapturedInputGuard::kStartGrace), Release);
}

void CapturedInputGuardTests::captureStart_startsNewRun()
{
  CapturedInputGuard guard;
  QVERIFY(feed(guard, 0ms, 900ms, Restart).isEmpty());
  guard.captureStarted(kStart + 900ms);
  QVERIFY(feed(guard, 900ms, 2800ms, Restart).isEmpty());
  QCOMPARE(feed(guard, 2800ms, 3000ms, Restart).size(), 1);
}

QTEST_MAIN(CapturedInputGuardTests)
