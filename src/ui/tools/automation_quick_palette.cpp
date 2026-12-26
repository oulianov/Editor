/*
 * This file is part of EasyRPG Editor.
 *
 * EasyRPG Editor is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EasyRPG Editor is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with EasyRPG Editor. If not, see <http://www.gnu.org/licenses/>.
 */

#include "automation_quick_items.h"
#include "automation_quick_map.h"
#include "common/logging.h"
#include "model/map_document.h"
#include "ui/map/map_editor.h"
#include <QQuickItem>

namespace {

/** Runs a command on the palette of the window; a window without one leaves it */
template <bool (*command)(AutomationQuickMap& map, const QStringList& args)>
bool onPalette(AutomationQuick& quick, const QStringList& args) {
	AutomationQuickMap map(quick);
	return map.palette() ? command(map, args) : quick.leave();
}

const EditorState* editorState(const QQuickItem* palette) {
	return qobject_cast<EditorState*>(palette->property("editorState").value<QObject*>());
}

/** The names of the layers, by EditorState::layer() */
QStringList layers() {
	return {"lower", "upper", "event"};
}

bool click(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0;
	const QString option = args.value(3);
	if (!toInts(args, 1, {&x, &y}) || (!option.isEmpty() && option != "right")) {
		return map.quick.usage();
	}
	map.click(map.paletteCellPoint(x, y), option == "right" ? Qt::RightButton : Qt::LeftButton);
	return true;
}

bool drag(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0, x2 = 0, y2 = 0;
	const QString option = args.value(5);
	if (!toInts(args, 1, {&x, &y, &x2, &y2}) || (!option.isEmpty() && option != "cancel")) {
		return map.quick.usage();
	}
	if (option != "cancel") {
		map.drag(QPoint(x, y), QPoint(x2, y2), Qt::LeftButton, true);
		return true;
	}
	// the right button before the left one is released
	const QPointF from = map.paletteCellPoint(x, y);
	const QPointF to = map.paletteCellPoint(x2, y2);
	map.mouse(QEvent::MouseMove, from, Qt::NoButton, Qt::NoButton);
	map.mouse(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
	map.mouse(QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
	map.mouse(QEvent::MouseButtonPress, to, Qt::RightButton, Qt::LeftButton | Qt::RightButton);
	map.mouse(QEvent::MouseButtonRelease, to, Qt::RightButton, Qt::LeftButton);
	map.mouse(QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
	return true;
}

// Ctrl + wheel over a cell of the palette: its zoom
bool wheel(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0, delta = 0;
	const bool touchpad = args.size() == 6;
	if (!toInts(args, 1, {&x, &y, &delta}) || args[4] != "ctrl" || (touchpad && args[5] != "touchpad")) {
		return map.quick.usage();
	}
	map.wheel(map.paletteCellPoint(x, y), delta, Qt::ControlModifier, touchpad);
	return true;
}

bool expectFrame(AutomationQuickMap& map, const QStringList& args) {
	const bool lower = args[1] == "lower";
	if (!lower && args[1] != "upper") {
		return map.expectRect(QStringLiteral("the palette's selection"), map.palette()->property("selectionRect").toRect(), args);
	}
	// the frame of a side of the palette, in its own cells: the side by
	// side's lower tiles (alone: the layer edited's), or the upper ones
	const auto* picker = map.palette()->property(lower ? "picker" : "upperPicker").value<QObject*>();
	return picker && map.expectRect(QStringLiteral("the frame of the %1 tiles").arg(args[1]), picker->property("selection").toRect(), args, 2);
}

bool expectSplit(AutomationQuickMap& map, const QStringList& args) {
	if (!isOnOff(args[1])) {
		return map.quick.usage();
	}
	const bool on = args[1] == "on";
	return map.palette()->property("split").toBool() == on
		|| map.quick.fail(QStringLiteral("the palette %1 (%2 wide)").arg(QLatin1String(on ? "shows a layer" : "shows both layers"))
			.arg(map.palette()->width()));
}

bool expectZoom(AutomationQuickMap& map, const QStringList& args) {
	const double zoom = map.palette()->property("zoom").toDouble();
	return qFuzzyCompare(zoom, args[1].toDouble())
		|| map.quick.fail(QStringLiteral("the palette's zoom is %1, not %2").arg(zoom).arg(args[1]));
}

// the layer edited, as the tool bar's layer buttons set it
bool expectLayer(AutomationQuickMap& map, const QStringList& args) {
	const EditorState* state = editorState(map.palette());
	if (!state || !layers().contains(args[1])) {
		return map.quick.usage();
	}
	const QString layer = layers().at(state->layer());
	return layer == args[1]
		|| map.quick.fail(QStringLiteral("the layer edited is the %1 one, not the %2 one").arg(layer, args[1]));
}

bool logPalette(AutomationQuickMap& map, const QStringList&) {
	QQuickItem* palette = map.palette();
	// its size, zoom, layout, the layer edited, the frames of both sides
	const auto* state = editorState(palette);
	const auto frame = [palette](const char* picker) {
		const auto* side = palette->property(picker).value<QObject*>();
		return side ? AutomationQuickMap::rectText(side->property("selection").toRect()) : QStringLiteral("?");
	};
	// side by side from: 12 columns, the gap, the scroll bar
	const QQuickItem* bar = QuickItems::named(QuickItems::tree(palette), QStringLiteral("paletteScrollY"));
	const double both = 12 * palette->property("cellSize").toDouble() + palette->property("gap").toDouble()
		+ (bar ? bar->implicitWidth() : 0);
	qCInfo(lcAutomation).noquote() << QStringLiteral("palette: %1x%2, zoom %3, %4 (side by side from %5), layer %6, frame %7, lower/left %8, upper %9")
		.arg(palette->width()).arg(palette->height()).arg(palette->property("zoom").toDouble())
		.arg(palette->property("split").toBool() ? "side by side" : "alone").arg(both)
		.arg(state ? layers().value(state->layer()) : QStringLiteral("?"))
		.arg(AutomationQuickMap::rectText(palette->property("selectionRect").toRect()), frame("picker"), frame("upperPicker"));
	return true;
}

}

std::span<const AutomationQuickCommand> AutomationQuickCommands::palette() {
	static const AutomationQuickCommand commands[] = {
		{"palette-click", "X Y [right]", 2, 3, onPalette<click>},
		{"palette-drag", "X1 Y1 X2 Y2 [cancel]", 4, 5, onPalette<drag>},
		{"palette-wheel", "X Y DELTA ctrl [touchpad]", 4, 5, onPalette<wheel>},
		{"expect-palette", "[lower|upper] X Y W H|none", 1, 5, onPalette<expectFrame>},
		{"expect-palette-split", "on/off", 1, 1, onPalette<expectSplit>},
		{"expect-palette-zoom", "ZOOM", 1, 1, onPalette<expectZoom>},
		{"expect-layer", "lower|upper|event", 1, 1, onPalette<expectLayer>},
		{"log-palette", "", 0, 0, onPalette<logPalette>},
	};
	return commands;
}
