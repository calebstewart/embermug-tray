#include "mugstate.h"
#include <QtTest>

using Ember::BatteryState;
using Ember::LiquidState;

class TestTransitions : public QObject {
  Q_OBJECT

private slots:
  void testLiquidAtTarget();
  void testLiquidHeatingStarted();
  void testLiquidHeatingStopped();
  void testLiquidNoNotice();
  void testBatteryStateCharging();
  void testBatteryStateRemoved();
  void testBatteryLevelFull();
  void testBatteryLevelThresholds();
  void testBatteryLevelQuiet();
  void testConnectNotices();
  void testTopics();
  void testPresets();
  void testFormatTemp();
};

void TestTransitions::testLiquidAtTarget() {
  auto n = Notices::liquidTransition(LiquidState::Heating, LiquidState::AtTarget);
  QVERIFY(n.has_value());
  QCOMPARE(n->title, QStringLiteral("Target Temperature Reached"));
  QCOMPARE(n->urgency, NoticeUrgency::Information);
  QVERIFY(!Notices::liquidTransition(LiquidState::AtTarget, LiquidState::AtTarget));
}

void TestTransitions::testLiquidHeatingStarted() {
  auto n = Notices::liquidTransition(LiquidState::Cold, LiquidState::Heating);
  QVERIFY(n.has_value());
  QCOMPARE(n->title, QStringLiteral("Heating Started"));
}

void TestTransitions::testLiquidHeatingStopped() {
  auto cooling = Notices::liquidTransition(LiquidState::Heating, LiquidState::Cooling);
  QVERIFY(cooling.has_value());
  QCOMPARE(cooling->title, QStringLiteral("Heating Stopped"));
  QCOMPARE(cooling->body, QStringLiteral("Your drink is cooling down."));

  auto empty = Notices::liquidTransition(LiquidState::Heating, LiquidState::Empty);
  QVERIFY(empty.has_value());
  QCOMPARE(empty->body, QStringLiteral("Heating has stopped."));
}

void TestTransitions::testLiquidNoNotice() {
  // The first reading after connecting is not a transition
  QVERIFY(!Notices::liquidTransition(LiquidState::Unknown, LiquidState::Heating));
  QVERIFY(!Notices::liquidTransition(LiquidState::Unknown, LiquidState::AtTarget));
  QVERIFY(!Notices::liquidTransition(LiquidState::Cold, LiquidState::Cooling));
  QVERIFY(!Notices::liquidTransition(LiquidState::Empty, LiquidState::Filling));
}

void TestTransitions::testBatteryStateCharging() {
  auto n = Notices::batteryStateTransition(BatteryState::Discharging, BatteryState::Charging);
  QVERIFY(n.has_value());
  QCOMPARE(n->title, QStringLiteral("Charging"));
  QVERIFY(!Notices::batteryStateTransition(BatteryState::Charging, BatteryState::Charging));
  // The first reading after connecting is not a transition
  QVERIFY(!Notices::batteryStateTransition(BatteryState::Unknown, BatteryState::Charging));
}

void TestTransitions::testBatteryStateRemoved() {
  auto n = Notices::batteryStateTransition(BatteryState::Charging, BatteryState::Discharging);
  QVERIFY(n.has_value());
  QCOMPARE(n->title, QStringLiteral("Not Charging"));
  QVERIFY(!Notices::batteryStateTransition(BatteryState::Charging, BatteryState::Full));
}

void TestTransitions::testBatteryLevelFull() {
  const BatteryThresholds t;
  auto n = Notices::batteryLevelTransition(99, 100, BatteryState::Charging, t);
  QVERIFY(n.has_value());
  QCOMPARE(n->title, QStringLiteral("Fully Charged"));
  QVERIFY(!Notices::batteryLevelTransition(99, 100, BatteryState::Discharging, t));
}

void TestTransitions::testBatteryLevelThresholds() {
  const BatteryThresholds t{15, 4};

  auto low = Notices::batteryLevelTransition(16, 15, BatteryState::Discharging, t);
  QVERIFY(low.has_value());
  QCOMPARE(low->title, QStringLiteral("Battery Low"));
  QCOMPARE(low->body, QStringLiteral("Battery is at 15%."));
  QCOMPARE(low->urgency, NoticeUrgency::Warning);

  auto critical = Notices::batteryLevelTransition(5, 4, BatteryState::Discharging, t);
  QVERIFY(critical.has_value());
  QCOMPARE(critical->title, QStringLiteral("Battery Critical"));
  QCOMPARE(critical->urgency, NoticeUrgency::Critical);

  // Jumping past both thresholds reports the critical one.
  auto both = Notices::batteryLevelTransition(30, 3, BatteryState::Discharging, t);
  QVERIFY(both.has_value());
  QCOMPARE(both->title, QStringLiteral("Battery Critical"));
}

void TestTransitions::testBatteryLevelQuiet() {
  const BatteryThresholds t;
  // Unknown previous level (just connected)
  QVERIFY(!Notices::batteryLevelTransition(-1, 3, BatteryState::Discharging, t));
  // Already below the threshold
  QVERIFY(!Notices::batteryLevelTransition(19, 18, BatteryState::Discharging, t));
  // Charging: no low-battery warnings
  QVERIFY(!Notices::batteryLevelTransition(21, 20, BatteryState::Charging, t));
}

void TestTransitions::testConnectNotices() {
  const Notice c = Notices::connected(QStringLiteral("Ember Mug 2"));
  QCOMPARE(c.title, QStringLiteral("Mug Connected"));
  QCOMPARE(c.body, QStringLiteral("Connected to Ember Mug 2."));
  QCOMPARE(Notices::disconnected().urgency, NoticeUrgency::Warning);
}

void TestTransitions::testTopics() {
  const BatteryThresholds t;
  QCOMPARE(Notices::connected(QString()).topic, NoticeTopic::Connection);
  QCOMPARE(Notices::disconnected().topic, NoticeTopic::Connection);
  for (const auto state : {LiquidState::AtTarget, LiquidState::Cooling}) {
    QCOMPARE(Notices::liquidTransition(LiquidState::Heating, state)->topic, NoticeTopic::Heating);
  }
  QCOMPARE(Notices::liquidTransition(LiquidState::Cold, LiquidState::Heating)->topic, NoticeTopic::Heating);
  QCOMPARE(Notices::batteryStateTransition(BatteryState::Discharging, BatteryState::Charging)->topic, NoticeTopic::Charging);
  QCOMPARE(Notices::batteryStateTransition(BatteryState::Charging, BatteryState::Discharging)->topic, NoticeTopic::Charging);
  QCOMPARE(Notices::batteryLevelTransition(99, 100, BatteryState::Charging, t)->topic, NoticeTopic::Charging);
  QCOMPARE(Notices::batteryLevelTransition(21, 20, BatteryState::Discharging, t)->topic, NoticeTopic::BatteryLevel);
  QCOMPARE(Notices::batteryLevelTransition(6, 5, BatteryState::Discharging, t)->topic, NoticeTopic::BatteryLevel);
}

void TestTransitions::testPresets() {
  const auto &presets = tempPresets();
  QCOMPARE(presets.size(), size_t(4));
  QVERIFY(presetMatches(presets.at(1), 57.3f));
  QVERIFY(!presetMatches(presets.at(1), 57.6f));
}

void TestTransitions::testFormatTemp() {
  QCOMPARE(formatTemp(57.0f, Ember::TempUnit::Celsius), QStringLiteral("57.0\u00B0C"));
  QCOMPARE(formatTemp(57.0f, Ember::TempUnit::Fahrenheit), QStringLiteral("134.6\u00B0F"));
}

QTEST_MAIN(TestTransitions)
#include "test_transitions.moc"
