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

#include "automation_quick_commands.h"
#include <QHash>
#include <QLineF>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtMath>
#include <algorithm>
#include <optional>
#include <qpa/qwindowsysteminterface.h>

namespace {

/*
 * The cells of a map or tile view (MapCellView: mapPreview, chipSelector)
 */

/** The middle of a cell of a view (MapCellView.cellPoint), in the scene, scrolled into view */
std::optional<QPointF> cellPoint(QQuickItem* view, int x, int y) {
	QVariant point;
	if (x < 0 || y < 0 || x >= view->property("columns").toInt() || y >= view->property("rows").toInt()
			|| !QMetaObject::invokeMethod(view, "cellPoint", Q_RETURN_ARG(QVariant, point), Q_ARG(QVariant, x), Q_ARG(QVariant, y))) {
		return std::nullopt;
	}
	return view->mapToScene(point.toPointF());
}

/** The cell of NAME X Y, the line's first arguments, of view, the item NAME; none once failed */
std::optional<QPointF> firstCell(AutomationQuick& quick, const QStringList& args, QQuickItem* view) {
	int x = 0, y = 0;
	if (!toInts(args, 2, {&x, &y})) {
		quick.usage();
		return std::nullopt;
	}
	const auto cell = view ? cellPoint(view, x, y) : std::nullopt;
	if (!cell) {
		quick.fail(QStringLiteral("no cell %1 %2 in %3").arg(x).arg(y).arg(args[1]));
	}
	return cell;
}

// The events are delivered at once: a point is right until the view scrolls
// for the next cell
void pressAt(AutomationQuick& quick, const QPointF& point) {
	quick.mouseNow(quick.window(), point, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
}

void releaseAt(AutomationQuick& quick, const QPointF& point) {
	quick.mouseNow(quick.window(), point, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
}

bool clickCell(AutomationQuick& quick, const QStringList& args, bool twice) {
	const auto cell = firstCell(quick, args, quick.item(args[1]));
	if (!cell) {
		return false;
	}
	for (int i = 0; i < (twice ? 2 : 1); ++i) {
		pressAt(quick, *cell);
		releaseAt(quick, *cell);
	}
	return true;
}

bool previewClick(AutomationQuick& quick, const QStringList& args) {
	return clickCell(quick, args, false);
}

bool previewDoubleClick(AutomationQuick& quick, const QStringList& args) {
	return clickCell(quick, args, true);
}

bool previewDrag(AutomationQuick& quick, const QStringList& args) {
	QQuickItem* view = quick.item(args[1]);
	const auto first = firstCell(quick, args, view);
	if (!first) {
		return false;
	}
	pressAt(quick, *first);
	int x = 0, y = 0;
	const auto second = toInts(args, 4, {&x, &y}) ? cellPoint(view, x, y) : std::nullopt;
	if (!second) {
		releaseAt(quick, *first);
		return quick.fail(QStringLiteral("no cell %1 %2 in %3").arg(args[4], args[5], args[1]));
	}
	quick.mouseNow(quick.window(), *second, Qt::LeftButton, Qt::NoButton, QEvent::MouseMove);
	releaseAt(quick, *second);
	return true;
}

/*
 * The points of an item (a tile view, a graphic), in its own coordinates
 */

/** An event of the mouse at a point of an item */
void mouseAt(AutomationQuick& quick, const QQuickItem* item, const QPointF& point, Qt::MouseButtons buttons, Qt::MouseButton button,
		QEvent::Type type, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
	quick.mouse(quick.window(), item->mapToScene(point), buttons, button, type, modifiers);
}

bool viewClick(AutomationQuick& quick, const QStringList& args) {
	QQuickItem* item = quick.require(args[1]);
	if (!item) {
		return false;
	}
	int x = 0, y = 0;
	Qt::MouseButton button = Qt::LeftButton;
	bool twice = false;
	for (const QString& option : args.mid(4)) {
		if (option == QLatin1String("right")) {
			button = Qt::RightButton;
		} else if (option == QLatin1String("double")) {
			twice = true;
		} else {
			return quick.usage();
		}
	}
	if (!toInts(args, 2, {&x, &y})) {
		return quick.usage();
	}
	const QPointF at(x, y);
	AutomationQuick::scrollTo(item, QRectF(at, at).adjusted(-1, -1, 1, 1));
	mouseAt(quick, item, at, Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
	for (int i = 0; i < (twice ? 2 : 1); ++i) {
		mouseAt(quick, item, at, button, button, QEvent::MouseButtonPress);
		mouseAt(quick, item, at, Qt::NoButton, button, QEvent::MouseButtonRelease);
	}
	return true;
}

bool viewDrag(AutomationQuick& quick, const QStringList& args) {
	QQuickItem* item = quick.require(args[1]);
	if (!item) {
		return false;
	}
	int x = 0, y = 0, x2 = 0, y2 = 0;
	// the right button, the keys held during the drag, Escape before the
	// button is released, or the button still held (view-release follows)
	Qt::MouseButton button = Qt::LeftButton;
	Qt::KeyboardModifiers modifiers = Qt::NoModifier;
	bool escape = false;
	bool hold = false;
	for (const QString& option : args.mid(6)) {
		if (option == QLatin1String("right")) {
			button = Qt::RightButton;
		} else if (option == QLatin1String("shift")) {
			modifiers |= Qt::ShiftModifier;
		} else if (option == QLatin1String("ctrl")) {
			modifiers |= Qt::ControlModifier;
		} else if (option == QLatin1String("escape")) {
			escape = true;
		} else if (option == QLatin1String("hold")) {
			hold = true;
		} else {
			return quick.usage();
		}
	}
	if (!toInts(args, 2, {&x, &y, &x2, &y2})) {
		return quick.usage();
	}
	const QPointF from(x, y);
	const QPointF to(x2, y2);
	AutomationQuick::scrollTo(item, QRectF(from, to).normalized().adjusted(-1, -1, 1, 1));
	mouseAt(quick, item, from, Qt::NoButton, Qt::NoButton, QEvent::MouseMove, modifiers);
	mouseAt(quick, item, from, button, button, QEvent::MouseButtonPress, modifiers);
	// small steps, as a hand would
	const int steps = std::max(1, qRound(QLineF(from, to).length() / 4));
	for (int i = 1; i <= steps; ++i) {
		mouseAt(quick, item, from + (to - from) * i / steps, button, Qt::NoButton, QEvent::MouseMove, modifiers);
	}
	if (escape) {
		AutomationQuick::sendKey(quick.window(), Qt::Key_Escape, modifiers);
	}
	if (!hold) {
		mouseAt(quick, item, to, Qt::NoButton, button, QEvent::MouseButtonRelease, modifiers);
	}
	return true;
}

/** NAME X Y [right] of view-press and view-release */
struct HalfClick {
	QQuickItem* item = nullptr;
	QPoint at;
	Qt::MouseButton button = Qt::LeftButton;
};

/** None once failed */
std::optional<HalfClick> halfClick(AutomationQuick& quick, const QStringList& args) {
	int x = 0, y = 0;
	QQuickItem* item = quick.item(args[1]);
	if (!item || !toInts(args, 2, {&x, &y}) || (args.size() == 5 && args[4] != QLatin1String("right"))) {
		quick.usage();
		return std::nullopt;
	}
	return HalfClick{item, QPoint(x, y), args.size() == 5 ? Qt::RightButton : Qt::LeftButton};
}

// what the press does is seen before the release (a right-click menu opens
// on the press)
bool viewPress(AutomationQuick& quick, const QStringList& args) {
	const auto click = halfClick(quick, args);
	if (!click) {
		return false;
	}
	AutomationQuick::scrollTo(click->item, QRectF(click->at.x() - 1, click->at.y() - 1, 2, 2));
	mouseAt(quick, click->item, click->at, Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
	mouseAt(quick, click->item, click->at, click->button, click->button, QEvent::MouseButtonPress);
	return true;
}

bool viewRelease(AutomationQuick& quick, const QStringList& args) {
	const auto click = halfClick(quick, args);
	if (!click) {
		return false;
	}
	mouseAt(quick, click->item, click->at, Qt::NoButton, click->button, QEvent::MouseButtonRelease);
	return true;
}

// the wheel turned over a point of an item (a notch is 120); with a phase,
// the fingers on a trackpad, in pixels (a click with two fingers scrolls a
// little between its press and its release)
bool viewWheel(AutomationQuick& quick, const QStringList& args) {
	static const QHash<QString, Qt::ScrollPhase> phases = {
		{ QStringLiteral("begin"), Qt::ScrollBegin },
		{ QStringLiteral("update"), Qt::ScrollUpdate },
		{ QStringLiteral("end"), Qt::ScrollEnd },
	};
	int x = 0, y = 0, delta = 0;
	const bool phased = args.size() == 6;
	const QQuickItem* item = quick.item(args[1]);
	if (!item || !toInts(args, 2, {&x, &y, &delta}) || (phased && !phases.contains(args[5]))) {
		return quick.usage();
	}
	const QPointF scene = item->mapToScene(QPointF(x, y));
	const auto at = AutomationQuick::native(quick.window(), scene);
	if (phased) {
		// the pointer stays where it is (a button may be held)
		QWindowSystemInterface::handleWheelEvent(quick.window(), quick.nextTime(), at.local, at.global, QPoint(0, delta),
			QPoint(0, delta), Qt::NoModifier, phases.value(args[5]));
		return true;
	}
	quick.mouse(quick.window(), scene, Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
	QWindowSystemInterface::handleWheelEvent(quick.window(), quick.nextTime(), at.local, at.global, QPoint(), QPoint(0, delta),
		Qt::NoModifier);
	return true;
}

}

std::span<const AutomationQuickCommand> AutomationQuickCommands::views() {
	static const AutomationQuickCommand commands[] = {
		{"preview-click", "NAME X Y", 3, 3, previewClick},
		{"preview-double-click", "NAME X Y", 3, 3, previewDoubleClick},
		{"preview-drag", "NAME X1 Y1 X2 Y2", 5, 5, previewDrag},
		{"view-click", "NAME X Y [right|double]", 3, -1, viewClick},
		{"view-drag", "NAME X Y X2 Y2 [right] [shift] [ctrl] [escape] [hold]", 5, -1, viewDrag},
		{"view-press", "NAME X Y [right]", 3, 4, viewPress},
		{"view-release", "NAME X Y [right]", 3, 4, viewRelease},
		{"view-wheel", "NAME X Y DELTA [begin|update|end]", 4, 5, viewWheel},
	};
	return commands;
}
