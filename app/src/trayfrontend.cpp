#include "trayfrontend.h"
#include "mugsession.h"
#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QIcon>
#include <QPainter>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <array>

TrayFrontend::TrayFrontend(MugSession *session, QObject *parent)
    : QObject(parent), m_session(session),
      m_trayIcon(new QSystemTrayIcon(this)), m_contextMenu(new QMenu()) {
  // Status action (non-interactive)
  m_statusAction =
      new QAction(QStringLiteral("Status: Not connected"), m_contextMenu);
  m_statusAction->setEnabled(false);
  m_contextMenu->addAction(m_statusAction);

  // Temperature display
  m_tempAction = new QAction(QStringLiteral("Temp: --"), m_contextMenu);
  m_tempAction->setEnabled(false);
  m_contextMenu->addAction(m_tempAction);

  // Battery display
  m_batteryAction = new QAction(QStringLiteral("Battery: --"), m_contextMenu);
  m_batteryAction->setEnabled(false);
  m_contextMenu->addAction(m_batteryAction);

  // Set target temperature submenu
  m_targetTempMenu = new QMenu(QStringLiteral("Set Target"), m_contextMenu);
  m_targetTempMenu->setEnabled(false); // Disabled until connected
  m_contextMenu->addMenu(m_targetTempMenu);

  m_contextMenu->addSeparator();

  // Devices submenu - always titled "Switch Device"
  m_devicesMenu = new QMenu(QStringLiteral("Switch Device"), m_contextMenu);
  m_contextMenu->addMenu(m_devicesMenu);

  // Scan while the menu is open
  connect(m_contextMenu, &QMenu::aboutToShow, this,
          [this]() { m_session->setScanInterest(this, true); });
  connect(m_contextMenu, &QMenu::aboutToHide, this,
          [this]() { m_session->setScanInterest(this, false); });

  m_contextMenu->addSeparator();

  // Quit action
  m_quitAction = new QAction(QStringLiteral("Quit"), m_contextMenu);
  connect(m_quitAction, &QAction::triggered, qApp, &QApplication::quit);
  m_contextMenu->addAction(m_quitAction);

  m_trayIcon->setContextMenu(m_contextMenu);

  initIconCache();

  connect(m_session, &MugSession::stateChanged, this,
          &TrayFrontend::onStateChanged);
  connect(m_session, &MugSession::devicesChanged, this,
          &TrayFrontend::rebuildDeviceMenu);

  onStateChanged();
  rebuildDeviceMenu();
}

TrayFrontend::~TrayFrontend() { delete m_contextMenu; }

void TrayFrontend::show() { m_trayIcon->setVisible(true); }

void TrayFrontend::onStateChanged() {
  updateStatus();
  updateMugDisplay();
  rebuildTargetTempMenu();
  updateTrayTooltip();
  updateTrayIcon();
}

void TrayFrontend::updateStatus() {
  const MugSnapshot snap = m_session->snapshot();
  QString text;
  switch (snap.phase) {
  case ConnectionPhase::Disconnected:
    text = QStringLiteral("Status: Not connected");
    break;
  case ConnectionPhase::Failed:
    text = QStringLiteral("Status: Connection failed");
    break;
  case ConnectionPhase::Connecting:
    text = QStringLiteral("Status: Connecting...");
    break;
  case ConnectionPhase::Linked:
    text = QStringLiteral("Status: Connected");
    break;
  case ConnectionPhase::Ready:
    text = QStringLiteral("Status: Connected to %1").arg(snap.name);
    break;
  }
  m_statusAction->setText(text);
}

void TrayFrontend::rebuildDeviceMenu() {
  m_devicesMenu->clear();

  const QList<DeviceEntry> devices = m_session->devices();
  const bool scanning = m_session->snapshot().scanning;

  if (scanning) {
    auto *placeholder =
        m_devicesMenu->addAction(QStringLiteral("Looking for nearby mugs..."));
    placeholder->setEnabled(false);
  } else if (devices.isEmpty()) {
    auto *placeholder =
        m_devicesMenu->addAction(QStringLiteral("No ember mugs found"));
    placeholder->setEnabled(false);
    return;
  }

  for (const auto &device : devices) {
    QAction *action = m_devicesMenu->addAction(device.name);
    action->setCheckable(true);
    action->setChecked(device.connected);

    const QString address = device.address;
    connect(action, &QAction::triggered, this,
            [this, address]() { m_session->selectDevice(address); });
  }
}

void TrayFrontend::updateMugDisplay() {
  const MugSnapshot snap = m_session->snapshot();
  if (snap.phase != ConnectionPhase::Ready) {
    m_tempAction->setText(QStringLiteral("Temp: --"));
    m_batteryAction->setText(QStringLiteral("Battery: --"));
    return;
  }

  QString suffix;
  if (snap.pendingTargetC) {
    suffix = QStringLiteral(" (setting\u2026)");
  } else if (snap.heating) {
    suffix = QStringLiteral(" (Heating)");
  }
  m_tempAction->setText(QStringLiteral("Temp: %1 → %2%3")
                            .arg(formatTemp(snap.currentTempC, snap.unit),
                                 formatTemp(snap.shownTargetC(), snap.unit),
                                 suffix));

  m_batteryAction->setText(
      QStringLiteral("Battery: %1% (%2)")
          .arg(snap.batteryLevel)
          .arg(Ember::batteryStateToString(snap.batteryState)));
}

void TrayFrontend::updateTrayTooltip() {
  QString tooltip = QStringLiteral("EmberMug Tray\n");

  const MugSnapshot snap = m_session->snapshot();
  if (snap.phase == ConnectionPhase::Ready) {
    tooltip += QStringLiteral("Status: Connected\n");
    tooltip += QStringLiteral("Current Temp: %1\n")
                   .arg(formatTemp(snap.currentTempC, snap.unit));
    tooltip += QStringLiteral("Target Temp: %1\n")
                   .arg(formatTemp(snap.shownTargetC(), snap.unit));
    tooltip += QStringLiteral("Battery: %1% (%2)")
                   .arg(snap.batteryLevel)
                   .arg(Ember::batteryStateToString(snap.batteryState));
  } else {
    tooltip += QStringLiteral("Status: Not connected");
  }

  m_trayIcon->setToolTip(tooltip);
}

void TrayFrontend::rebuildTargetTempMenu() {
  m_targetTempMenu->clear();

  const MugSnapshot snap = m_session->snapshot();
  const bool ready = snap.phase == ConnectionPhase::Ready;
  m_targetTempMenu->setEnabled(ready);
  if (!ready) {
    return;
  }

  for (const auto &preset : tempPresets()) {
    const QString label = QStringLiteral("%1 (%2 \u00B0C / %3 \u00B0F)")
                              .arg(QString::fromLatin1(preset.name))
                              .arg(preset.celsius, 0, 'f', 1)
                              .arg(preset.fahrenheit);

    QAction *action = m_targetTempMenu->addAction(label);
    action->setCheckable(true);
    action->setChecked(presetMatches(preset, snap.shownTargetC()));

    const float presetCelsius = preset.celsius;
    connect(action, &QAction::triggered, this, [this, presetCelsius]() {
      m_session->setTargetTemperature(presetCelsius);
    });
  }
}

// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
QIcon TrayFrontend::renderIcon(const QColor &mugColor,
                                 const QColor &plateColor) {
  QFile file(QStringLiteral(":/coffee.svg"));
  if (!file.open(QIODevice::ReadOnly)) {
    qWarning() << "Failed to open coffee.svg";
    // NOLINTNEXTLINE(modernize-return-braced-init-list) - explicit constructor
    return QIcon();
  }
  QString svgContent = QString::fromUtf8(file.readAll());
  file.close();

  // Replace fill colors for mug and plate paths
  static QRegularExpression mugFillRe(
      QStringLiteral(R"((<path[^>]*id="mug"[^>]*fill=")#[0-9a-fA-F]{6}("))"));
  static QRegularExpression plateFillRe(
      QStringLiteral(R"((<path[^>]*id="plate"[^>]*fill=")#[0-9a-fA-F]{6}("))"));

  svgContent.replace(mugFillRe,
                     QStringLiteral("\\1%1\\2").arg(mugColor.name()));
  svgContent.replace(plateFillRe,
                     QStringLiteral("\\1%1\\2").arg(plateColor.name()));

  QByteArray svgData = svgContent.toUtf8();
  QSvgRenderer renderer(svgData);

  QPixmap pixmap(22, 22);
  pixmap.fill(Qt::transparent);
  QPainter painter(&pixmap);
  renderer.render(&painter);

  // NOLINTNEXTLINE(modernize-return-braced-init-list) - explicit constructor
  return QIcon(pixmap);
}

void TrayFrontend::initIconCache() {
  // Mug colors represent temperature/liquid state
  const std::array<QColor, 4> mugColors = {
      QColor(QStringLiteral("#e8e8e8")), // Empty (off-white, matches Good plate)
      QColor(QStringLiteral("#4488ff")), // Cold (blue - liquid is cold)
      QColor(QStringLiteral("#44cc44")), // AtTarget (green)
      QColor(QStringLiteral("#ff4444"))  // Hot (red - liquid is hot)
  };

  // Plate colors represent battery/charging state
  const std::array<QColor, 4> plateColors = {
      QColor(QStringLiteral("#64b5f6")), // Charging (Material Light Blue 300)
      QColor(QStringLiteral("#e8e8e8")), // Good (off-white)
      QColor(QStringLiteral("#ffa726")), // LowBattery (Material Orange 400)
      QColor(QStringLiteral("#ef5350"))  // CriticalBattery (Material Red 400)
  };

  for (size_t ms = 0; ms < mugColors.size(); ++ms) {
    for (size_t ps = 0; ps < plateColors.size(); ++ps) {
      m_iconCache.at(ms).at(ps) = renderIcon(mugColors.at(ms), plateColors.at(ps));
    }
  }

  // Disconnected icon: both elements dark gray
  QColor darkGray(QStringLiteral("#616161")); // Material Gray 700
  m_disconnectedIcon = renderIcon(darkGray, darkGray);
}

void TrayFrontend::updateTrayIcon() {
  const MugSnapshot snap = m_session->snapshot();

  // Disconnected state: entire icon is dark gray
  if (snap.phase != ConnectionPhase::Ready) {
    m_trayIcon->setIcon(m_disconnectedIcon);
    return;
  }

  // Mug state based on liquid temperature (not the action being taken)
  MugState mugState = MugState::Empty;
  switch (snap.liquidState) {
  case Ember::LiquidState::Empty:
  case Ember::LiquidState::Unknown:
  case Ember::LiquidState::Filling:
    mugState = MugState::Empty;
    break;
  case Ember::LiquidState::Heating:
  case Ember::LiquidState::Cold:
    // Liquid is cold (below target, being heated or just sitting cold)
    mugState = MugState::Cold;
    break;
  case Ember::LiquidState::AtTarget:
    mugState = MugState::AtTarget;
    break;
  case Ember::LiquidState::Cooling:
    // Liquid is hot (above target, cooling down)
    mugState = MugState::Hot;
    break;
  }

  // Plate state based on battery/charging state
  PlateState plateState = PlateState::Good;
  if (snap.batteryState == Ember::BatteryState::Charging) {
    plateState = PlateState::Charging;
  } else {
    const BatteryThresholds thresholds = m_session->batteryThresholds();
    if (snap.batteryLevel < thresholds.critical) {
      plateState = PlateState::CriticalBattery;
    } else if (snap.batteryLevel < thresholds.low) {
      plateState = PlateState::LowBattery;
    }
  }

  m_trayIcon->setIcon(
      m_iconCache.at(static_cast<size_t>(mugState)).at(static_cast<size_t>(plateState)));
}
