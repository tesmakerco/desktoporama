import QtQuick
import "scenes"

// A window over one whole screen: the picture of what was on it, the scene on top of
// that, and the mouse and keyboard on their way to the scene.
Window {
  id: win
  required property var run
  required property string plan
  readonly property var info: JSON.parse(plan)
  readonly property real shownAt: Date.now()
  property bool settledIn: false
  readonly property bool sized: width >= info.w - 2 && height >= info.h - 2

  title: "Desktoporama"
  flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
  color: "transparent"
  // Some desktops give the window its full size only a moment after it appears.
  onSizedChanged: if (sized) settledIn = true
  Component.onCompleted: if (sized) settledIn = true
  Timer { interval: 1500; running: !win.settledIn; onTriggered: win.settledIn = true }

  Item {
    id: stage
    anchors.fill: parent
    opacity: win.run.fade
    focus: true

    Keys.onPressed: function(event) {
      event.accepted = true
      var it = sceneLoader.item
      if (win.run.stuck) { win.run.host.quit(); return }
      if (!win.run.interactive || event.key === Qt.Key_Escape || (event.key === Qt.Key_Q && !(it && it.usesQ))) win.run.leave()
      else {
        pill.nudge()
        // scenes with keyboard players take the rest (WASD + Space, arrows + Enter)
        if (!event.isAutoRepeat && it && it.key) it.key(event.key, true)
      }
    }
    Keys.onReleased: function(event) {
      event.accepted = true
      if (win.run.interactive && !event.isAutoRepeat && sceneLoader.item && sceneLoader.item.key) sceneLoader.item.key(event.key, false)
    }

    // What was on the screen. The scenes draw only where something has happened to it.
    // Without a picture (capture refused, or a screen plugged in since) it is black.
    Rectangle { anchors.fill: parent; color: "black" }
    Image {
      id: frozen
      anchors.fill: parent
      cache: false
      source: win.info.shot && !gone ? win.info.shot : ""
      readonly property bool gone: sceneLoader.item !== null && sceneLoader.item.covered === true
    }

    Loader {
      id: sceneLoader
      anchors.fill: parent
      active: win.settledIn
      // A scene that will not load, or says it has failed, gives way to snow.
      property bool broken: false
      readonly property bool gaveUp: status === Loader.Error || (item !== null && item.failed === true)
      onGaveUpChanged: if (gaveUp) Qt.callLater(swap)
      function swap() {
        if (broken || win.run.scene === "snow") return
        console.warn(win.run.scene + " failed on " + win.info.name + ", showing snow")
        broken = true
      }
      source: broken ? "scenes/Snow.qml" : ({ snow: "scenes/Snow.qml", rain: "scenes/Rain.qml", worms: "scenes/Worms.qml" })[win.run.scene]
      onLoaded: {
        item.app = win.run
        item.info = win.info
        item.begin()
      }
    }

    MouseArea {
      id: input
      anchors.fill: parent
      hoverEnabled: true
      acceptedButtons: Qt.AllButtons
      // no arrow over a picture nobody is playing with
      cursorShape: win.run.interactive && !still.quiet ? Qt.ArrowCursor : Qt.BlankCursor
      property real seenX: -1
      property real seenY: -1
      Timer { id: still; property bool quiet: false; interval: 5000; running: true; onTriggered: quiet = true }

      // A scene with pressButton is told which button (0 left, 1 right); the
      // others take any button as a click.
      function button(down, which, x, y) {
        var it = sceneLoader.item
        if (!it) return
        if (it.pressButton) {
          var n = which === Qt.LeftButton ? 0 : (which === Qt.RightButton ? 1 : -1)
          if (n < 0) return
          if (down) { held |= which; it.pressButton(n, x, y) }
          else if (held & which) { held &= ~which; it.releaseButton(n, x, y) }
        } else if (down) it.press(x, y)
        else it.release(x, y)
      }

      // Let go of whatever is no longer down, in case its release never came.
      property int held: 0
      function check(buttons, x, y) {
        if (held & Qt.LeftButton && !(buttons & Qt.LeftButton)) button(false, Qt.LeftButton, x, y)
        if (held & Qt.RightButton && !(buttons & Qt.RightButton)) button(false, Qt.RightButton, x, y)
      }

      function settled() { return Date.now() - win.shownAt > 1200 }
      function awake() { still.quiet = false; still.restart(); pill.nudge() }

      function moved(x, y) {
        if (!settled()) return
        if (win.run.interactive) {
          awake()
          if (sceneLoader.item) sceneLoader.item.pointerMove(x, y)
          return
        }
        // A window appearing under a still pointer reports a position;
        // only real travel dismisses.
        if (seenX < 0) { seenX = x; seenY = y; return }
        if (Math.abs(x - seenX) + Math.abs(y - seenY) > 14) win.run.leave()
      }

      onPositionChanged: function(mouse) { check(mouse.buttons, mouse.x, mouse.y); moved(mouse.x, mouse.y) }
      onPressed: function(mouse) {
        if (win.run.stuck) { win.run.host.quit(); return }
        if (!settled()) return
        if (!win.run.interactive) { win.run.leave(); return }
        still.quiet = false; still.restart()
        button(true, mouse.button, mouse.x, mouse.y)
      }
      onReleased: function(mouse) {
        if (win.run.interactive) button(false, mouse.button, mouse.x, mouse.y)
        check(mouse.buttons, mouse.x, mouse.y)
      }
      onCanceled: check(0, mouseX, mouseY)
      onExited: if (sceneLoader.item) sceneLoader.item.pointerGone()
      onWheel: function(wheel) {
        if (!settled()) return
        if (!win.run.interactive) { win.run.leave(); return }
        awake()
        if (sceneLoader.item && sceneLoader.item.wheel) sceneLoader.item.wheel(wheel.angleDelta.y)
      }
    }

    // Tests: a scripted pointer wanders and clicks every two seconds, with no real input.
    Timer {
      interval: 30
      repeat: true
      running: win.run.demo && sceneLoader.item !== null
      property int beat: -1
      onTriggered: {
        var it = sceneLoader.item, t = (Date.now() - win.shownAt) / 1000 - 6
        if (t < 0) return
        var x = stage.width * (0.5 + 0.42 * Math.sin(t * 0.45)), y = stage.height * (0.74 + 0.16 * Math.sin(t * 0.8))
        it.pointerMove(x, y)
        if (Math.floor(t / 2) !== beat) {
          beat = Math.floor(t / 2)
          var which = beat % 2 ? Qt.RightButton : Qt.LeftButton
          input.button(true, which, x, y); input.button(false, which, x, y)
        }
        if (it.key) {
          // and holds a key for each keyboard player in turn
          var k = Math.floor(t / 1.5) % 4
          it.key(Qt.Key_W, k === 0); it.key(Qt.Key_D, k === 1); it.key(Qt.Key_S, k === 2); it.key(Qt.Key_A, k === 3)
          it.key(Qt.Key_Left, k === 0); it.key(Qt.Key_Up, k === 1); it.key(Qt.Key_Right, k === 2); it.key(Qt.Key_Down, k === 3)
          if (k === 2 && beat % 2 === 0) { it.key(Qt.Key_Space, true); it.key(Qt.Key_Return, true) }
        }
      }
    }

    // What there is to play with, for a scene that has more to say than a hint.
    Loader {
      anchors.fill: parent
      sourceComponent: sceneLoader.item && sceneLoader.item.panel ? sceneLoader.item.panel : null
    }

    // The way out once moving the mouse no longer dismisses.
    Rectangle {
      id: pill
      property real shown: 0
      function nudge() { shown = 1; pillHide.restart() }

      anchors.horizontalCenter: parent.horizontalCenter
      y: 14
      width: pillText.implicitWidth + 28
      height: pillText.implicitHeight + 14
      radius: height / 2
      color: Qt.rgba(0.04, 0.04, 0.05, 0.78)
      border.color: Qt.rgba(1, 1, 1, 0.18)
      border.width: 1
      opacity: shown
      visible: opacity > 0.01 && win.run.interactive && !win.run.test
      Behavior on shown { NumberAnimation { duration: 250 } }
      Timer { id: pillHide; interval: 3500; onTriggered: pill.shown = 0 }

      Text {
        id: pillText
        anchors.centerIn: parent
        text: (sceneLoader.item && sceneLoader.item.hint ? sceneLoader.item.hint + "      " : "") + "Leave  ·  Esc"
        color: Qt.rgba(1, 1, 1, 0.82)
        font.pixelSize: 13
      }
      MouseArea {
        anchors.fill: parent
        anchors.margins: -8
        cursorShape: Qt.PointingHandCursor
        onClicked: win.run.leave()
      }
    }
  }

  Rectangle {
    anchors.fill: parent
    color: "black"
    visible: win.run.blackout
    Column {
      anchors.centerIn: parent
      visible: win.run.stuck
      spacing: 10
      Text { anchors.horizontalCenter: parent.horizontalCenter; text: "The computer could not be locked"; color: "#f0f0f0"; font.pixelSize: 22 }
      Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Press a key or click to go back to the desktop, and lock it yourself."; color: "#a0a0a0"; font.pixelSize: 14 }
    }
  }
}
