#ifndef MUGSESSION_H
#define MUGSESSION_H

#include "mugstate.h"
#include <QBluetoothDeviceInfo>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <ember/ember.h>

class DeviceMonitor;
class ConnectionManager;

/**
 * @brief The mug, as every frontend sees it.
 *
 * Picks the mug to connect to, keeps its values fresh, and turns its state
 * changes into notices. The frontends (tray, Strata tile) read it and call
 * into it; none of them talks to DeviceMonitor or ConnectionManager.
 */
class MugSession : public QObject {
  Q_OBJECT
  Q_DISABLE_COPY_MOVE(MugSession)

public:
  /**
   * @brief Construct a session.
   * @param monitor Device discovery.
   * @param manager Connection lifecycle.
   * @param parent The parent object.
   */
  explicit MugSession(DeviceMonitor *monitor, ConnectionManager *manager,
                      QObject *parent = nullptr);
  ~MugSession() override = default;

  /** @brief Load the device preferences and start looking for a mug. */
  void start();

  /**
   * @brief The mug's state now.
   * @return A snapshot; its values are valid when phase is Ready.
   */
  [[nodiscard]] MugSnapshot snapshot() const;

  /**
   * @brief The nearby mugs, with the connected one always among them.
   * @return The devices.
   */
  [[nodiscard]] QList<DeviceEntry> devices() const;

  /**
   * @brief The battery thresholds from QSettings.
   * @return The thresholds.
   */
  [[nodiscard]] BatteryThresholds batteryThresholds() const;

  /**
   * @brief Set the mug's target temperature, if it is ready.
   *
   * The snapshot shows it as pending until the mug reports it back.
   * @param celsius The target in Celsius.
   */
  void setTargetTemperature(float celsius);

  /**
   * @brief Remember a device as preferred and switch to it.
   * @param address Its Bluetooth address.
   */
  void selectDevice(const QString &address);

  /**
   * @brief Ask for device scanning, or stop asking.
   *
   * Scanning runs while no mug is connected, or while any holder asks.
   * @param holder Who is asking (a frontend).
   * @param wanted True while it wants fresh results.
   */
  void setScanInterest(const QObject *holder, bool wanted);

signals:
  /** @brief The connection or the mug's values changed. */
  void stateChanged();

  /** @brief The device list, the scan or the connected device changed. */
  void devicesChanged();

  /**
   * @brief Something the user should be told about happened.
   * @param notice The notification to show.
   */
  void notice(const Notice &notice);

private slots:
  void onDevicesChanged();
  void onConnecting();
  void onConnected();
  void onDisconnected();
  void onMugReady();
  void onConnectionFailed(const QString &error);
  void onLiquidStateChanged();
  void onBatteryStateChanged();
  void onBatteryLevelChanged();
  void onRefreshTimer();
  void onMugStateUpdated();
  void onPendingTimeout();

private:
  void setPhase(ConnectionPhase phase);
  void updateScanning();
  void autoConnect();
  [[nodiscard]] Ember::Mug *readyMug() const;

  DeviceMonitor *m_monitor;
  ConnectionManager *m_manager;

  QTimer m_refreshTimer;
  QTimer m_pendingTimer; ///< Gives up on an unconfirmed target
  std::optional<float> m_pendingTargetC;
  QSettings m_settings;

  QString m_preferredAddress;
  QString m_preferredName;
  QString m_connectingName;
  ConnectionPhase m_phase = ConnectionPhase::Disconnected;
  QSet<const QObject *> m_scanHolders;
  /// Every mug seen, by address: a scan clears the monitor's list, but a
  /// frontend may still offer a mug from the previous one.
  QHash<QString, QBluetoothDeviceInfo> m_seenDevices;
  bool m_started = false;

  Ember::LiquidState m_previousLiquidState = Ember::LiquidState::Unknown;
  Ember::BatteryState m_previousBatteryState = Ember::BatteryState::Unknown;
  int m_previousBatteryLevel = -1;
};

#endif // MUGSESSION_H
