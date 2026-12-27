/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2024 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024, 2026 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2022, 2026 Red Hat, Inc.
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "mt/Thread.h"
#include "platform/CapturedInputGuard.h"
#include "platform/EiComputer.h"

#include <QByteArray>

#include <glib.h>
#include <libportal/inputcapture.h>
#include <libportal/portal.h>

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

namespace deskflow {

class EiClipboard;

class PortalInputCapture
{
public:
  PortalInputCapture(EiComputer *computer, IEventQueue *events);
  ~PortalInputCapture();

  // Get the clipboard for the specified ID
  EiClipboard *getClipboard(ClipboardID id) const;
  void enable();
  void disable();
  void release();
  void release(double x, double y);

  //! Handle input that arrived through the capture while this computer has the cursor
  /*!
  The input means the compositor still holds the pointer. If no capture is known
  to be active, it is released anyway, and the session is restarted if input keeps
  arriving.
  */
  void releaseCapturedInput();

  //! The compositor started sending input, which happens when a capture starts
  void handleCaptureStarted();

  //! Set the edges that lead to another computer
  /*!
  The barriers are replaced once the pointer is no longer captured.
  */
  void setEdges(const MonitorEdgeList &edges);

  bool isActive() const
  {
    return m_isActive;
  }

private:
  void glibThread(const void *);
  gboolean timeoutHandler() const;
  gboolean initSession();
  void setupSession(XdpInputCaptureSession *session);
  void handleStart(GObject *object, GAsyncResult *res);
  void handleInitSession(GObject *object, GAsyncResult *res);
  void handleSetPointerBarriers(const GObject *object, GAsyncResult *res);
  void handleSessionClosed(XdpSession *session);
  void handleDisabled(const XdpInputCaptureSession *session, const GVariant *option);
  void handleActivated(const XdpInputCaptureSession *session, const std::uint32_t activationId, GVariant *options);
  void
  handleDeactivated(const XdpInputCaptureSession *session, const std::uint32_t activationId, const GVariant *options);
  void handleZonesChanged(XdpInputCaptureSession *session, const GVariant *options);

  void handleSelectionTransfer(XdpSession *session, const char *mimeType, uint32_t serial) const;
  void readClipboardSelection(XdpSession *session) const;
  void claimClipboardOwnership(XdpSession *session) const;

  /// g_signal_connect callback wrapper
  static void sessionClosed(XdpSession *session, const gpointer data)
  {
    static_cast<PortalInputCapture *>(data)->handleSessionClosed(session);
  }
  static void disabled(const XdpInputCaptureSession *session, const GVariant *options, const gpointer data)
  {
    static_cast<PortalInputCapture *>(data)->handleDisabled(session, options);
  }
  static void activated(
      const XdpInputCaptureSession *session, const std::uint32_t activationId, GVariant *options, const gpointer data
  )
  {
    static_cast<PortalInputCapture *>(data)->handleActivated(session, activationId, options);
  }
  static void deactivated(
      const XdpInputCaptureSession *session, const std::uint32_t activationId, const GVariant *options,
      const gpointer data
  )
  {
    static_cast<PortalInputCapture *>(data)->handleDeactivated(session, activationId, options);
  }
  static void zonesChanged(XdpInputCaptureSession *session, const GVariant *options, const gpointer data)
  {
    static_cast<PortalInputCapture *>(data)->handleZonesChanged(session, options);
  }
  static void selectionTransfer(XdpSession *session, const char *mimeType, uint32_t serial, const gpointer data)
  {
    static_cast<PortalInputCapture *>(data)->handleSelectionTransfer(session, mimeType, serial);
  }

  enum class Signal : uint8_t
  {
    SessionClosed,
    Disabled,
    Activated,
    Deactivated,
    ZonesChanged,

    // Clipboard signals
    SelectionTransfer,
  };

  void scheduleUpdate();
  void updateBarriers();
  void handleReleased();
  void restartSession();
  void clearBarriers();
  void addBarrier(guint id, const MonitorEdge &edge);

  EiComputer *m_computer = nullptr;
  IEventQueue *m_events = nullptr;
  int m_portalVersion = 0;

  Thread *m_glibThread;
  GMainLoop *m_glibMainLoop = nullptr;

  XdpPortal *m_portal = nullptr;
  XdpInputCaptureSession *m_session = nullptr;

  std::map<Signal, gulong> m_signals = {
      {Signal::SessionClosed, 0},     {Signal::Disabled, 0},     {Signal::Activated, 0},
      {Signal::Deactivated, 0},       {Signal::ZonesChanged, 0},

      {Signal::SelectionTransfer, 0},
  };

  bool m_enabled = false;
  std::atomic<bool> m_isActive = false;
  std::atomic<std::uint32_t> m_activationId = 0;
  deskflow::CapturedInputGuard m_inputGuard;

  // only used on the glib thread
  std::vector<XdpInputCapturePointerBarrier *> m_barriers;
  MonitorEdgeList m_appliedEdges;
  MonitorEdgeList m_requestedBarriers;
  bool m_areBarriersStale = false;
  bool m_isSettingBarriers = false;
  std::atomic<bool> m_isUpdatePending = false;

  // shared between threads
  std::mutex m_mutex;
  MonitorEdgeList m_edges;
  MonitorEdgeList m_activeBarriers;
  MonitorList m_zones;

  EiClipboard *m_clipboard = nullptr;
};

} // namespace deskflow
