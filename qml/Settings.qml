import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The settings window. Everything takes effect at once.
ApplicationWindow {
  id: win
  readonly property var speeds: [0.25, 0.5, 0.75, 1, 1.5, 2, 3, 4, 6, 8, 12, 16]
  readonly property color ink: "#eef1f6"
  readonly property color soft: "#97a1b2"
  readonly property color accent: "#8fb8ee"

  title: "Desktoporama"
  width: 620
  height: page.implicitHeight + 56
  minimumWidth: 520
  minimumHeight: height
  color: "#12161e"
  visible: true
  onClosing: app.windowClosed()

  function near(v) {
    var best = 0
    for (var i = 1; i < speeds.length; i++) if (Math.abs(speeds[i] - v) < Math.abs(speeds[best] - v)) best = i
    return best
  }
  function fillTime(speed) {
    var s = 1200 / speed
    return s >= 90 ? "About " + Math.round(s / 60) + " min to cover the screen" : "About " + Math.round(s) + " s to cover the screen"
  }

  component Words: Column {
    property string title
    property string note
    Layout.fillWidth: true
    spacing: 2
    Text { width: parent.width; text: parent.title; color: win.ink; font.pixelSize: 15 }
    Text { width: parent.width; text: parent.note; visible: text !== ""; color: win.soft; font.pixelSize: 12; wrapMode: Text.WordWrap }
  }
  component Toggle: Switch {
    id: toggle
    indicator: Rectangle {
      implicitWidth: 44; implicitHeight: 24; radius: 12
      x: toggle.leftPadding; y: (toggle.height - height) / 2
      color: toggle.checked ? win.accent : "#2a3240"
      opacity: toggle.enabled ? 1 : 0.4
      border.width: toggle.visualFocus ? 2 : 0; border.color: win.ink
      Rectangle {
        x: toggle.checked ? 22 : 2; y: 2; width: 20; height: 20; radius: 10
        color: toggle.checked ? "#0f141c" : "#c3cad6"
        Behavior on x { NumberAnimation { duration: 110 } }
      }
    }
  }
  component Bar: Slider {
    id: bar
    Layout.fillWidth: true
    background: Rectangle {
      x: bar.leftPadding; y: bar.topPadding + bar.availableHeight / 2 - 2
      width: bar.availableWidth; height: 4; radius: 2; color: "#2a3240"
      Rectangle { width: bar.visualPosition * parent.width; height: 4; radius: 2; color: win.accent; opacity: bar.enabled ? 1 : 0.35 }
    }
    handle: Rectangle {
      x: bar.leftPadding + bar.visualPosition * (bar.availableWidth - width); y: bar.topPadding + bar.availableHeight / 2 - height / 2
      implicitWidth: 18; implicitHeight: 18; radius: 9
      color: bar.enabled ? win.ink : "#596374"
      border.width: bar.visualFocus ? 3 : 0; border.color: win.accent
    }
  }
  component Line: Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#222a37" }

  ColumnLayout {
    id: page
    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 28 }
    spacing: 18

    RowLayout {
      Layout.fillWidth: true
      spacing: 14
      Repeater {
        model: [
          { id: "snow", name: "Snow", pic: "../pics/snow.jpg" },
          { id: "rain", name: "Rain", pic: "../pics/rain.jpg" },
          { id: "worms", name: "Worms", pic: "../pics/worms.jpg" }
        ]
        AbstractButton {
          id: card
          required property var modelData
          readonly property bool on: app.scene === modelData.id
          Layout.fillWidth: true
          Layout.preferredWidth: 1
          implicitHeight: width * 9 / 16 + 34
          Accessible.name: modelData.name
          onClicked: app.scene = modelData.id
          contentItem: Item {
            Rectangle {
              id: frame
              width: parent.width; height: parent.width * 9 / 16
              color: "transparent"
              border.width: card.on ? 2 : (card.visualFocus || card.hovered ? 1 : 0)
              border.color: card.on ? win.accent : win.soft
              radius: 4
              Image { anchors.fill: parent; anchors.margins: 4; source: card.modelData.pic; fillMode: Image.PreserveAspectCrop; smooth: true; mipmap: true; opacity: card.on || card.hovered ? 1 : 0.62 }
            }
            Text {
              anchors { top: frame.bottom; topMargin: 8; horizontalCenter: parent.horizontalCenter }
              text: card.modelData.name
              color: card.on ? win.ink : win.soft
              font.pixelSize: 15; font.bold: card.on
            }
          }
        }
      }
    }

    ColumnLayout {
      Layout.fillWidth: true
      spacing: 4
      Words {
        readonly property real now: win.speeds[speed.value]
        title: "Speed  " + now + "×"
        note: app.scene === "worms" ? "How soon the worms turn up and set about the desktop. They always move at the same pace."
                                    : win.fillTime(now) + ". Characters always move at the same pace."
      }
      Bar {
        id: speed
        from: 0; to: win.speeds.length - 1; stepSize: 1; snapMode: Slider.SnapAlways
        value: win.near(app.speed)
        Accessible.name: "Speed"
        onMoved: app.speed = win.speeds[value]
      }
    }

    Line {}

    RowLayout {
      Layout.fillWidth: true
      Words {
        title: "Start when the computer is idle"
        note: app.canIdle ? "Starts with your session and waits in the background. Films hold it off on Wayland and GNOME."
                          : "This desktop does not say when it is idle, so scenes can only be started by hand."
      }
      Toggle { checked: app.idleStart && app.canIdle; enabled: app.canIdle; Accessible.name: "Start when the computer is idle"; onToggled: app.idleStart = checked }
    }
    ColumnLayout {
      Layout.fillWidth: true
      spacing: 4
      visible: app.canIdle
      enabled: app.idleStart
      opacity: enabled ? 1 : 0.45
      Words { title: "After " + minutes.value + (minutes.value === 1 ? " minute" : " minutes") }
      Bar { id: minutes; from: 1; to: 60; stepSize: 1; snapMode: Slider.SnapAlways; value: app.idleMinutes; Accessible.name: "Idle minutes"; onMoved: app.idleMinutes = value }
      RowLayout {
        Layout.fillWidth: true
        Words { title: "On battery too" }
        Toggle { checked: app.onBattery; Accessible.name: "On battery too"; onToggled: app.onBattery = checked }
      }
    }

    Line {}

    RowLayout {
      Layout.fillWidth: true
      Words {
        title: "Lock the computer on the way out"
        note: app.lockWay !== "" ? "With " + app.lockWay + "."
                                 : "No lock screen was found here. Leaving a scene will say so and show the desktop."
      }
      Toggle { checked: app.lockOnExit; Accessible.name: "Lock the computer on the way out"; onToggled: app.lockOnExit = checked }
    }

    Button {
      id: go
      Layout.fillWidth: true
      Layout.topMargin: 4
      implicitHeight: 46
      text: app.running ? "Running" : "Start now"
      enabled: !app.running
      onClicked: app.start()
      contentItem: Text { text: go.text; color: "#0f141c"; font.pixelSize: 16; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
      background: Rectangle { radius: 6; color: go.down ? "#79a4dc" : (go.hovered ? "#a6c8f4" : win.accent); opacity: go.enabled ? 1 : 0.5; border.width: go.visualFocus ? 2 : 0; border.color: win.ink }
    }
  }
}
