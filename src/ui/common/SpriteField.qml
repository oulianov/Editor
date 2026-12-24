// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.easyrpg.editor as Ez

/**
 * A graphic of the project's data drawn as the game does: a character of a
 * CharSet (and its pose), a face of a FaceSet, a monster with its hue, a
 * picture of a folder (preview "Image": at its size or magnified, smaller
 * when it does not fit; flipped, turned, turning or wavering as EasyRPG
 * Player draws a picture's effects: scaleX, scaleY, flipX, flipY, angle,
 * turnSpeed, waver; a frame of a spritesheet, or its frames played: columns,
 * rows, frame, frameTime, once). A click
 * (or Space) opens the picker on it (Ez.Pickers.pickFile);
 * OK writes the file and the part chosen. Without a file it says so
 * (Ez.PickHint).
 *
 *   Ez.SpriteField { objectName: "graphicsCharset"; jsonData: hero; preview: "CharSet"
 *                    key: "character_name"; indexKey: "character_index" }
 *
 * key: the file name; indexKey: the character or face; directionKey and
 * patternKey: the pose (preview "CharSetPose"); hueKey: the monster's hue.
 * animated: the character turns and walks, as RPG Maker shows a hero's or a
 * vehicle's.
 * Without jsonData, the values shown are given (fileName...) and picked()
 * says what was chosen.
 */
Rectangle {
    id: root

    property var jsonData: null
    property string key: ""
    /** A click (or Space) chooses the file; false: it is shown only (no hint when empty) */
    property bool pickable: true
    property string indexKey: ""
    property string directionKey: ""
    property string patternKey: ""
    property string hueKey: ""
    /** A FilePickerModel.Preview name: "CharSet", "CharSetPose", "FaceSet", "Monster" or "Image" */
    property string preview: "CharSet"
    /** The folder of the game (by default the preview's: CharSet, FaceSet, Monster; Picture for an Image) */
    property string folder: preview === "FaceSet" ? "FaceSet" : preview === "Monster" ? "Monster"
                          : preview === "Image" ? "Picture" : "CharSet"
    /** The title of the picker (empty: "Select from <folder>") */
    property string title
    /** The sprite drawn bigger (pixel art: whole numbers) */
    property real zoom: preview === "FaceSet" || preview === "Monster" ? 1 : 2
    /** Drawn half transparent (a monster's or a hero's option) */
    property bool transparent: false
    /** What the picture of a preview "Image" is drawn with (ProjectImageProvider's query: "tone=100,50,100,100") */
    property string imageQuery: ""
    /** The character turns and walks (preview "CharSet") */
    property bool animated: false
    /** The picture (preview "Image") turned by it: degrees clockwise, around its center */
    property real angle: 0
    /** The picture (preview "Image") keeps turning: degrees a second, clockwise above 0 */
    property real turnSpeed: 0
    /** The picture (preview "Image") wavers: its rows swing from side to side by up to this many of
     *  its pixels, a wave every 32 rows, 1.875 waves a second (EasyRPG Player's) */
    property real waver: 0
    /** The picture (preview "Image") magnified across and down (1: its size; 0: not drawn) */
    property real scaleX: 1
    property real scaleY: 1
    /** The picture (preview "Image") flipped across and down */
    property bool flipX: false
    property bool flipY: false
    /** The picture (preview "Image") is a spritesheet of this many columns and rows (0: whole), only
     *  one of its frames drawn: from 0, along the rows (one the sheet does not have: nothing) */
    property int columns: 0
    property int rows: 0
    property int frame: 0
    /** The frames of the spritesheet are played, each shown this many seconds (0: the frame given) */
    property real frameTime: 0
    /** Played once, the picture goes after the last frame; shown again a moment later */
    property bool once: false
    /** The frame drawn (-1: none, the frames played once) */
    readonly property int shownFrame: frameTime <= 0 ? frame : player.at < player.count ? player.at : -1
    /** Something of it can move: shown, in a window shown (a window closed keeps its items) */
    readonly property bool live: visible && Window.window !== null && Window.window.visible

    /** The angle the picture is drawn at, its turn included: what is drawn over it turns as much */
    readonly property real shownAngle: preview === "Image" && graphic.item ? graphic.item.rotation : 0

    /** The values shown (the data's) */
    property string fileName: nameField.value ?? ""
    property int spriteIndex: indexField.valid ? Number(indexField.value) : 0
    property int direction: directionField.valid ? Number(directionField.value) : 2
    property int pattern: patternField.valid ? Number(patternField.value) : 1
    property int hue: hueField.valid ? Number(hueField.value) : 0
    /** The pose drawn, by default the one of the data (an animation shows others) */
    property int shownDirection: direction
    property int shownPattern: pattern
    /** Where a picture (preview "Image") is drawn, in the field: what is drawn over it lines up */
    readonly property rect pictureRect: {
        const image = preview === "Image" ? graphic.item : null
        if (!image || image.paintedWidth <= 0) {
            return Qt.rect(0, 0, 0, 0)
        }
        return Qt.rect(graphic.x + (image.width - image.paintedWidth) / 2, graphic.y + (image.height - image.paintedHeight) / 2,
                       image.paintedWidth, image.paintedHeight)
    }

    /** A graphic was chosen (OK of the picker): its choice */
    signal picked(var choice)

    /** Opens the picker on the graphic shown */
    function pick() {
        const choice = Ez.Pickers.pickFile({ folder: root.folder, preview: root.preview, name: root.fileName,
                                             index: root.spriteIndex, direction: root.direction,
                                             pattern: root.pattern, hue: root.hue, title: root.title }, root)
        if (!choice) {
            return
        }
        if (nameField.valid) {
            nameField.value = choice.name
        }
        if (indexField.valid) {
            indexField.value = choice.index
        }
        if (directionField.valid) {
            directionField.value = choice.direction
        }
        if (patternField.valid) {
            patternField.value = choice.pattern
        }
        if (hueField.valid) {
            hueField.value = choice.hue
        }
        root.picked(choice)
    }

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor
    border.color: activeFocus ? Kirigami.Theme.focusColor : Ez.Metrics.sectionBorderColor
    radius: 2
    activeFocusOnTab: true
    implicitWidth: preview === "Image" ? 164 : (preview === "FaceSet" ? 48 : preview === "Monster" ? 120 : 24) * zoom + 8
    implicitHeight: preview === "Image" ? 124 : (preview === "FaceSet" ? 48 : preview === "Monster" ? 120 : 32) * zoom + 8

    Ez.JsonField {
        id: nameField
        source: root.jsonData
        path: root.key
    }
    Ez.JsonField {
        id: indexField
        source: root.indexKey !== "" ? root.jsonData : null
        path: root.indexKey
    }
    Ez.JsonField {
        id: directionField
        source: root.directionKey !== "" ? root.jsonData : null
        path: root.directionKey
    }
    Ez.JsonField {
        id: patternField
        source: root.patternKey !== "" ? root.jsonData : null
        path: root.patternKey
    }
    Ez.JsonField {
        id: hueField
        source: root.hueKey !== "" ? root.jsonData : null
        path: root.hueKey
    }

    // the frames of a spritesheet: the picture is loaded once, whole, and only moved
    Timer {
        id: player
        /** The frame shown; count: none, for a moment (once) */
        property int at: 0
        readonly property real count: Math.max(1, root.columns * root.rows)
        running: root.live && root.frameTime > 0 && root.fileName !== ""
        repeat: true
        // rounded down: at each frame of the screen for the fastest, not every other one
        interval: at < count ? Math.max(1, Math.min(2147483647, Math.floor(root.frameTime * 1000))) : 1000
        onTriggered: at = at + 1 < (root.once ? count + 1 : count) ? at + 1 : 0
        onRunningChanged: if (!running) at = 0
        onCountChanged: at = 0
    }
    // from the start with another speed
    onFrameTimeChanged: player.at = 0

    Loader {
        id: graphic
        anchors.centerIn: parent
        sourceComponent: root.preview === "FaceSet" ? face : root.preview === "Monster" ? monster
                       : root.preview === "Image" ? picture : character
    }
    Ez.PickHint {
        anchors.centerIn: parent
        availableWidth: root.width
        visible: root.fileName === "" && root.pickable
    }
    Component {
        id: character
        Ez.CharSetPaintedItem {
            projectData: Ez.ProjectData
            filename: root.fileName
            cellIndex: root.spriteIndex
            facing: root.shownDirection
            frame: root.shownPattern
            spin: root.animated
            walk: root.animated
            transparent: root.transparent
            width: 24 * root.zoom
            height: 32 * root.zoom
        }
    }
    Component {
        id: face
        Ez.FaceSetPaintedItem {
            projectData: Ez.ProjectData
            filename: root.fileName
            cellIndex: root.spriteIndex
            transparent: root.transparent
            width: 48 * root.zoom
            height: 48 * root.zoom
        }
    }
    Component {
        id: monster
        Ez.MonsterPaintedItem {
            projectData: Ez.ProjectData
            filename: root.fileName
            hue: root.hue
            transparent: root.transparent
            width: (root.width - 8)
            height: (root.height - 8)
        }
    }

    Component {
        id: picture
        Item {
            id: shown
            // at its size (magnified), smaller when it does not fit, with room
            // for its effect: turning, its diagonal; turned, its corners;
            // wavering, the swing of its rows
            readonly property real fit: {
                const w = frameWidth * Math.abs(root.scaleX)
                const h = frameHeight * Math.abs(root.scaleY)
                if (w <= 0 || h <= 0) {
                    return 1
                }
                let across = w
                let down = h
                if (root.turnSpeed !== 0) {
                    across = down = Math.hypot(w, h)
                } else if (root.angle % 180 !== 0) {
                    const turn = root.angle * Math.PI / 180
                    across = w * Math.abs(Math.cos(turn)) + h * Math.abs(Math.sin(turn))
                    down = w * Math.abs(Math.sin(turn)) + h * Math.abs(Math.cos(turn))
                }
                if (root.waver !== 0) {
                    across = w + 2 * Math.abs(root.waver * root.scaleX)
                }
                return Math.max(0, Math.min(1, (root.width - 8) / across, (root.height - 8) / down))
            }
            /** A pixel of the picture in the field, across and down */
            readonly property real zoomX: Math.abs(root.scaleX) * fit
            readonly property real zoomY: Math.abs(root.scaleY) * fit
            /** A spritesheet: the size of a frame, in its pixels (else the picture's) */
            readonly property bool sheet: root.columns > 0 && root.rows > 0
            readonly property int frameWidth: sheet ? Math.floor(image.implicitWidth / root.columns) : image.implicitWidth
            readonly property int frameHeight: sheet ? Math.floor(image.implicitHeight / root.rows) : image.implicitHeight
            // whole pixels for a frame: none of the next one beside it
            readonly property real paintedWidth: sheet ? Math.floor(frameWidth * zoomX) : frameWidth * zoomX
            readonly property real paintedHeight: sheet ? Math.floor(frameHeight * zoomY) : frameHeight * zoomY
            /** How far it turned (turnSpeed), and where its waver is */
            property real turned: 0
            property real phase: 0
            width: paintedWidth
            height: paintedHeight
            rotation: root.angle + turned
            opacity: root.transparent ? 0.5 : 1

            // the picture, or the frame of the spritesheet: the whole sheet
            // behind a window of the size of a frame
            Item {
                id: view
                anchors.fill: parent
                clip: shown.sheet
                Image {
                    id: image
                    readonly property int column: shown.sheet ? root.shownFrame % root.columns : 0
                    readonly property int row: shown.sheet ? Math.floor(root.shownFrame / root.columns) : 0
                    source: root.fileName === "" ? ""
                          : "image://project/" + root.folder + "/" + root.fileName + (root.imageQuery !== "" ? "?" + root.imageQuery : "")
                    // a picture per value tried: not kept
                    cache: root.imageQuery === ""
                    x: -column * shown.frameWidth * shown.zoomX
                    y: -row * shown.frameHeight * shown.zoomY
                    width: implicitWidth * shown.zoomX
                    height: implicitHeight * shown.zoomY
                    visible: shown.sheet ? root.shownFrame >= 0 && root.shownFrame < root.columns * root.rows
                           : root.frameTime <= 0 || root.shownFrame >= 0
                    smooth: false
                    // flipped around the center of what is shown
                    transform: Scale {
                        origin.x: view.width / 2 - image.x
                        origin.y: view.height / 2 - image.y
                        xScale: root.flipX ? -1 : 1
                        yScale: root.flipY ? -1 : 1
                    }
                    // loaded at once, not asynchronously: the project's images are
                    // read on this thread (ProjectImageProvider), and a load cut
                    // short by the window closing kept the Editor from quitting
                }
            }
            // wavering: each row of pixels shifted as EasyRPG Player shifts
            // it (the rows of the field: as its own magnified)
            Repeater {
                model: root.waver !== 0 && shown.zoomY > 0 ? Math.ceil(shown.height) : 0
                ShaderEffectSource {
                    required property int index
                    sourceItem: view
                    hideSource: true
                    sourceRect: Qt.rect(0, index, shown.width, 1)
                    smooth: false
                    x: Math.round(root.waver * shown.zoomX * Math.sin(shown.phase + index / shown.zoomY * Math.PI / 16))
                    y: index
                    width: shown.width
                    height: 1
                }
            }
            FrameAnimation {
                running: root.live && (root.turnSpeed !== 0 || root.waver !== 0)
                onTriggered: {
                    shown.turned = (shown.turned + root.turnSpeed * frameTime) % 360
                    // a wave each 32 frames, 60 frames a second
                    shown.phase = (shown.phase + Math.PI * 2 * 1.875 * frameTime) % (Math.PI * 2)
                }
                onRunningChanged: {
                    if (!running) {
                        shown.turned = 0
                        shown.phase = 0
                    }
                }
            }
        }
    }

    TapHandler {
        enabled: root.pickable
        onTapped: {
            root.forceActiveFocus()
            root.pick()
        }
    }
    Keys.onSpacePressed: if (root.pickable) root.pick()
    Keys.onReturnPressed: if (root.pickable) root.pick()
}
