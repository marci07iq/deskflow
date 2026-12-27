/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/CapturedInputGuard.h"

namespace deskflow {

void CapturedInputGuard::captureStarted(Clock::time_point now)
{
  std::scoped_lock lock{m_mutex};
  m_startedAt = now;
  m_firstStrayInput.reset();
  m_lastStrayInput.reset();
}

void CapturedInputGuard::released(Clock::time_point now)
{
  std::scoped_lock lock{m_mutex};
  m_releasedAt = now;
}

CapturedInputGuard::Action CapturedInputGuard::strayInput(Clock::time_point now)
{
  std::scoped_lock lock{m_mutex};

  if ((m_releasedAt && now - *m_releasedAt < kGrace) || (m_startedAt && now - *m_startedAt < kStartGrace)) {
    return Action::None;
  }

  if (!m_lastStrayInput || now - *m_lastStrayInput >= kQuietGap) {
    m_firstStrayInput = now;
  }
  m_lastStrayInput = now;

  if (now - *m_firstStrayInput >= kRestartAfter && (!m_lastRestart || now - *m_lastRestart >= kRestartInterval)) {
    m_lastRestart = now;
    return Action::Restart;
  }

  if (!m_lastStrayRelease || now - *m_lastStrayRelease >= kReleaseInterval) {
    m_lastStrayRelease = now;
    return Action::Release;
  }

  return Action::None;
}

} // namespace deskflow
