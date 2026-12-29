#include "portalnotice.h"
#include <QDBusMetaType>
#include <QSet>
#include <QtTest>

class TestPortalNotice : public QObject {
  Q_OBJECT

private slots:
  void testPayload();
  void testPriorities();
  void testIcon();
  void testVersion1();
  void testIds();
  void testMissing_data();
  void testMissing();

private:
  static Notice notice(NoticeUrgency urgency);
};

Notice TestPortalNotice::notice(NoticeUrgency urgency) {
  return {QStringLiteral("Title"), QStringLiteral("Body."),
          NoticeTopic::Heating, urgency};
}

void TestPortalNotice::testPayload() {
  const QVariantMap n =
      PortalNotice::payload(notice(NoticeUrgency::Information), 2);
  QCOMPARE(n.value(QStringLiteral("title")).toString(), QStringLiteral("Title"));
  QCOMPARE(n.value(QStringLiteral("body")).toString(), QStringLiteral("Body."));
  // Replacing an open notice must show the new one, not edit in place
  QCOMPARE(n.value(QStringLiteral("display-hint")).toStringList(),
           QStringList{QStringLiteral("show-as-new")});
}

void TestPortalNotice::testPriorities() {
  const auto priority = [](NoticeUrgency urgency) {
    return PortalNotice::payload(notice(urgency), 2)
        .value(QStringLiteral("priority"))
        .toString();
  };
  QCOMPARE(priority(NoticeUrgency::Information), QStringLiteral("normal"));
  QCOMPARE(priority(NoticeUrgency::Warning), QStringLiteral("normal"));
  QCOMPARE(priority(NoticeUrgency::Critical), QStringLiteral("urgent"));
}

void TestPortalNotice::testIcon() {
  const auto icon = [](NoticeUrgency urgency) {
    return PortalNotice::payload(notice(urgency), 2)
        .value(QStringLiteral("icon"))
        .value<PortalNotice::Icon>();
  };
  const PortalNotice::Icon info = icon(NoticeUrgency::Information);
  QCOMPARE(info.type, QStringLiteral("themed"));
  QCOMPARE(info.value.variant().toStringList(),
           QStringList{QStringLiteral("dialog-information")});
  QCOMPARE(icon(NoticeUrgency::Warning).value.variant().toStringList(),
           QStringList{QStringLiteral("dialog-warning")});
  QCOMPARE(icon(NoticeUrgency::Critical).value.variant().toStringList(),
           QStringList{QStringLiteral("dialog-error")});

  // The portal checks the D-Bus signature
  QCOMPARE(QByteArray(QDBusMetaType::typeToSignature(
               QMetaType::fromType<PortalNotice::Icon>())),
           QByteArray("(sv)"));
}

void TestPortalNotice::testVersion1() {
  // Version 1 portals reject keys they don't know
  const QVariantMap n = PortalNotice::payload(notice(NoticeUrgency::Warning), 1);
  const QStringList known{QStringLiteral("body"), QStringLiteral("icon"),
                          QStringLiteral("priority"), QStringLiteral("title")};
  QCOMPARE(n.keys(), known);
}

void TestPortalNotice::testIds() {
  const QSet<QString> ids{PortalNotice::id(NoticeTopic::Connection),
                          PortalNotice::id(NoticeTopic::Heating),
                          PortalNotice::id(NoticeTopic::Charging),
                          PortalNotice::id(NoticeTopic::BatteryLevel)};
  QCOMPARE(ids.size(), 4);
}

void TestPortalNotice::testMissing_data() {
  QTest::addColumn<QString>("error");
  QTest::addColumn<bool>("missing");
  const auto row = [](const char *error, bool missing) {
    QTest::newRow(error) << QString::fromLatin1(error) << missing;
  };
  row("org.freedesktop.DBus.Error.ServiceUnknown", true);
  row("org.freedesktop.DBus.Error.UnknownMethod", true);
  row("org.freedesktop.DBus.Error.UnknownInterface", true);
  // The portal may have shown the notice, or refused it on purpose
  row("org.freedesktop.DBus.Error.NoReply", false);
  row("org.freedesktop.DBus.Error.AccessDenied", false);
  row("org.freedesktop.portal.Error.NotAllowed", false);
  row("org.freedesktop.portal.Error.InvalidArgument", false);
}

void TestPortalNotice::testMissing() {
  QFETCH(QString, error);
  QFETCH(bool, missing);
  QCOMPARE(PortalNotice::isMissing(error), missing);
}

QTEST_MAIN(TestPortalNotice)
#include "test_portalnotice.moc"
