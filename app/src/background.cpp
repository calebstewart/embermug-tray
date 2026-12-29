#include "background.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>
#include <QFile>
#include <QVariantMap>

namespace Background {

bool isSandboxed() {
  // What the portals themselves go by.
  return QFile::exists(QStringLiteral("/.flatpak-info"));
}

void request(QObject *parent) {
  QDBusMessage msg = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.portal.Desktop"),
      QStringLiteral("/org/freedesktop/portal/desktop"),
      QStringLiteral("org.freedesktop.portal.Background"),
      QStringLiteral("RequestBackground"));
  // No parent window. The user's answer, if the portal asks at all, isn't
  // needed: the portal stops the app itself if it is refused.
  msg << QString()
      << QVariantMap{
             {QStringLiteral("reason"),
              QStringLiteral("Keep the mug connected and notify you about it.")},
             {QStringLiteral("autostart"), false},
         };

  auto *watcher = new QDBusPendingCallWatcher(
      QDBusConnection::sessionBus().asyncCall(msg), parent);
  QObject::connect(watcher, &QDBusPendingCallWatcher::finished, parent,
                   [watcher]() {
                     watcher->deleteLater();
                     const QDBusPendingReply<QDBusObjectPath> reply = *watcher;
                     if (reply.isError()) {
                       qWarning() << "Background request failed:"
                                  << reply.error().name()
                                  << reply.error().message();
                     }
                   });
}

} // namespace Background
