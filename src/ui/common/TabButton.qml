// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.easyrpg.editor as Ez

/**
 * A tab of an Ez.TabBar: as wide as its text (Breeze shares the width of the
 * bar between them). It opens the menu of the bar (tabMenu) and is dragged
 * to another place in a movable one: it follows the pointer, the tabs it
 * passes make room.
 */
Controls.TabButton {
    id: root

    readonly property Ez.TabBar bar: Controls.TabBar.tabBar as Ez.TabBar
    readonly property int place: Controls.TabBar.index
    readonly property bool dragged: bar !== null && bar.dragFrom >= 0 && bar.dragFrom === place
    /** The room made for the tab dragged past this one */
    property real shift: bar ? bar.shiftOf(place) : 0
    Behavior on shift {
        enabled: root.bar !== null && root.bar.dragAnimated
        NumberAnimation {
            duration: 100
        }
    }

    width: implicitWidth
    font: Ez.Metrics.font
    z: dragged ? 1 : 0
    transform: Translate {
        x: root.dragged ? root.bar.dragOffset : root.shift
    }

    Ez.ContextMenuHandler {
        enabled: root.bar !== null && root.bar.tabMenu !== null
        contextMenu: root.bar ? root.bar.tabMenu : null
        onRequested: root.bar.tabPicked(root.place)
    }
    DragHandler {
        id: drag

        // not in the tab: it moves with the pointer
        function barX(scene: point): real {
            return root.bar.mapFromItem(null, scene.x, scene.y).x
        }

        enabled: root.bar !== null && root.bar.movable
        target: null
        yAxis.enabled: false
        onActiveChanged: {
            if (active) {
                // it takes Escape
                root.forceActiveFocus(Qt.MouseFocusReason)
                root.bar.beginDrag(root.place, barX(centroid.scenePressPosition))
                root.bar.moveDrag(barX(centroid.scenePosition))
            } else {
                // the button released, or the drag taken away (canceled comes after)
                Qt.callLater(root.bar.endDrag)
            }
        }
        onCentroidChanged: {
            if (active) {
                root.bar.moveDrag(barX(centroid.scenePosition))
            }
        }
        onCanceled: root.bar.cancelDrag()
    }
    // Escape puts it back, before the shortcuts of the window (its Cancel)
    Keys.onShortcutOverride: (event) => {
        event.accepted = root.dragged && event.key === Qt.Key_Escape
    }
    Keys.onEscapePressed: (event) => {
        if (root.dragged) {
            root.bar.cancelDrag()
        } else {
            event.accepted = false
        }
    }
}
