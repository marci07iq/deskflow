/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <chrono>
#include <optional>
#include <string>

namespace deskflow::server {

//! Keeps the cursor from bouncing straight back to the computer it just left
/*!
When the cursor returns from a computer, the edge it came through stays closed
to that computer for a short time. Each attempt to cross it in that time keeps
it closed, so the cursor crosses again only after it has stayed away from the
edge for a moment.

This gives a program that traps the cursor, such as a fullscreen game, time to
trap it again: if the cursor escaped while the game was switching from its menu
to its own pointer control, every push against the edge would otherwise send
the cursor straight back.
*/
class BounceGuard
{
public:
  using Clock = std::chrono::steady_clock;

  //! How long the edge stays closed after the return or the last attempt
  static constexpr auto kDuration = std::chrono::milliseconds(500);

  //! The cursor came back from the computer named `from`
  void returned(const std::string &from, Clock::time_point now);

  //! Whether moving to the computer named `to` is blocked; a blocked attempt keeps it blocked
  bool blocks(const std::string &to, Clock::time_point now);

private:
  std::optional<std::string> m_from;
  Clock::time_point m_until;
};

} // namespace deskflow::server
