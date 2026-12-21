/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/PlatformComputer.h"
#include "base/DirectionTypes.h"
#include "base/String.h"
#include "deskflow/App.h"

PlatformComputer::PlatformComputer(IEventQueue *events) : IPlatformComputer(events)
{
  // do nothing
}

void PlatformComputer::updateKeyMap()
{
  getKeyState()->updateKeyMap();
}

void PlatformComputer::updateKeyState()
{
  getKeyState()->updateKeyState();
  updateButtons();
}

void PlatformComputer::setHalfDuplexMask(KeyModifierMask mask)
{
  getKeyState()->setHalfDuplexMask(mask);
}

void PlatformComputer::fakeKeyDown(KeyID id, KeyModifierMask mask, KeyButton button, const std::string &lang)
{
  getKeyState()->fakeKeyDown(id, mask, button, lang);
}

bool PlatformComputer::fakeKeyRepeat(
    KeyID id, KeyModifierMask mask, int32_t count, KeyButton button, const std::string &lang
)
{
  return getKeyState()->fakeKeyRepeat(id, mask, count, button, lang);
}

bool PlatformComputer::fakeKeyUp(KeyButton button)
{
  return getKeyState()->fakeKeyUp(button);
}

void PlatformComputer::fakeAllKeysUp()
{
  getKeyState()->fakeAllKeysUp();
}

bool PlatformComputer::fakeCtrlAltDel()
{
  return getKeyState()->fakeCtrlAltDel();
}

bool PlatformComputer::isKeyDown(KeyButton button) const
{
  return getKeyState()->isKeyDown(button);
}

KeyModifierMask PlatformComputer::getActiveModifiers() const
{
  return getKeyState()->getActiveModifiers();
}

KeyModifierMask PlatformComputer::pollActiveModifiers() const
{
  return getKeyState()->pollActiveModifiers();
}

int32_t PlatformComputer::pollActiveGroup() const
{
  return getKeyState()->pollActiveGroup();
}

void PlatformComputer::pollPressedKeys(KeyButtonSet &pressedKeys) const
{
  getKeyState()->pollPressedKeys(pressedKeys);
}

void PlatformComputer::clearStaleModifiers()
{
  getKeyState()->clearStaleModifiers();
}

std::string PlatformComputer::edgesToString(const deskflow::MonitorEdgeList &edges)
{
  if (edges.empty()) {
    return "none";
  }

  std::string text;
  for (const auto &edge : edges) {
    if (!text.empty()) {
      text += ", ";
    }
    switch (edge.side) {
      using enum Direction;
    case Left:
      text += "left";
      break;
    case Right:
      text += "right";
      break;
    case Top:
      text += "top";
      break;
    case Bottom:
      text += "bottom";
      break;
    default:
      text += "unknown";
      break;
    }
    const auto &[x, y, w, h] = edge.monitor;
    text += deskflow::string::sprintf(" %d-%d of %dx%d@%d,%d", edge.start, edge.end, w, h, x, y);
  }
  return text;
}
