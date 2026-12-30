#pragma once
#include "platform.h"
#include <QElapsedTimer>
#include <QLocalServer>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QSettings>
#include <QTimer>
class QSystemTrayIcon;
class QMenu;

// The part that stays: settings, the wait for an idle computer, and an eye on the scene
// while one runs, which is a process of its own (runner.h).
class App : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString scene READ scene WRITE setScene NOTIFY changed)
  Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY changed)
  Q_PROPERTY(bool idleStart READ idleStart WRITE setIdleStart NOTIFY changed)
  Q_PROPERTY(int idleMinutes READ idleMinutes WRITE setIdleMinutes NOTIFY changed)
  Q_PROPERTY(bool onBattery READ onBattery WRITE setOnBattery NOTIFY changed)
  Q_PROPERTY(bool lockOnExit READ lockOnExit WRITE setLockOnExit NOTIFY changed)
  Q_PROPERTY(bool canIdle READ canIdle CONSTANT)
  Q_PROPERTY(QString lockWay READ lockWay NOTIFY changed)
  Q_PROPERTY(bool running READ running NOTIFY runningChanged)
public:
  explicit App(QObject *parent = nullptr);
  ~App() override;

  enum Mode { Window, Background, StartNow };
  bool begin(Mode mode, const QString &scene);   // false: could not
  static bool tell(const QByteArray &word);      // to the instance already running; false if there is none

  QString scene() const { return value("scene", QStringLiteral("snow")).toString(); }
  double speed() const { return qBound(0.25, value("speed", 1.0).toDouble(), 16.0); }
  bool idleStart() const { return value("idleStart", false).toBool(); }
  int idleMinutes() const { return qBound(1, value("idleMinutes", 5).toInt(), 120); }
  bool onBattery() const { return value("onBattery", false).toBool(); }
  bool lockOnExit() const { return value("lockOnExit", true).toBool(); }
  void setScene(const QString &v) { set("scene", v); }
  void setSpeed(double v) { set("speed", v); }
  void setIdleStart(bool v);
  void setIdleMinutes(int v) { set("idleMinutes", v); watch(); }
  void setOnBattery(bool v) { set("onBattery", v); }
  void setLockOnExit(bool v) { set("lockOnExit", v); }
  bool canIdle() const { return m_platform->canWatchIdle(); }
  QString lockWay() const { return m_platform->lockWay(lockCommand()); }
  bool running() const { return m_scene.state() != QProcess::NotRunning; }

  Q_INVOKABLE void start();         // from the settings window: it steps aside first
  Q_INVOKABLE void stop();
  Q_INVOKABLE void windowClosed();
signals:
  void changed();
  void runningChanged();
private:
  QVariant value(const char *key, const QVariant &other) const { return m_settings.value(QLatin1String(key), other); }
  void set(const char *key, const QVariant &v);
  QString lockCommand() const { return value("lockCommand", QString()).toString(); }
  void launch(const QString &scene, bool play);
  void ended(int code, QProcess::ExitStatus how);
  void watch();
  void openWindow();
  void tray();
  void word(const QByteArray &w);

  QSettings m_settings;
  Platform *m_platform;
  QQmlApplicationEngine m_engine;
  QLocalServer m_door;
  QProcess m_scene;
  QTimer m_pulse;
  QElapsedTimer m_heard;
  QSystemTrayIcon *m_tray = nullptr;
  QMenu *m_menu = nullptr;
  bool m_locks = false, m_once = false, m_reopen = false;
};
