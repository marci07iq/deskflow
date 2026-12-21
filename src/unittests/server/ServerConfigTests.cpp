/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ServerConfigTests.h"

#include "common/Settings.h"
#include "server/Config.h"

#include <QTemporaryDir>

#include <optional>
#include <sstream>

class OnlySystemFilter : public InputFilter::Condition
{
public:
  Condition *clone() const override
  {
    return new OnlySystemFilter();
  }
  std::string format() const override
  {
    return "";
  }

  InputFilter::FilterStatus match(const Event &ev) override
  {
    return ev.getType() == EventTypes::System ? InputFilter::FilterStatus::Activate
                                              : InputFilter::FilterStatus::NoMatch;
  }
};

using namespace deskflow::server;

namespace {

std::optional<Config> parse(const std::string &text)
{
  std::istringstream stream(text);
  Config config(nullptr);
  try {
    stream >> config;
  } catch (const ServerConfigReadException &) {
    return std::nullopt;
  }
  return config;
}

} // namespace

void ServerConfigTests::initTestCase()
{
  // the names of the computers are read from the settings, not from the server config
  m_arch.init();
  static QTemporaryDir dir;
  QVERIFY(dir.isValid());
  Settings::setSettingsFile(dir.filePath("Deskflow.conf"));
  Settings::setStateFile(dir.filePath("Deskflow.state"));
  for (const auto *name : {"server", "laptop", "unplaced"}) {
    Settings::setValue(Settings::Computer::Name.arg(name), name);
  }
}

void ServerConfigTests::equalityCheck()
{
  Config a(nullptr);
  Config b(nullptr);
  QVERIFY(a.addComputer("computerA"));
  QVERIFY(a != b);

  QVERIFY(b.addComputer("computerB"));
  QVERIFY(a != b);

  QVERIFY(a.addComputer("computerB"));
  QVERIFY(a.addComputer("computerC"));
  QVERIFY(a.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  QVERIFY(a.connect("computerB", Direction::Left, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  QVERIFY(b.addComputer("computerA"));
  QVERIFY(b.addComputer("computerC"));
  QVERIFY(b.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  QVERIFY(b.connect("computerB", Direction::Left, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  QVERIFY(a.addOption("computerA", kOptionClipboardSharing, 1));
  QVERIFY(b.addOption("computerA", kOptionClipboardSharing, 1));
  QVERIFY(a.addOption(std::string(), kOptionClipboardSharing, 1));
  QVERIFY(b.addOption(std::string(), kOptionClipboardSharing, 1));

  a.getInputFilter()->addFilterRule(InputFilter::Rule{new OnlySystemFilter()});
  b.getInputFilter()->addFilterRule(InputFilter::Rule{new OnlySystemFilter()});
  QVERIFY(a.addAlias("computerA", "aliasA"));
  QVERIFY(b.addAlias("computerA", "aliasA"));
  /* TODO Fix linking to the proper libs
  NetworkAddress addr1("localhost", 8080);
  addr1.resolve();
  NetworkAddress addr2("localhost", 8080);
  addr2.resolve();
  a.setDeskflowAddress(addr1);
  b.setDeskflowAddress(addr2);
  */
  QVERIFY(a == b);
}

void ServerConfigTests::equalityCheck_diff_options()
{
  Config a(nullptr);
  Config b(nullptr);

  QVERIFY(a.addComputer("computerA"));
  QVERIFY(b.addComputer("computerA"));
  QVERIFY(a.addOption("computerA", kOptionClipboardSharing, 0));
  QVERIFY(b.addOption("computerA", kOptionClipboardSharing, 1));
  QVERIFY(a != b);
}

void ServerConfigTests::equalityCheck_diff_alias()
{
  Config a(nullptr);
  Config b(nullptr);

  QVERIFY(a.addComputer("computerA"));
  QVERIFY(b.addComputer("computerA"));
  QVERIFY(b.addAlias("computerA", "aliasA"));
  QVERIFY(a != b);

  QVERIFY(a.addAlias("computerA", "aliasA"));
  QVERIFY(b.addAlias("computerA", "aliasB"));
  QVERIFY(a != b);
}

void ServerConfigTests::equalityCheck_diff_filters()
{
  Config a(nullptr);
  Config b(nullptr);
  QVERIFY(a.addComputer("computerA"));
  QVERIFY(b.addComputer("computerA"));

  a.getInputFilter()->addFilterRule(InputFilter::Rule{new OnlySystemFilter()});
  QVERIFY(a != b);
}

// TODO FIX
/*
void ServerConfigTests::equalityCheck_diff_address()
{
  Config a(nullptr);
  Config b(nullptr);
  QVERIFY(a.addComputer("computerA"));
  QVERIFY(b.addComputer("computerA"));
  a.setDeskflowAddress(NetworkAddress(8000));
  b.setDeskflowAddress(NetworkAddress(9000));
  QVERIFY(a != b);
}
*/

void ServerConfigTests::equalityCheck_diff_neighbours1()
{
  Config a(nullptr);
  Config b(nullptr);
  QVERIFY(a.addComputer("computerA"));
  QVERIFY(a.addComputer("computerB"));
  QVERIFY(a.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  QVERIFY(b.addComputer("computerA"));
  QVERIFY(b.addComputer("computerB"));
  QVERIFY(a != b);
  QVERIFY(b != a);
}

void ServerConfigTests::equalityCheck_diff_neighbours2()
{
  Config a(nullptr);
  Config b(nullptr);
  QVERIFY(a.addComputer("computerA"));
  QVERIFY(a.addComputer("computerB"));
  QVERIFY(a.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  QVERIFY(b.addComputer("computerA"));
  QVERIFY(b.addComputer("computerB"));
  QVERIFY(b.connect("computerA", Direction::Bottom, 0.0f, 0.25f, "computerB", 0.25f, 1.0f));
  QVERIFY(a != b);
}

void ServerConfigTests::equalityCheck_diff_neighbours3()
{
  Config a(nullptr);
  Config b(nullptr);
  QVERIFY(a.addComputer("computerA"));
  QVERIFY(a.addComputer("computerB"));
  QVERIFY(a.addComputer("computerC"));
  QVERIFY(a.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  QVERIFY(b.addComputer("computerA"));
  QVERIFY(b.addComputer("computerB"));
  QVERIFY(b.addComputer("computerC"));
  QVERIFY(b.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerC", 0.5f, 1.0f));
  QVERIFY(a != b);
}

void ServerConfigTests::equalityCheck_diff_position()
{
  Config a(nullptr);
  Config b(nullptr);
  QVERIFY(a.addComputer("computerA"));
  QVERIFY(b.addComputer("computerA"));
  QVERIFY(a.setPosition("computerA", {1, 2}));
  QVERIFY(a != b);
  QVERIFY(b.setPosition("computerA", {1, 3}));
  QVERIFY(a != b);
  QVERIFY(b.setPosition("computerA", {1, 2}));
  QVERIFY(a == b);
}

void ServerConfigTests::layout_roundTrip()
{
  const auto config = parse(
      "section: layout\n\tserver = 0,0\n\tlaptop = -1920, 120\nend\n"
      "section: options\nend\n"
  );
  QVERIFY(config.has_value());
  QVERIFY(config->hasPositions());
  QCOMPARE(config->getPosition("server"), (MonitorLayout::Point{0, 0}));
  QCOMPARE(config->getPosition("laptop"), (MonitorLayout::Point{-1920, 120}));
  QVERIFY(!config->getPosition("unplaced").has_value());

  std::ostringstream text;
  text << *config;
  const auto copy = parse(text.str());
  QVERIFY(copy.has_value());

  std::ostringstream copyText;
  copyText << *copy;
  QCOMPARE(copyText.str(), text.str());
}

void ServerConfigTests::layout_alias_resolves()
{
  Config config(nullptr);
  QVERIFY(config.addComputer("server"));
  QVERIFY(config.addAlias("server", "desk"));
  QVERIFY(config.setPosition("desk", {5, 6}));
  QCOMPARE(config.getPosition("server"), (MonitorLayout::Point{5, 6}));
  QCOMPARE(config.getPosition("desk"), (MonitorLayout::Point{5, 6}));
  QVERIFY(!config.setPosition("other", {5, 6}));
}

void ServerConfigTests::layout_invalid_data()
{
  QTest::addColumn<QString>("line");
  QTest::newRow("unknown computer") << "other = 0,0";
  QTest::newRow("no value") << "server";
  QTest::newRow("one number") << "server = 5";
  QTest::newRow("three numbers") << "server = 5,6,7";
  QTest::newRow("not a number") << "server = 5,abc";
  QTest::newRow("too big") << "server = 99999999999,0";
}

void ServerConfigTests::layout_invalid()
{
  QFETCH(QString, line);
  const auto text = QStringLiteral("section: layout\n\t%1\nend\n").arg(line).toStdString();
  QVERIFY(!parse(text).has_value());
  QVERIFY(parse("section: layout\n\tserver = 5,6\nend\n").has_value());
}

void ServerConfigTests::links_roundTrip_hasNoLayout()
{
  const auto config = parse("section: links\n\tserver:\n\t\tright = laptop\nend\nsection: options\nend\n");
  QVERIFY(config.has_value());
  QVERIFY(!config->hasPositions());
  QVERIFY(config->hasNeighbor("server", Direction::Right));

  std::ostringstream text;
  text << *config;
  QVERIFY(text.str().find("section: layout") == std::string::npos);
  const auto copy = parse(text.str());
  QVERIFY(copy.has_value());

  std::ostringstream copyText;
  copyText << *copy;
  QCOMPARE(copyText.str(), text.str());
}

QTEST_MAIN(ServerConfigTests)
