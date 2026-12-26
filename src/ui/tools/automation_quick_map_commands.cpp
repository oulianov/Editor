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

#include "automation_quick_map.h"
#include "common/logging.h"
#include "model/autotile.h"
#include "model/map_document.h"
#include "ui/map/map_editor.h"
#include <QElapsedTimer>
#include <QKeySequence>
#include <QMetaEnum>
#include <QPointer>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <qpa/qwindowsysteminterface.h>

namespace {

/**
 * Times the frames of a window while its map view scrolls a step a frame
 * (back at the edges), and logs them once it has enough
 */
class FrameProbe : public QObject
{
public:
	FrameProbe(QQuickWindow* window, QQuickItem* view, int frames, const QPointF& step, const QString& name) :
		QObject(window), m_window(window), m_view(view), m_frames(frames), m_step(step), m_name(name)
	{
		// on the thread of the scene graph: what a frame costs it
		connect(window, &QQuickWindow::beforeSynchronizing, this, [this]() { m_render.start(); }, Qt::DirectConnection);
		connect(window, &QQuickWindow::frameSwapped, this, [this]() {
			if (m_render.isValid())
				m_renderTimes.append(m_render.nsecsElapsed() / 1e6);
		}, Qt::DirectConnection);
		connect(window, &QQuickWindow::frameSwapped, this, &FrameProbe::nextFrame, Qt::QueuedConnection);
		m_interval.start();
		m_window->update();
	}

private:
	void nextFrame()
	{
		if (!m_view || m_done)
			return;
		m_intervals.append(m_interval.nsecsElapsed() / 1e6);
		m_interval.restart();
		if (m_intervals.size() >= m_frames) {
			m_done = true;
			report();
			deleteLater();
			return;
		}
		// a step, back at the ends
		for (const auto& [axis, size, view_size, step] : {
				std::tuple{"contentX", "contentWidth", "width", &m_step.rx()},
				std::tuple{"contentY", "contentHeight", "height", &m_step.ry()}}) {
			if (*step == 0)
				continue;
			const qreal end = m_view->property(size).toReal() - m_view->property(view_size).toReal();
			qreal next = m_view->property(axis).toReal() + *step;
			if (next < 0 || next > end) {
				*step = -*step;
				next = std::clamp(next, 0.0, std::max(0.0, end));
			}
			m_view->setProperty(axis, next);
		}
		m_window->update();
	}

	void report() const
	{
		auto stats = [](QList<double> times) {
			if (times.isEmpty())
				return QStringLiteral("none");
			std::ranges::sort(times);
			const double mean = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
			const double p95 = times[std::min<qsizetype>(times.size() - 1, times.size() * 95 / 100)];
			return QStringLiteral("mean %1 ms, median %2 ms, 95% %3 ms, max %4 ms")
				.arg(mean, 0, 'f', 2).arg(times[times.size() / 2], 0, 'f', 2).arg(p95, 0, 'f', 2).arg(times.last(), 0, 'f', 2);
		};
		// the first is the scene graph made for the view
		const QList<double> intervals = m_intervals.mid(1);
		const QString api = m_window->rendererInterface()->graphicsApi() == QSGRendererInterface::Software
			? QStringLiteral("software") : QStringLiteral("rhi %1").arg(m_window->rendererInterface()->graphicsApi());
		qCInfo(lcAutomation).noquote() << QStringLiteral("map frames (%1, %2, pixel ratio %3): %4 frames, between them: %5")
			.arg(m_name, api).arg(m_window->effectiveDevicePixelRatio()).arg(intervals.size()).arg(stats(intervals));
		qCInfo(lcAutomation).noquote() << QStringLiteral("map frames (%1): synchronizing and rendering: %2").arg(m_name, stats(m_renderTimes.mid(1)));
	}

	QPointer<QQuickWindow> m_window;
	QPointer<QQuickItem> m_view;
	int m_frames;
	QPointF m_step;
	QString m_name;
	bool m_done = false;
	QElapsedTimer m_interval;
	QElapsedTimer m_render;
	QList<double> m_intervals;
	QList<double> m_renderTimes;
};

/** Runs a command on the map of the window; a window without a map leaves it */
template <bool (*command)(AutomationQuickMap& map, const QStringList& args)>
bool onMap(AutomationQuick& quick, const QStringList& args) {
	AutomationQuickMap map(quick);
	return map.hasMap() ? command(map, args) : quick.leave();
}

/** Whether the words after the cells (the button, the keys held) are of allowed */
bool onlyWords(const QStringList& words, const QStringList& allowed) {
	return std::ranges::all_of(words, [&](const QString& word) { return allowed.contains(word); });
}

/*
 * The mouse and the keys
 */

bool clickCell(AutomationQuickMap& map, const QStringList& args, bool twice) {
	int x = 0, y = 0;
	const QStringList words = args.mid(3);
	if (!toInts(args, 1, {&x, &y}) || !onlyWords(words, {"left", "right", "middle", "shift"})) {
		return map.quick.usage();
	}
	const Qt::MouseButton button = words.contains("right") ? Qt::RightButton
		: words.contains("middle") ? Qt::MiddleButton : Qt::LeftButton;
	map.click(map.cellPoint(x, y, true), button, twice, words.contains("shift") ? Qt::ShiftModifier : Qt::NoModifier);
	return true;
}

bool click(AutomationQuickMap& map, const QStringList& args) {
	return clickCell(map, args, false);
}

bool doubleClick(AutomationQuickMap& map, const QStringList& args) {
	return clickCell(map, args, true);
}

bool drag(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0, x2 = 0, y2 = 0;
	const QStringList words = args.mid(5);
	if (!toInts(args, 1, {&x, &y, &x2, &y2}) || !onlyWords(words, {"right", "shift"})) {
		return map.quick.usage();
	}
	map.drag(QPoint(x, y), QPoint(x2, y2), words.contains("right") ? Qt::RightButton : Qt::LeftButton, false,
		words.contains("shift") ? Qt::ShiftModifier : Qt::NoModifier);
	return true;
}

bool press(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0;
	if (!toInts(args, 1, {&x, &y})) {
		return map.quick.usage();
	}
	const Qt::MouseButton button = args.value(3) == "right" ? Qt::RightButton
		: args.value(3) == "middle" ? Qt::MiddleButton : Qt::LeftButton;
	const QPointF at = map.cellPoint(x, y, true);
	auto& pointer = AutomationQuickMap::pointer();
	pointer.pressScroll = map.scroll();
	map.mouse(QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
	map.mouse(QEvent::MouseButtonPress, at, button, pointer.buttons | button);
	return true;
}

// the buttons held stay held
bool move(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0;
	if (!toInts(args, 1, {&x, &y})) {
		return map.quick.usage();
	}
	const Qt::MouseButtons held = AutomationQuickMap::pointer().buttons;
	map.mouse(QEvent::MouseMove, map.cellPoint(x, y, held == Qt::NoButton), Qt::NoButton, held);
	return true;
}

// past an edge of the view, the other coordinate kept
bool moveOut(AutomationQuickMap& map, const QStringList& args) {
	int pixels = 0;
	if (!toInt(args[2], pixels)) {
		return map.quick.usage();
	}
	const auto& pointer = AutomationQuickMap::pointer();
	const QQuickItem* view = map.view();
	const QRectF shown = view->mapRectToScene(QRectF(0, 0, view->width(), view->height()));
	QPointF at = pointer.window == map.quick.window() ? pointer.position : shown.center();
	if (args[1] == "left") {
		at.setX(shown.left() - pixels);
	} else if (args[1] == "right") {
		at.setX(shown.right() + pixels);
	} else if (args[1] == "up") {
		at.setY(shown.top() - pixels);
	} else if (args[1] == "down") {
		at.setY(shown.bottom() + pixels);
	} else {
		return map.quick.usage();
	}
	map.mouse(QEvent::MouseMove, at, Qt::NoButton, pointer.buttons);
	return true;
}

bool release(AutomationQuickMap& map, const QStringList&) {
	const auto pointer = AutomationQuickMap::pointer();
	const Qt::MouseButton button = pointer.buttons & Qt::LeftButton ? Qt::LeftButton
		: pointer.buttons & Qt::RightButton ? Qt::RightButton : Qt::MiddleButton;
	map.mouse(QEvent::MouseButtonRelease, pointer.position, button, pointer.buttons & ~button);
	return true;
}

// as typed on the map: the shortcuts of the window unless the map takes the
// key first (ShortcutOverride), else the map
bool key(AutomationQuickMap& map, const QStringList& args) {
	const QKeySequence sequence = QKeySequence::fromString(args[1]);
	if (sequence.isEmpty()) {
		return map.quick.usage();
	}
	using Sync = QWindowSystemInterface::SynchronousDelivery;
	const QKeyCombination key = sequence[0];
	QQuickWindow* window = map.quick.window();
	AutomationQuick::activate(window);
	map.canvas()->forceActiveFocus(Qt::OtherFocusReason);
	if (QWindowSystemInterface::handleShortcutEvent(window, map.quick.nextTime(), key.key(), key.keyboardModifiers(), 0, 0, 0)) {
		return true;
	}
	QWindowSystemInterface::handleKeyEvent<Sync>(window, map.quick.nextTime(), QEvent::KeyPress, key.key(), key.keyboardModifiers());
	QWindowSystemInterface::handleKeyEvent<Sync>(window, map.quick.nextTime(), QEvent::KeyRelease, key.key(), key.keyboardModifiers());
	return true;
}

// a wheel turned over a cell (a notch is 120), with Ctrl to zoom
bool wheel(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0, delta = 0;
	const QStringList words = args.mid(4);
	if (!toInts(args, 1, {&x, &y, &delta}) || !onlyWords(words, {"ctrl", "meta", "shift", "touchpad"})) {
		return map.quick.usage();
	}
	Qt::KeyboardModifiers modifiers;
	modifiers.setFlag(Qt::ControlModifier, words.contains("ctrl"));
	modifiers.setFlag(Qt::MetaModifier, words.contains("meta"));
	modifiers.setFlag(Qt::ShiftModifier, words.contains("shift"));
	map.wheel(map.cellPoint(x, y, true), delta, modifiers, words.contains("touchpad"));
	return true;
}

// a trackpad pinch over the middle of the view, the fingers spreading
// (factor above 1) or closing, in ten events as macOS
bool pinch(AutomationQuickMap& map, const QStringList& args) {
	bool ok = false;
	const double factor = args[2].toDouble(&ok);
	if (args[1] != "map" || !ok || factor <= 0) {
		return map.quick.usage();
	}
	QQuickWindow* window = map.quick.window();
	const auto* view = map.view();
	const QPointF at = view->mapToScene(QPointF(view->width() / 2, view->height() / 2));
	const auto [local, global] = AutomationQuick::native(window, at);
	// a touchpad, as the platform has
	static const QPointingDevice* touchpad = [] {
		auto* device = new QPointingDevice(QStringLiteral("automation touchpad"), 1000, QInputDevice::DeviceType::TouchPad,
			QPointingDevice::PointerType::Finger, QInputDevice::Capability::Position, 5, 0);
		QWindowSystemInterface::registerInputDevice(device);
		return device;
	}();
	map.mouse(QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
	const double step = std::pow(factor, 0.1) - 1.0;
	QWindowSystemInterface::handleGestureEvent(window, map.quick.nextTime(), touchpad, Qt::BeginNativeGesture, local, global, 2);
	for (int i = 0; i < 10; ++i)
		QWindowSystemInterface::handleGestureEventWithRealValue(window, map.quick.nextTime(), touchpad, Qt::ZoomNativeGesture, step, local, global, 2);
	QWindowSystemInterface::handleGestureEvent(window, map.quick.nextTime(), touchpad, Qt::EndNativeGesture, local, global, 2);
	QWindowSystemInterface::flushWindowSystemEvents();
	qCInfo(lcAutomation).noquote() << QStringLiteral("map zoomed x%1").arg(map.editor()->scale());
	return true;
}

/*
 * The view
 */

// as the zoom menu sets it, snapped to the screen
bool setZoom(AutomationQuickMap& map, const QStringList& args) {
	bool ok = false;
	const double zoom = args[1].toDouble(&ok);
	if (!ok || zoom <= 0) {
		return map.quick.usage();
	}
	map.editor()->setScale(zoom);
	return true;
}

// the dashed boundaries of an area, centered (MapCanvas.showArea)
bool showArea(AutomationQuickMap& map, const QStringList& args) {
	const std::optional<QRect> area = AutomationQuickMap::toRect(args, 1);
	if (!area) {
		return map.quick.usage();
	}
	return QMetaObject::invokeMethod(map.canvas(), "showArea", Q_ARG(QVariant, QRectF(*area)));
}

// the view at a point of the map, in its pixels (expect-scrolled from there)
bool scrollTo(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0;
	if (!toInts(args, 1, {&x, &y})) {
		return map.quick.usage();
	}
	const bool done = QMetaObject::invokeMethod(map.canvas(), "scrollTo", Q_ARG(QVariant, x), Q_ARG(QVariant, y), Q_ARG(QVariant, true));
	AutomationQuickMap::pointer().pressScroll = map.scroll();
	return done;
}

// times the next frames while the view scrolls (x, y pixels a frame);
// logged once done, with the rest of the line: wait meanwhile
bool timeFrames(AutomationQuickMap& map, const QStringList& args) {
	int frames = 0, x = 0, y = 0;
	if (!toInts(args, 1, {&frames, &x, &y}) || frames <= 1) {
		return map.quick.usage();
	}
	new FrameProbe(map.quick.window(), map.view(), frames, QPointF(x, y), textFrom(args, 4));
	return true;
}

bool logMap(AutomationQuickMap& map, const QStringList&) {
	const QRectF cells = map.editor()->viewCells();
	qCInfo(lcAutomation).noquote() << QStringLiteral("map: zoom %1, scrolled to %2, %3, cells %4,%5 to %6,%7 shown, selection %8, brush %9")
		.arg(map.editor()->scale()).arg(map.scroll().x()).arg(map.scroll().y()).arg(cells.left(), 0, 'f', 1).arg(cells.top(), 0, 'f', 1)
		.arg(cells.right(), 0, 'f', 1).arg(cells.bottom(), 0, 'f', 1).arg(AutomationQuickMap::rectText(map.editor()->selectionRect()), AutomationQuickMap::rectText(map.editor()->brushRect()))
		// the window's: the hand of a drag with the middle button
		+ QStringLiteral(", window cursor %1").arg(QLatin1String(QMetaEnum::fromType<Qt::CursorShape>().valueToKey(map.quick.window()->cursor().shape())));
	return true;
}

/*
 * Expectations
 */

// the tiles picked for the layer edited: the first one, the size
bool expectPicked(AutomationQuickMap& map, const QStringList& args) {
	int expected = 0, w = 0, h = 0;
	if (!toInts(args, 1, {&expected, &w, &h})) {
		return map.quick.usage();
	}
	const EditorState* state = map.editor()->state();
	const int tile = state->selection(0, 0);
	if (tile != expected || state->selWidth() != w || state->selHeight() != h) {
		return map.quick.fail(QStringLiteral("the tiles picked are %1 (%2 x %3), not %4 (%5 x %6)").arg(tile)
			.arg(state->selWidth()).arg(state->selHeight()).arg(expected).arg(w).arg(h));
	}
	return true;
}

bool expectTile(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0, expected = 0;
	const bool lower = args[1] == "lower";
	const bool exact = args.size() == 6;
	if ((!lower && args[1] != "upper") || !toInts(args, 2, {&x, &y, &expected}) || (exact && args[5] != "exact")) {
		return map.quick.usage();
	}
	const int tile = map.document()->tileAt(lower ? EditorState::LOWER : EditorState::UPPER, x, y);
	// lower tiles: the terrain is compared (autotiles change with their
	// neighbours), unless exact: the borders too
	const bool same = lower && !exact
		? Autotile::translate(static_cast<short>(tile)) == Autotile::translate(static_cast<short>(expected))
		: tile == expected;
	return same || map.quick.fail(QStringLiteral("%1 tile at %2,%3 is %4, not %5").arg(args[1]).arg(x).arg(y).arg(tile).arg(expected));
}

bool expectEvent(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0, id = 0;
	if (!toInts(args, 1, {&x, &y, &id})) {
		return map.quick.usage();
	}
	const int found = map.document()->eventIdAt(x, y);
	return found == id || map.quick.fail(QStringLiteral("event at %1,%2 is %3, not %4").arg(x).arg(y).arg(found).arg(id));
}

bool expectCell(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0;
	if (!toInts(args, 1, {&x, &y})) {
		return map.quick.usage();
	}
	const QPoint cell = map.editor()->selectedCell();
	return cell == QPoint(x, y)
		|| map.quick.fail(QStringLiteral("the cell selected is %1,%2, not %3,%4").arg(cell.x()).arg(cell.y()).arg(x).arg(y));
}

// the cell under the pointer now (after a zoom, a scroll)
bool expectCellUnder(AutomationQuickMap& map, const QStringList& args) {
	int x = 0, y = 0;
	if (!toInts(args, 1, {&x, &y})) {
		return map.quick.usage();
	}
	QVariant found;
	const QPointF at = AutomationQuickMap::pointer().position;
	QMetaObject::invokeMethod(map.canvas(), "cellAtScene", Q_RETURN_ARG(QVariant, found), Q_ARG(QVariant, at.x()), Q_ARG(QVariant, at.y()));
	const QPointF cell = found.toPointF();
	return cell.toPoint() == QPoint(x, y)
		|| map.quick.fail(QStringLiteral("the cell under the pointer is %1,%2, not %3,%4").arg(cell.x()).arg(cell.y()).arg(x).arg(y));
}

bool expectZoom(AutomationQuickMap& map, const QStringList& args) {
	bool ok = false;
	const double zoom = args[1].toDouble(&ok);
	const double shown = map.canvas()->property("zoom").toDouble();
	const double scale = map.editor()->scale();
	return (ok && qFuzzyCompare(zoom, shown) && qFuzzyCompare(zoom, scale))
		|| map.quick.fail(QStringLiteral("the zoom is %1 (shown %2), not %3").arg(scale).arg(shown).arg(args[1]));
}

bool expectSelection(AutomationQuickMap& map, const QStringList& args) {
	return map.expectRect(QStringLiteral("the selection"), map.editor()->selectionRect(), args);
}

bool expectBrush(AutomationQuickMap& map, const QStringList& args) {
	return map.expectRect(QStringLiteral("the brush"), map.editor()->brushRect(), args);
}

bool expectFloating(AutomationQuickMap& map, const QStringList& args) {
	return map.expectRect(QStringLiteral("the pasted tiles"), map.editor()->floatingRect(), args);
}

bool expectCursor(AutomationQuickMap& map, const QStringList& args) {
	const MapEditor* editor = map.editor();
	const QLatin1String shown(QMetaEnum::fromType<MapEditor::Cursor>().valueToKey(editor->cursor()));
	if (args[1] != shown) {
		return map.quick.fail(QStringLiteral("the cursor is %1, not %2").arg(shown, args[1]));
	}
	// over the map, the overlay shows it
	const auto* overlay = map.canvas()->property("overlay").value<QQuickItem*>();
	const bool has_cursor = overlay && overlay->cursor().shape() != Qt::ArrowCursor;
	if (overlay && has_cursor != (editor->cursor() != MapEditor::ArrowCursor)) {
		return map.quick.fail(QStringLiteral("the map does not show the cursor %1").arg(args[1]));
	}
	return true;
}

bool expectDragging(AutomationQuickMap& map, const QStringList& args) {
	const bool dragging = map.editor()->isDragging();
	return dragging == (args[1] == "on")
		|| map.quick.fail(QStringLiteral("the map is %1 dragged on").arg(QLatin1String(dragging ? "" : "not")));
}

// since the last map-press or map-scroll
bool expectScrolled(AutomationQuickMap& map, const QStringList& args) {
	const QPointF moved = map.scroll() - AutomationQuickMap::pointer().pressScroll;
	const QString direction = moved.x() < 0 ? QStringLiteral("left") : moved.x() > 0 ? QStringLiteral("right")
		: moved.y() < 0 ? QStringLiteral("up") : moved.y() > 0 ? QStringLiteral("down") : QStringLiteral("none");
	qCInfo(lcAutomation).noquote() << QStringLiteral("the map scrolled by %1, %2").arg(moved.x()).arg(moved.y());
	return direction == args[1] || map.quick.fail(QStringLiteral("the map scrolled %1, not %2").arg(direction, args[1]));
}

}

std::span<const AutomationQuickCommand> AutomationQuickCommands::map() {
	static const AutomationQuickCommand commands[] = {
		{"map-click", "X Y [left|right|middle] [shift]", 2, -1, onMap<click>},
		{"map-double-click", "X Y [left|right|middle] [shift]", 2, -1, onMap<doubleClick>},
		{"map-drag", "X1 Y1 X2 Y2 [right] [shift]", 4, -1, onMap<drag>},
		{"map-press", "X Y [right|middle]", 2, 3, onMap<press>},
		{"map-move", "X Y", 2, 2, onMap<move>},
		{"map-move-out", "left|right|up|down PIXELS", 2, 2, onMap<moveOut>},
		{"map-release", "", 0, 0, onMap<release>},
		{"map-key", "SEQUENCE", 1, 1, onMap<key>},
		{"map-wheel", "X Y DELTA [ctrl] [meta] [shift] [touchpad]", 3, -1, onMap<wheel>},
		{"pinch", "map FACTOR", 2, 2, onMap<pinch>},
		{"map-zoom", "ZOOM", 1, 1, onMap<setZoom>},
		{"map-area", "X Y W H|none", 1, 4, onMap<showArea>},
		{"map-scroll", "X Y", 2, 2, onMap<scrollTo>},
		{"map-frames", "COUNT X Y [NAME]", 3, -1, onMap<timeFrames>},
		{"log-map", "", 0, 0, onMap<logMap>},
		{"expect-picked", "TILE W H", 3, 3, onMap<expectPicked>},
		{"expect-tile", "lower|upper X Y ID [exact]", 4, 5, onMap<expectTile>},
		{"expect-event", "X Y ID", 3, 3, onMap<expectEvent>},
		{"expect-cell", "X Y", 2, 2, onMap<expectCell>},
		{"expect-cell-under", "X Y", 2, 2, onMap<expectCellUnder>},
		{"expect-zoom", "ZOOM", 1, 1, onMap<expectZoom>},
		{"expect-selection", "X Y W H|none", 1, 4, onMap<expectSelection>},
		{"expect-brush", "X Y W H|none", 1, 4, onMap<expectBrush>},
		{"expect-floating", "X Y W H|none", 1, 4, onMap<expectFloating>},
		{"expect-cursor", "CURSOR", 1, 1, onMap<expectCursor>},
		{"expect-dragging", "on/off", 1, 1, onMap<expectDragging>},
		{"expect-scrolled", "left|right|up|down|none", 1, 1, onMap<expectScrolled>},
	};
	return commands;
}
