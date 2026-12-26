// SPDX-FileCopyrightText: EasyRPG Editor Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick.Controls as Controls
import org.easyrpg.editor as Ez

/** A tab of an Ez.TabBar: as wide as its text (Breeze shares the width of the bar between them) */
Controls.TabButton {
    width: implicitWidth
    font: Ez.Metrics.font
}
