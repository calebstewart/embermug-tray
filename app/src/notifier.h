#ifndef NOTIFIER_H
#define NOTIFIER_H

#include "mugstate.h"
#include <QObject>

/**
 * @brief Sends desktop notifications over D-Bus.
 *
 * There is one Notifier whichever frontends run, so each notice is sent
 * once. It needs no tray icon.
 *
 * Notices go to the desktop portal (org.freedesktop.portal.Notification),
 * which works out the app id itself: from the sandbox, or from the systemd
 * unit's name. Only when the portal or that interface doesn't exist does a
 * notice go to org.freedesktop.Notifications instead. Any other error is
 * logged and the notice is not sent again, as it may have been shown.
 *
 * Portal notifications have one id per NoticeTopic, so a notice replaces an
 * open one on the same topic. They have no timeout: how long they stay is up
 * to the desktop.
 */
class Notifier : public QObject {
  Q_OBJECT
  Q_DISABLE_COPY_MOVE(Notifier)

public:
  /**
   * @brief Construct a notifier.
   * @param parent The parent object.
   */
  explicit Notifier(QObject *parent = nullptr);
  ~Notifier() override = default;

public slots:
  /**
   * @brief Show a notification.
   *
   * Returns at once; the D-Bus calls are asynchronous.
   * @param notice What to show.
   */
  void show(const Notice &notice);

private:
  void sendToPortal(const Notice &notice, uint version);
  void sendToServer(const Notice &notice);
};

#endif // NOTIFIER_H
