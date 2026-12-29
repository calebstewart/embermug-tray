#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>
#include <memory>

#include "background.h"
#include "connectionmanager.h"
#include "devicemonitor.h"
#include "mugsession.h"
#include "notifier.h"
#include "stratatile.h"
#include "trayfrontend.h"

int main(int argc, char *argv[]) {
  // Qt picks its Bluetooth LE backend from the bluetoothd version, which it
  // finds through /proc/<pid>. In a sandbox with its own PID namespace that
  // fails, and Qt falls back to raw Bluetooth sockets, which need the host's
  // network namespace: scanning works, but connecting does not. Name a version
  // so that Qt uses BlueZ over D-Bus. For the central role it only has to be at
  // least 5.42, not match the installed BlueZ. Qt caches the version, so this
  // must come before any use of Qt Bluetooth.
  if (qEnvironmentVariableIsEmpty("BLUETOOTH_FORCE_DBUS_LE_VERSION")) {
    qputenv("BLUETOOTH_FORCE_DBUS_LE_VERSION", "5.64");
  }

  QApplication app(argc, argv);
  QApplication::setOrganizationName(QStringLiteral("embermug"));
  QApplication::setApplicationName(QStringLiteral("tray"));
  QApplication::setApplicationVersion(QStringLiteral("0.2.0"));
  QApplication::setQuitOnLastWindowClosed(false);

  QCommandLineParser parser;
  parser.setApplicationDescription(
      QStringLiteral("Control an Ember Mug from the system tray or Strata."));
  parser.addHelpOption();
  parser.addVersionOption();
  const QCommandLineOption frontendOption(
      QStringLiteral("frontend"),
      QStringLiteral("Where to show the mug: tray, strata or both."),
      QStringLiteral("frontend"), QStringLiteral("tray"));
  const QCommandLineOption appIdOption(
      QStringLiteral("app-id"),
      QStringLiteral("App id (and bus name) of the Strata tile."),
      QStringLiteral("id"), QString::fromLatin1(StrataTile::DEFAULT_APP_ID));
  parser.addOption(frontendOption);
  parser.addOption(appIdOption);
  parser.process(app);

  const QString frontend = parser.value(frontendOption);
  const bool wantTray = frontend == QLatin1String("tray") ||
                        frontend == QLatin1String("both");
  const bool wantStrata = frontend == QLatin1String("strata") ||
                          frontend == QLatin1String("both");
  if (!wantTray && !wantStrata) {
    qCritical() << "Unknown --frontend" << frontend
                << "(expected tray, strata or both)";
    return 2;
  }

  qInfo() << "embermug-tray started, frontend:" << frontend;

  DeviceMonitor monitor;
  ConnectionManager connectionManager;
  MugSession session(&monitor, &connectionManager);

  // One notifier whichever frontends run, so each notice is sent once.
  Notifier notifier;
  QObject::connect(&session, &MugSession::notice, &notifier, &Notifier::show);

  std::unique_ptr<TrayFrontend> tray;
  if (wantTray) {
    tray = std::make_unique<TrayFrontend>(&session);
    tray->show();
    qInfo() << "System tray icon created";
  }

  std::unique_ptr<StrataTile> tile;
  if (wantStrata) {
    tile = std::make_unique<StrataTile>(&session, parser.value(appIdOption));
    if (!tile->start() && !wantTray) {
      return 1;
    }
  }

  if (Background::isSandboxed()) {
    Background::request(&app);
  }

  session.start();

  return QApplication::exec();
}
