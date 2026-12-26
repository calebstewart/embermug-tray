#ifndef TILESTATE_H
#define TILESTATE_H

/**
 * @file tilestate.h
 * @brief The Strata tile's dictionary, built from the mug's state.
 *
 * Pure functions, kept apart from the D-Bus client so they can be tested
 * without a bus. See Strata's docs/external-tiles.md for the keys.
 */

#include "mugstate.h"
#include <QList>
#include <QVariantMap>
#include <optional>

namespace Tile {

/** @brief The tile's id within the app. */
inline constexpr const char *TILE_ID = "mug";

/** @brief The most rows Strata shows in a tile's list. */
inline constexpr int MAX_ITEMS = 12;

/** @brief The rows of a tile's list, marshalled as aa{sv}. */
using Items = QList<QVariantMap>;

/**
 * @brief Build every key of the tile but `kind`.
 * @param snapshot The mug's state.
 * @param devices The nearby mugs.
 * @return The tile dictionary; `items` holds a Tile::Items.
 */
[[nodiscard]] QVariantMap build(const MugSnapshot &snapshot,
                                const QList<DeviceEntry> &devices);

/**
 * @brief The keys of @p next that differ from @p previous.
 * @param previous The tile as last sent.
 * @param next The tile as it is now.
 * @return The changed keys and their new values.
 */
[[nodiscard]] QVariantMap changes(const QVariantMap &previous,
                                  const QVariantMap &next);

/**
 * @brief The list row id for a device.
 * @param address Its Bluetooth address.
 * @return "device-" and the address in lower-case hex without colons.
 */
[[nodiscard]] QString deviceItemId(const QString &address);

/**
 * @brief The target temperature a selected row stands for.
 * @param itemId The row id from a `select` action.
 * @return The preset's temperature in Celsius, or nullopt.
 */
[[nodiscard]] std::optional<float> presetForItem(const QString &itemId);

/**
 * @brief The device a selected row stands for.
 * @param itemId The row id from a `select` action.
 * @param devices The nearby mugs.
 * @return The device's address, or nullopt.
 */
[[nodiscard]] std::optional<QString>
deviceForItem(const QString &itemId, const QList<DeviceEntry> &devices);

} // namespace Tile

#endif // TILESTATE_H
