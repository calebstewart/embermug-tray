#ifndef STRATATILE_H
#define STRATATILE_H

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantMap>

class MugSession;

/**
 * @brief The Strata overlay frontend: one external tile over D-Bus.
 *
 * Owns the bus name equal to the app id and registers the `menu` tile
 * `<app-id>/mug` with art.calebstew.Strata.Tiles1. It pushes the mug's state
 * as Update calls, and turns the tile's Action signals into MugSession
 * calls. When strata-core restarts, it registers the tile again.
 */
class StrataTile : public QObject {
  Q_OBJECT
  Q_DISABLE_COPY_MOVE(StrataTile)

public:
  /** @brief The default app id, and the bus name owned for it. */
  static constexpr const char *DEFAULT_APP_ID = "art.calebstew.EmberMugTray";

  /**
   * @brief Construct the tile frontend.
   * @param session The mug session to show.
   * @param appId The app id (a bus name this process will own).
   * @param parent The parent object.
   */
  explicit StrataTile(MugSession *session, QString appId,
                      QObject *parent = nullptr);
  ~StrataTile() override = default;

  /**
   * @brief Claim the app id and register once Strata is there.
   * @return False if the app id could not be owned.
   */
  bool start();

private slots:
  void onStrataOwnerChanged(const QString &name, const QString &oldOwner,
                            const QString &newOwner);
  void onActionSignal(const QDBusMessage &msg);
  void onApprovalSignal(const QDBusMessage &msg);
  void scheduleUpdate();
  void sendUpdate();

private:
  void registerTile();
  [[nodiscard]] bool fromStrata(const QDBusMessage &msg) const;
  [[nodiscard]] QVariantMap currentTile() const;

  MugSession *m_session;
  QString m_appId;
  QDBusConnection m_bus;
  QDBusServiceWatcher m_watcher;
  QTimer m_updateTimer;
  QTimer m_scanTimeout;  ///< Drops scan interest if the list's close is missed

  QString m_strataOwner;    ///< Unique name of strata-core, empty when gone
  bool m_registered = false;
  QVariantMap m_sent;       ///< The tile as Strata last heard it
};

#endif // STRATATILE_H
