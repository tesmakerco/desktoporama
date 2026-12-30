#pragma once
#include "platform.h"
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTimer>
#include <memory>

// What one run of a scene is started with.
struct Order {
  QString scene = QStringLiteral("snow");
  double speed = 1;
  bool lock = true;          // lock the computer when somebody leaves
  bool play = false;         // interactive at once (started by hand)
  double interactive = 2;    // else: minutes until it is
  QString lockCommand;
  QStringList words() const;                      // as arguments of `--run`
  static Order read(const QStringList &words);
};

// The scene itself, in a process of its own: takes the pictures, puts a window on every
// screen, and is gone when somebody leaves. Should it crash or hang, the process that
// started it (app.cpp) locks the computer.
class Runner : public QObject {
  Q_OBJECT
public:
  Runner(const Order &order, QObject *parent = nullptr);
  void begin();
  Q_INVOKABLE void lock();                  // answered by lockDone
  Q_INVOKABLE void quit(int code = 0);
  Q_INVOKABLE void dropPicture(const QString &address);
signals:
  void lockDone(bool ok);
private:
  void show(QScreen *screen, const QImage &shot);
  void hear();
  void focusChanged();
  void leave();

  Order m_order;
  Platform *m_platform;
  QQmlEngine m_engine;
  std::unique_ptr<QObject> m_run;           // Run.qml: the clock and what all windows share
  std::unique_ptr<QQmlComponent> m_stage;
  QHash<QScreen *, QQuickWindow *> m_windows;
  QTimer m_beat, m_away;
  bool m_test = false, m_hadFocus = false;
  int m_shown = 0;
};
