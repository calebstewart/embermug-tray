#ifndef MUGSTATE_H
#define MUGSTATE_H

/**
 * @file mugstate.h
 * @brief Frontend-independent mug state, presets and notification rules.
 *
 * Everything here is plain data and pure functions, so the tray, the Strata
 * tile and the tests share one definition of what the mug is doing and when
 * the user is told about it.
 */

#include <QList>
#include <QString>
#include <array>
#include <ember/types.h>
#include <optional>

/**
 * @brief Where the connection to the mug stands.
 */
enum class ConnectionPhase {
  Disconnected, ///< No mug, nothing in progress
  Failed,       ///< The last connection attempt failed
  Connecting,   ///< Connecting to a mug
  Linked,       ///< BLE link up, mug still initializing
  Ready         ///< Mug initialized; the values in MugSnapshot are valid
};

/**
 * @brief A copy of everything a frontend shows about the mug.
 */
struct MugSnapshot {
  ConnectionPhase phase = ConnectionPhase::Disconnected;
  QString name;          ///< Mug name, or the device being connected to
  float currentTempC = 0.0f;
  float targetTempC = 0.0f;
  Ember::TempUnit unit = Ember::TempUnit::Celsius;
  int batteryLevel = 0;
  Ember::BatteryState batteryState = Ember::BatteryState::Unknown;
  Ember::LiquidState liquidState = Ember::LiquidState::Unknown;
  bool heating = false;
  bool scanning = false; ///< A device scan is running
  /// A target asked for that the mug hasn't confirmed yet (Celsius)
  std::optional<float> pendingTargetC;

  /**
   * @brief The target to show: the pending one while it is being set.
   * @return Target temperature in Celsius.
   */
  [[nodiscard]] float shownTargetC() const {
    return pendingTargetC.value_or(targetTempC);
  }
};

/**
 * @brief A nearby mug a frontend can offer to switch to.
 */
struct DeviceEntry {
  QString address;        ///< Bluetooth address, "AA:BB:CC:DD:EE:FF"
  QString name;           ///< Display name (the address when unnamed)
  bool connected = false; ///< This is the connected mug
};

/**
 * @brief A target temperature preset.
 */
struct TempPreset {
  const char *id;   ///< Stable id, [a-z0-9-]
  const char *name; ///< Display name
  float celsius;
  int fahrenheit;
};

/**
 * @brief The target temperature presets, hottest first.
 * @return The presets.
 */
[[nodiscard]] const std::array<TempPreset, 4> &tempPresets();

/**
 * @brief Whether a preset is the current target (within 0.5 °C).
 * @param preset The preset.
 * @param targetCelsius The mug's target temperature.
 * @return True if they match.
 */
[[nodiscard]] bool presetMatches(const TempPreset &preset,
                                 float targetCelsius);

/**
 * @brief Format a temperature in the mug's unit, e.g. "57.0°C".
 * @param celsius Temperature in Celsius.
 * @param unit The unit to show.
 * @return The formatted temperature.
 */
[[nodiscard]] QString formatTemp(float celsius, Ember::TempUnit unit);

/**
 * @brief How urgent a notification is.
 */
enum class NoticeUrgency { Information, Warning, Critical };

/**
 * @brief What a notification is about.
 *
 * A newer notice makes an older one on the same topic stale, and may replace
 * it; notices on different topics stand side by side.
 */
enum class NoticeTopic {
  Connection,  ///< Mug connected or disconnected
  Heating,     ///< Heating started or stopped, target reached
  Charging,    ///< On or off the charger, fully charged
  BatteryLevel ///< Battery low or critical
};

/**
 * @brief A desktop notification to send.
 */
struct Notice {
  QString title;
  QString body;
  NoticeTopic topic = NoticeTopic::Connection;
  NoticeUrgency urgency = NoticeUrgency::Information;

  bool operator==(const Notice &other) const {
    return title == other.title && body == other.body &&
           topic == other.topic && urgency == other.urgency;
  }
};

/**
 * @brief Battery thresholds for warnings and the tray icon.
 */
struct BatteryThresholds {
  int low = 20;     ///< notifications.batteryLow
  int critical = 5; ///< notifications.batteryCritical
};

namespace Notices {

/**
 * @brief The notice for a mug becoming ready.
 * @param name The mug's name.
 * @return The notice.
 */
[[nodiscard]] Notice connected(const QString &name);

/**
 * @brief The notice for losing the mug.
 * @return The notice.
 */
[[nodiscard]] Notice disconnected();

/**
 * @brief The notice, if any, for a liquid state change.
 *
 * A change from Unknown is the first reading, not a transition: no notice.
 * @param oldState The previous state.
 * @param newState The new state.
 * @return The notice, or nullopt.
 */
[[nodiscard]] std::optional<Notice>
liquidTransition(Ember::LiquidState oldState, Ember::LiquidState newState);

/**
 * @brief The notice, if any, for a battery state change.
 *
 * A change from Unknown is the first reading, not a transition: no notice.
 * @param oldState The previous state.
 * @param newState The new state.
 * @return The notice, or nullopt.
 */
[[nodiscard]] std::optional<Notice>
batteryStateTransition(Ember::BatteryState oldState,
                       Ember::BatteryState newState);

/**
 * @brief The notice, if any, for a battery level change.
 * @param oldLevel The previous level; below 0 when unknown.
 * @param newLevel The new level.
 * @param state The current battery state.
 * @param thresholds The low and critical thresholds.
 * @return The notice, or nullopt.
 */
[[nodiscard]] std::optional<Notice>
batteryLevelTransition(int oldLevel, int newLevel, Ember::BatteryState state,
                       const BatteryThresholds &thresholds);

} // namespace Notices

#endif // MUGSTATE_H
