#include "tilestate.h"
#include <QRegularExpression>
#include <QtTest>

class TestTileState : public QObject {
  Q_OBJECT

private slots:
  void testDisconnected();
  void testConnecting();
  void testReady();
  void testFahrenheit();
  void testItemLimitAndIds();
  void testSelectRoundTrip();
  void testChanges();
  void testPendingTarget();
  void testStateLines_data();
  void testStateLines();

private:
  static MugSnapshot readySnapshot();
  static Tile::Items items(const QVariantMap &tile);
};

MugSnapshot TestTileState::readySnapshot() {
  MugSnapshot s;
  s.phase = ConnectionPhase::Ready;
  s.name = QStringLiteral("Ember Mug 2");
  s.currentTempC = 54.8f;
  s.targetTempC = 57.0f;
  s.batteryLevel = 82;
  s.batteryState = Ember::BatteryState::Charging;
  s.liquidState = Ember::LiquidState::Heating;
  s.heating = true;
  return s;
}

Tile::Items TestTileState::items(const QVariantMap &tile) {
  return tile.value(QStringLiteral("items")).value<Tile::Items>();
}

void TestTileState::testDisconnected() {
  MugSnapshot s;
  s.scanning = true;
  const QVariantMap tile = Tile::build(s, {});
  QCOMPARE(tile.value(QStringLiteral("label")).toString(), QStringLiteral("Ember Mug"));
  QCOMPARE(tile.value(QStringLiteral("value")).toString(), QStringLiteral("Not connected"));
  QCOMPARE(tile.value(QStringLiteral("glyph")).toString(), QStringLiteral("cup"));
  QVERIFY(tile.value(QStringLiteral("enabled")).toBool());
  QVERIFY(!tile.contains(QStringLiteral("kind")));
  // No presets while disconnected; a placeholder row instead
  QCOMPARE(items(tile).size(), 1);
}

void TestTileState::testConnecting() {
  MugSnapshot s;
  s.phase = ConnectionPhase::Connecting;
  s.name = QStringLiteral("Ember Mug 2");
  const QVariantMap tile = Tile::build(s, {});
  QCOMPARE(tile.value(QStringLiteral("value")).toString(), QStringLiteral("Connecting\u2026"));
  QCOMPARE(tile.value(QStringLiteral("detail")).toString(), QStringLiteral("Ember Mug 2"));
  QVERIFY(tile.value(QStringLiteral("enabled")).toBool());
}

void TestTileState::testReady() {
  const QList<DeviceEntry> devices{
      {QStringLiteral("AA:BB:CC:DD:EE:FF"), QStringLiteral("Ember Mug 2"), true}};
  const QVariantMap tile = Tile::build(readySnapshot(), devices);
  QCOMPARE(tile.value(QStringLiteral("label")).toString(), QStringLiteral("Ember Mug 2"));
  QCOMPARE(tile.value(QStringLiteral("value")).toString(),
           QStringLiteral("Heating to 57.0\u00B0C"));
  QCOMPARE(tile.value(QStringLiteral("detail")).toString(),
           QStringLiteral("Now 54.8\u00B0C \u00B7 82% \u00B7 charging"));

  const Tile::Items rows = items(tile);
  QCOMPARE(rows.size(), 5);
  QCOMPARE(rows.at(1).value(QStringLiteral("id")).toString(), QStringLiteral("preset-coffee"));
  QVERIFY(rows.at(1).value(QStringLiteral("current")).toBool());
  QVERIFY(!rows.at(0).value(QStringLiteral("current")).toBool());
  QCOMPARE(rows.at(4).value(QStringLiteral("id")).toString(),
           QStringLiteral("device-aabbccddeeff"));
}

void TestTileState::testFahrenheit() {
  MugSnapshot s = readySnapshot();
  s.unit = Ember::TempUnit::Fahrenheit;
  const QVariantMap tile = Tile::build(s, {});
  QCOMPARE(tile.value(QStringLiteral("value")).toString(),
           QStringLiteral("Heating to 134.6\u00B0F"));
  QCOMPARE(items(tile).at(0).value(QStringLiteral("meta")).toString(),
           QStringLiteral("144.5\u00B0F"));
}

void TestTileState::testItemLimitAndIds() {
  QList<DeviceEntry> devices;
  for (int i = 0; i < 20; ++i) {
    devices.append({QStringLiteral("AA:BB:CC:DD:EE:%1").arg(i, 2, 16, QLatin1Char('0')),
                    QStringLiteral("Mug %1").arg(i), false});
  }
  const Tile::Items rows = items(Tile::build(readySnapshot(), devices));
  QCOMPARE(rows.size(), Tile::MAX_ITEMS);

  static const QRegularExpression idRe(QStringLiteral("^[a-z0-9-]+$"));
  for (const auto &row : rows) {
    QVERIFY(idRe.match(row.value(QStringLiteral("id")).toString()).hasMatch());
    QVERIFY(row.value(QStringLiteral("label")).toString().size() <= 48);
    QVERIFY(row.value(QStringLiteral("meta")).toString().size() <= 24);
  }
}

void TestTileState::testSelectRoundTrip() {
  const QList<DeviceEntry> devices{
      {QStringLiteral("AA:BB:CC:DD:EE:FF"), QStringLiteral("Mug"), false}};
  QCOMPARE(Tile::presetForItem(QStringLiteral("preset-tea")).value_or(0.0f), 54.0f);
  QVERIFY(!Tile::presetForItem(QStringLiteral("preset-nope")));
  QCOMPARE(Tile::deviceForItem(QStringLiteral("device-aabbccddeeff"), devices).value_or(QString()),
           QStringLiteral("AA:BB:CC:DD:EE:FF"));
  QVERIFY(!Tile::deviceForItem(QStringLiteral("no-devices"), devices));
}

void TestTileState::testChanges() {
  const QVariantMap before = Tile::build(readySnapshot(), {});
  QVERIFY(Tile::changes(before, before).isEmpty());

  MugSnapshot s = readySnapshot();
  s.currentTempC = 55.0f;
  const QVariantMap changed = Tile::changes(before, Tile::build(s, {}));
  QCOMPARE(changed.keys(), QStringList{QStringLiteral("detail")});

  s.targetTempC = 54.0f; // moves the current preset
  QVERIFY(Tile::changes(before, Tile::build(s, {})).contains(QStringLiteral("items")));
}

void TestTileState::testPendingTarget() {
  MugSnapshot s = readySnapshot(); // target is Coffee (57.0)
  s.pendingTargetC = 54.0f;        // Tea picked, not confirmed yet
  const QVariantMap tile = Tile::build(s, {});
  QCOMPARE(tile.value(QStringLiteral("value")).toString(),
           QStringLiteral("Setting 54.0\u00B0C\u2026"));

  const Tile::Items rows = items(tile);
  QVERIFY(!rows.at(1).value(QStringLiteral("current")).toBool()); // Coffee
  QVERIFY(rows.at(2).value(QStringLiteral("current")).toBool());  // Tea
  QCOMPARE(rows.at(2).value(QStringLiteral("meta")).toString(),
           QStringLiteral("setting\u2026"));
}

void TestTileState::testStateLines_data() {
  QTest::addColumn<Ember::LiquidState>("state");
  QTest::addColumn<QString>("value");
  QTest::addColumn<QString>("detail");

  const QString tail = QStringLiteral(" \u00B7 82% \u00B7 charging");
  QTest::newRow("heating") << Ember::LiquidState::Heating
                           << QStringLiteral("Heating to 57.0\u00B0C")
                           << QStringLiteral("Now 54.8\u00B0C") + tail;
  QTest::newRow("cooling") << Ember::LiquidState::Cooling
                           << QStringLiteral("Cooling to 57.0\u00B0C")
                           << QStringLiteral("Now 54.8\u00B0C") + tail;
  QTest::newRow("stable") << Ember::LiquidState::AtTarget
                          << QStringLiteral("Stable at 57.0\u00B0C")
                          << QStringLiteral("Now 54.8\u00B0C") + tail;
  QTest::newRow("cold") << Ember::LiquidState::Cold << QStringLiteral("Cold")
                        << QStringLiteral("Target 57.0\u00B0C \u00B7 Now 54.8\u00B0C") + tail;
  QTest::newRow("empty") << Ember::LiquidState::Empty << QStringLiteral("Empty")
                         << QStringLiteral("Target 57.0\u00B0C") + tail;
  QTest::newRow("filling") << Ember::LiquidState::Filling << QStringLiteral("Filling")
                           << QStringLiteral("Target 57.0\u00B0C") + tail;
  QTest::newRow("unknown") << Ember::LiquidState::Unknown
                           << QStringLiteral("Target 57.0\u00B0C")
                           << QStringLiteral("Now 54.8\u00B0C") + tail;
}

void TestTileState::testStateLines() {
  QFETCH(Ember::LiquidState, state);
  QFETCH(QString, value);
  QFETCH(QString, detail);

  MugSnapshot s = readySnapshot();
  s.liquidState = state;
  const QVariantMap tile = Tile::build(s, {});
  QCOMPARE(tile.value(QStringLiteral("value")).toString(), value);
  QCOMPARE(tile.value(QStringLiteral("detail")).toString(), detail);
  QVERIFY(value.size() <= 32);
}

QTEST_MAIN(TestTileState)
#include "test_tilestate.moc"
