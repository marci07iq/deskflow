/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/BounceGuard.h"

namespace deskflow::server {

void BounceGuard::returned(const std::string &from, Clock::time_point now)
{
  m_from = from;
  m_until = now + kDuration;
}

bool BounceGuard::blocks(const std::string &to, Clock::time_point now)
{
  if (!m_from || *m_from != to || now >= m_until) {
    return false;
  }

  m_until = now + kDuration;
  return true;
}

} // namespace deskflow::server
