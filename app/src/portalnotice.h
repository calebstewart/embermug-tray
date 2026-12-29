#ifndef PORTALNOTICE_H
#define PORTALNOTICE_H

/**
 * @file portalnotice.h
 * @brief A Notice as org.freedesktop.portal.Notification takes it.
 *
 * Pure functions, kept apart from Notifier's D-Bus calls so they can be
 * tested without a bus.
 */

#include "mugstate.h"
#include <QDBusArgument>
#include <QDBusVariant>
#include <QMetaType>
#include <QString>
#include <QVariantMap>

namespace PortalNotice {

/** @brief A serialized icon, marshalled as (sv). */
struct Icon {
  QString type;       ///< What @ref value holds, e.g. "themed"
  QDBusVariant value; ///< For "themed", the icon names as a QStringList
};

QDBusArgument &operator<<(QDBusArgument &arg, const Icon &icon);
const QDBusArgument &operator>>(const QDBusArgument &arg, Icon &icon);

/**
 * @brief The icon theme name for an urgency.
 * @param urgency The notice's urgency.
 * @return A freedesktop icon name.
 */
[[nodiscard]] QString iconName(NoticeUrgency urgency);

/**
 * @brief The portal notification id for a topic.
 *
 * The portal replaces an open notification with the same id, so there is one
 * per topic: a notice only ever replaces a stale one.
 * @param topic The notice's topic.
 * @return The id.
 */
[[nodiscard]] QString id(NoticeTopic topic);

/**
 * @brief Build the a{sv} argument of AddNotification.
 * @param notice What to show.
 * @param version The portal's Notification interface version. Version 1
 *        rejects a notification with keys it doesn't know, so later keys are
 *        left out for it.
 * @return The notification; `icon` holds an Icon.
 */
[[nodiscard]] QVariantMap payload(const Notice &notice, uint version);

/**
 * @brief Whether an error means there is no notification portal to call.
 *
 * Only then is it certain that the portal didn't take the notification. After
 * any other error (a timeout, say), sending it elsewhere could show it twice.
 * @param errorName The D-Bus error name of a failed AddNotification.
 * @return True if the portal or its Notification interface doesn't exist.
 */
[[nodiscard]] bool isMissing(const QString &errorName);

} // namespace PortalNotice

Q_DECLARE_METATYPE(PortalNotice::Icon)

#endif // PORTALNOTICE_H
