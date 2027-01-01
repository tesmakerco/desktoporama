#include "app.h"
#include "runner.h"
#include <QApplication>
#include <QLocalSocket>
#include <QMenu>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QSystemTrayIcon>

namespace {
constexpr int Hung = 40000;   // ms without a sign of life before a scene counts as hung
QString doorName() {
  // in the user's own runtime folder where there is one, so nobody else can knock
  const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
  return dir.isEmpty() ? QStringLiteral("idlescenes-") + qEnvironmentVariable("USERNAME") : dir + QStringLiteral("/idlescenes.sock");
}
}

App::App(QObject *parent)
    : QObject(parent), m_settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("idlescenes"), QStringLiteral("idlescenes")), m_platform(Platform::make(this)) {
  connect(m_platform, &Platform::idle, this, [this] {
    if (running() || m_platform->isLocked() || (!onBattery() && m_platform->onBattery())) return;
    launch(scene(), false);
  });
  connect(&m_scene, &QProcess::finished, this, &App::ended);
  connect(&m_scene, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
    if (e != QProcess::FailedToStart) return;
    emit runningChanged();
    if (m_once) QCoreApplication::exit(1);
  });
  connect(&m_scene, &QProcess::readyReadStandardOutput, this, [this] { m_scene.readAllStandardOutput(); m_heard.restart(); });
  m_pulse.setInterval(5000);
  connect(&m_pulse, &QTimer::timeout, this, [this] { if (running() && m_heard.elapsed() > Hung) m_scene.kill(); });
}

App::~App() {
  m_scene.disconnect(this);
  if (running()) { m_scene.write("leave\n"); if (!m_scene.waitForFinished(15000)) m_scene.kill(); }
}

bool App::tell(const QByteArray &word) {
  QLocalSocket s;
  s.connectToServer(doorName());
  if (!s.waitForConnected(500)) return false;
  s.write(word + '\n');
  return s.waitForBytesWritten(1000);
}

bool App::begin(Mode mode, const QString &scene) {
  m_door.setSocketOptions(QLocalServer::UserAccessOption);
  if (!m_door.listen(doorName())) { QLocalServer::removeServer(doorName()); m_door.listen(doorName()); }
  connect(&m_door, &QLocalServer::newConnection, this, [this] {
    while (QLocalSocket *s = m_door.nextPendingConnection()) {
      connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
      connect(s, &QLocalSocket::readyRead, this, [this, s] { while (s->canReadLine()) word(s->readLine(64).trimmed()); });
    }
  });
  if (mode == StartNow) { m_once = true; launch(scene.isEmpty() ? this->scene() : scene, true); return true; }
  watch();
  tray();
  if (mode == Background) {
    // nothing to wait for: do not sit there for no reason
    return idleStart() && canIdle();
  }
  openWindow();
  return !m_engine.rootObjects().isEmpty();
}

void App::word(const QByteArray &w) {
  if (w == "show") openWindow();
  else if (w == "stop") stop();
  else if (w.startsWith("start")) {
    const QString s = QString::fromLatin1(w.mid(6));
    launch(s.isEmpty() ? scene() : s, true);
  }
}

void App::set(const char *key, const QVariant &v) {
  m_settings.setValue(QLatin1String(key), v);
  m_settings.sync();
  emit changed();
}

void App::setIdleStart(bool v) {
  set("idleStart", v);
  m_platform->setAutostart(v);
  watch();
  tray();
}

void App::watch() {
  static const int minute = qEnvironmentVariableIntegerValue("IDLESCENES_MINUTE").value_or(60000);   // shorter in tests
  m_platform->watchIdle(idleStart() ? idleMinutes() * minute : 0);
}

void App::start() {
  m_reopen = false;
  for (QObject *o : m_engine.rootObjects())
    if (auto *w = qobject_cast<QQuickWindow *>(o); w && w->isVisible()) { w->hide(); m_reopen = true; }
  // out of the picture before it is taken
  QTimer::singleShot(500, this, [this] { launch(scene(), true); });
}

void App::stop() { if (running()) m_scene.write("leave\n"); }

void App::launch(const QString &scene, bool play) {
  if (running()) return;
  Order o;
  o.scene = scene;
  o.speed = speed();
  o.lock = m_locks = lockOnExit();
  o.play = play;
  o.interactive = value("interactiveMinutes", 2).toDouble();
  o.lockCommand = lockCommand();
  auto env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("IDLESCENES_CHILD"), QStringLiteral("1"));
  m_scene.setProcessEnvironment(env);
  m_scene.setProcessChannelMode(QProcess::ForwardedErrorChannel);
  m_heard.start();
  m_pulse.start();
  m_scene.start(QCoreApplication::applicationFilePath(), QStringList{QStringLiteral("--run")} + o.words());
  emit runningChanged();
}

void App::ended(int code, QProcess::ExitStatus how) {
  m_pulse.stop();
  emit runningChanged();
  const auto after = [this] {
    if (m_once) QCoreApplication::exit(0);
    else if (std::exchange(m_reopen, false)) openWindow();
  };
  // It locks as it leaves. If it crashed or hung it never got to that, so do it here.
  if (m_locks && (how == QProcess::CrashExit || code != 0) && qEnvironmentVariable("IDLESCENES_TEST") != u"1") {
    connect(m_platform, &Platform::lockDone, this, after, Qt::SingleShotConnection);
    m_platform->lock(lockCommand());
  } else after();
}

void App::openWindow() {
  if (m_engine.rootObjects().isEmpty()) {
    m_engine.rootContext()->setContextProperty(QStringLiteral("app"), this);
    m_engine.load(QUrl(QStringLiteral("qrc:/qt/qml/IdleScenes/qml/Settings.qml")));
  }
  for (QObject *o : m_engine.rootObjects())
    if (auto *w = qobject_cast<QQuickWindow *>(o)) { w->show(); w->raise(); w->requestActivate(); }
}

void App::windowClosed() {
  if (!idleStart() || !canIdle()) QCoreApplication::quit();
}

void App::tray() {
  if (!idleStart() || !QSystemTrayIcon::isSystemTrayAvailable()) { if (m_tray) m_tray->hide(); return; }
  if (!m_tray) {
    m_menu = new QMenu;
    connect(this, &QObject::destroyed, m_menu, &QObject::deleteLater);
    m_menu->addAction(tr("Start now"), this, &App::start);
    m_menu->addAction(tr("Settings"), this, &App::openWindow);
    m_menu->addSeparator();
    m_menu->addAction(tr("Quit"), qApp, &QCoreApplication::quit);
    m_tray = new QSystemTrayIcon(QApplication::windowIcon(), this);
    m_tray->setToolTip(QStringLiteral("Desktoporama"));
    m_tray->setContextMenu(m_menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) { if (r == QSystemTrayIcon::Trigger) openWindow(); });
  }
  m_tray->show();
}
