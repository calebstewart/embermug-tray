#include "stratatile.h"
#include "mugsession.h"
#include "tilestate.h"
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDBusVariant>
#include <QDebug>
#include <utility>

namespace {

const QString STRATA_NAME = QStringLiteral("art.calebstew.Strata.Tiles");
const QString STRATA_PATH = QStringLiteral("/art/calebstew/Strata/Tiles");
const QString STRATA_IFACE = QStringLiteral("art.calebstew.Strata.Tiles1");

// Coalesce bursts of state changes (each refresh updates several values).
constexpr int UPDATE_DELAY_MS = 100;
// Strata may not send open=false (its list stays open while the overlay is
// hidden), so stop scanning for the tile after this long regardless.
constexpr int SCAN_TIMEOUT_MS = 120000;
// Wait before registering again after Strata refused for now.
constexpr int REGISTER_RETRY_MS = 10000;

// Errors that a later Register can get past (InUse: our previous connection
// still holds the tile; TooMany: another app may leave).
bool retryable(const QString &errorName) {
  return errorName.endsWith(QLatin1String(".InUse")) ||
         errorName.endsWith(QLatin1String(".TooMany")) ||
         errorName == QLatin1String("org.freedesktop.DBus.Error.NoReply") ||
         errorName == QLatin1String("org.freedesktop.DBus.Error.Timeout");
}

QDBusMessage strataCall(const QString &member) {
  return QDBusMessage::createMethodCall(STRATA_NAME, STRATA_PATH, STRATA_IFACE,
                                        member);
}

} // namespace

StrataTile::StrataTile(MugSession *session, QString appId, QObject *parent)
    : QObject(parent), m_session(session), m_appId(std::move(appId)),
      m_bus(QDBusConnection::sessionBus()),
      m_watcher(STRATA_NAME, m_bus, QDBusServiceWatcher::WatchForOwnerChange) {
  // Tile items go out as aa{sv}.
  qDBusRegisterMetaType<Tile::Items>();

  m_updateTimer.setSingleShot(true);
  m_updateTimer.setInterval(UPDATE_DELAY_MS);
  connect(&m_updateTimer, &QTimer::timeout, this, &StrataTile::sendUpdate);

  m_scanTimeout.setSingleShot(true);
  m_scanTimeout.setInterval(SCAN_TIMEOUT_MS);
  connect(&m_scanTimeout, &QTimer::timeout, this,
          [this]() { m_session->setScanInterest(this, false); });

  connect(m_session, &MugSession::stateChanged, this,
          &StrataTile::scheduleUpdate);
  connect(m_session, &MugSession::devicesChanged, this,
          &StrataTile::scheduleUpdate);
  connect(&m_watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
          &StrataTile::onStrataOwnerChanged);
}

bool StrataTile::start() {
  if (!m_bus.isConnected()) {
    qWarning() << "Strata tile: no session bus";
    return false;
  }

  // Strata checks the app id against a bus name we own.
  if (!m_bus.registerService(m_appId)) {
    qWarning() << "Strata tile: could not own bus name" << m_appId << "-"
               << m_bus.lastError().message();
    return false;
  }

  // QtDBus follows the owner of STRATA_NAME and drops signals from others;
  // fromStrata() checks again.
  m_bus.connect(STRATA_NAME, STRATA_PATH, STRATA_IFACE,
                QStringLiteral("Action"), this,
                SLOT(onActionSignal(QDBusMessage)));
  m_bus.connect(STRATA_NAME, STRATA_PATH, STRATA_IFACE,
                QStringLiteral("Approval"), this,
                SLOT(onApprovalSignal(QDBusMessage)));

  const QDBusReply<QString> owner = m_bus.interface()->serviceOwner(STRATA_NAME);
  if (owner.isValid() && !owner.value().isEmpty()) {
    m_strataOwner = owner.value();
    registerTile();
  } else {
    qInfo() << "Strata tile: waiting for" << STRATA_NAME;
  }
  return true;
}

void StrataTile::onStrataOwnerChanged(const QString & /*name*/,
                                      const QString & /*oldOwner*/,
                                      const QString &newOwner) {
  m_strataOwner = newOwner;
  m_registered = false;
  m_sent.clear();
  m_scanTimeout.stop();
  m_session->setScanInterest(this, false);

  if (!newOwner.isEmpty()) {
    qInfo() << "Strata tile: Strata is on the bus, registering";
    registerTile();
  }
}

QVariantMap StrataTile::currentTile() const {
  return Tile::build(m_session->snapshot(), m_session->devices());
}

void StrataTile::registerTile() {
  QVariantMap tile = currentTile();
  tile.insert(QStringLiteral("kind"), QStringLiteral("menu"));

  QDBusMessage msg = strataCall(QStringLiteral("Register"));
  msg << m_appId << QString::fromLatin1(Tile::TILE_ID) << tile;

  const QString owner = m_strataOwner;
  auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(msg), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this,
          [this, watcher, owner, tile]() {
            watcher->deleteLater();
            const QDBusPendingReply<QString> reply = *watcher;
            if (owner != m_strataOwner) {
              return; // strata-core restarted meanwhile; a new Register is out
            }
            if (reply.isError()) {
              const QString error = reply.error().name();
              qWarning() << "Strata tile: Register failed:" << error
                         << reply.error().message();
              if (retryable(error)) {
                QTimer::singleShot(REGISTER_RETRY_MS, this, [this, owner]() {
                  if (owner == m_strataOwner && !m_registered) {
                    registerTile();
                  }
                });
              }
              return;
            }
            qInfo() << "Strata tile registered:" << reply.value();
            m_registered = true;
            m_sent = tile;
            m_sent.remove(QStringLiteral("kind"));
            sendUpdate(); // anything that changed while we waited
          });
}

void StrataTile::scheduleUpdate() {
  if (m_registered && !m_updateTimer.isActive()) {
    m_updateTimer.start();
  }
}

void StrataTile::sendUpdate() {
  if (!m_registered) {
    return;
  }

  const QVariantMap tile = currentTile();
  const QVariantMap changed = Tile::changes(m_sent, tile);
  if (changed.isEmpty()) {
    return;
  }

  QDBusMessage msg = strataCall(QStringLiteral("Update"));
  msg << QString::fromLatin1(Tile::TILE_ID) << changed;

  auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(msg), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher]() {
    watcher->deleteLater();
    const QDBusPendingReply<> reply = *watcher;
    if (reply.isError()) {
      qWarning() << "Strata tile: Update failed:" << reply.error().name()
                 << reply.error().message();
    }
  });

  m_sent = tile;
}

bool StrataTile::fromStrata(const QDBusMessage &msg) const {
  return !m_strataOwner.isEmpty() && msg.service() == m_strataOwner;
}

void StrataTile::onActionSignal(const QDBusMessage &msg) {
  const QList<QVariant> args = msg.arguments();
  if (!fromStrata(msg) || args.size() != 3 ||
      args.at(0).toString() != QLatin1String(Tile::TILE_ID)) {
    return;
  }

  const QString action = args.at(1).toString();
  const QVariant value = args.at(2).value<QDBusVariant>().variant();
  qDebug() << "Strata tile action:" << action << value;

  if (action == QLatin1String("open")) {
    const bool open = value.toBool();
    m_session->setScanInterest(this, open);
    if (open) {
      m_scanTimeout.start();
    } else {
      m_scanTimeout.stop();
    }
    return;
  }

  if (action == QLatin1String("select")) {
    const QString item = value.toString();
    if (auto celsius = Tile::presetForItem(item)) {
      m_session->setTargetTemperature(*celsius);
    } else if (auto address = Tile::deviceForItem(item, m_session->devices())) {
      m_session->selectDevice(*address);
    }
  }
}

void StrataTile::onApprovalSignal(const QDBusMessage &msg) {
  const QList<QVariant> args = msg.arguments();
  if (!fromStrata(msg) || args.size() != 2 ||
      args.at(0).toString() != QLatin1String(Tile::TILE_ID)) {
    return;
  }
  qInfo() << "Strata tile approval:" << args.at(1).toString();
}
