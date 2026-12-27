/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <chrono>
#include <mutex>
#include <optional>

namespace deskflow {

//! Decides what to do with captured input that arrives while this computer has the cursor
/*!
The compositor only sends input through the capture while it holds the pointer.
If such input arrives although no capture is known to be active, the compositor
and Deskflow disagree, and the cursor stays hidden and unusable until the capture
ends. The capture is then released again, and if input keeps arriving the
session is restarted, which ends any capture.

Thread safe: released() is called from the portal thread.
*/
class CapturedInputGuard
{
public:
  using Clock = std::chrono::steady_clock;

  //! Input that was already on its way when a capture ended
  static constexpr auto kGrace = std::chrono::milliseconds(300);
  //! Input of a new capture can arrive before the portal reports its activation
  static constexpr auto kStartGrace = std::chrono::seconds(1);
  //! Shortest time between two releases of a stray capture
  static constexpr auto kReleaseInterval = std::chrono::milliseconds(200);
  //! How long stray input may continue before the session is restarted
  static constexpr auto kRestartAfter = std::chrono::seconds(1);
  //! Shortest time between two restarts of the session
  static constexpr auto kRestartInterval = std::chrono::seconds(5);
  //! A pause this long ends a run of stray input
  static constexpr auto kQuietGap = std::chrono::seconds(2);

  enum class Action
  {
    None,
    Release,
    Restart
  };

  //! A capture started: its input is expected, even before the portal reports it
  void captureStarted(Clock::time_point now);

  //! A capture was released or ended
  void released(Clock::time_point now);

  //! Input arrived although no capture is known to be active
  Action strayInput(Clock::time_point now);

private:
  std::mutex m_mutex;
  std::optional<Clock::time_point> m_releasedAt;
  std::optional<Clock::time_point> m_startedAt;
  std::optional<Clock::time_point> m_firstStrayInput;
  std::optional<Clock::time_point> m_lastStrayInput;
  std::optional<Clock::time_point> m_lastStrayRelease;
  std::optional<Clock::time_point> m_lastRestart;
};

} // namespace deskflow
