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
#include "automation_quick_items.h"
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <algorithm>
#include <qpa/qwindowsysteminterface.h>
#include <QtGui/private/qhighdpiscaling_p.h>

AutomationQuick::AutomationQuick(QQuickWindow* window, const AutomationQuickCommand& command, const AutomationQuickDriver::Fail& fail, ulong& timestamp) :
	m_window(window), m_command(command), m_fail(fail), m_timestamp(timestamp) {}

bool AutomationQuick::fail(const QString& message) {
	m_fail(message);
	return false;
}

bool AutomationQuick::usage() {
	const QString arguments = QString::fromLatin1(m_command.arguments);
	return fail(QStringLiteral("usage: ") + QString::fromLatin1(m_command.name) + (arguments.isEmpty() ? QString() : u' ' + arguments));
}

bool AutomationQuick::leave() {
	m_handled = false;
	return false;
}

QQuickItem* AutomationQuick::item(const QString& name) const {
	return QuickItems::find(m_window, name);
}

QQuickItem* AutomationQuick::require(const QString& name, const char* kind) {
	QQuickItem* found = item(name);
	if (!found) {
		fail(QStringLiteral("no ") + QString::fromLatin1(kind) + u' ' + name);
	}
	return found;
}

QQuickItem* AutomationQuick::requireShown(const QString& name) {
	QQuickItem* found = item(name);
	if (!found || !found->isVisible()) {
		fail("no button " + name);
		return nullptr;
	}
	return found;
}

QQuickItem* AutomationQuick::requireTabBar(const QString& name) {
	QQuickItem* bar = item(name);
	if (!bar) {
		leave();
	} else if (!bar->inherits("QQuickTabBar")) {
		fail("no tab bar " + name);
		return nullptr;
	}
	return bar;
}

void AutomationQuick::activate(QQuickWindow* window) {
	if (QGuiApplication::focusWindow() != window) {
		QWindowSystemInterface::handleFocusWindowChanged<QWindowSystemInterface::SynchronousDelivery>(window);
	}
}

void AutomationQuick::scrollTo(QQuickItem* item, const QRectF& rect) {
	for (QQuickItem* parent = item->parentItem(); parent; parent = parent->parentItem()) {
		if (parent->inherits("QQuickFlickable")) {
			auto* content = parent->property("contentItem").value<QQuickItem*>();
			if (content) {
				const QRectF shown = item->mapRectToItem(content, rect);
				const qreal y = parent->property("contentY").toReal();
				if (shown.top() < y || shown.bottom() > y + parent->height()) {
					parent->setProperty("contentY", std::max(0.0, shown.center().y() - parent->height() / 2));
				}
			}
			break;
		}
	}
}

void AutomationQuick::sendKey(QQuickWindow* window, int key, Qt::KeyboardModifiers modifiers, const QString& text) {
	QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyPress, key, modifiers, text);
	QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyRelease, key, modifiers, text);
}

AutomationQuick::NativePoint AutomationQuick::native(const QQuickWindow* window, const QPointF& scene) {
	return {QHighDpi::toNativeLocalPosition(scene, window), QHighDpi::toNativeGlobalPosition(window->mapToGlobal(scene), window)};
}

void AutomationQuick::mouse(QQuickWindow* window, const QPointF& scene, Qt::MouseButtons buttons, Qt::MouseButton button,
		QEvent::Type type, Qt::KeyboardModifiers modifiers) {
	const NativePoint at = native(window, scene);
	QWindowSystemInterface::handleMouseEvent(window, nextTime(), at.local, at.global, buttons, button, type, modifiers);
}

void AutomationQuick::mouseNow(QQuickWindow* window, const QPointF& scene, Qt::MouseButtons buttons, Qt::MouseButton button,
		QEvent::Type type, Qt::KeyboardModifiers modifiers) {
	const NativePoint at = native(window, scene);
	QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(window, nextTime(), at.local, at.global,
		buttons, button, type, modifiers);
}

void AutomationQuick::click(QQuickItem* item, bool twice) {
	// scrolled into view first, as a user would
	scrollTo(item, QRectF(0, 0, item->width(), item->height()));
	// in the window of the item: a pop-up or a menu may have one of its own
	QQuickWindow* window = item->window() ? item->window() : m_window;
	const QPointF scene = QuickItems::center(item);
	for (int i = 0; i < (twice ? 2 : 1); ++i) {
		mouse(window, scene, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
		mouse(window, scene, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
	}
}
