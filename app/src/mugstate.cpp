#include "mugstate.h"
#include <cmath>

const std::array<TempPreset, 4> &tempPresets() {
  static const std::array<TempPreset, 4> presets = {{
      {"extra-hot", "Extra Hot", 62.5f, 145},
      {"coffee", "Coffee", 57.0f, 135},
      {"tea", "Tea", 54.0f, 130},
      {"warm", "Warm", 51.0f, 124},
  }};
  return presets;
}

bool presetMatches(const TempPreset &preset, float targetCelsius) {
  return std::fabs(targetCelsius - preset.celsius) < 0.5f;
}

QString formatTemp(float celsius, Ember::TempUnit unit) {
  if (unit == Ember::TempUnit::Fahrenheit) {
    return QStringLiteral("%1\u00B0F")
        .arg(QString::number(Ember::celsiusToFahrenheit(celsius), 'f', 1));
  }
  return QStringLiteral("%1\u00B0C").arg(QString::number(celsius, 'f', 1));
}

namespace Notices {

Notice connected(const QString &name) {
  return {QStringLiteral("Mug Connected"),
          QStringLiteral("Connected to %1.").arg(name),
          NoticeTopic::Connection, NoticeUrgency::Information};
}

Notice disconnected() {
  return {QStringLiteral("Mug Disconnected"),
          QStringLiteral("Lost connection to Ember Mug."),
          NoticeTopic::Connection, NoticeUrgency::Warning};
}

std::optional<Notice> liquidTransition(Ember::LiquidState oldState,
                                       Ember::LiquidState newState) {
  using Ember::LiquidState;

  // Unknown: no reading yet (just connected), so nothing changed.
  if (oldState == LiquidState::Unknown) {
    return std::nullopt;
  }

  if (newState == LiquidState::AtTarget && oldState != LiquidState::AtTarget) {
    return Notice{
        QStringLiteral("Target Temperature Reached"),
        QStringLiteral("Your drink is now at the perfect temperature."),
        NoticeTopic::Heating, NoticeUrgency::Information};
  }

  if (newState == LiquidState::Heating && oldState != LiquidState::Heating) {
    return Notice{QStringLiteral("Heating Started"),
                  QStringLiteral("Your Ember Mug is now heating your drink."),
                  NoticeTopic::Heating, NoticeUrgency::Information};
  }

  if (oldState == LiquidState::Heating && newState != LiquidState::Heating &&
      newState != LiquidState::AtTarget) {
    return Notice{QStringLiteral("Heating Stopped"),
                  newState == LiquidState::Cooling
                      ? QStringLiteral("Your drink is cooling down.")
                      : QStringLiteral("Heating has stopped."),
                  NoticeTopic::Heating, NoticeUrgency::Information};
  }

  return std::nullopt;
}

std::optional<Notice> batteryStateTransition(Ember::BatteryState oldState,
                                             Ember::BatteryState newState) {
  using Ember::BatteryState;

  // Unknown: no reading yet (just connected), so nothing changed.
  if (oldState == BatteryState::Unknown) {
    return std::nullopt;
  }

  if (newState == BatteryState::Charging && oldState != BatteryState::Charging) {
    return Notice{QStringLiteral("Charging"),
                  QStringLiteral("Your Ember Mug is now charging."),
                  NoticeTopic::Charging, NoticeUrgency::Information};
  }

  if (oldState == BatteryState::Charging &&
      newState == BatteryState::Discharging) {
    return Notice{QStringLiteral("Not Charging"),
                  QStringLiteral("Your Ember Mug was removed from the charger."),
                  NoticeTopic::Charging, NoticeUrgency::Information};
  }

  return std::nullopt;
}

std::optional<Notice>
batteryLevelTransition(int oldLevel, int newLevel, Ember::BatteryState state,
                       const BatteryThresholds &thresholds) {
  if (oldLevel < 0) {
    return std::nullopt;
  }

  const bool charging = state == Ember::BatteryState::Charging;

  if (newLevel == 100 && oldLevel < 100 && charging) {
    return Notice{QStringLiteral("Fully Charged"),
                  QStringLiteral("Your Ember Mug is fully charged."),
                  NoticeTopic::Charging, NoticeUrgency::Information};
  }

  if (charging) {
    return std::nullopt;
  }

  if (newLevel <= thresholds.critical && oldLevel > thresholds.critical) {
    return Notice{
        QStringLiteral("Battery Critical"),
        QStringLiteral("Battery is at %1%. Charge your mug soon.").arg(newLevel),
        NoticeTopic::BatteryLevel, NoticeUrgency::Critical};
  }

  if (newLevel <= thresholds.low && oldLevel > thresholds.low) {
    return Notice{QStringLiteral("Battery Low"),
                  QStringLiteral("Battery is at %1%.").arg(newLevel),
                  NoticeTopic::BatteryLevel, NoticeUrgency::Warning};
  }

  return std::nullopt;
}

} // namespace Notices
