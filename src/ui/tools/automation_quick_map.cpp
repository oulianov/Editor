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
#include "automation_quick_items.h"
#include "model/map_document.h"
#include "ui/map/map_editor.h"
#include <QPointingDevice>
#include <QQuickItem>
#include <algorithm>
#include <qpa/qwindowsysteminterface.h>

AutomationQuickMap::Pointer& AutomationQuickMap::pointer() {
	static Pointer state;
	return state;
}

AutomationQuickMap::AutomationQuickMap(AutomationQuick& quick) : quick(quick) {
	const auto items = QuickItems::tree(quick.window()->contentItem());
	m_canvas = QuickItems::named(items, QStringLiteral("mapView"));
	m_palette = QuickItems::named(items, QStringLiteral("graphicsPalette"));
	if (m_canvas) {
		m_editor = qobject_cast<MapEditor*>(m_canvas->property("editor").value<QObject*>());
		m_doc = m_editor ? m_editor->document() : nullptr;
	}
}

QQuickItem* AutomationQuickMap::view() const {
	return m_canvas->property("view").value<QQuickItem*>();
}

QPointF AutomationQuickMap::scroll() const {
	const QQuickItem* scrolled = view();
	return scrolled ? QPointF(scrolled->property("contentX").toReal(), scrolled->property("contentY").toReal()) : QPointF();
}

QPointF AutomationQuickMap::cellPoint(int x, int y, bool reveal) const {
	QVariant point;
	QMetaObject::invokeMethod(m_canvas, "cellPoint", Q_RETURN_ARG(QVariant, point), Q_ARG(QVariant, x),
		Q_ARG(QVariant, y), Q_ARG(QVariant, reveal));
	return m_canvas->mapToScene(point.toPointF());
}

QPointF AutomationQuickMap::paletteCellPoint(int x, int y) const {
	QVariant point;
	QMetaObject::invokeMethod(m_palette, "cellPoint", Q_RETURN_ARG(QVariant, point), Q_ARG(QVariant, x), Q_ARG(QVariant, y));
	return m_palette->mapToScene(point.toPointF());
}

void AutomationQuickMap::mouse(QEvent::Type type, const QPointF& position, Qt::MouseButton button, Qt::MouseButtons buttons,
		Qt::KeyboardModifiers modifiers) {
	Pointer& state = pointer();
	state.window = quick.window();
	state.position = position;
	state.buttons = buttons;
	quick.mouseNow(quick.window(), position, buttons, button, type, modifiers);
}

void AutomationQuickMap::click(const QPointF& position, Qt::MouseButton button, bool twice, Qt::KeyboardModifiers modifiers) {
	mouse(QEvent::MouseMove, position, Qt::NoButton, Qt::NoButton, modifiers);
	for (int i = 0; i < (twice ? 2 : 1); i++) {
		mouse(QEvent::MouseButtonPress, position, button, button, modifiers);
		mouse(QEvent::MouseButtonRelease, position, button, Qt::NoButton, modifiers);
	}
}

void AutomationQuickMap::drag(const QPoint& from, const QPoint& to, Qt::MouseButton button, bool on_palette, Qt::KeyboardModifiers modifiers) {
	auto at = [&](int x, int y) { return on_palette ? paletteCellPoint(x, y) : cellPoint(x, y, false); };
	const QPointF start = on_palette ? paletteCellPoint(from.x(), from.y()) : cellPoint(from.x(), from.y(), true);
	mouse(QEvent::MouseMove, start, Qt::NoButton, Qt::NoButton, modifiers);
	mouse(QEvent::MouseButtonPress, start, button, button, modifiers);
	const int steps = std::max(std::abs(to.x() - from.x()), std::abs(to.y() - from.y()));
	for (int i = 1; i <= steps; i++) {
		mouse(QEvent::MouseMove, at(from.x() + (to.x() - from.x()) * i / steps, from.y() + (to.y() - from.y()) * i / steps),
			Qt::NoButton, button, modifiers);
	}
	mouse(QEvent::MouseButtonRelease, at(to.x(), to.y()), button, Qt::NoButton, modifiers);
}

void AutomationQuickMap::wheel(const QPointF& at, int delta, Qt::KeyboardModifiers modifiers, bool touchpad) {
	mouse(QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton, modifiers);
	const auto native = AutomationQuick::native(quick.window(), at);
	if (touchpad) {
		static const QPointingDevice* device = [] {
			auto* device = new QPointingDevice(QStringLiteral("automation relative pointer"), 1001,
				QInputDevice::DeviceType::TouchPad, QPointingDevice::PointerType::Finger,
				QInputDevice::Capability::Position | QInputDevice::Capability::Scroll, 1, 3);
			QWindowSystemInterface::registerInputDevice(device);
			return device;
		}();
		QWindowSystemInterface::handleWheelEvent(quick.window(), quick.nextTime(), device, native.local, native.global,
			QPoint(), QPoint(0, delta), modifiers);
	} else {
		QWindowSystemInterface::handleWheelEvent(quick.window(), quick.nextTime(), native.local, native.global, QPoint(),
			QPoint(0, delta), modifiers);
	}
	QWindowSystemInterface::flushWindowSystemEvents();
}

bool AutomationQuickMap::expectRect(const QString& what, const QRect& shown, const QStringList& args, qsizetype first) {
	const std::optional<QRect> expected = toRect(args, first);
	if (!expected) {
		return quick.usage();
	}
	if (shown.isEmpty() != expected->isEmpty() || (!shown.isEmpty() && shown != *expected)) {
		return quick.fail(QStringLiteral("%1 is %2, not %3").arg(what, rectText(shown), rectText(*expected)));
	}
	return true;
}

QString AutomationQuickMap::rectText(const QRect& rect) {
	return rect.isEmpty() ? QStringLiteral("none")
		: QStringLiteral("%1 %2 %3 %4").arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
}

std::optional<QRect> AutomationQuickMap::toRect(const QStringList& args, qsizetype first) {
	if (args.size() == first + 1 && args[first] == QLatin1String("none")) {
		return QRect();
	}
	int x = 0, y = 0, w = 0, h = 0;
	if (args.size() != first + 4 || !toInts(args, first, {&x, &y, &w, &h})) {
		return std::nullopt;
	}
	return QRect(x, y, w, h);
}
