// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Translator: "ChipsetWidget"
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * A chipset: its name and graphic, its tiles edited in a mode (their
 * terrain, passability, the directions the hero can walk out of them as
 * RPG Maker 2003's arrows and dots, counters) on the lower or upper layer,
 * zoomed by its buttons, Ctrl + wheel or a pinch, and the animation of its
 * water.
 */
DatabaseEntryPage {
    id: root
    // its canvas or list as large as the page
    fillHeight: true

    readonly property alias canvas: canvas

    /** Pixels per pixel of a tile: from RPG Maker's own size to six times it */
    readonly property int minimumZoom: 1
    readonly property int maximumZoom: 6

    /** Zooms the tiles; the point at x, y of their view (by default its middle) stays in place */
    function setZoom(zoom, x, y) {
        const view = scroll.contentItem as Flickable
        const before = canvas.cellSize
        const anchorX = x ?? view.width / 2
        const anchorY = y ?? view.height / 2
        const tileX = (view.contentX + anchorX) / before
        const tileY = (view.contentY + anchorY) / before
        canvas.zoom = Math.max(minimumZoom, Math.min(maximumZoom, zoom))
        view.contentX = Math.max(0, Math.min(canvas.implicitWidth - view.width, tileX * canvas.cellSize - anchorX))
        view.contentY = Math.max(0, Math.min(canvas.implicitHeight - view.height, tileY * canvas.cellSize - anchorY))
    }

    /** What the window remembers of it: the layer, the mode and the zoom */
    function viewState() {
        return { layer: layer.currentIndex, mode: canvas.mode, zoom: canvas.zoom }
    }
    function restoreViewState(state) {
        if (state) {
            layer.currentIndex = state.layer ?? 0
            canvas.mode = state.mode ?? 1
            canvas.zoom = Math.max(minimumZoom, Math.min(maximumZoom, state.zoom ?? 3))
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: Ez.Metrics.sectionSpacing

        // the tiles of a layer
        ColumnLayout {
            id: tilesColumn
            // the tiles and their scroll bar, in the room the settings leave
            readonly property real room: root.width - 2 * Ez.Metrics.pagePadding - settings.implicitWidth - Ez.Metrics.sectionSpacing
            spacing: 0
            Layout.fillWidth: false
            Layout.fillHeight: true
            Layout.preferredWidth: Math.max(frame.implicitWidth, Math.min(room, canvas.implicitWidth + scroll.effectiveScrollBarWidth + 2))

            Controls.TabBar {
                id: layer
                objectName: "tabLayer"
                font: Ez.Metrics.font
                Layout.fillWidth: true
                Controls.TabButton {
                    text: qsTr("Lower Layer")
                    width: implicitWidth
                    font: Ez.Metrics.font
                }
                Controls.TabButton {
                    text: qsTr("Upper Layer")
                    width: implicitWidth
                    font: Ez.Metrics.font
                }
            }
            Rectangle {
                id: frame
                Kirigami.Theme.colorSet: Kirigami.Theme.View
                Kirigami.Theme.inherit: false
                color: Kirigami.Theme.backgroundColor
                border.color: Ez.Metrics.sectionBorderColor
                // at least RPG Maker's tiles: the whole chipset does not make the page as tall
                implicitWidth: 6 * 32 + scroll.effectiveScrollBarWidth + 2
                implicitHeight: 160
                Layout.fillWidth: true
                Layout.fillHeight: true

                WheelHandler {
                    // the turns not zoomed yet (a notch is 120)
                    property real turned: 0

                    target: null
                    // the mice of XWayland too, which Qt takes for touchpads (Linux)
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    acceptedModifiers: Qt.ControlModifier
                    onWheel: (event) => {
                        turned += event.angleDelta.y
                        const steps = Math.trunc(turned / 120)
                        turned -= steps * 120
                        if (steps !== 0) {
                            root.setZoom(Math.round(canvas.zoom) + steps, point.position.x, point.position.y)
                        }
                    }
                }
                PinchHandler {
                    property real startZoom: 1

                    target: null
                    onActiveChanged: {
                        if (active) {
                            startZoom = canvas.zoom
                        }
                    }
                    onActiveScaleChanged: {
                        const zoom = Math.max(root.minimumZoom, Math.min(root.maximumZoom, Math.round(startZoom * activeScale)))
                        if (active && zoom !== canvas.zoom) {
                            root.setZoom(zoom, centroid.position.x, centroid.position.y)
                        }
                    }
                }

                Controls.ScrollView {
                    id: scroll
                    anchors.fill: parent
                    anchors.margins: 1
                    contentWidth: canvas.implicitWidth
                    contentHeight: canvas.implicitHeight

                    Ez.ChipsetCanvas {
                        id: canvas
                        objectName: "viewTiles"
                        entry: root.entry
                        lowerLayer: layer.currentIndex === 0
                        mode: 1
                        zoom: 3
                        // RPG Maker's modes: the terrain on the lower layer, the counters on the upper one
                        onLowerLayerChanged: if (mode === (lowerLayer ? 3 : 0)) mode = 1
                        onTerrainPicked: id => terrain.currentIndex = Math.max(0, terrain.indexOfValue(id))
                        terrainId: terrain.currentIndex >= 0 ? Number(terrain.currentValue) : 1
                        background: Kirigami.Theme.backgroundColor
                        width: implicitWidth
                        height: implicitHeight
                    }
                }
            }
            RowLayout {
                spacing: Ez.Metrics.columnSpacing
                Layout.topMargin: Ez.Metrics.rowSpacing
                Ez.Button {
                    objectName: "pushZoomOut"
                    text: qsTranslate("PreviewZoom", "Zoom Out")
                    enabled: canvas.zoom > root.minimumZoom
                    onClicked: root.setZoom(Math.round(canvas.zoom) - 1)
                }
                Ez.Button {
                    objectName: "pushZoomIn"
                    text: qsTranslate("PreviewZoom", "Zoom In")
                    enabled: canvas.zoom < root.maximumZoom
                    onClicked: root.setZoom(Math.round(canvas.zoom) + 1)
                }
            }
        }

        // its settings
        ColumnLayout {
            id: settings
            spacing: Ez.Metrics.sectionSpacing
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: true

            Ez.Form {
                Ez.FormLabel {
                    text: qsTr("Name")
                }
                Ez.TextField {
                    objectName: "lineName"
                    jsonData: root.entry
                    key: "name"
                    limit: 20
                    Layout.fillWidth: true
                }
                Ez.FormLabel {
                    text: qsTr("Graphic")
                }
                Ez.FileField {
                    jsonData: root.entry
                    key: "chipset_name"
                    folder: "ChipSet"
                    fieldName: "lineChipsetFile"
                    buttonName: "pushChipsetFile"
                }
            }

            Ez.Section {
                title: qsTr("Editing Mode")

                Controls.ButtonGroup {
                    id: modes
                    objectName: "editingMode"
                }
                Ez.RadioButton {
                    objectName: "radioTerrain"
                    text: qsTr("Terrain")
                    enabled: canvas.lowerLayer
                    checked: canvas.mode === 0
                    Controls.ButtonGroup.group: modes
                    onToggled: if (checked) canvas.mode = 0
                }
                Ez.RefComboBox {
                    id: terrain
                    objectName: "comboTerrain"
                    database: root.database
                    listKey: "terrains"
                    pickable: true
                    enabled: canvas.mode === 0 && canvas.lowerLayer
                    currentIndex: 0
                    Layout.leftMargin: 20
                    Layout.fillWidth: true
                }
                Ez.Button {
                    objectName: "pushUniformTerrain"
                    text: qsTr("Set Uniform Terrain")
                    enabled: canvas.lowerLayer
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    Controls.ToolTip.text: qsTr("Gives one terrain to all the tiles of the lower layer")
                    onClicked: Ez.Editor.exec("SetUniformTerrainDialog", { database: root.database, canvas: canvas,
                                                                        terrain: terrain.currentIndex }, this)
                }
                Ez.RadioButton {
                    objectName: "radioPassability"
                    text: qsTr("Passability")
                    checked: canvas.mode === 1
                    Controls.ButtonGroup.group: modes
                    onToggled: if (checked) canvas.mode = 1
                }
                Ez.RadioButton {
                    objectName: "radioDirections"
                    text: qsTr("Directions")
                    checked: canvas.mode === 2
                    Controls.ButtonGroup.group: modes
                    onToggled: if (checked) canvas.mode = 2
                }
                Ez.RadioButton {
                    objectName: "radioCounter"
                    text: qsTr("Counter")
                    enabled: !canvas.lowerLayer
                    checked: canvas.mode === 3
                    Controls.ButtonGroup.group: modes
                    onToggled: if (checked) canvas.mode = 3
                }
                // what a click does in the current mode
                Ez.Note {
                    objectName: "labelHint"
                    color: Ez.Metrics.mutedTextColor
                    text: [qsTr("Click or drag over tiles to give them the terrain above. Right click takes the terrain of a tile."),
                           canvas.lowerLayer
                               ? qsTr("Click a tile: passable (○), blocked (×), above the hero (☆), on the autotiles a wall (□). Right click goes back. Drag to paint the same.")
                               : qsTr("Click a tile: passable (○), blocked (×), above the hero (☆). Right click goes back. Drag to paint the same."),
                           qsTr("An arrow: the hero can walk out of the tile that way; a dot: not. Click a side of a tile to change it. Drag to do the same on other tiles."),
                           qsTr("Click a tile to make it a counter: events can be talked to across it (◇). Drag to paint the same.")][canvas.mode] ?? ""
                    Layout.fillWidth: true
                }
            }

            Ez.Section {
                title: qsTr("Water Animation")
                enabled: canvas.lowerLayer

                Ez.Form {
                    Ez.FormLabel {
                        text: qsTr("Sequence")
                    }
                    Ez.RadioGroup {
                        jsonData: root.entry
                        key: "animation_type"
                        columns: 2
                        choices: [
                            { name: "radioSequence0", text: "1-2-3-2" },
                            { name: "radioSequence1", text: "1-2-3" },
                        ]
                    }
                    Ez.FormLabel {
                        text: qsTr("Speed")
                    }
                    Ez.RadioGroup {
                        jsonData: root.entry
                        key: "animation_speed"
                        columns: 2
                        choices: [
                            { name: "radioSpeedSlow", text: qsTr("Slow") },
                            { name: "radioSpeedFast", text: qsTr("Fast") },
                        ]
                    }
                }
            }
        }
    }
}
