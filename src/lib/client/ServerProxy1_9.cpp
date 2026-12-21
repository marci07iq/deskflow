/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/ServerProxy1_9.h"

#include "base/Log.h"
#include "client/Client.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"

#include <vector>

ServerProxy1_9::ServerProxy1_9(Client *client, deskflow::IStream *stream, IEventQueue *events)
    : ServerProxy1_8(client, stream, events)
{
}

void ServerProxy1_9::sendInfo(const ClientInfo &info)
{
  // the server acts on the monitors once it gets the shape, so they go first
  std::vector<uint32_t> values;
  for (const auto &monitor : getClient()->getMonitors()) {
    LOG_VERBOSE("sending monitor %d,%d %dx%d", monitor.x, monitor.y, monitor.w, monitor.h);
    for (const auto value : {monitor.x, monitor.y, monitor.w, monitor.h}) {
      values.push_back(static_cast<uint32_t>(value));
    }
  }
  ProtocolUtil::writef(getStream(), kMsgDMonitors, &values);
  ServerProxy1_8::sendInfo(info);
}
