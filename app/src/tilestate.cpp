#include "tilestate.h"
#include <QStringList>

namespace Tile {

namespace {

QString readyDetail(const MugSnapshot &snapshot) {
  using Ember::LiquidState;
  const QString target = formatTemp(snapshot.shownTargetC(), snapshot.unit);
  const QString now = formatTemp(snapshot.currentTempC, snapshot.unit);

  QStringList parts;
  switch (snapshot.liquidState) {
  case LiquidState::Heating:
  case LiquidState::Cooling:
  case LiquidState::AtTarget:
  case LiquidState::Unknown:
    // The value line already names the target.
    parts << QStringLiteral("Now %1").arg(now);
    break;
  case LiquidState::Cold:
    parts << QStringLiteral("Target %1").arg(target)
          << QStringLiteral("Now %1").arg(now);
    break;
  case LiquidState::Empty:
  case LiquidState::Filling:
    parts << QStringLiteral("Target %1").arg(target);
    break;
  }
  parts << QStringLiteral("%1%").arg(snapshot.batteryLevel);
  if (snapshot.batteryState == Ember::BatteryState::Charging) {
    parts << QStringLiteral("charging");
  }
  return parts.join(QStringLiteral(" \u00B7 "));
}

QString readyValue(const MugSnapshot &snapshot) {
  using Ember::LiquidState;
  const QString target = formatTemp(snapshot.shownTargetC(), snapshot.unit);

  if (snapshot.pendingTargetC) {
    return QStringLiteral("Setting %1\u2026").arg(target);
  }
  switch (snapshot.liquidState) {
  case LiquidState::Heating:
    return QStringLiteral("Heating to %1").arg(target);
  case LiquidState::Cooling:
    return QStringLiteral("Cooling to %1").arg(target);
  case LiquidState::AtTarget:
    return QStringLiteral("Stable at %1").arg(target);
  case LiquidState::Cold:
    return QStringLiteral("Cold");
  case LiquidState::Empty:
    return QStringLiteral("Empty");
  case LiquidState::Filling:
    return QStringLiteral("Filling");
  case LiquidState::Unknown:
    break;
  }
  return QStringLiteral("Target %1").arg(target);
}

QString detailFor(const MugSnapshot &snapshot) {
  switch (snapshot.phase) {
  case ConnectionPhase::Ready:
    return readyDetail(snapshot);
  case ConnectionPhase::Connecting:
  case ConnectionPhase::Linked:
    return snapshot.name;
  case ConnectionPhase::Failed:
    return QStringLiteral("Connection failed");
  case ConnectionPhase::Disconnected:
    break;
  }
  return snapshot.scanning ? QStringLiteral("Looking for nearby mugs\u2026")
                           : QStringLiteral("No mug found");
}

QString valueFor(const MugSnapshot &snapshot) {
  switch (snapshot.phase) {
  case ConnectionPhase::Ready:
    return readyValue(snapshot);
  case ConnectionPhase::Connecting:
  case ConnectionPhase::Linked:
    return QStringLiteral("Connecting\u2026");
  case ConnectionPhase::Disconnected:
  case ConnectionPhase::Failed:
    break;
  }
  return QStringLiteral("Not connected");
}

Items itemsFor(const MugSnapshot &snapshot, const QList<DeviceEntry> &devices) {
  Items items;
  const bool ready = snapshot.phase == ConnectionPhase::Ready;

  if (ready) {
    for (const auto &preset : tempPresets()) {
      const bool current = presetMatches(preset, snapshot.shownTargetC());
      const bool setting = current && snapshot.pendingTargetC.has_value();
      items.append({
          {QStringLiteral("id"),
           QStringLiteral("preset-%1").arg(QLatin1String(preset.id))},
          {QStringLiteral("label"), QString::fromLatin1(preset.name)},
          {QStringLiteral("meta"),
           setting ? QStringLiteral("setting\u2026")
                   : formatTemp(preset.celsius, snapshot.unit)},
          {QStringLiteral("current"), current},
      });
    }
  }

  for (const auto &device : devices) {
    if (items.size() >= MAX_ITEMS) {
      break;
    }
    items.append({
        {QStringLiteral("id"), deviceItemId(device.address)},
        {QStringLiteral("label"), device.name},
        {QStringLiteral("meta"), device.connected ? QStringLiteral("connected")
                                                  : QStringLiteral("switch")},
        {QStringLiteral("current"), device.connected},
    });
  }

  if (devices.isEmpty() && items.size() < MAX_ITEMS) {
    items.append({
        {QStringLiteral("id"), QStringLiteral("no-devices")},
        {QStringLiteral("label"),
         snapshot.scanning ? QStringLiteral("Looking for nearby mugs\u2026")
                           : QStringLiteral("No other mugs found")},
    });
  }

  return items;
}

} // namespace

QVariantMap build(const MugSnapshot &snapshot,
                  const QList<DeviceEntry> &devices) {
  const bool ready = snapshot.phase == ConnectionPhase::Ready;

  QString label = QStringLiteral("Ember Mug");
  if (ready && !snapshot.name.isEmpty()) {
    label = snapshot.name;
  }

  return {
      {QStringLiteral("label"), label},
      {QStringLiteral("value"), valueFor(snapshot)},
      {QStringLiteral("detail"), detailFor(snapshot)},
      {QStringLiteral("glyph"), QStringLiteral("cup")},
      // Enabled while connecting too, so a hung connection can be swapped
      // for another mug from the list.
      {QStringLiteral("enabled"), true},
      {QStringLiteral("items-title"), ready ? QStringLiteral("Target temperature")
                                            : QStringLiteral("Nearby mugs")},
      {QStringLiteral("items"), QVariant::fromValue(itemsFor(snapshot, devices))},
  };
}

QVariantMap changes(const QVariantMap &previous, const QVariantMap &next) {
  QVariantMap out;
  for (auto it = next.cbegin(); it != next.cend(); ++it) {
    const auto old = previous.constFind(it.key());
    if (old == previous.cend() || old.value() != it.value()) {
      out.insert(it.key(), it.value());
    }
  }
  return out;
}

QString deviceItemId(const QString &address) {
  QString hex = address.toLower();
  hex.remove(QLatin1Char(':'));
  return QStringLiteral("device-") + hex;
}

std::optional<float> presetForItem(const QString &itemId) {
  for (const auto &preset : tempPresets()) {
    if (itemId == QStringLiteral("preset-%1").arg(QLatin1String(preset.id))) {
      return preset.celsius;
    }
  }
  return std::nullopt;
}

std::optional<QString> deviceForItem(const QString &itemId,
                                     const QList<DeviceEntry> &devices) {
  for (const auto &device : devices) {
    if (itemId == deviceItemId(device.address)) {
      return device.address;
    }
  }
  return std::nullopt;
}

} // namespace Tile
