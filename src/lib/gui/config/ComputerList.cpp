/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2021 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerList.h"

#include <algorithm>

namespace layout = deskflow::gui::layout;

const Computer *ComputerList::server() const
{
  const auto it = std::ranges::find_if(*this, &Computer::isServer);
  return it == end() ? nullptr : &*it;
}

layout::Monitors ComputerList::otherMonitors(const QString &name) const
{
  layout::Monitors monitors;
  for (const auto &computer : *this) {
    if (computer.name() != name) {
      monitors += layout::translated(computer.monitors(), computer.position());
    }
  }
  return monitors;
}

void ComputerList::addNextToServer(Computer computer)
{
  const auto monitors = computer.monitors();
  const auto own = layout::boundingRect(monitors);
  const auto others = otherMonitors({});
  const auto *next = server();
  const auto rect = next ? layout::boundingRect(layout::translated(next->monitors(), next->position()))
                         : layout::boundingRect(others);

  // left, right, above and below
  for (const auto corner :
       {QPoint(rect.x() - own.width(), rect.y()), QPoint(rect.x() + rect.width(), rect.y()),
        QPoint(rect.x(), rect.y() - own.height()), QPoint(rect.x(), rect.y() + rect.height())}) {
    const auto position = corner - own.topLeft();
    if (!layout::overlaps(layout::translated(monitors, position), others)) {
      computer.setPosition(position);
      append(computer);
      return;
    }
  }

  const auto all = layout::boundingRect(others);
  computer.setPosition(QPoint(all.x() + all.width(), rect.y()) - own.topLeft());
  append(computer);
}

void ComputerList::alignToServer()
{
  const auto *origin = server();
  if (!origin) {
    return;
  }
  const auto offset = origin->position();
  for (auto &computer : *this) {
    computer.setPosition(computer.position() - offset);
  }
}

bool ComputerList::separate(const QString &changed)
{
  QList<Computer *> computers;
  for (auto &computer : *this) {
    computers.append(&computer);
  }
  std::ranges::stable_sort(computers, {}, [&changed](const Computer *computer) {
    if (computer->isServer()) {
      return 0;
    }
    return computer->name() == changed ? 2 : 1;
  });

  bool hasMoved = false;
  layout::Monitors placed;
  for (auto *computer : std::as_const(computers)) {
    auto monitors = layout::translated(computer->monitors(), computer->position());
    if (const auto offset = layout::separationOffset(monitors, placed); !offset.isNull()) {
      computer->setPosition(computer->position() + offset);
      monitors = layout::translated(monitors, offset);
      hasMoved = true;
    }
    placed += monitors;
  }
  return hasMoved;
}
