#include "portalnotice.h"
#include <QDBusMetaType>
#include <QStringList>

namespace PortalNotice {

QDBusArgument &operator<<(QDBusArgument &arg, const Icon &icon) {
  arg.beginStructure();
  arg << icon.type << icon.value;
  arg.endStructure();
  return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, Icon &icon) {
  arg.beginStructure();
  arg >> icon.type >> icon.value;
  arg.endStructure();
  // NOLINTNEXTLINE(bugprone-return-const-ref-from-parameter) - QtDBus's form
  return arg;
}

QString iconName(NoticeUrgency urgency) {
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

QString id(NoticeTopic topic) {
  switch (topic) {
  case NoticeTopic::Heating:
    return QStringLiteral("heating");
  case NoticeTopic::Charging:
    return QStringLiteral("charging");
  case NoticeTopic::BatteryLevel:
    return QStringLiteral("battery-level");
  case NoticeTopic::Connection:
    break;
  }
  return QStringLiteral("connection");
}

QVariantMap payload(const Notice &notice, uint version) {
  // QtDBus can only marshal an Icon once its type is registered.
  qDBusRegisterMetaType<Icon>();

  const Icon icon{QStringLiteral("themed"),
                  QDBusVariant(QStringList{iconName(notice.urgency)})};

  // Warnings are "normal", not "high": some desktops let "high" through
  // their focus mode.
  QVariantMap notification{
      {QStringLiteral("title"), notice.title},
      {QStringLiteral("body"), notice.body},
      {QStringLiteral("icon"), QVariant::fromValue(icon)},
      {QStringLiteral("priority"), notice.urgency == NoticeUrgency::Critical
                                       ? QStringLiteral("urgent")
                                       : QStringLiteral("normal")},
  };

  if (version >= 2) {
    // Without this, replacing an open notification only edits it in place:
    // "Target Temperature Reached" would silently overwrite "Heating Started".
    notification.insert(QStringLiteral("display-hint"),
                        QStringList{QStringLiteral("show-as-new")});
  }
  return notification;
}

bool isMissing(const QString &errorName) {
  static const QStringList missing = {
      // No portal on the bus, and none to activate
      QStringLiteral("org.freedesktop.DBus.Error.ServiceUnknown"),
      QStringLiteral("org.freedesktop.DBus.Error.NameHasNoOwner"),
      QStringLiteral("org.freedesktop.DBus.Error.Spawn.ServiceNotFound"),
      // A portal without a Notification interface: it leaves out those no
      // installed backend implements. GDBus reports that as UnknownMethod.
      QStringLiteral("org.freedesktop.DBus.Error.UnknownObject"),
      QStringLiteral("org.freedesktop.DBus.Error.UnknownInterface"),
      QStringLiteral("org.freedesktop.DBus.Error.UnknownMethod"),
  };
  return missing.contains(errorName);
}

} // namespace PortalNotice
