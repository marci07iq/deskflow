/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2024 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024, 2026 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2022, 2026 Red Hat, Inc.
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/PortalInputCapture.h"
#include "base/DirectionTypes.h"
#include "base/Event.h"
#include "base/Log.h"
#include "base/TMethodJob.h"
#include "common/Settings.h"
#include "deskflow/ClipboardTypes.h"
#include "platform/EiClipboard.h"
#include "platform/PointerBarriers.h"

#ifdef HAVE_LIBPORTAL_CLIPBOARD
#include "platform/PortalClipboard.h"
#endif

#include <algorithm>
#include <poll.h>
#include <sys/socket.h> // for EIS fd hack, remove
#include <sys/un.h>     // for EIS fd hack, remove

#include <QBuffer>
#include <QByteArray>
#include <QByteArrayList>
#include <QDataStream>
#include <QFile>
#include <QImage>
#include <QtEndian>

namespace deskflow {

PortalInputCapture::PortalInputCapture(EiComputer *computer, IEventQueue *events)
    : m_computer{computer},
      m_events{events},
      m_portalVersion(0),
      m_portal{xdp_portal_new()}
{
  // Create clipboard for primary clipboard ID
  m_clipboard = new EiClipboard(kClipboardClipboard);

  m_glibMainLoop = g_main_loop_new(nullptr, true);

  auto tMethodJob = new TMethodJob<PortalInputCapture>(this, &PortalInputCapture::glibThread);
  m_glibThread = new Thread(tMethodJob);

  auto captureCallback = [](gpointer data) { return static_cast<PortalInputCapture *>(data)->initSession(); };

  g_idle_add(captureCallback, this);
}

PortalInputCapture::~PortalInputCapture()
{
  if (g_main_loop_is_running(m_glibMainLoop))
    g_main_loop_quit(m_glibMainLoop);

  if (m_glibThread) {
    m_glibThread->cancel();
    m_glibThread->wait();
    m_glibThread = nullptr;

    g_main_loop_unref(m_glibMainLoop);
    m_glibMainLoop = nullptr;
  }

  if (m_session) {
    using enum Signal;
    XdpSession *parentSession = xdp_input_capture_session_get_session(m_session);
    if (m_signals.at(SessionClosed) != 0)
      g_signal_handler_disconnect(parentSession, m_signals.at(SessionClosed));
    g_signal_handler_disconnect(m_session, m_signals.at(Disabled));
    g_signal_handler_disconnect(m_session, m_signals.at(Activated));
    g_signal_handler_disconnect(m_session, m_signals.at(Deactivated));
    g_signal_handler_disconnect(m_session, m_signals.at(ZonesChanged));
#ifdef HAVE_LIBPORTAL_CLIPBOARD
    g_signal_handler_disconnect(parentSession, m_signals.at(SelectionTransfer));
#endif
    g_object_unref(m_session);
  }

  clearBarriers();
  g_object_unref(m_portal);

  delete m_clipboard;
}

EiClipboard *PortalInputCapture::getClipboard(ClipboardID id) const
{
  // Currently only supporting primary clipboard
  if (id == kClipboardClipboard) {
    return m_clipboard;
  }
  return nullptr;
}

gboolean PortalInputCapture::timeoutHandler() const
{
  return true; // keep re-triggering
}

void PortalInputCapture::handleSessionClosed(XdpSession *session)
{
  LOG_ERR("portal input capture session was closed, exiting");
  g_main_loop_quit(m_glibMainLoop);
  m_events->addEvent(Event(EventTypes::Quit));

  g_signal_handler_disconnect(session, m_signals.at(Signal::SessionClosed));
  m_signals.at(Signal::SessionClosed) = 0;
}

void PortalInputCapture::claimClipboardOwnership([[maybe_unused]] XdpSession *session) const
{
#ifdef HAVE_LIBPORTAL_CLIPBOARD
  PortalClipboard::claimOwnership(m_clipboard, session);
#endif
}

void PortalInputCapture::readClipboardSelection(XdpSession *session) const
{
#ifdef HAVE_LIBPORTAL_CLIPBOARD
  const qint64 maxBytes = static_cast<qint64>(m_computer->maximumClipboardSize()) * 1024;
  LOG_DEBUG("clipboard read cap: %lld bytes", static_cast<long long>(maxBytes));

  const char **mimeTypes = xdp_session_get_selection_mime_types(session);
  if (!mimeTypes) {
    LOG_DEBUG("clipboard has no mime types available to read");
    return;
  }

  if (PortalClipboard::readSelectionIntoCache(m_clipboard, session, mimeTypes, maxBytes))
    m_computer->sendClipboardEvent(EventTypes::ClipboardGrabbed, kClipboardClipboard);
#else
  (void)session;
#endif
}

void PortalInputCapture::handleSelectionTransfer(XdpSession *session, const char *mimeType, uint32_t serial) const
{
#ifdef HAVE_LIBPORTAL_CLIPBOARD
  if (m_isActive) {
    LOG_DEBUG("skipping clipboard selection transfer, clipboard is active");
    return;
  }
  PortalClipboard::serveSelectionTransfer(m_clipboard, session, mimeType, serial);
#else
  (void)session;
  (void)mimeType;
  (void)serial;
#endif
}

void PortalInputCapture::setupSession(XdpInputCaptureSession *session)
{
  g_autoptr(GError) error = nullptr;
  XdpSession *parentSession = xdp_input_capture_session_get_session(session);

#ifdef HAVE_LIBPORTAL_CLIPBOARD
  if (!xdp_session_is_clipboard_enabled(parentSession) && m_portalVersion > 1) {
    if (Settings::value(Settings::Server::XdpClipboardRetried).toBool()) {
      // some backends never report clipboard enabled even when granted; don't loop forever
      LOG_DEBUG("clipboard still not enabled on session after one retry, continuing without it");
    } else {
      LOG_WARN("clipboard not enabled on session, discarding restore token to force a fresh session");
#ifdef HAVE_LIBPORTAL_INPUTCAPTURE_RESTORE
      Settings::setValue(Settings::Server::XdpRestoreToken, QString());
#endif
      Settings::setValue(Settings::Server::XdpClipboardRetried, true);
      g_object_unref(m_session);
      m_session = nullptr;
      g_idle_add([](gpointer data) { return static_cast<PortalInputCapture *>(data)->initSession(); }, this);
      return;
    }
  }
#endif

  auto fd = xdp_input_capture_session_connect_to_eis(session, &error);
  if (fd < 0) {
    LOG_ERR("failed to connect to eis: %s", error->message);
    g_main_loop_quit(m_glibMainLoop);
    m_events->addEvent(Event(EventTypes::Quit));
    return;
  }

  // Socket ownership is transferred to the EiComputer
  m_events->addEvent(Event(EventTypes::EIConnected, m_computer->getEventTarget(), EiComputer::EiConnectInfo::alloc(fd))
  );

  using enum Signal;
  m_signals.at(Disabled) = g_signal_connect(G_OBJECT(session), "disabled", G_CALLBACK(disabled), this);
  m_signals.at(Activated) = g_signal_connect(G_OBJECT(session), "activated", G_CALLBACK(activated), this);
  m_signals.at(Deactivated) = g_signal_connect(G_OBJECT(session), "deactivated", G_CALLBACK(deactivated), this);
  m_signals.at(ZonesChanged) = g_signal_connect(G_OBJECT(session), "zones-changed", G_CALLBACK(zonesChanged), this);
  m_signals.at(SessionClosed) = g_signal_connect(G_OBJECT(parentSession), "closed", G_CALLBACK(sessionClosed), this);
  handleZonesChanged(session, nullptr);

#ifdef HAVE_LIBPORTAL_CLIPBOARD
  m_signals.at(SelectionTransfer) =
      g_signal_connect(G_OBJECT(parentSession), "selection-transfer", G_CALLBACK(selectionTransfer), this);
#endif
}

void PortalInputCapture::handleInitSession(GObject *object, GAsyncResult *res)
{
  g_autoptr(GError) error = nullptr;

  LOG_DEBUG("portal input capture session initialized");

  auto session = xdp_portal_create_input_capture_session_finish(XDP_PORTAL(object), res, &error);
  if (!session) {
    LOG_ERR("failed to initialize input capture session, quitting: %s", error->message);
    g_main_loop_quit(m_glibMainLoop);
    m_events->addEvent(Event(EventTypes::Quit));
    return;
  }

  m_session = session;

  setupSession(session);
}

void PortalInputCapture::handleStart(GObject *object, GAsyncResult *res)
{
  g_autoptr(GError) error = nullptr;

#ifdef HAVE_LIBPORTAL_INPUTCAPTURE_RESTORE
  LOG_DEBUG("portal input capture session initialized");
  if (!xdp_input_capture_session_start_finish(m_session, res, &error)) {
    LOG_ERR("failed to start input capture session, quitting: %s", error->message);
    g_main_loop_quit(m_glibMainLoop);
    m_events->addEvent(Event(EventTypes::Quit));
    return;
  }

  auto restoreToken = QString(xdp_input_capture_session_get_restore_token(m_session));
  if (!restoreToken.isEmpty()) {
    Settings::setValue(Settings::Server::XdpRestoreToken, restoreToken);
  }
#endif
  setupSession(m_session);
}

void PortalInputCapture::handleSetPointerBarriers(const GObject *, GAsyncResult *res)
{
  g_autoptr(GError) error = nullptr;

  auto failedList = xdp_input_capture_session_set_pointer_barriers_finish(m_session, res, &error);
  if (error) {
    LOG_WARN("failed to set pointer barriers: %s", error->message);
  }

  for (auto it = failedList; it != nullptr; it = it->next) {
    const auto barrier = std::ranges::find(m_barriers, it->data);
    if (barrier == m_barriers.end()) {
      continue;
    }

    guint id;
    int x1;
    int x2;
    int y1;
    int y2;
    g_object_get(G_OBJECT(*barrier), "id", &id, "x1", &x1, "x2", &x2, "y1", &y1, "y2", &y2, nullptr);
    LOG_WARN("failed to apply barrier %d (%d/%d-%d/%d)", id, x1, y1, x2, y2);

    g_object_unref(*barrier);
    m_barriers.erase(barrier);

    // ids start at 1 and follow the order of the requested barriers
    std::scoped_lock lock{m_mutex};
    std::erase(m_activeBarriers, m_requestedBarriers.at(id - 1));
  }
  g_list_free_full(failedList, g_object_unref);

  m_isSettingBarriers = false;
  if (m_isUpdatePending) {
    updateBarriers();
  }
  enable();
}

void PortalInputCapture::setEdges(const MonitorEdgeList &edges)
{
  {
    std::scoped_lock lock{m_mutex};
    m_edges = edges;
  }
  scheduleUpdate();
}

void PortalInputCapture::scheduleUpdate()
{
  g_idle_add(
      [](gpointer data) -> gboolean {
        static_cast<PortalInputCapture *>(data)->updateBarriers();
        return false;
      },
      this
  );
}

void PortalInputCapture::clearBarriers()
{
  for (auto b : m_barriers)
    g_object_unref(b);
  m_barriers.clear();
}

void PortalInputCapture::updateBarriers()
{
  MonitorEdgeList barriers;
  {
    std::scoped_lock lock{m_mutex};
    if (m_zones.empty()) {
      return; // called again once they are known
    }

    // setting barriers ends the capture, which must not happen while it is in use
    if (m_isSettingBarriers || m_isActive) {
      m_isUpdatePending = true;
      return;
    }
    m_isUpdatePending = false;

    if (!m_areBarriersStale && m_edges == m_appliedEdges) {
      return;
    }
    m_appliedEdges = m_edges;
    barriers = selectPointerBarriers(m_zones, m_edges);
    if (!m_areBarriersStale && barriers == m_requestedBarriers) {
      return;
    }
    m_activeBarriers = barriers;
  }
  m_requestedBarriers = barriers;
  m_areBarriersStale = false;

  // portals differ in whether setting barriers disables the session, so always do it
  disable();
  clearBarriers();

  if (barriers.empty()) {
    LOG_DEBUG("no pointer barriers needed");
    return;
  }

  GList *list = nullptr;
  for (guint id = 1; const auto &barrier : barriers) {
    addBarrier(id++, barrier);
    list = g_list_append(list, m_barriers.back());
  }

  m_isSettingBarriers = true;
  xdp_input_capture_session_set_pointer_barriers(
      m_session, list,
      nullptr, // cancellable
      [](GObject *obj, GAsyncResult *res, gpointer data) {
        static_cast<PortalInputCapture *>(data)->handleSetPointerBarriers(obj, res);
      },
      this
  );
}

void PortalInputCapture::addBarrier(guint id, const MonitorEdge &edge)
{
  // the line just past the monitor is used for the right and bottom sides
  const auto &zone = edge.monitor;
  gint x1 = zone.x;
  gint y1 = zone.y;
  gint x2 = zone.right() - 1;
  gint y2 = zone.bottom() - 1;
  switch (edge.side) {
    using enum Direction;
  case Left:
    x2 = x1;
    break;
  case Right:
    x1 = x2 = zone.right();
    break;
  case Top:
    y2 = y1;
    break;
  default:
    y1 = y2 = zone.bottom();
    break;
  }

  LOG_DEBUG("barrier %u at %d,%d-%d,%d", id, x1, y1, x2, y2);
  m_barriers.push_back(XDP_INPUT_CAPTURE_POINTER_BARRIER(
      g_object_new(XDP_TYPE_INPUT_CAPTURE_POINTER_BARRIER, "id", id, "x1", x1, "y1", y1, "x2", x2, "y2", y2, nullptr)
  ));
}

gboolean PortalInputCapture::initSession()
{
  LOG_DEBUG("setting up input capture session");
  XdpInputCaptureSession *session;
#ifdef HAVE_LIBPORTAL_INPUTCAPTURE_RESTORE
  g_autoptr(GError) error = nullptr;

  m_portalVersion = xdp_portal_get_input_capture_version_sync(
      m_portal,
      nullptr, // Cancellable
      nullptr
  );
  LOG_DEBUG("input capture version %d", m_portalVersion);

  switch (m_portalVersion) {
  case 0:
    LOG_WARN("portal bug: input capture version is %d", m_portalVersion);
    // fallthrough
  case 1:
    xdp_portal_create_input_capture_session(
        m_portal,
        nullptr, // parent
        static_cast<XdpInputCapability>(XDP_INPUT_CAPABILITY_KEYBOARD | XDP_INPUT_CAPABILITY_POINTER),
        nullptr, // cancellable
        [](GObject *obj, GAsyncResult *res, gpointer data) {
          static_cast<PortalInputCapture *>(data)->handleInitSession(obj, res);
        },
        this
    );
    break;
  default:
    session = xdp_portal_create_input_capture_session2_sync(
        m_portal,
        nullptr, // Cancellable
        &error
    );
    if (!session) {
      LOG_ERR("failed to initialize input capture session, quitting: %s", error->message);
      g_main_loop_quit(m_glibMainLoop);
      m_events->addEvent(Event(EventTypes::Quit));
      return FALSE;
    }
    m_session = session;
    xdp_session_request_clipboard(xdp_input_capture_session_get_session(session));
    xdp_input_capture_session_set_session_persistence(session, XDP_INPUT_CAPTURE_SESSION_PERSISTENCE_PERSISTENT);
    if (auto sessionToken = Settings::value(Settings::Server::XdpRestoreToken).toByteArray(); !sessionToken.isEmpty()) {
      xdp_input_capture_session_set_restore_token(session, strdup(sessionToken.data()));
    }
    xdp_input_capture_session_start(
        m_session,
        nullptr, // parent
        static_cast<XdpInputCapability>(XDP_INPUT_CAPABILITY_KEYBOARD | XDP_INPUT_CAPABILITY_POINTER),
        nullptr, // cancellable
        [](GObject *obj, GAsyncResult *res, gpointer data) {
          static_cast<PortalInputCapture *>(data)->handleStart(obj, res);
        },
        this
    );
    break;
  }
#else
  xdp_portal_create_input_capture_session(
      m_portal,
      nullptr, // parent
      static_cast<XdpInputCapability>(XDP_INPUT_CAPABILITY_KEYBOARD | XDP_INPUT_CAPABILITY_POINTER),
      nullptr, // cancellable
      [](GObject *obj, GAsyncResult *res, gpointer data) {
        static_cast<PortalInputCapture *>(data)->handleInitSession(obj, res);
      },
      this
  );
#endif

  return false;
}

void PortalInputCapture::enable()
{
  // enabled later if the barriers are still being set, and not at all if there are none
  if (!m_enabled && !m_isSettingBarriers && !m_barriers.empty()) {
    LOG_DEBUG("enabling the portal input capture session");
    xdp_input_capture_session_enable(m_session);
    m_enabled = true;
  }
}

void PortalInputCapture::disable()
{
  if (m_enabled) {
    LOG_DEBUG("disabling the portal input capture session");
    xdp_input_capture_session_disable(m_session);
    m_enabled = false;
  }
}

void PortalInputCapture::release()
{
  const auto activationId = m_activationId.load();
  LOG_DEBUG("releasing input capture session, id=%d", activationId);
  xdp_input_capture_session_release(m_session, activationId);
  handleReleased();
}

void PortalInputCapture::release(double x, double y)
{
  const auto activationId = m_activationId.load();
  std::pair<int32_t, int32_t> position;
  {
    std::scoped_lock lock{m_mutex};
    position = avoidPointerBarriers(m_zones, m_activeBarriers, x, y);
  }
  LOG_DEBUG(
      "releasing input capture session, id=%d x=%.1f y=%.1f actual=%d,%d", activationId, x, y, position.first,
      position.second
  );
  xdp_input_capture_session_release_at(m_session, activationId, position.first, position.second);
  handleReleased();
}

void PortalInputCapture::releaseCapturedInput()
{
  if (m_isActive) {
    release();
    return;
  }

  using enum deskflow::CapturedInputGuard::Action;
  switch (m_inputGuard.strayInput(deskflow::CapturedInputGuard::Clock::now())) {
  case Release:
    LOG_WARN("input is captured although no capture is active, releasing it");
    release();
    break;
  case Restart:
    LOG_WARN("input is still captured, restarting the input capture session");
    g_idle_add(
        [](gpointer data) -> gboolean {
          static_cast<PortalInputCapture *>(data)->restartSession();
          return false;
        },
        this
    );
    break;
  case None:
    break;
  }
}

void PortalInputCapture::handleCaptureStarted()
{
  m_inputGuard.captureStarted(deskflow::CapturedInputGuard::Clock::now());
}

void PortalInputCapture::restartSession()
{
  // disabling ends any capture. this is done even if the session is believed to
  // be disabled already, as that belief is what may be wrong
  LOG_DEBUG("disabling the portal input capture session");
  xdp_input_capture_session_disable(m_session);
  m_enabled = false;
  handleReleased();

  // setting the barriers again enables the session
  m_areBarriersStale = true;
  updateBarriers();
}

void PortalInputCapture::handleReleased()
{
  m_isActive = false;
  m_inputGuard.released(deskflow::CapturedInputGuard::Clock::now());
  if (m_isUpdatePending) {
    scheduleUpdate();
  }
}

void PortalInputCapture::handleDisabled(const XdpInputCaptureSession *, const GVariant *)
{
  LOG_DEBUG("portal cb disabled");

  if (!m_enabled)
    return; // Nothing to do

  m_enabled = false;
  handleReleased();

  // FIXME: need some better heuristics here of when we want to enable again
  // But we don't know *why* we got disabled (and it's doubtfull we ever
  // will), so we just assume that the zones will change or something and we
  // can re-enable again
  // ... very soon
  g_timeout_add(
      1000,
      [](gpointer data) -> gboolean {
        static_cast<PortalInputCapture *>(data)->enable();
        return false;
      },
      this
  );
}

void PortalInputCapture::handleActivated(
    const XdpInputCaptureSession *, const std::uint32_t activationId, GVariant *options
)
{
  LOG_DEBUG("portal cb activated, id=%d", activationId);
  m_activationId = activationId;
  handleCaptureStarted();

  if (options) {
    gdouble x;
    gdouble y;
    if (g_variant_lookup(options, "cursor_position", "(dd)", &x, &y)) {
      std::pair<int32_t, int32_t> position;
      {
        std::scoped_lock lock{m_mutex};
        position = snapToPointerBarrier(m_zones, m_activeBarriers, x, y);
      }
      const auto [warpX, warpY] = position;
      LOG_DEBUG("activated at %.1f,%.1f, using %d,%d", x, y, warpX, warpY);

      m_computer->warpCursor(warpX, warpY);
      m_events->addEvent(Event(
          EventTypes::PrimaryComputerMotionOnPrimary, m_computer->getEventTarget(),
          IPrimaryComputer::MotionInfo::alloc(warpX, warpY)
      ));
    } else {
      LOG_WARN("failed to get cursor position");
    }
  } else {
    LOG_WARN("activation has no options");
  }

  // set after the event is queued, motion would release the capture otherwise
  m_isActive = true;

#ifdef HAVE_LIBPORTAL_CLIPBOARD
  if (m_session) {
    LOG_DEBUG("reading clipboard selection on activation");
    m_computer->sendClipboardEvent(EventTypes::ClipboardGrabbed, kClipboardClipboard);

    XdpSession *session = xdp_input_capture_session_get_session(m_session);
    const char **mimeTypes = xdp_session_get_selection_mime_types(session);

    if (mimeTypes && mimeTypes[0]) {
      LOG_DEBUG("clipboard current selection mime types: %s", PortalClipboard::formatMimeTypes(mimeTypes).constData());
      if (!xdp_session_is_selection_owned_by_session(session))
        readClipboardSelection(session);
    } else {
      LOG_DEBUG("no current clipboard selection");
    }

    claimClipboardOwnership(session);
    LOG_DEBUG("activation clipboard handling complete");
  } else {
    LOG_WARN("input capture activated without a session, skipping clipboard read");
  }
#endif
}

void PortalInputCapture::handleDeactivated(
    const XdpInputCaptureSession *, const std::uint32_t activationId, const GVariant *
)
{
  LOG_DEBUG("cb deactivated, id=%i", activationId);
  handleReleased();
}

void PortalInputCapture::handleZonesChanged(XdpInputCaptureSession *session, const GVariant *)
{
  MonitorList zones;
  for (auto it = xdp_input_capture_session_get_zones(session); it != nullptr; it = it->next) {
    guint w;
    guint h;
    gint x;
    gint y;
    g_object_get(it->data, "width", &w, "height", &h, "x", &x, "y", &y, nullptr);
    LOG_DEBUG("input capture zone, %dx%d@%d,%d", w, h, x, y);

    // mirrored monitors have the same zone
    const MonitorRect zone = {x, y, static_cast<int32_t>(w), static_cast<int32_t>(h)};
    if (std::ranges::find(zones, zone) == zones.end()) {
      zones.push_back(zone);
    }
  }
  if (zones.empty()) {
    LOG_WARN("no input capture zones found");
  }

  {
    std::scoped_lock lock{m_mutex};
    m_zones = zones;
  }
  m_events->addEvent(
      Event(EventTypes::EIZonesChanged, m_computer->getEventTarget(), new EiComputer::ZonesEventData(std::move(zones)))
  );

  // the portal has dropped the old barriers, along with any capture
  m_areBarriersStale = true;
  m_isActive = false;
  m_inputGuard.released(deskflow::CapturedInputGuard::Clock::now());
  updateBarriers();
}

void PortalInputCapture::glibThread(const void *)
{
  auto context = g_main_loop_get_context(m_glibMainLoop);

  LOG_DEBUG("glib thread running");

  while (g_main_loop_is_running(m_glibMainLoop)) {
    Thread::testCancel();
    g_main_context_iteration(context, true);
  }

  LOG_DEBUG("shutting down glib thread");
}

} // namespace deskflow
