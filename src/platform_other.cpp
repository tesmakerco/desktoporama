// The least a system has to offer: Qt's own screen capture, which works on Windows and
// X11. No idle start and no lock, and the app says so. The starting point for a new system.
#include "platform.h"
#include <QPixmap>
#include <QTimer>

namespace {
class Other : public Platform {
public:
  using Platform::Platform;
  void capture(const QList<QScreen *> &screens, std::function<void(Pictures)> done) override {
    Pictures out;
    for (QScreen *s : screens) if (const QImage im = s->grabWindow(0).toImage(); !im.isNull()) out.insert(s, im);
    done(out);
  }
  void watchIdle(int) override {}
  bool canWatchIdle() const override { return false; }
  void lock(const QString &) override { QTimer::singleShot(0, this, [this] { emit lockDone(false); }); }
  QString lockWay(const QString &) const override { return {}; }
  bool isLocked() const override { return false; }
  bool onBattery() const override { return false; }
  bool setAutostart(bool) override { return false; }
};
}
Platform *Platform::make(QObject *parent) { return new Other(parent); }
