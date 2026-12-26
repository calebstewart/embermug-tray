#include "mugsession.h"
#include "connectionmanager.h"
#include "devicemonitor.h"
#include <QDebug>
#include <cmath>

MugSession::MugSession(DeviceMonitor *monitor, ConnectionManager *manager,
                       QObject *parent)
    : QObject(parent), m_monitor(monitor), m_manager(manager) {
  connect(m_monitor, &DeviceMonitor::devicesChanged, this,
          &MugSession::onDevicesChanged);
  connect(m_monitor, &DeviceMonitor::scanStarted, this,
          &MugSession::devicesChanged);
  connect(m_monitor, &DeviceMonitor::scanFinished, this,
          &MugSession::devicesChanged);
  // The snapshot carries the scanning flag too.
  connect(m_monitor, &DeviceMonitor::scanStarted, this,
          &MugSession::stateChanged);
  connect(m_monitor, &DeviceMonitor::scanFinished, this,
          &MugSession::stateChanged);

  connect(m_manager, &ConnectionManager::connecting, this,
          &MugSession::onConnecting);
  connect(m_manager, &ConnectionManager::connected, this,
          &MugSession::onConnected);
  connect(m_manager, &ConnectionManager::disconnected, this,
          &MugSession::onDisconnected);
  connect(m_manager, &ConnectionManager::mugReady, this,
          &MugSession::onMugReady);
  connect(m_manager, &ConnectionManager::connectionFailed, this,
          &MugSession::onConnectionFailed);

  m_pendingTimer.setSingleShot(true);
  m_pendingTimer.setInterval(5000);
  connect(&m_pendingTimer, &QTimer::timeout, this,
          &MugSession::onPendingTimeout);

  m_refreshTimer.setInterval(2000);
  connect(&m_refreshTimer, &QTimer::timeout, this,
          &MugSession::onRefreshTimer);
}

void MugSession::start() {
  m_preferredAddress =
      m_settings.value(QStringLiteral("device.address")).toString();
  m_preferredName = m_settings.value(QStringLiteral("device.name")).toString();
  m_started = true;
  updateScanning();
}

MugSnapshot MugSession::snapshot() const {
  MugSnapshot snap;
  snap.phase = m_phase;
  snap.scanning = m_monitor->isScanning();

  Ember::Mug *mug = readyMug();
  if (mug == nullptr) {
    snap.name = m_connectingName;
    return snap;
  }

  snap.name = mug->name().isEmpty() ? QStringLiteral("Ember Mug") : mug->name();
  snap.currentTempC = mug->currentTemp();
  snap.targetTempC = mug->targetTemp();
  snap.unit = mug->tempUnit();
  snap.batteryLevel = mug->batteryLevel();
  snap.batteryState = mug->batteryState();
  snap.liquidState = mug->liquidState();
  snap.heating = mug->isHeating();
  snap.pendingTargetC = m_pendingTargetC;
  return snap;
}

QList<DeviceEntry> MugSession::devices() const {
  QList<DeviceEntry> out;
  const bool connected = m_manager->isConnected();
  const QBluetoothAddress connectedAddress =
      connected ? m_manager->connectedDevice().address() : QBluetoothAddress();

  auto displayName = [](const QBluetoothDeviceInfo &device) {
    return device.name().isEmpty() ? device.address().toString()
                                   : device.name();
  };

  bool sawConnected = false;
  const QList<QBluetoothDeviceInfo> found = m_monitor->availableDevices();
  for (const auto &device : found) {
    const bool isConnected = connected && device.address() == connectedAddress;
    sawConnected = sawConnected || isConnected;
    out.append({device.address().toString(), displayName(device), isConnected});
  }

  // A connected mug may stop advertising, so a fresh scan can miss it.
  if (connected && !sawConnected) {
    const QBluetoothDeviceInfo device = m_manager->connectedDevice();
    out.prepend({device.address().toString(), displayName(device), true});
  }
  return out;
}

BatteryThresholds MugSession::batteryThresholds() const {
  BatteryThresholds thresholds;
  thresholds.low =
      m_settings.value(QStringLiteral("notifications.batteryLow"), 20).toInt();
  thresholds.critical =
      m_settings.value(QStringLiteral("notifications.batteryCritical"), 5)
          .toInt();
  return thresholds;
}

void MugSession::setTargetTemperature(float celsius) {
  Ember::Mug *mug = readyMug();
  if (mug == nullptr) {
    return;
  }
  mug->setTargetTemperature(celsius);
  if (std::fabs(mug->targetTemp() - celsius) >= 0.05f) {
    m_pendingTargetC = celsius;
    m_pendingTimer.start();
    emit stateChanged();
  }
}

void MugSession::onMugStateUpdated() {
  Ember::Mug *mug = readyMug();
  if (m_pendingTargetC && mug != nullptr &&
      std::fabs(mug->targetTemp() - *m_pendingTargetC) < 0.05f) {
    m_pendingTargetC.reset();
    m_pendingTimer.stop();
  }
  emit stateChanged();
}

void MugSession::onPendingTimeout() {
  if (m_pendingTargetC) {
    qWarning() << "The mug did not confirm target" << *m_pendingTargetC;
    m_pendingTargetC.reset();
    emit stateChanged();
  }
}

void MugSession::selectDevice(const QString &address) {
  const QBluetoothAddress addr(address);
  if (m_manager->isConnected() &&
      m_manager->connectedDevice().address() == addr) {
    return; // already this one
  }
  const auto seen = m_seenDevices.constFind(addr.toString());
  if (seen == m_seenDevices.cend()) {
    qWarning() << "Unknown device" << address;
    return;
  }
  // A copy: the slots run by disconnect/connect may touch m_seenDevices.
  // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
  const QBluetoothDeviceInfo device = seen.value();

  m_settings.setValue(QStringLiteral("device.address"), address);
  m_preferredAddress = address;
  m_manager->disconnect();
  m_manager->connectToDevice(device);
}

void MugSession::setScanInterest(const QObject *holder, bool wanted) {
  if (wanted) {
    m_scanHolders.insert(holder);
  } else {
    m_scanHolders.remove(holder);
  }
  updateScanning();
}

void MugSession::updateScanning() {
  if (!m_started) {
    return;
  }
  // Scan until a mug is connected (to find one), and while a frontend
  // shows the device list.
  const bool needMug = !m_manager->isConnected() && !m_manager->isConnecting();
  if (needMug || !m_scanHolders.isEmpty()) {
    m_monitor->startMonitoring();
  } else {
    m_monitor->stopMonitoring();
  }
}

void MugSession::onDevicesChanged() {
  const QList<QBluetoothDeviceInfo> found = m_monitor->availableDevices();
  for (const auto &device : found) {
    m_seenDevices.insert(device.address().toString(), device);
  }
  emit devicesChanged();
  autoConnect();
}

void MugSession::autoConnect() {
  if (m_manager->isConnected() || m_manager->isConnecting()) {
    return;
  }

  // Priority 1: the preferred address
  if (!m_preferredAddress.isEmpty()) {
    auto device =
        m_monitor->findByAddress(QBluetoothAddress(m_preferredAddress));
    if (device) {
      m_manager->connectToDevice(*device);
      return;
    }
  }

  // Priority 2: the preferred name
  if (!m_preferredName.isEmpty()) {
    auto device = m_monitor->findByName(m_preferredName);
    if (device) {
      m_manager->connectToDevice(*device);
      return;
    }
  }

  // Priority 3: the first Ember mug found
  const QList<QBluetoothDeviceInfo> mugs = m_monitor->availableDevices();
  if (!mugs.isEmpty()) {
    m_manager->connectToDevice(mugs.first());
  }
}

void MugSession::onConnecting() {
  const QBluetoothDeviceInfo device = m_manager->connectedDevice();
  m_seenDevices.insert(device.address().toString(), device);
  m_connectingName =
      device.name().isEmpty() ? device.address().toString() : device.name();
  setPhase(ConnectionPhase::Connecting);
  emit devicesChanged();
}

void MugSession::onConnected() { setPhase(ConnectionPhase::Linked); }

void MugSession::onDisconnected() {
  m_previousLiquidState = Ember::LiquidState::Unknown;
  m_previousBatteryState = Ember::BatteryState::Unknown;
  m_previousBatteryLevel = -1;
  m_refreshTimer.stop();
  m_pendingTargetC.reset();
  m_pendingTimer.stop();

  emit notice(Notices::disconnected());

  updateScanning();
  setPhase(ConnectionPhase::Disconnected);
  emit devicesChanged();
}

void MugSession::onMugReady() {
  Ember::Mug *mug = m_manager->mug();
  if (mug == nullptr) {
    return;
  }

  connect(mug, &Ember::Mug::stateUpdated, this,
          &MugSession::onMugStateUpdated);
  connect(mug, &Ember::Mug::liquidStateChanged, this,
          &MugSession::onLiquidStateChanged);
  connect(mug, &Ember::Mug::batteryStateChanged, this,
          &MugSession::onBatteryStateChanged);
  connect(mug, &Ember::Mug::batteryLevelChanged, this,
          &MugSession::onBatteryLevelChanged);

  // Start from the current state, so connecting sends no transition notices
  m_previousLiquidState = mug->liquidState();
  m_previousBatteryState = mug->batteryState();
  // The mug is ready before its first readings arrive. Level and state are
  // read together; until then the level is a placeholder 0, not a reading.
  m_previousBatteryLevel = mug->batteryState() == Ember::BatteryState::Unknown
                               ? -1
                               : mug->batteryLevel();

  m_refreshTimer.start();
  updateScanning();
  setPhase(ConnectionPhase::Ready);
  emit notice(Notices::connected(snapshot().name));
  emit devicesChanged();
}

void MugSession::onConnectionFailed(const QString &error) {
  qWarning() << "Connection failed:" << error;
  updateScanning();
  setPhase(ConnectionPhase::Failed);
  emit devicesChanged();
}

void MugSession::onLiquidStateChanged() {
  Ember::Mug *mug = m_manager->mug();
  if (mug == nullptr) {
    return;
  }
  const Ember::LiquidState oldState = m_previousLiquidState;
  m_previousLiquidState = mug->liquidState();
  if (auto next = Notices::liquidTransition(oldState, m_previousLiquidState)) {
    emit notice(*next);
  }
}

void MugSession::onBatteryStateChanged() {
  Ember::Mug *mug = m_manager->mug();
  if (mug == nullptr) {
    return;
  }
  const Ember::BatteryState oldState = m_previousBatteryState;
  m_previousBatteryState = mug->batteryState();
  if (auto next = Notices::batteryStateTransition(oldState, m_previousBatteryState)) {
    emit notice(*next);
  }
}

void MugSession::onBatteryLevelChanged() {
  Ember::Mug *mug = m_manager->mug();
  if (mug == nullptr) {
    return;
  }
  const int oldLevel = m_previousBatteryLevel;
  m_previousBatteryLevel = mug->batteryLevel();
  if (auto next = Notices::batteryLevelTransition(oldLevel, m_previousBatteryLevel,
                                               mug->batteryState(),
                                               batteryThresholds())) {
    emit notice(*next);
  }
}

void MugSession::onRefreshTimer() {
  Ember::Mug *mug = readyMug();
  if (mug != nullptr) {
    mug->refresh();
  }
}

void MugSession::setPhase(ConnectionPhase phase) {
  m_phase = phase;
  emit stateChanged();
}

Ember::Mug *MugSession::readyMug() const {
  Ember::Mug *mug = m_manager->mug();
  return (mug != nullptr && mug->isReady()) ? mug : nullptr;
}
