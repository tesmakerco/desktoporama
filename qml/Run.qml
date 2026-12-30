import QtQuick

// One run: the clock, the phases and the way out, shared by the windows on all screens.
// The scenes know it as `app`.
QtObject {
  id: root

  required property var host
  required property string scene
  required property real speed
  required property bool locks             // leaving locks the computer
  required property bool play              // interactive from the start
  required property real interactiveMinutes
  required property bool test
  required property bool demo
  required property real warp              // time multiplier, to look at a later stage without waiting
  readonly property bool video: false      // the scenes can work round a video window; nothing here finds one yet

  readonly property real t0: Date.now()
  property real now: Date.now()
  // Scene seconds since the start.
  readonly property real elapsed: (now - t0) / 1000 * warp
  // The weather only changes what it lands on, so some writing always slips by it. Over
  // the second half of the fill time this closes over the whole screen; at 1 nothing of
  // the desktop can be read. Every scene has to honour it, except Worms: they clear the
  // desktop in their own time, and only use this if their core fails.
  readonly property real veil: Math.max(0, Math.min(1, (elapsed * speed - 600) / 600))
  readonly property bool interactive: play || elapsed >= interactiveMinutes * 60
  property bool leaving: false
  property bool blackout: false            // opaque black, so the desktop never shows on the way to the lock
  property bool stuck: false               // the lock did not take
  property real fade: 1

  readonly property Timer tick: Timer { interval: 500; running: true; repeat: true; onTriggered: root.now = Date.now() }

  function leave() {
    if (leaving) return
    leaving = true
    if (locks) { blackout = true; host.lock() }
    else { fadeOut.start(); after.start() }
  }
  readonly property Connections answer: Connections {
    target: root.host
    function onLockDone(ok) { if (ok) root.settle.start(); else root.stuck = true }
  }
  readonly property Timer settle: Timer { interval: 300; onTriggered: root.host.quit() }
  readonly property NumberAnimation fadeOut: NumberAnimation { target: root; property: "fade"; to: 0; duration: 380; easing.type: Easing.InQuad }
  readonly property Timer after: Timer { interval: 420; onTriggered: root.host.quit() }
}
