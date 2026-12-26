#ifndef TRAYFRONTEND_H
#define TRAYFRONTEND_H

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>
#include <array>

// Temperature/liquid state (for mug element)
enum class MugState { Empty, Cold, AtTarget, Hot };

// Battery/charging state (for plate element)
enum class PlateState { Charging, Good, LowBattery, CriticalBattery };

class MugSession;

/**
 * @brief The system tray frontend: icon, tooltip and context menu.
 *
 * Shows MugSession's state and calls into it. Notifications are not its
 * job; Notifier sends them.
 */
class TrayFrontend : public QObject {
  Q_OBJECT
  Q_DISABLE_COPY_MOVE(TrayFrontend)

public:
  /**
   * @brief Construct the tray frontend.
   * @param session The mug session to show.
   * @param parent The parent object.
   */
  explicit TrayFrontend(MugSession *session, QObject *parent = nullptr);
  ~TrayFrontend() override;

  /** @brief Show the tray icon. */
  void show();

private slots:
  void onStateChanged();
  void rebuildDeviceMenu();

private:
  void rebuildTargetTempMenu();
  void updateStatus();
  void updateMugDisplay();
  void updateTrayTooltip();
  QIcon renderIcon(const QColor &mugColor, const QColor &plateColor);
  void initIconCache();
  void updateTrayIcon();

  MugSession *m_session;

  QSystemTrayIcon *m_trayIcon;
  QMenu *m_contextMenu;
  QMenu *m_devicesMenu;
  QAction *m_statusAction;
  QAction *m_tempAction;
  QAction *m_batteryAction;
  QMenu *m_targetTempMenu;
  QAction *m_quitAction;

  QIcon m_disconnectedIcon;                        // Dark gray icon for disconnected state
  std::array<std::array<QIcon, 4>, 4> m_iconCache; // [MugState][PlateState]
};

#endif // TRAYFRONTEND_H
