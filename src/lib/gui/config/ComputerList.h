/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2021 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "Computer.h"

class ComputerList : public QList<Computer>
{
public:
  using QList<Computer>::QList;

  //! Add a computer next to the server, or beside all others if there is no space left
  void addNextToServer(Computer computer);

  //! Move all computers together so that the server is at the origin
  void alignToServer();

  //! Move computers that overlap others
  /*!
  The server is never moved. If the monitors of just one other computer have
  changed then pass its name, so that it makes way for the rest. Returns true
  if any computer was moved.
  */
  bool separate(const QString &changed = {});

  //! Get the monitors of every computer except the given one, on the shared plane
  deskflow::gui::layout::Monitors otherMonitors(const QString &name) const;

private:
  const Computer *server() const;
};
