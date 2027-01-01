// Linux: Wayland (Hyprland, Sway, KDE, COSMIC, GNOME) and X11.
#include "platform.h"
#include "ext-idle-notify-v1-client-protocol.h"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QWindow>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <memory>
#ifdef HAVE_XSS
#include <xcb/screensaver.h>
#endif

namespace {
QString program(const QString &name) { return QStandardPaths::findExecutable(name); }
bool onBus(const QString &name) {
  auto *i = QDBusConnection::sessionBus().interface();
  return i && i->isServiceRegistered(name);
}
bool wayland() { return QGuiApplication::platformName().startsWith(u"wayland"); }

// ---- screen capture ----------------------------------------------------------------

// Waits for one answer of the desktop portal, then goes.
class PortalShot : public QObject {
  Q_OBJECT
public:
  PortalShot(QObject *parent, std::function<void(QImage)> done) : QObject(parent), m_done(std::move(done)) {
    auto bus = QDBusConnection::sessionBus();
    const QString token = QStringLiteral("idlescenes%1").arg(QRandomGenerator::global()->generate());
    const QString path = QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(bus.baseService().mid(1).replace(u'.', u'_'), token);
    // listen first: the answer can be quicker than the reply to the call
    bus.connect(QStringLiteral("org.freedesktop.portal.Desktop"), path, QStringLiteral("org.freedesktop.portal.Request"),
                QStringLiteral("Response"), this, SLOT(answer(uint, QVariantMap)));
    auto call = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
                                               QStringLiteral("org.freedesktop.portal.Screenshot"), QStringLiteral("Screenshot"));
    call << QString() << QVariantMap{{QStringLiteral("handle_token"), token}, {QStringLiteral("interactive"), false}};
    m_asked = QDateTime::currentDateTime();
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] { if (w->isError()) finish({}); });
    QTimer::singleShot(60000, this, [this] { finish({}); });   // long: the first time it asks the user
  }
public slots:
  void answer(uint code, const QVariantMap &result) {
    const QString file = QUrl(result.value(QStringLiteral("uri")).toString()).toLocalFile();
    QImage im;
    if (code == 0 && !file.isEmpty()) {
      im.load(file);
      // The portal only hands over files. Take it away if it was made since we asked. A file that was there
      // before stays, even if it changed just now; so do links, and files whose age is not known.
      const QFileInfo made(file);
      const QDateTime born = made.birthTime();
      if (made.isFile() && !made.isSymLink() && born.isValid() && born >= m_asked.addMSecs(-50)) QFile::remove(file);
    }
    finish(im);
  }
private:
  void finish(const QImage &im) {
    if (!m_done) return;
    std::exchange(m_done, nullptr)(im);
    deleteLater();
  }
  std::function<void(QImage)> m_done;
  QDateTime m_asked;
};

// One picture of the whole desktop, cut into screens.
Platform::Pictures cut(const QImage &all, const QList<QScreen *> &screens) {
  Platform::Pictures out;
  if (all.isNull() || screens.isEmpty()) return out;
  QRect whole;
  for (QScreen *s : QGuiApplication::screens()) whole |= s->geometry();
  const double k = double(all.width()) / whole.width();
  for (QScreen *s : screens) {
    const QRect g = s->geometry().translated(-whole.topLeft());
    const QRect r = QRect(qRound(g.x() * k), qRound(g.y() * k), qRound(g.width() * k), qRound(g.height() * k)) & all.rect();
    if (r.width() > 64 && r.height() > 64) out.insert(s, all.copy(r));
  }
  return out;
}

// ---- idle: the compositor tells (Hyprland, Sway, KDE 6, COSMIC) ----------------------

struct IdleNotify {
  ext_idle_notifier_v1 *notifier = nullptr;
  ext_idle_notification_v1 *note = nullptr;
  std::function<void()> fired;
};
const wl_registry_listener registryListener = {
  [](void *data, wl_registry *r, uint32_t name, const char *iface, uint32_t) {
    if (!strcmp(iface, ext_idle_notifier_v1_interface.name))
      static_cast<IdleNotify *>(data)->notifier = static_cast<ext_idle_notifier_v1 *>(wl_registry_bind(r, name, &ext_idle_notifier_v1_interface, 1));
  },
  [](void *, wl_registry *, uint32_t) {}};
const ext_idle_notification_v1_listener noteListener = {
  [](void *data, ext_idle_notification_v1 *) { static_cast<IdleNotify *>(data)->fired(); },
  [](void *, ext_idle_notification_v1 *) {}};

class Linux : public Platform {
  Q_OBJECT
public:
  explicit Linux(QObject *parent) : Platform(parent) {
    if (auto *w = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
      // Qt reads the connection; what is bound here is answered on its own queue
      m_registry = wl_display_get_registry(w->display());
      wl_registry_add_listener(m_registry, &registryListener, &m_notify);
      wl_display_roundtrip(w->display());
    }
    m_notify.fired = [this] { emit idle(); };
    m_poll.setInterval(5000);
    connect(&m_poll, &QTimer::timeout, this, &Linux::poll);
    m_locking.setInterval(100);
    connect(&m_locking, &QTimer::timeout, this, &Linux::lockStep);
  }
  ~Linux() override { watchIdle(0); }

  void capture(const QList<QScreen *> &screens, std::function<void(Pictures)> done) override {
    if (!wayland()) {
      Pictures out;
      for (QScreen *s : screens) if (const QImage im = s->grabWindow(0).toImage(); !im.isNull()) out.insert(s, im);
      return done(out);
    }
    auto portal = [this, screens, done] { new PortalShot(this, [screens, done](const QImage &im) { done(cut(im, screens)); }); };
    const QString grim = program(QStringLiteral("grim"));
    if (grim.isEmpty()) return portal();
    // grim, straight into memory: one picture per screen, nothing on disk
    struct Job { Pictures got; qsizetype left; };
    auto job = std::make_shared<Job>(Job{{}, screens.size()});
    for (QScreen *s : screens) {
      auto *p = new QProcess(this);
      auto end = [=] {
        if (p->property("over").toBool()) return;
        p->setProperty("over", true);
        if (p->exitStatus() == QProcess::NormalExit && p->exitCode() == 0) {
          const QImage im = QImage::fromData(p->readAllStandardOutput(), "ppm");
          if (!im.isNull() && QGuiApplication::screens().contains(s)) job->got.insert(s, im);
        }
        p->deleteLater();
        if (--job->left == 0) job->got.isEmpty() ? portal() : done(job->got);   // KDE and GNOME have no grim
      };
      connect(p, &QProcess::finished, this, end);
      connect(p, &QProcess::errorOccurred, this, [=](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) end(); });
      QTimer::singleShot(10000, p, [p] { p->kill(); });
      p->setStandardErrorFile(QProcess::nullDevice());
      p->start(grim, {QStringLiteral("-o"), s->name(), QStringLiteral("-t"), QStringLiteral("ppm"), QStringLiteral("-")});
    }
  }

  // ---- idle ---------------------------------------------------------------------------
  bool canWatchIdle() const override { return m_notify.notifier || idleFor() >= 0; }
  void watchIdle(int ms) override {
    m_wait = ms;
    m_fired = false;
    m_poll.stop();
    if (m_notify.note) { ext_idle_notification_v1_destroy(m_notify.note); m_notify.note = nullptr; }
    if (ms <= 0) return;
    auto *w = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (m_notify.notifier && w && w->seat()) {
      m_notify.note = ext_idle_notifier_v1_get_idle_notification(m_notify.notifier, uint32_t(ms), w->seat());
      ext_idle_notification_v1_add_listener(m_notify.note, &noteListener, &m_notify);
      wl_display_flush(w->display());
    } else m_poll.start();
  }

  // ---- lock ---------------------------------------------------------------------------
  QString lockWay(const QString &command) const override {
    const auto list = ways(command);
    return list.isEmpty() ? QString() : list.first().label;
  }
  void lock(const QString &command) override {
    if (m_locking.isActive()) return;
    m_ways = ways(command);
    m_vouched = false;
    if (m_ways.isEmpty()) { QTimer::singleShot(0, this, [this] { emit lockDone(false); }); return; }
    nextWay();
    m_locking.start();
  }
  bool isLocked() const override {
    if (QStandardPaths::findExecutable(QStringLiteral("loginctl")).isEmpty()) return false;
    auto call = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1/session/auto"),
                                               QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    call << QStringLiteral("org.freedesktop.login1.Session") << QStringLiteral("LockedHint");
    const QDBusReply<QVariant> r = QDBusConnection::systemBus().call(call, QDBus::Block, 1000);
    return r.isValid() && r.value().toBool();
  }

  // ---- the rest -----------------------------------------------------------------------
  bool onBattery() const override {
    bool battery = false;
    const QDir dir(QStringLiteral("/sys/class/power_supply"));
    auto word = [&](const QString &name, const char *what) {
      QFile f(dir.filePath(name) + u'/' + QLatin1String(what));
      return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()).trimmed() : QString();
    };
    for (const QString &name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
      const QString type = word(name, "type");
      if ((type == u"Mains" || type == u"USB") && word(name, "online") == u"1") return false;
      // a mouse has a battery too, but that one powers a device, not the computer
      if (type == u"Battery" && word(name, "scope") != u"Device") battery = true;
    }
    return battery;
  }
  bool setAutostart(bool on) override {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/autostart");
    const QString path = dir + QStringLiteral("/idlescenes.desktop");
    if (!on) return !QFile::exists(path) || QFile::remove(path);
    QString exe = qEnvironmentVariable("APPIMAGE", QCoreApplication::applicationFilePath());
    exe.replace(u'\\', QStringLiteral("\\\\")).replace(u'"', QStringLiteral("\\\"")).replace(u'%', QStringLiteral("%%"));
    QFile f(path);
    if (!QDir().mkpath(dir) || !f.open(QIODevice::WriteOnly)) return false;
    return f.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=Desktoporama\nExec=\"%1\" --background\nIcon=idlescenes\n").arg(exe).toUtf8()) > 0;
  }

private:
  // Milliseconds since the last touch, for desktops where it has to be asked for. -1: no telling.
  qint64 idleFor() const {
    if (onBus(QStringLiteral("org.gnome.Mutter.IdleMonitor"))) {
      auto call = QDBusMessage::createMethodCall(QStringLiteral("org.gnome.Mutter.IdleMonitor"), QStringLiteral("/org/gnome/Mutter/IdleMonitor/Core"),
                                                 QStringLiteral("org.gnome.Mutter.IdleMonitor"), QStringLiteral("GetIdletime"));
      const QDBusReply<qulonglong> r = QDBusConnection::sessionBus().call(call, QDBus::Block, 1000);
      if (r.isValid()) return qint64(r.value());
    }
#ifdef HAVE_XSS
    if (auto *x = qGuiApp->nativeInterface<QNativeInterface::QX11Application>()) {
      xcb_connection_t *c = x->connection();
      const auto *ext = xcb_get_extension_data(c, &xcb_screensaver_id);
      if (!ext || !ext->present) return -1;
      auto *r = xcb_screensaver_query_info_reply(c, xcb_screensaver_query_info(c, xcb_setup_roots_iterator(xcb_get_setup(c)).data->root), nullptr);
      if (!r) return -1;
      const qint64 ms = r->ms_since_user_input;
      free(r);
      return ms;
    }
#endif
    return -1;
  }
  // Does something ask for the screen to stay on (8, in GNOME's numbers)?
  bool held() const {
    if (!onBus(QStringLiteral("org.gnome.SessionManager"))) return false;
    auto call = QDBusMessage::createMethodCall(QStringLiteral("org.gnome.SessionManager"), QStringLiteral("/org/gnome/SessionManager"),
                                               QStringLiteral("org.gnome.SessionManager"), QStringLiteral("IsInhibited"));
    call << 8u;
    const QDBusReply<bool> r = QDBusConnection::sessionBus().call(call, QDBus::Block, 1000);
    return r.isValid() && r.value();
  }
  void poll() {
    const qint64 ms = idleFor();
    if (ms < m_wait) { m_fired = false; return; }
    if (m_fired || held()) return;
    m_fired = true;
    emit idle();
  }

  struct Way {
    QString label;
    std::function<void(Linux *)> go;
    bool stays = false;     // the program runs for as long as the screen is locked
  };
  // What there is to lock with here, best first.
  QList<Way> ways(const QString &command) const {
    QList<Way> out;
    auto run = [](const QStringList &words) {
      return [words](Linux *me) {
        // on its own: it must outlive this app
        QProcess p;
        p.setProgram(words.first());
        p.setArguments(words.mid(1));
        p.setStandardOutputFile(QProcess::nullDevice());
        p.setStandardErrorFile(QProcess::nullDevice());
        if (!p.startDetached(&me->m_locker)) me->m_locker = 0;
      };
    };
    if (const QStringList words = QProcess::splitCommand(command); !words.isEmpty()) { out.append({words.first(), run(words), true}); return out; }
    struct Service { const char *name, *path, *label; };
    for (const Service &s : {Service{"org.gnome.ScreenSaver", "/org/gnome/ScreenSaver", "the GNOME lock screen"},
                             Service{"org.cinnamon.ScreenSaver", "/org/cinnamon/ScreenSaver", "the Cinnamon lock screen"},
                             Service{"org.mate.ScreenSaver", "/org/mate/ScreenSaver", "the MATE lock screen"},
                             Service{"org.xfce.ScreenSaver", "/org/xfce/ScreenSaver", "the Xfce lock screen"},
                             Service{"org.kde.screensaver", "/ScreenSaver", "the KDE lock screen"}}) {
      if (!onBus(QLatin1String(s.name))) continue;
      const bool kde = !strcmp(s.name, "org.kde.screensaver");
      const QString name = QLatin1String(s.name), path = QLatin1String(s.path), iface = kde ? QStringLiteral("org.freedesktop.ScreenSaver") : name;
      out.append({QLatin1String(s.label), [name, path, iface](Linux *me) {
        auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(name, path, iface, QStringLiteral("Lock")), 5000), me);
        connect(w, &QDBusPendingCallWatcher::finished, me, [me, w] { if (!w->isError()) me->m_vouched = true; w->deleteLater(); });
      }});
    }
    for (const QStringList &words : {QStringList{QStringLiteral("omarchy-system-lock")}, {QStringLiteral("hyprlock")}, {QStringLiteral("swaylock")},
                                     {QStringLiteral("gtklock")}, {QStringLiteral("waylock")}})
      if (wayland() && !program(words.first()).isEmpty()) out.append({words.first(), run(words), words.first() != u"omarchy-system-lock"});
    // These say yes whether or not anything listens, so they only count if the lock is seen.
    if (!program(QStringLiteral("loginctl")).isEmpty()) out.append({QStringLiteral("loginctl"), run({QStringLiteral("loginctl"), QStringLiteral("lock-session")})});
    if (!wayland() && !program(QStringLiteral("xdg-screensaver")).isEmpty()) out.append({QStringLiteral("xdg-screensaver"), run({QStringLiteral("xdg-screensaver"), QStringLiteral("lock")})});
    return out;
  }
  void nextWay() {
    m_way = m_ways.takeFirst();
    m_since.start();
    m_lost = -1;
    m_locker = 0;
    m_hadFocus = QGuiApplication::focusWindow() != nullptr;
    m_way.go(this);
  }
  // A lock screen shows in one of three ways: the session says so, the keyboard is taken
  // from us, or the program that draws it is still there. Failing those, a desktop's own
  // lock service that answered without an error is believed (m_vouched).
  void lockStep() {
    const qint64 t = m_since.elapsed();
    if (QGuiApplication::focusWindow()) m_lost = -1;
    else if (m_lost < 0) m_lost = t;
    const bool taken = m_hadFocus && m_lost >= 0 && t - m_lost >= 400;
    const bool there = m_way.stays && m_locker > 0 && t >= 1500 && (kill(pid_t(m_locker), 0) == 0 || errno == EPERM);
    const bool said = t % 500 < 100 && isLocked();
    if (!(taken || there || said)) {
      // a program that should be on the screen by now and has ended is not going to be
      if (t < (m_way.stays ? 2000 : 5000)) return;
      if (!m_vouched && !m_ways.isEmpty()) return nextWay();
    }
    m_locking.stop();
    emit lockDone(taken || there || said || m_vouched);
  }

  IdleNotify m_notify;
  wl_registry *m_registry = nullptr;
  QTimer m_poll, m_locking;
  int m_wait = 0;
  bool m_fired = false;
  QList<Way> m_ways;
  Way m_way;
  QElapsedTimer m_since;
  qint64 m_locker = 0, m_lost = -1;
  bool m_hadFocus = false, m_vouched = false;
};
}  // namespace
Platform *Platform::make(QObject *parent) { return new Linux(parent); }
#include "platform_linux.moc"
