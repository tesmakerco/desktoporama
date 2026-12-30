#pragma once
#include <QImage>
#include <QQuickImageProvider>
#include <QUrl>

// The pictures of the screen, in memory only. Scenes ask for them as image://shot/ID.
class Shots : public QQuickImageProvider {
public:
  Shots() : QQuickImageProvider(QQuickImageProvider::Image) {}
  QImage requestImage(const QString &id, QSize *size, const QSize &) override;
  // Keeps a picture and returns the address QML can load it from.
  static QString keep(const QString &id, const QImage &im);
  static QImage get(const QString &address);
  static void drop(const QString &address);
  // A qrc: or file: address as something QFile can open.
  static QString path(const QUrl &url);
};
