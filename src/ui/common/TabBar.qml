// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * The tabs of a window (Ez.TabButton), in the font of the forms. More tabs
 * than fit in its width: two arrows at its right scroll them; the current
 * one is kept in view.
 *
 * addable: a "+" after the last tab (before the arrows when they scroll),
 * which is no tab: it is never the current one, count leaves it out.
 * tabMenu: the right-click menu of the tabs. movable: a tab is dragged to
 * another place. The tab right-clicked or dragged is picked first
 * (tabPicked: to show it).
 *
 *   Ez.TabBar {
 *       addable: true
 *       addToolTip: qsTr("New Page")
 *       onAddRequested: pages.add()
 *       movable: true
 *       onTabPicked: (index) => pages.show(index)
 *       onTabMoved: (from, to) => pages.move(from, to)
 *   }
 */
Controls.TabBar {
    id: root

    readonly property ListView tabs: contentItem as ListView
    /** The tabs need more than its width */
    readonly property bool scrolls: width > 0 && contentWidth > width - addWidth

    /** The "+" after the tabs, whether it can be clicked, and its tooltip */
    property bool addable: false
    property bool addEnabled: true
    property string addToolTip: ""
    signal addRequested()
    readonly property real addWidth: addable ? addButton.width : 0

    /** The right-click menu of the tabs (none: null) */
    property Ez.ContextMenu tabMenu: null
    /** The tabs can be dragged to another place */
    property bool movable: false
    /** The tab at index right-clicked or dragged: before the menu opens or it moves */
    signal tabPicked(int index)
    /** The tab dropped at another place (it moves when the pages do) */
    signal tabMoved(int from, int to)

    /** The tab dragged (-1: none) and where it would be dropped */
    property int dragFrom: -1
    property int dragTo: -1
    /** The tabs passed slide (not once dropped: they are at their place then) */
    property bool dragAnimated: false
    // the pointer in the bar, and in the tab when it was pressed
    property real dragPoint: 0
    property real dragGrab: 0
    /** How far the tab dragged is from its place */
    readonly property real dragOffset: {
        const tab = dragFrom >= 0 ? itemAt(dragFrom) : null
        if (!tab) {
            return 0
        }
        const x = dragPoint + tabs.contentX - dragGrab
        return Math.max(tabs.originX, Math.min(x, tabs.originX + tabs.contentWidth - tab.width)) - tab.x
    }
    /** The room the tab at index makes for the one dragged */
    function shiftOf(index: int): real {
        const tab = dragFrom >= 0 ? itemAt(dragFrom) : null
        if (!tab || index === dragFrom) {
            return 0
        }
        const step = tab.width + spacing
        return index > dragFrom && index <= dragTo ? -step : index < dragFrom && index >= dragTo ? step : 0
    }
    function beginDrag(index: int, x: real) {
        tabPicked(index)
        const tab = itemAt(index)
        if (!tab) {
            return
        }
        dragPoint = x
        dragGrab = x + tabs.contentX - tab.x
        dragTo = index
        dragFrom = index
        dragAnimated = true
    }
    function moveDrag(x: real) {
        if (dragFrom < 0) {
            return
        }
        dragPoint = x
        // the place of the tab under the pointer (beyond the last one: its place)
        const at = tabs.indexAt(Math.max(0, Math.min(x, tabs.width - 1)) + tabs.contentX, tabs.height / 2)
        dragTo = at >= 0 ? at : count - 1
    }
    function endDrag() {
        const from = dragFrom
        const to = dragTo
        cancelDrag()
        if (from >= 0 && to !== from) {
            tabMoved(from, to)
        }
    }
    function cancelDrag() {
        dragAnimated = false
        dragFrom = -1
        dragTo = -1
    }
    // at an end of the bar, the tabs scroll under the tab dragged
    Timer {
        interval: 16
        repeat: true
        running: root.scrolls && root.dragFrom >= 0
        onTriggered: {
            const edge = 20
            const step = root.dragPoint < edge ? -6 : root.dragPoint > root.tabs.width - edge ? 6 : 0
            const first = root.tabs.originX
            const last = first + root.tabs.contentWidth - root.tabs.width
            const x = Math.max(first, Math.min(root.tabs.contentX + step, last))
            if (step !== 0 && x !== root.tabs.contentX) {
                root.tabs.contentX = x
                root.moveDrag(root.dragPoint)
            }
        }
    }

    /** Scrolls to the tabs hidden at the left (-1) or at the right (1) */
    function scroll(side: int) {
        const middle = tabs.height / 2
        if (side < 0) {
            tabs.positionViewAtIndex(tabs.indexAt(tabs.contentX + 1, middle), ListView.End)
        } else {
            tabs.positionViewAtIndex(tabs.indexAt(tabs.contentX + tabs.width - 1, middle), ListView.Beginning)
        }
    }

    /** The current tab in view, whole */
    function showCurrent() {
        if (scrolls && currentIndex >= 0) {
            tabs.positionViewAtIndex(currentIndex, ListView.Contain)
        }
    }
    // once the tabs are placed
    onCurrentIndexChanged: Qt.callLater(showCurrent)
    onScrollsChanged: Qt.callLater(showCurrent)

    font: Ez.Metrics.font
    rightPadding: (scrolls ? arrows.width : 0) + addWidth
    Component.onCompleted: {
        // the tabs stop before the "+" and the arrows
        tabs.clip = Qt.binding(() => root.scrolls)
        if (movable) {
            // a drag moves a tab, it does not scroll them (the arrows do);
            // every tab stays there, the one dragged far away too
            tabs.acceptedButtons = Qt.NoButton
            tabs.cacheBuffer = 100000
        }
    }

    /** An arrow: as high as the tabs, narrow */
    component Arrow: Controls.ToolButton {
        implicitWidth: 20
        implicitHeight: root.availableHeight
        padding: 2
        focusPolicy: Qt.NoFocus
        autoRepeat: true
        opacity: enabled ? 1 : Ez.Metrics.disabledOpacity
        icon.width: 16
        icon.height: 16
    }
    // a property: an item declared in the bar would be a tab
    readonly property Item arrows: Row {
        parent: root
        visible: root.scrolls
        x: root.width - width
        y: root.topPadding

        Arrow {
            objectName: "tabsLeft"
            icon.name: "arrow-left"
            enabled: root.tabs && !root.tabs.atXBeginning
            onClicked: root.scroll(-1)
        }
        Arrow {
            objectName: "tabsRight"
            icon.name: "arrow-right"
            enabled: root.tabs && !root.tabs.atXEnd
            onClicked: root.scroll(1)
        }
    }
    readonly property Item addButton: Controls.ToolButton {
        objectName: "tabsAdd"
        parent: root
        visible: root.addable
        x: root.scrolls ? root.width - root.arrows.width - width : root.contentWidth
        y: root.topPadding
        implicitWidth: 28
        implicitHeight: root.availableHeight
        padding: 2
        focusPolicy: Qt.NoFocus
        enabled: root.addEnabled
        opacity: enabled ? 1 : Ez.Metrics.disabledOpacity
        icon.source: (Ez.Metrics.palette.window.hslLightness < 0.5 ? "qrc:/dark/" : "qrc:/bright/") + "list-add"
        icon.width: 16
        icon.height: 16
        Controls.ToolTip.visible: hovered && root.addToolTip !== ""
        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
        Controls.ToolTip.text: root.addToolTip
        onClicked: root.addRequested()
    }
}
