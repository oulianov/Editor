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
#include <QAbstractItemModel>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QKeySequence>
#include <QQuickItem>
#include <QQuickWindow>
#include <qpa/qwindowsysteminterface.h>
#include <QtGui/private/qguiapplication_p.h>
#include <QtGui/private/qshortcutmap_p.h>

using namespace QuickItems;

namespace {

bool clickButton(AutomationQuick& quick, const QStringList& args, bool twice) {
	QQuickItem* item = quick.requireShown(textFrom(args, 1));
	if (!item) {
		return false;
	}
	quick.click(item, twice);
	return true;
}

bool click(AutomationQuick& quick, const QStringList& args) {
	return clickButton(quick, args, false);
}

bool doubleClick(AutomationQuick& quick, const QStringList& args) {
	return clickButton(quick, args, true);
}

/** One event of the mouse over the middle of a control */
bool mouseOver(AutomationQuick& quick, const QStringList& args, Qt::MouseButtons buttons, Qt::MouseButton button, QEvent::Type type) {
	const QQuickItem* item = quick.requireShown(textFrom(args, 1));
	if (!item) {
		return false;
	}
	quick.mouse(item->window() ? item->window() : quick.window(), center(item), buttons, button, type);
	return true;
}

// half a click: a wait between press and release, as a person clicks
bool press(AutomationQuick& quick, const QStringList& args) {
	return mouseOver(quick, args, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
}

bool release(AutomationQuick& quick, const QStringList& args) {
	return mouseOver(quick, args, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
}

bool hover(AutomationQuick& quick, const QStringList& args) {
	return mouseOver(quick, args, Qt::NoButton, Qt::NoButton, QEvent::MouseMove);
}

/** A line of a list (by object name), by its text */
bool clickLine(AutomationQuick& quick, const QStringList& args, bool twice) {
	const QString& name = args[1];
	const QString text = textFrom(args, 2);
	QQuickItem* view = quick.item(name);
	if (!view) {
		return quick.leave();
	}
	QQuickItem* line = nullptr;
	if (view->metaObject()->indexOfMethod("automationItem(QVariant)") >= 0) {
		// a view that finds its lines itself (the map tree)
		QVariant found;
		QMetaObject::invokeMethod(view, "automationItem", Q_RETURN_ARG(QVariant, found), Q_ARG(QVariant, text));
		line = found.value<QQuickItem*>();
		if (!line) {
			return quick.fail(QStringLiteral("no line \"%1\" in %2").arg(text, name));
		}
	} else {
		const auto* model = view->property("model").value<QAbstractItemModel*>();
		if (!isItemView(view) || !model) {
			return quick.fail("no list " + name);
		}
		const int row = findRow(model, text);
		if (row < 0) {
			return quick.fail(QStringLiteral("no line \"%1\" in %2").arg(text, name));
		}
		// scrolled to it first, as a user would
		QMetaObject::invokeMethod(view, "positionViewAtIndex", Q_ARG(int, row), Q_ARG(int, 2 /* ListView.Contain */));
		QMetaObject::invokeMethod(view, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, line), Q_ARG(int, row));
		if (!line) {
			return quick.fail(QStringLiteral("the line \"%1\" of %2 is not shown").arg(text, name));
		}
	}
	quick.click(line, twice);
	return true;
}

bool clickItem(AutomationQuick& quick, const QStringList& args) {
	return clickLine(quick, args, false);
}

bool doubleClickItem(AutomationQuick& quick, const QStringList& args) {
	return clickLine(quick, args, true);
}

// a right click on the item, on its current line for a list
bool contextMenu(AutomationQuick& quick, const QStringList& args) {
	QQuickItem* item = quick.require(args[1]);
	if (!item) {
		return false;
	}
	const auto* current = item->property("currentItem").value<QQuickItem*>();
	const QPointF local = center(current && isItemView(item) ? current : item);
	// in points of the window, not scaled by QT_SCALE_FACTOR
	const QPointF global = quick.window()->mapToGlobal(local);
	QWindowSystemInterface::handleMouseEvent(quick.window(), quick.nextTime(), local, global,
		Qt::RightButton, Qt::RightButton, QEvent::MouseButtonPress);
	QWindowSystemInterface::handleMouseEvent(quick.window(), quick.nextTime(), local, global,
		Qt::NoButton, Qt::RightButton, QEvent::MouseButtonRelease);
	return true;
}

// an item of the menu shown, by its text
bool menu(AutomationQuick& quick, const QStringList& args) {
	const QString text = textFrom(args, 1);
	for (QQuickItem* item : popupsFirst(quick.window())) {
		if (item->inherits("QQuickMenuItem") && item->isVisible() && item->isEnabled()
				&& (buttonText(item) == text || buttonText(item) == text + QStringLiteral("...") || item->objectName() == text)) {
			quick.click(item);
			return true;
		}
	}
	return quick.fail("no menu item " + text);
}

bool focus(AutomationQuick& quick, const QStringList& args) {
	QQuickItem* item = quick.require(args[1], "control");
	if (!item) {
		return false;
	}
	AutomationQuick::activate(quick.window());
	item->forceActiveFocus(Qt::OtherFocusReason);
	return true;
}

bool key(AutomationQuick& quick, const QStringList& args) {
	const QKeySequence sequence = QKeySequence::fromString(args[1]);
	if (sequence.isEmpty()) {
		return quick.usage();
	}
	const QKeyCombination combination = sequence[0];
	// a pop-up or menu in a window of its own takes the keys while shown
	const QList<QQuickWindow*> popups = popupWindows(quick.window());
	QQuickWindow* window = popups.isEmpty() ? quick.window() : popups.first();
	// the window takes the keys: its shortcuts first, as when typed
	AutomationQuick::activate(window);
	// unless the focused control takes the key first (a field being typed
	// in takes Escape and Return), as the window system asks it
	QKeyEvent override(QEvent::ShortcutOverride, combination.key(), combination.keyboardModifiers());
	override.ignore();
	QCoreApplication::sendEvent(window, &override);
	QKeyEvent press(QEvent::KeyPress, combination.key(), combination.keyboardModifiers());
	if (!override.isAccepted() && QGuiApplicationPrivate::instance()->shortcutMap.tryShortcut(&press)) {
		return true;
	}
	AutomationQuick::sendKey(window, combination.key(), combination.keyboardModifiers());
	return true;
}

bool type(AutomationQuick& quick, const QStringList& args) {
	// typed in the window in front: active now (a window just shown
	// may not be yet, its focused item has no active focus then)
	AutomationQuick::activate(quick.window());
	if (!quick.window()->activeFocusItem()) {
		return quick.fail("nothing has the focus");
	}
	for (const QChar c : textFrom(args, 1)) {
		AutomationQuick::sendKey(quick.window(), 0, Qt::NoModifier, QString(c));
	}
	return true;
}

}

std::span<const AutomationQuickCommand> AutomationQuickCommands::input() {
	static const AutomationQuickCommand commands[] = {
		{"click", "TEXT", 1, -1, click},
		{"double-click", "TEXT", 1, -1, doubleClick},
		{"press", "TEXT", 1, -1, press},
		{"release", "TEXT", 1, -1, release},
		{"hover", "TEXT", 1, -1, hover},
		{"click-item", "NAME TEXT", 2, -1, clickItem},
		{"double-click-item", "NAME TEXT", 2, -1, doubleClickItem},
		{"context-menu", "NAME", 1, 1, contextMenu},
		{"menu", "TEXT", 1, -1, menu},
		{"focus", "NAME", 1, 1, focus},
		{"key", "SEQUENCE", 1, 1, key},
		{"type", "TEXT", 1, -1, type},
	};
	return commands;
}
