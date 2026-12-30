#include "runner.h"
#include "level.h"
#include "shots.h"
#include <QCoreApplication>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QQmlComponent>
#include <QSocketNotifier>
#include <cstdio>
#ifndef Q_OS_WIN
#include <unistd.h>
#endif

QStringList Order::words() const {
  return {scene, QString::number(speed), lock ? QStringLiteral("1") : QStringLiteral("0"), play ? QStringLiteral("1") : QStringLiteral("0"),
          QString::number(interactive), lockCommand};
}
Order Order::read(const QStringList &w) {
  Order o;
  if (w.size() < 6) return o;
  if (w[0] == u"rain" || w[0] == u"worms") o.scene = w[0];
  o.speed = qBound(0.25, w[1].toDouble(), 16.0);
  o.lock = w[2] != u"0";
  o.play = w[3] == u"1";
  o.interactive = qMax(0.0, w[4].toDouble());
  o.lockCommand = w[5];
  return o;
}

Runner::Runner(const Order &order, QObject *parent) : QObject(parent), m_order(order), m_platform(Platform::make(this)) {
  // Tests: never locks, tells the log what goes on. WARP runs the scene's clock faster.
  m_test = qEnvironmentVariable("IDLESCENES_TEST") == u"1";
  connect(m_platform, &Platform::lockDone, this, &Runner::lockDone);
  m_engine.addImageProvider(QStringLiteral("shot"), new Shots);
  // A sign of life every 2 s, from the thread that would be the one to hang.
  m_beat.setInterval(2000);
  connect(&m_beat, &QTimer::timeout, this, [] { fputs(".\n", stdout); fflush(stdout); });
  m_beat.start();
  hear();
}

// The process that started this one says "leave" on stdin when the scene has to end.
void Runner::hear() {
#ifndef Q_OS_WIN
  if (qEnvironmentVariable("IDLESCENES_CHILD") != u"1") return;
  auto *in = new QSocketNotifier(STDIN_FILENO, QSocketNotifier::Read, this);
  connect(in, &QSocketNotifier::activated, this, [this, in] {
    char buf[64];
    const auto n = ::read(STDIN_FILENO, buf, sizeof buf);
    if (n <= 0) in->setEnabled(false);        // whoever started this is gone; carry on alone
    else leave();
  });
#endif
}

void Runner::begin() {
  const auto screens = QGuiApplication::screens();
  m_platform->capture(screens, [this, screens](const Platform::Pictures &got) {
    QQmlComponent run(&m_engine, QUrl(QStringLiteral("qrc:/qt/qml/IdleScenes/qml/Run.qml")));
    m_run.reset(run.createWithInitialProperties({
      {QStringLiteral("host"), QVariant::fromValue(this)}, {QStringLiteral("scene"), m_order.scene}, {QStringLiteral("speed"), m_order.speed},
      {QStringLiteral("locks"), m_order.lock && !m_test}, {QStringLiteral("play"), m_order.play}, {QStringLiteral("interactiveMinutes"), m_order.interactive},
      {QStringLiteral("test"), m_test}, {QStringLiteral("warp"), qMax(1.0, qEnvironmentVariable("IDLESCENES_WARP").toDouble())},
      {QStringLiteral("demo"), m_test && qEnvironmentVariable("IDLESCENES_DEMO") == u"1"}}));
    m_stage = std::make_unique<QQmlComponent>(&m_engine, QUrl(QStringLiteral("qrc:/qt/qml/IdleScenes/qml/Stage.qml")));
    if (!m_run || !m_stage->isReady()) {
      qWarning().noquote() << run.errorString() << m_stage->errorString();
      return quit(4);
    }
    const auto now = QGuiApplication::screens();
    for (QScreen *s : now) show(s, got.value(s));
    if (m_windows.isEmpty()) return quit(4);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this](QScreen *s) { show(s, {}); });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen *s) { if (auto *w = m_windows.take(s)) w->deleteLater(); });
    connect(qGuiApp, &QGuiApplication::focusWindowChanged, this, &Runner::focusChanged);
    m_away.setInterval(700);
    m_away.setSingleShot(true);
    connect(&m_away, &QTimer::timeout, this, [this] {
      if (QGuiApplication::focusWindow()) return;
      // Something else has the keyboard, and it did not come back when asked for. If that
      // is the lock screen there is nothing left to do here; anything else may be the
      // desktop itself (another workspace), and that must not lie open.
      m_platform->isLocked() ? quit() : leave();
    });
  });
}

void Runner::show(QScreen *screen, const QImage &shot) {
  const QSize size = screen->size();   // what the scenes count in
  QJsonObject info{{QStringLiteral("name"), screen->name()}, {QStringLiteral("w"), size.width()}, {QStringLiteral("h"), size.height()},
                   {QStringLiteral("holes"), QJsonArray()}};
  const int top = qMax(0, screen->availableGeometry().top() - screen->geometry().top());
  info[QStringLiteral("top")] = top;
  int gw = qRound(size.width() / double(level::Cell)), gh = qRound(size.height() / double(level::Cell));
  if (!shot.isNull()) {
    const QString id = QString::number(m_shown++);
    info[QStringLiteral("shot")] = Shots::keep(id + QStringLiteral("/shot"), shot);
    if (m_order.scene != u"worms") {       // the worms read the picture for themselves
      const auto plan = level::plan(shot.scaled(gw, gh, Qt::IgnoreAspectRatio, Qt::SmoothTransformation), m_order.scene == u"rain", top ? top / level::Cell + 1 : 0);
      const QJsonObject more = plan.json();
      for (auto it = more.begin(); it != more.end(); ++it) info[it.key()] = it.value();
      info[QStringLiteral("backdrop")] = Shots::keep(id + QStringLiteral("/plain"), plan.plain);
      info[QStringLiteral("fog")] = Shots::keep(id + QStringLiteral("/fog"), plan.fog);
    }
  }
  if (!info.contains(QStringLiteral("gw")) || info[QStringLiteral("gw")].toInt() < 8) { info[QStringLiteral("gw")] = gw; info[QStringLiteral("gh")] = gh; }
  auto *w = qobject_cast<QQuickWindow *>(m_stage->createWithInitialProperties({
    {QStringLiteral("run"), QVariant::fromValue(m_run.get())},
    {QStringLiteral("plan"), QString::fromUtf8(QJsonDocument(info).toJson(QJsonDocument::Compact))}}));
  if (!w) { qWarning().noquote() << m_stage->errorString(); return; }
  m_windows.insert(screen, w);
  w->setScreen(screen);
  w->setGeometry(screen->geometry());
  w->showFullScreen();
  if (screen == QGuiApplication::primaryScreen()) w->requestActivate();
}

void Runner::focusChanged() {
  if (QGuiApplication::focusWindow()) { m_hadFocus = true; m_away.stop(); return; }
  if (!m_hadFocus || m_test || m_run->property("leaving").toBool()) return;
  if (!m_windows.isEmpty()) { auto *w = m_windows.begin().value(); w->raise(); w->requestActivate(); }
  m_away.start();
}

void Runner::leave() {
  if (m_run) QMetaObject::invokeMethod(m_run.get(), "leave");
  else quit();
}
void Runner::lock() { m_platform->lock(m_order.lockCommand); }
void Runner::dropPicture(const QString &address) { Shots::drop(address); }
void Runner::quit(int code) { QCoreApplication::exit(code); }
