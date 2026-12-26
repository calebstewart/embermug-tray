#include "notifier.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QGuiApplication>
#include <QVariantMap>

namespace {

constexpr int EXPIRE_TIMEOUT_MS = 10000; // QSystemTrayIcon::showMessage's default

QString iconFor(NoticeUrgency urgency) {
  switch (urgency) {
  case NoticeUrgency::Warning:
    return QStringLiteral("dialog-warning");
  case NoticeUrgency::Critical:
    return QStringLiteral("dialog-error");
  case NoticeUrgency::Information:
    break;
  }
  return QStringLiteral("dialog-information");
}

} // namespace

Notifier::Notifier(QObject *parent) : QObject(parent) {}

// NOLINTNEXTLINE(readability-convert-member-functions-to-static) - a slot
void Notifier::show(const Notice &notice) {
  QDBusMessage msg = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.Notifications"),
      QStringLiteral("/org/freedesktop/Notifications"),
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));

  // Urgency: 1 normal, 2 critical (the spec's byte hint).
  const quint8 urgency = notice.urgency == NoticeUrgency::Critical ? 2 : 1;
  const QVariantMap hints{{QStringLiteral("urgency"), QVariant::fromValue(urgency)}};

  msg << QGuiApplication::applicationDisplayName() << quint32(0)
      << iconFor(notice.urgency) << notice.title << notice.body << QStringList()
      << hints << qint32(EXPIRE_TIMEOUT_MS);

  // Fire and forget: nothing to do with the returned id.
  QDBusConnection::sessionBus().send(msg);
}
