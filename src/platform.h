#pragma once
#include <QHash>
#include <QImage>
#include <QObject>
#include <QScreen>
#include <functional>

// Everything that differs from one system to the next. A new system is one new file that
// makes one of these (see platform_linux.cpp; platform_other.cpp is the least that works).
class Platform : public QObject {
  Q_OBJECT
public:
  using QObject::QObject;
  using Pictures = QHash<QScreen *, QImage>;
  static Platform *make(QObject *parent);

  // Pictures of the screens as they are now. A screen that could not be had is left out.
  // Nothing may be left on disk. `done` is called once, maybe much later (a first-time
  // permission question).
  virtual void capture(const QList<QScreen *> &screens, std::function<void(Pictures)> done) = 0;

  // idle() once nobody has touched the computer for `ms` and nothing (a film) asks for the
  // screen to stay on, where that can be told (not on X11 without GNOME); again after the
  // next time somebody has. 0 stops watching.
  virtual void watchIdle(int ms) = 0;
  virtual bool canWatchIdle() const = 0;

  // Lock the computer. lockDone(true) only when it is known, or well vouched for, that it
  // took. `command` is what the user has asked for instead of the usual ways, or empty.
  virtual void lock(const QString &command) = 0;
  virtual QString lockWay(const QString &command) const = 0;   // for people to read; empty: none found
  virtual bool isLocked() const = 0;                           // false when it cannot be told

  virtual bool onBattery() const = 0;
  virtual bool setAutostart(bool on) = 0;   // start with the session, as `--background`

signals:
  void idle();
  void lockDone(bool ok);
};
