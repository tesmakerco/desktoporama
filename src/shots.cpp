#include "shots.h"
#include <QHash>
#include <QMutex>

namespace {
QMutex lock;   // QML may load from a thread of its own
QHash<QString, QImage> kept;
const QString Prefix = QStringLiteral("image://shot/");
}

QImage Shots::requestImage(const QString &id, QSize *size, const QSize &) {
  const QImage im = get(Prefix + id);
  if (size) *size = im.size();
  return im;
}
QString Shots::keep(const QString &id, const QImage &im) {
  if (im.isNull()) return {};
  QMutexLocker hold(&lock);
  kept.insert(Prefix + id, im);
  return Prefix + id;
}
QImage Shots::get(const QString &address) {
  QMutexLocker hold(&lock);
  return kept.value(address);
}
void Shots::drop(const QString &address) {
  QMutexLocker hold(&lock);
  kept.remove(address);
}
QString Shots::path(const QUrl &url) { return url.scheme() == u"qrc" ? u':' + url.path() : url.toLocalFile(); }
