#include "notifier.h"
#include "portalnotice.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDebug>
#include <QGuiApplication>
#include <QVariantMap>

namespace {

const QString PORTAL_NAME = QStringLiteral("org.freedesktop.portal.Desktop");
const QString PORTAL_PATH = QStringLiteral("/org/freedesktop/portal/desktop");
const QString PORTAL_IFACE =
    QStringLiteral("org.freedesktop.portal.Notification");

constexpr int EXPIRE_TIMEOUT_MS = 10000; // QSystemTrayIcon::showMessage's default

} // namespace

Notifier::Notifier(QObject *parent) : QObject(parent) {}

void Notifier::show(const Notice &notice) {
  // Ask for the version each time: the portal can be replaced while we run,
  // and notices are rare.
  QDBusMessage msg = QDBusMessage::createMethodCall(
      PORTAL_NAME, PORTAL_PATH,
      QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
  msg << PORTAL_IFACE << QStringLiteral("version");

  auto *watcher = new QDBusPendingCallWatcher(
      QDBusConnection::sessionBus().asyncCall(msg), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this,
          [this, watcher, notice]() {
            watcher->deleteLater();
            const QDBusPendingReply<QDBusVariant> reply = *watcher;
            // On an error, still try: only AddNotification's own reply
            // decides whether the portal is missing.
            const uint version =
                reply.isError() ? 1 : reply.value().variant().toUInt();
            sendToPortal(notice, version);
          });
}

void Notifier::sendToPortal(const Notice &notice, uint version) {
  QDBusMessage msg = QDBusMessage::createMethodCall(
      PORTAL_NAME, PORTAL_PATH, PORTAL_IFACE,
      QStringLiteral("AddNotification"));
  msg << PortalNotice::id(notice.topic)
      << PortalNotice::payload(notice, version);

  auto *watcher = new QDBusPendingCallWatcher(
      QDBusConnection::sessionBus().asyncCall(msg), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this,
          [this, watcher, notice]() {
            watcher->deleteLater();
            const QDBusPendingReply<> reply = *watcher;
            if (!reply.isError()) {
              return;
            }
            const QDBusError error = reply.error();
            if (PortalNotice::isMissing(error.name())) {
              qInfo() << "No notification portal, using"
                      << "org.freedesktop.Notifications:" << error.name();
              sendToServer(notice);
              return;
            }
            qWarning() << "Notification" << notice.title
                       << "failed in the portal:" << error.name()
                       << error.message();
          });
}

void Notifier::sendToServer(const Notice &notice) {
  QDBusMessage msg = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.Notifications"),
      QStringLiteral("/org/freedesktop/Notifications"),
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));

  // Urgency: 1 normal, 2 critical (the spec's byte hint).
  const quint8 urgency = notice.urgency == NoticeUrgency::Critical ? 2 : 1;
  const QVariantMap hints{{QStringLiteral("urgency"), QVariant::fromValue(urgency)}};

  msg << QGuiApplication::applicationDisplayName() << quint32(0)
      << PortalNotice::iconName(notice.urgency) << notice.title << notice.body
      << QStringList() << hints << qint32(EXPIRE_TIMEOUT_MS);

  auto *watcher = new QDBusPendingCallWatcher(
      QDBusConnection::sessionBus().asyncCall(msg), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this,
          [watcher, title = notice.title]() {
            watcher->deleteLater();
            const QDBusPendingReply<quint32> reply = *watcher;
            if (reply.isError()) {
              qWarning() << "Notification" << title
                         << "failed:" << reply.error().name()
                         << reply.error().message();
            }
          });
}
