// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "ManiacCommandWidget"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.easyrpg.editor as Ez

/**
 * Control Text Processing (Maniac Patch): the form of its schema, then what
 * the common event gets for each call, in tabs, as in the patch's editor
 * (its Control Message): the variables and strings from the first ones, a
 * star after those the common event can change.
 */
ColumnLayout {
    id: root

    required property Ez.CommandEditSession session
    readonly property string title: qsTranslate("EventCommandPalette", "Control Text Processing")

    readonly property var windowPlace: [qsTr("window X") + " *", qsTr("window Y") + " *"]
    readonly property var windowSize: [qsTr("window width") + " *", qsTr("window height") + " *"]
    readonly property var facePlace: [qsTr("face X") + " *", qsTr("face Y") + " *"]
    readonly property var calls: [
        { title: qsTr("User event"),
          numbers: [qsTr("reason of the call (%1)").arg(1)].concat(windowPlace, facePlace,
                   [qsTr("current line"), qsTr("X of the next character"), qsTr("Y of the next character")]),
          texts: [] },
        { title: qsTr("Window created"),
          numbers: [qsTr("reason of the call (%1)").arg(2)].concat(windowPlace, windowSize, facePlace,
                   [qsTr("index of the face"), qsTr("opening animation (0, 1)") + " *"]),
          texts: [qsTr("file of the face")] },
        { title: qsTr("Window destroyed"),
          numbers: [qsTr("reason of the call (%1)").arg(4)].concat(windowPlace, windowSize, facePlace,
                   [qsTr("closing animation (0, 1)") + " *"]),
          texts: [] },
        { title: qsTr("Each character drawn"),
          numbers: [qsTr("reason of the call (%1)").arg(8)].concat(windowPlace, facePlace,
                   [qsTr("character X") + " *", qsTr("character Y") + " *", qsTr("text color 1") + " *", qsTr("text color 2") + " *"]),
          texts: [qsTr("the character")] }]

    function numbered(list) {
        return list.map((text, index) => index + ": " + text).join("\n")
    }

    spacing: Ez.Metrics.sectionSpacing
    Layout.fillWidth: true
    Layout.fillHeight: true

    SchemaForm {
        session: root.session
        only: [0, 1, 2]
        Layout.fillHeight: false
    }

    Controls.TabBar {
        id: tabs
        objectName: "textProcessingTabs"
        Layout.fillWidth: true
        font: Ez.Metrics.font
        // the first call chosen
        Component.onCompleted: currentIndex = Math.max(0, ["onMarker", "onOpen", "onClose", "onCharacter"]
                                                          .findIndex(id => root.session.read(id) !== 0))
        Repeater {
            model: root.calls
            Controls.TabButton {
                required property var modelData
                text: modelData.title
                width: implicitWidth
                font: Ez.Metrics.font
            }
        }
    }

    StackLayout {
        currentIndex: tabs.currentIndex
        Layout.fillWidth: true
        Layout.fillHeight: false

        Repeater {
            model: root.calls
            RowLayout {
                id: call
                required property var modelData
                required property int index
                spacing: Ez.Metrics.sectionSpacing

                Ez.Section {
                    title: qsTr("System Numbers (*: can be changed)")
                    Layout.alignment: Qt.AlignTop
                    Ez.Note {
                        text: root.numbered(call.modelData.numbers)
                        Layout.fillWidth: true
                    }
                }
                Ez.Section {
                    title: qsTr("System Texts")
                    visible: call.modelData.texts.length > 0
                    Layout.alignment: Qt.AlignTop
                    Ez.Note {
                        text: root.numbered(call.modelData.texts)
                        Layout.fillWidth: true
                    }
                }
                Ez.Section {
                    title: qsTr("User Numbers and Texts")
                    visible: call.index === 0
                    Layout.alignment: Qt.AlignTop
                    Ez.Note {
                        text: qsTr("those of \\e[], in their order")
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    Item {
        Layout.fillHeight: true
    }
}
