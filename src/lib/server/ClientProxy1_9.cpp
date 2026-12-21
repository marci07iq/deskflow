/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_9.h"

#include "base/Log.h"
#include "deskflow/ProtocolUtil.h"

#include <cstring>
#include <limits>

namespace {

// DINF describes the same area with 16 bit values, so nothing valid is larger
constexpr int32_t kMaxCoordinate = std::numeric_limits<int16_t>::max();

bool isValid(const deskflow::MonitorRect &monitor)
{
  return monitor.x >= -kMaxCoordinate && monitor.x <= kMaxCoordinate && //
         monitor.y >= -kMaxCoordinate && monitor.y <= kMaxCoordinate && //
         monitor.w > 0 && monitor.w <= kMaxCoordinate &&                //
         monitor.h > 0 && monitor.h <= kMaxCoordinate;
}

} // namespace

ClientProxy1_9::ClientProxy1_9(
    const std::string &name, deskflow::IStream *adoptedStream, Server *server, IEventQueue *events
)
    : ClientProxy1_8(name, adoptedStream, server, events)
{
  // do nothing
}

deskflow::MonitorList ClientProxy1_9::getMonitors() const
{
  return m_monitors.empty() ? ClientProxy1_8::getMonitors() : m_monitors;
}

bool ClientProxy1_9::parseHandshakeMessage(const uint8_t *code)
{
  if (memcmp(code, kMsgDMonitors, 4) == 0) {
    return recvMonitors();
  }
  return ClientProxy1_8::parseHandshakeMessage(code);
}

bool ClientProxy1_9::parseMessage(const uint8_t *code)
{
  if (memcmp(code, kMsgDMonitors, 4) == 0) {
    return recvMonitors();
  }
  return ClientProxy1_8::parseMessage(code);
}

bool ClientProxy1_9::recvMonitors()
{
  std::vector<uint32_t> values;
  if (!ProtocolUtil::readf(getStream(), kMsgDMonitors + 4, &values)) {
    return false;
  }

  // without usable monitors the shape from DINF is used as a single monitor
  m_monitors.clear();
  if (values.size() % 4 != 0 || values.size() / 4 > kMaxMonitors) {
    LOG_WARN("ignoring malformed monitor list from client \"%s\"", getName().c_str());
    return true;
  }

  deskflow::MonitorList monitors;
  for (size_t i = 0; i < values.size(); i += 4) {
    const deskflow::MonitorRect monitor = {
        static_cast<int32_t>(values[i]), static_cast<int32_t>(values[i + 1]), static_cast<int32_t>(values[i + 2]),
        static_cast<int32_t>(values[i + 3])
    };
    if (!isValid(monitor)) {
      LOG_WARN("ignoring monitor list with invalid monitor from client \"%s\"", getName().c_str());
      return true;
    }
    LOG_DEBUG(
        "received client \"%s\" monitor %d,%d %dx%d", getName().c_str(), monitor.x, monitor.y, monitor.w, monitor.h
    );
    monitors.push_back(monitor);
  }

  // the client sends its shape next, which announces the change
  m_monitors = std::move(monitors);
  return true;
}
