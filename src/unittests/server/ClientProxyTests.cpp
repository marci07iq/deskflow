/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ClientProxyTests.h"

#include "../deskflow/MockEventQueue.h"
#include "deskflow/AppUtil.h"
#include "io/IStream.h"
#include "server/ClientProxy1_0.h"
#include "server/ClientProxy1_1.h"
#include "server/ClientProxy1_6.h"
#include "server/ClientProxy1_7.h"
#include "server/ClientProxy1_8.h"
#include "server/ClientProxy1_9.h"

#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <QByteArray>
#include <QTest>

namespace {

class TestAppUtil : public AppUtil
{
public:
  int run() override
  {
    return 0;
  }

  std::vector<std::string> getKeyboardLayoutList() override
  {
    return {"en"};
  }

  std::string getCurrentLanguageCode() override
  {
    return "en";
  }
};

class CapturingStream : public deskflow::IStream
{
public:
  QByteArray take()
  {
    auto bytes = m_buffer;
    m_buffer.clear();
    return bytes;
  }

  //! Queue bytes that are returned by read()
  void feed(const QByteArray &bytes)
  {
    m_input.append(bytes);
  }

  void write(const void *buffer, uint32_t n) override
  {
    m_buffer.append(static_cast<const char *>(buffer), n);
  }

  void close() override
  {
  }

  uint32_t read(void *buffer, uint32_t n) override
  {
    const auto bytes = m_input.left(n);
    m_input.remove(0, bytes.size());
    if (buffer != nullptr) {
      memcpy(buffer, bytes.constData(), bytes.size());
    }
    return static_cast<uint32_t>(bytes.size());
  }

  void flush() override
  {
  }

  void shutdownInput() override
  {
  }

  void shutdownOutput() override
  {
  }

  void *getEventTarget() const override
  {
    return const_cast<CapturingStream *>(this);
  }

  bool isReady() const override
  {
    return false;
  }

  uint32_t getSize() const override
  {
    return 0;
  }

private:
  QByteArray m_buffer;
  QByteArray m_input;
};

std::unique_ptr<ClientProxy> makeProxy(int minor, deskflow::IStream *stream, IEventQueue *events)
{
  // the 1.4 and later constructors assert the server pointer is non-null but only store it
  auto *server = reinterpret_cast<Server *>(0x1);

  std::unique_ptr<ClientProxy> proxy;
  switch (minor) {
  case 0:
    proxy = std::make_unique<ClientProxy1_0>("client", stream, events);
    break;
  case 1:
    proxy = std::make_unique<ClientProxy1_1>("client", stream, events);
    break;
  case 6:
    proxy = std::make_unique<ClientProxy1_6>("client", stream, server, events);
    break;
  case 7:
    proxy = std::make_unique<ClientProxy1_7>("client", stream, server, events);
    break;
  case 8:
    proxy = std::make_unique<ClientProxy1_8>("client", stream, server, events);
    break;
  default:
    break;
  }
  return proxy;
}

struct ProxyUnderTest
{
  MockEventQueue events;
  CapturingStream *stream = new CapturingStream;
  std::unique_ptr<ClientProxy> proxy;

  explicit ProxyUnderTest(int minor) : proxy(makeProxy(minor, stream, &events))
  {
    // drop the query-info and layout-sync messages the constructors send
    stream->take();
  }
};

//! A message's values: 4 byte values after a count, or 2 byte values without one
QByteArray encode(const std::vector<int> &values, bool hasCount)
{
  QByteArray bytes;
  const auto append = [&bytes](uint32_t value, int size) {
    for (int shift = (size - 1) * 8; shift >= 0; shift -= 8) {
      bytes.append(static_cast<char>(value >> shift));
    }
  };
  if (hasCount) {
    append(static_cast<uint32_t>(values.size()), 4);
  }
  for (const auto value : values) {
    append(static_cast<uint32_t>(value), hasCount ? 4 : 2);
  }
  return bytes;
}

//! Tracks timers, and lets the test deliver incoming data like the real queue
class TimerTrackingEvents : public MockEventQueue
{
public:
  EventQueueTimer *newOneShotTimer(double, void *) override
  {
    return addTimer();
  }

  EventQueueTimer *newTimer(double, void *) override
  {
    return addTimer();
  }

  void deleteTimer(EventQueueTimer *timer) override
  {
    m_timers.erase(timer);
  }

  void addHandler(EventTypes type, void *, const EventHandler &handler) override
  {
    if (type == EventTypes::StreamInputReady) {
      m_inputReady = handler;
    }
  }

  //! Tell the proxy that data arrived
  void inputReady() const
  {
    m_inputReady(Event());
  }

  size_t timerCount() const
  {
    return m_timers.size();
  }

private:
  EventQueueTimer *addTimer()
  {
    // never dereferenced, only compared
    auto *timer = reinterpret_cast<EventQueueTimer *>(++m_nextTimer);
    m_timers.insert(timer);
    return timer;
  }

  std::set<EventQueueTimer *> m_timers;
  uintptr_t m_nextTimer = 0;
  EventHandler m_inputReady;
};

//! Gives access to the message parser that runs during the handshake
template <typename Proxy> class HandshakingProxy : public Proxy
{
public:
  using Proxy::Proxy;

  bool receive(CapturingStream *stream, const char *code, const std::vector<int> &values, bool hasCount)
  {
    stream->feed(encode(values, hasCount));
    return this->parseHandshakeMessage(reinterpret_cast<const uint8_t *>(code));
  }

  //! Receive a shape with the cursor in its top left corner
  bool receiveShape(CapturingStream *stream, int x, int y, int w, int h)
  {
    return receive(stream, "DINF", {x, y, w, h, 0, x, y}, false);
  }
};

template <typename Proxy> struct MonitorsUnderTest
{
  MockEventQueue events;
  CapturingStream *stream = new CapturingStream;
  HandshakingProxy<Proxy> proxy{"client", stream, reinterpret_cast<Server *>(0x1), &events};
};

const KeyID kKey = 0x61;
const KeyModifierMask kMask = 0;
const KeyButton kButton = 0x1e;
const int32_t kCount = 3;
const std::string kLang = "en";

} // namespace

void ClientProxyTests::initTestCase()
{
  // the 1.8 constructor reads the keyboard layouts through AppUtil::instance()
  static TestAppUtil appUtil;
}

// These formats are frozen because shipped third-party clients parse them byte
// for byte: Synergy 1.4 through 1.14.1 negotiate 1.4 through 1.7, Barrier and
// Input Leap negotiate 1.6, and Synergy 1.14.2 onwards and Deskflow negotiate 1.8.
void ClientProxyTests::keyDown_data()
{
  QTest::addColumn<int>("minor");
  QTest::addColumn<QByteArray>("expected");

  QTest::newRow("1.0") << 0 << "DKDN" + QByteArray::fromHex("0061 0000");
  QTest::newRow("1.1") << 1 << "DKDN" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.6") << 6 << "DKDN" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.7") << 7 << "DKDN" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.8") << 8 << "DKDL" + QByteArray::fromHex("0061 0000 001e 00000002") + "en";
}

void ClientProxyTests::keyDown()
{
  QFETCH(int, minor);
  QFETCH(QByteArray, expected);

  ProxyUnderTest test(minor);
  test.proxy->keyDown(kKey, kMask, kButton, kLang);
  QCOMPARE(test.stream->take(), expected);
}

void ClientProxyTests::keyRepeat_data()
{
  QTest::addColumn<int>("minor");
  QTest::addColumn<QByteArray>("expected");

  QTest::newRow("1.0") << 0 << "DKRP" + QByteArray::fromHex("0061 0000 0003");
  QTest::newRow("1.1") << 1 << "DKRP" + QByteArray::fromHex("0061 0000 0003 001e");
  QTest::newRow("1.6") << 6 << "DKRP" + QByteArray::fromHex("0061 0000 0003 001e");
  QTest::newRow("1.7") << 7 << "DKRP" + QByteArray::fromHex("0061 0000 0003 001e");
  QTest::newRow("1.8") << 8 << "DKRP" + QByteArray::fromHex("0061 0000 0003 001e 00000002") + "en";
}

void ClientProxyTests::keyRepeat()
{
  QFETCH(int, minor);
  QFETCH(QByteArray, expected);

  ProxyUnderTest test(minor);
  test.proxy->keyRepeat(kKey, kMask, kCount, kButton, kLang);
  QCOMPARE(test.stream->take(), expected);
}

void ClientProxyTests::keyUp_data()
{
  QTest::addColumn<int>("minor");
  QTest::addColumn<QByteArray>("expected");

  QTest::newRow("1.0") << 0 << "DKUP" + QByteArray::fromHex("0061 0000");
  QTest::newRow("1.1") << 1 << "DKUP" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.6") << 6 << "DKUP" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.7") << 7 << "DKUP" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.8") << 8 << "DKUP" + QByteArray::fromHex("0061 0000 001e");
}

void ClientProxyTests::keyUp()
{
  QFETCH(int, minor);
  QFETCH(QByteArray, expected);

  ProxyUnderTest test(minor);
  test.proxy->keyUp(kKey, kMask, kButton);
  QCOMPARE(test.stream->take(), expected);
}

void ClientProxyTests::monitors_olderClient_usesShape()
{
  MonitorsUnderTest<ClientProxy1_8> test;
  QVERIFY(test.proxy.receiveShape(test.stream, -100, 20, 1920, 1080));
  QCOMPARE(test.proxy.getMonitors(), (deskflow::MonitorList{{-100, 20, 1920, 1080}}));
}

void ClientProxyTests::monitors_received()
{
  MonitorsUnderTest<ClientProxy1_9> test;
  QVERIFY(test.proxy.receive(test.stream, "DMON", {-1920, 0, 1920, 1080, 0, -120, 1920, 1200}, true));
  QVERIFY(test.proxy.receiveShape(test.stream, -1920, -120, 3840, 1200));

  const deskflow::MonitorList expected = {{-1920, 0, 1920, 1080}, {0, -120, 1920, 1200}};
  QCOMPARE(test.proxy.getMonitors(), expected);
}

void ClientProxyTests::monitors_malformed_usesShape_data()
{
  QTest::addColumn<QList<int>>("values");
  QTest::newRow("none") << QList<int>{};
  QTest::newRow("incomplete") << QList<int>{0, 0, 1920, 1080, 1920};
  QTest::newRow("no width") << QList<int>{0, 0, 0, 1080};
  QTest::newRow("negative height") << QList<int>{0, 0, 1920, -1080};
  QTest::newRow("far away") << QList<int>{2000000000, 0, 1920, 1080};
  QTest::newRow("too many") << QList<int>(4 * 65, 1);
}

void ClientProxyTests::monitors_malformed_usesShape()
{
  QFETCH(QList<int>, values);

  MonitorsUnderTest<ClientProxy1_9> test;
  QVERIFY(test.proxy.receive(test.stream, "DMON", {values.begin(), values.end()}, true));
  QVERIFY(test.proxy.receiveShape(test.stream, 0, 0, 800, 600));
  QCOMPARE(test.proxy.getMonitors(), (deskflow::MonitorList{{0, 0, 800, 600}}));
}

void ClientProxyTests::handshake_splitAcrossReads_keepsOneAlarm()
{
  TimerTrackingEvents events;
  auto *stream = new CapturingStream;
  ClientProxy1_9 proxy("client", stream, reinterpret_cast<Server *>(0x1), &events);

  // the monitors and the info arrive separately; the first read already starts the alarm
  stream->feed("DMON" + encode({0, 0, 1920, 1080}, true));
  events.inputReady();
  stream->feed("DINF" + encode({0, 0, 1920, 1080, 0, 0, 0}, false));
  events.inputReady();

  // one timer sends keep alives, one declares the client dead; any other would fire
  // although the client answers
  QCOMPARE(events.timerCount(), 2);
}

QTEST_MAIN(ClientProxyTests)
