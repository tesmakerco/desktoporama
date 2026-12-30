import QtQuick
// A made-up desktop to run the scenes over. It fills the screen that has the focus.
Window {
  id: w
  visible: true
  color: "#1b2230"
  title: "desk"
  property bool second: Qt.application.arguments.indexOf("second") >= 0
  Rectangle { anchors.fill: parent; gradient: Gradient { GradientStop { position: 0; color: w.second ? "#304a5c" : "#26304a" } GradientStop { position: 1; color: w.second ? "#7c5a4a" : "#5b4a68" } } }
  Rectangle { width: parent.width; height: 28; color: "#10141c"
    Text { x: 14; anchors.verticalCenter: parent.verticalCenter; text: "1  2  3  4      Files  Edit  View  Window"; color: "#cdd5e2"; font.pixelSize: 13 }
    Text { anchors.right: parent.right; anchors.rightMargin: 14; anchors.verticalCenter: parent.verticalCenter; text: "Sun 27 Dec   19:42"; color: "#cdd5e2"; font.pixelSize: 13 } }
  Column { x: 30; y: 60; spacing: 34
    Repeater { model: ["Documents", "Pictures", "Projects", "Music", "Trash"]
      Column { required property string modelData; required property int index; spacing: 6
        Rectangle { width: 56; height: 48; radius: 8; anchors.horizontalCenter: parent.horizontalCenter; color: ["#e0a94f", "#5fa8d3", "#8bbf6a", "#c96a8a", "#8f97a8"][index] }
        Text { text: modelData; color: "white"; font.pixelSize: 13; anchors.horizontalCenter: parent.horizontalCenter } } } }
  component Win: Rectangle {
    property string name; property string body; property color ink: "#222"
    radius: 8; clip: true
    Rectangle { width: parent.width; height: 34; radius: 8; color: Qt.darker(parent.color, 1.15); Text { anchors.centerIn: parent; text: name; color: ink; font.pixelSize: 14; font.bold: true } }
    Text { x: 22; y: 50; width: parent.width - 44; text: body; color: ink; font.pixelSize: 16; lineHeight: 1.35; wrapMode: Text.WordWrap }
  }
  readonly property string prose: "Shopping for the week\n\n- bread, eggs, two lemons\n- lamp oil and a box of matches\n- string for the kite\n\nThe path along the river is closed until spring. Take the upper road past the mill and turn left at the second gate, where the wall has come down.\n\nCall the workshop about the bench: the legs are the wrong height, and the top still needs two coats of oil before it can go outside.\n\nBring the ladder back on Saturday."
  readonly property string code: "fn main() {\n    let mut total = 0;\n    for line in read(\"trees.txt\") {\n        let (name, height) = split(line);\n        if height > 12.0 { total += 1; }\n        println!(\"{name}: {height}\");\n    }\n    println!(\"{total} tall trees\");\n}\n\n$ cargo run\n   Compiling trees v0.1.0\n    Finished in 0.84s\noak: 14.2\nbirch: 11.0\nspruce: 21.7\n2 tall trees"
  Win { x: w.width * 0.12; y: 90; width: w.width * 0.36; height: w.height * 0.62; color: "#f7f5ef"; name: "Notes"; body: w.prose }
  Win { x: w.width * 0.52; y: 150; width: w.width * 0.40; height: w.height * 0.68; color: "#151a22"; ink: "#a9d6a0"; name: "Terminal"; body: w.code }
}
