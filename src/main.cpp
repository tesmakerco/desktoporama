#include "app.h"
#include "level.h"
#include "runner.h"
#include <QApplication>
#include <QFile>
#include <QIcon>
#include <QJsonDocument>
#include <QQuickStyle>
#include <cstdio>
#ifndef Q_OS_WIN
#include <csignal>
#endif

namespace {
const char *Help = R"(idlescenes                       the settings window
idlescenes --start [SCENE]       start now: snow, rain or worms (the chosen one if left out)
idlescenes --stop                end a running scene
idlescenes --background          no window: wait until the computer is idle
)";

// For the tests: the level planned from a picture of one pixel a cell, as JSON.
int plan(const QStringList &a) {
  const auto got = level::plan(QImage(a.value(0)), a.value(1) == u"rain", a.value(2).toInt());
  if (a.size() > 3) { got.plain.save(a[3] + QStringLiteral(".plain.png")); got.fog.save(a[3] + QStringLiteral(".fog.png")); }
  puts(QJsonDocument(got.json()).toJson(QJsonDocument::Compact).constData());
  return got.gw ? 0 : 1;
}
}

int main(int argc, char **argv) {
  const QByteArray first = argc > 1 ? argv[1] : "";
  if (first == "--help" || first == "-h") { fputs(Help, stdout); return 0; }
#ifndef Q_OS_WIN
  signal(SIGPIPE, SIG_IGN);
#endif
  QCoreApplication::setApplicationName(QStringLiteral("idlescenes"));
  QGuiApplication::setApplicationDisplayName(QStringLiteral("Desktoporama"));
  QGuiApplication::setDesktopFileName(QStringLiteral("idlescenes"));

  if (first == "--plan") {
    QCoreApplication a(argc, argv);
    return plan(a.arguments().mid(2));
  }
  if (first == "--run") {
    QGuiApplication a(argc, argv);
    QGuiApplication::setQuitOnLastWindowClosed(false);
    Runner r(Order::read(a.arguments().mid(2)));
    QMetaObject::invokeMethod(&r, &Runner::begin, Qt::QueuedConnection);
    return a.exec();
  }

  QApplication a(argc, argv);
  QApplication::setQuitOnLastWindowClosed(false);
  QApplication::setWindowIcon(QIcon(QStringLiteral(":/qt/qml/IdleScenes/pics/icon.svg")));
  QQuickStyle::setStyle(QStringLiteral("Basic"));
  const QString scene = a.arguments().value(2);
  App::Mode mode = App::Window;
  QByteArray word = "show";
  if (first == "--start") {
    if (!scene.isEmpty() && scene != u"snow" && scene != u"rain" && scene != u"worms") { fputs(Help, stderr); return 2; }
    mode = App::StartNow;
    word = "start " + scene.toLatin1();
  } else if (first == "--background") { mode = App::Background; word = "here"; }
  else if (first == "--stop") return App::tell("stop") ? 0 : 1;
  else if (!first.isEmpty()) { fputs(Help, stderr); return 2; }
  if (App::tell(word.trimmed())) return 0;
  App app;
  if (!app.begin(mode, scene)) return 1;
  return a.exec();
}
