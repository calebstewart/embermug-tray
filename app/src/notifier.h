#ifndef NOTIFIER_H
#define NOTIFIER_H

#include "mugstate.h"
#include <QObject>

/**
 * @brief Sends desktop notifications over org.freedesktop.Notifications.
 *
 * There is one Notifier whichever frontends run, so each notice is sent
 * once. It calls the same D-Bus method QSystemTrayIcon::showMessage() uses
 * on Linux, so it works without a tray icon.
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
   * @param notice What to show.
   */
  void show(const Notice &notice);
};

#endif // NOTIFIER_H
