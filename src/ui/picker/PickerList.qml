// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * The list of a picker in its frame: one line per row of the model (its
 * text), the current one highlighted, dense as RPG Maker's lists. The
 * current row is the one clicked or reached with the keys (picked);
 * activated: a double-click or Return on a row.
 *
 * With a depthRole the lines are those of a tree: indented by their depth,
 * with an arrow on the ones holding others (the roles hasChildren and
 * expanded of the model), which expands or collapses them (toggled), as a
 * double-click and the right and left arrow keys.
 */
Rectangle {
    id: root

    /** The name of the ListView, for the scripts */
    property alias listName: list.objectName
    property alias model: list.model
    property alias currentIndex: list.currentIndex
    /** The ListView (its objectName is the one of the picker) */
    readonly property alias view: list
    /** The role of the text of a line */
    property string textRole: "display"
    /** The role of a line shown dimmed (a file of the RTP); "": none */
    property string dimRole: ""
    /**
     * Typing selects a row starting with the letters typed, as the file
     * lists of the systems: (text, from) => the first such row from the row
     * from on (wrapping), -1 for none. null: no search
     */
    property var findRow: null
    /** The role of the depth of a line in a tree, 0 at the top; "": a plain list */
    property string depthRole: ""
    readonly property bool tree: depthRole !== ""

    /** The letters typed so far (a pause starts a new search) */
    property string typed: ""

    signal picked(int row)
    signal activated(int row)
    /** A line of a tree is to be expanded or collapsed */
    signal toggled(int row, bool expanded)

    /** Shows a row, in the middle of the list when it was not shown */
    function show(row) {
        list.currentIndex = row
        if (row >= 0) {
            list.positionViewAtIndex(row, ListView.Contain)
        }
    }

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor
    border.color: Ez.Metrics.sectionBorderColor
    radius: 2
    implicitWidth: 160
    implicitHeight: 160

    Timer {
        id: typing
        interval: 1000
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.margins: 1
        clip: true
        focus: !root.tree
        activeFocusOnTab: true
        keyNavigationEnabled: true
        highlightMoveDuration: 0
        highlightResizeDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        currentIndex: -1
        // the lines scrolled out are used again for the ones coming in
        reuseItems: true
        // shown while the list is longer than its frame, as RPG Maker's
        Controls.ScrollBar.vertical: Controls.ScrollBar {
            id: bar
            policy: Controls.ScrollBar.AlwaysOn
        }
        // the keys move the current row: the picker follows
        onCurrentIndexChanged: {
            if (currentIndex >= 0) {
                root.picked(currentIndex)
            }
        }
        Keys.onReturnPressed: root.activated(currentIndex)
        Keys.onEnterPressed: root.activated(currentIndex)
        Keys.onRightPressed: event => {
            event.accepted = root.tree
            if (root.tree) {
                root.toggled(currentIndex, true)
            }
        }
        Keys.onLeftPressed: event => {
            event.accepted = root.tree
            if (root.tree) {
                root.toggled(currentIndex, false)
            }
        }
        Keys.onPressed: event => {
            if (!root.findRow || event.text === "" || event.text.charCodeAt(0) < 32
                    || (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
                    || (event.text === " " && !typing.running)) {
                return
            }
            // a new search starts past the row selected, a longer one on it
            const from = typing.running ? Math.max(0, currentIndex) : currentIndex + 1
            root.typed = typing.running ? root.typed + event.text : event.text
            typing.restart()
            const row = root.findRow(root.typed, from)
            if (row >= 0) {
                root.show(row)
            }
            event.accepted = true
        }

        // a line: its highlight and its text, light (a list can have thousands
        // of entries: the switches of a game)
        delegate: Item {
            id: line

            required property int index
            required property var model
            readonly property bool highlighted: ListView.isCurrentItem
            readonly property string text: model[root.textRole] ?? ""
            /** Of a tree: as the location picker's */
            readonly property int indent: root.tree ? 14 * (model[root.depthRole] + 1) : 0

            width: ListView.view.width - (bar.visible ? bar.width : 0)
            height: label.implicitHeight + 2
            opacity: root.dimRole !== "" && model[root.dimRole] && !highlighted ? 0.6 : 1

            Rectangle {
                anchors.fill: parent
                visible: line.highlighted
                radius: 3
                color: Kirigami.Theme.highlightColor
            }
            Text {
                id: label
                x: 4 + line.indent
                width: parent.width - 8 - line.indent
                anchors.verticalCenter: parent.verticalCenter
                text: line.text
                elide: Text.ElideRight
                font: Ez.Metrics.font
                color: line.highlighted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    list.forceActiveFocus()
                    list.currentIndex = line.index
                }
                onDoubleClicked: root.tree ? root.toggled(line.index, !line.model.expanded) : root.activated(line.index)
            }
            // the arrow of a line holding others
            Text {
                x: line.indent - width
                width: 14
                height: parent.height
                visible: root.tree && line.model.hasChildren
                text: visible && line.model.expanded ? "▾" : "▸"
                font: Ez.Metrics.font
                color: label.color
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                MouseArea {
                    anchors.fill: parent
                    onClicked: root.toggled(line.index, !line.model.expanded)
                }
            }
        }
    }
}
