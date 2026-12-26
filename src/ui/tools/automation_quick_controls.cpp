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
#include "common/logging.h"
#include <QMetaMethod>
#include <QQuickItem>
#include <QQuickWindow>

using namespace QuickItems;

namespace {

bool invoke(QObject* object, const char* method) {
	return QMetaObject::invokeMethod(object, method);
}

/** Gives a control its value, as the user does; false for another item, or a wrong value */
bool setValue(QQuickItem* item, const QString& value) {
	int number = 0;
	if (item->inherits("QQuickComboBox") && toInt(value, number)) {
		item->setProperty("currentIndex", number);
		// as chosen by the user
		QMetaObject::invokeMethod(item, "activated", Q_ARG(int, number));
		return true;
	}
	if (item->inherits("QQuickSpinBox") && toInt(value, number)) {
		item->setProperty("value", number);
		invoke(item, "valueModified");
		return true;
	}
	if (item->inherits("QQuickSlider")) {
		item->setProperty("value", value.toDouble());
		invoke(item, "moved");
		return true;
	}
	if (isButton(item) && item->property("checkable").toBool()) {
		const bool on = value == QLatin1String("on");
		if (item->property("checked").toBool() != on) {
			// as clicked: toggled, then clicked
			invoke(item, "toggle");
			invoke(item, "toggled");
			invoke(item, "clicked");
		}
		return true;
	}
	if (item->inherits("QQuickTextField")) {
		// as typed: fields that save on textEdited see it
		item->forceActiveFocus(Qt::OtherFocusReason);
		item->setProperty("text", value);
		invoke(item, "textEdited");
		invoke(item, "editingFinished");
		return true;
	}
	if (item->inherits("QQuickTextArea") || item->inherits("QQuickTextEdit")) {
		item->forceActiveFocus(Qt::OtherFocusReason);
		item->setProperty("text", value);
		return true;
	}
	if (item->inherits("QQuickTabBar") && toInt(value, number)) {
		item->setProperty("currentIndex", number);
		return true;
	}
	return false;
}

bool setControl(AutomationQuick& quick, const QStringList& args) {
	QQuickItem* item = quick.item(args[1]);
	return (item && setValue(item, textFrom(args, 2))) || quick.fail("no control " + args[1]);
}

// a control (or a section, with its controls) greyed, to see how the
// windows draw what cannot be changed
bool setEnabled(AutomationQuick& quick, const QStringList& args) {
	if (!isOnOff(args[2])) {
		return quick.usage();
	}
	QQuickItem* item = quick.require(args[1], "control");
	if (!item) {
		return false;
	}
	item->setEnabled(args[2] == QLatin1String("on"));
	return true;
}

bool tab(AutomationQuick& quick, const QStringList& args) {
	int index = 0;
	if (!toInt(args[2], index)) {
		return quick.usage();
	}
	QQuickItem* item = quick.item(args[1]);
	if (!item || index < 0 || index >= item->property("count").toInt()) {
		return quick.fail(QStringLiteral("no tab %1 in %2").arg(index).arg(args[1]));
	}
	item->setProperty("currentIndex", index);
	return true;
}

/** The tab bar NAME of a line and its tabs at the indices after it (the map tabs); null once failed */
QQuickItem* barWithTabs(AutomationQuick& quick, const QStringList& args, std::initializer_list<int*> indices) {
	if (!toInts(args, 2, indices)) {
		quick.usage();
		return nullptr;
	}
	QQuickItem* bar = quick.requireTabBar(args[1]);
	if (!bar) {
		return nullptr;
	}
	const int count = bar->property("count").toInt();
	for (const int* index : indices) {
		if (*index < 0 || *index >= count) {
			quick.fail("no tab " + args[2] + " in " + args[1]);
			return nullptr;
		}
	}
	return bar;
}

bool clickTab(AutomationQuick& quick, const QStringList& args) {
	int index = 0;
	QQuickItem* bar = barWithTabs(quick, args, {&index});
	QQuickItem* tab = bar ? itemAt(bar, index) : nullptr;
	if (!tab) {
		return false;
	}
	quick.click(tab);
	return true;
}

bool closeTab(AutomationQuick& quick, const QStringList& args) {
	int index = 0;
	QQuickItem* bar = barWithTabs(quick, args, {&index});
	// queued: a question about its changes must not block the script
	return bar && QMetaObject::invokeMethod(bar, "closeTab", Qt::QueuedConnection, Q_ARG(QVariant, index));
}

bool moveTab(AutomationQuick& quick, const QStringList& args) {
	int from = 0, to = 0;
	QQuickItem* bar = barWithTabs(quick, args, {&from, &to});
	return bar && QMetaObject::invokeMethod(bar, "moveTab", Q_ARG(QVariant, from), Q_ARG(QVariant, to));
}

// the command list shown (CommandList.qml): a line by its index
bool selectCommand(AutomationQuick& quick, const QStringList& args) {
	int index = 0;
	if (!toInt(args[1], index)) {
		return quick.usage();
	}
	QQuickItem* list = quick.item(QStringLiteral("commands"));
	if (!list) {
		return quick.leave();
	}
	QQuickItem* owner = list;
	while (owner && owner->metaObject()->indexOfMethod("selectLine(QVariant)") < 0) {
		owner = owner->parentItem();
	}
	if (!owner) {
		return quick.fail("no event command list");
	}
	AutomationQuick::activate(quick.window());
	QVariant selected;
	QMetaObject::invokeMethod(owner, "selectLine", Q_RETURN_ARG(QVariant, selected), Q_ARG(QVariant, index));
	return selected.toBool() || quick.fail(QStringLiteral("no event command at index %1").arg(index));
}

/** An action of a window (Controls.Action): one of an item shown first (the list of the page shown); null for none */
QObject* findAction(QQuickWindow* window, const QString& name) {
	QObject* hidden = nullptr;
	for (const QQuickItem* item : searchOrder(window)) {
		QObject* shown = nullptr;
		for (QObject* child : item->findChildren<QObject*>(name, Qt::FindDirectChildrenOnly)) {
			if (child->inherits("QQuickAction")) {
				(item->isVisible() ? shown : hidden) = child;
			}
		}
		if (shown) {
			return shown;
		}
	}
	if (hidden) {
		return hidden;
	}
	QObject* object = window->findChild<QObject*>(name);
	if (!object) {
		object = window->contentItem()->findChild<QObject*>(name);
	}
	return object && object->inherits("QQuickAction") ? object : nullptr;
}

// an action of the window, else one of the main window's (checked or
// unchecked with on or off)
bool action(AutomationQuick& quick, const QStringList& args) {
	QObject* action = args.size() == 2 ? findAction(quick.window(), args[1]) : nullptr;
	if (!action) {
		return quick.leave();
	}
	if (!action->property("enabled").toBool()) {
		return quick.fail("the action " + args[1] + " is disabled");
	}
	return QMetaObject::invokeMethod(action, "trigger", Qt::QueuedConnection);
}

// a function of the window or of an item (by objectName): what a file
// window gives it, what cannot be clicked (a pixel of an image)
bool call(AutomationQuick& quick, const QStringList& args) {
	QObject* target = quick.window();
	if (args[1] != target->objectName()) {
		target = quick.require(args[1]);
	}
	if (!target) {
		return false;
	}
	QMetaMethod method;
	const QByteArray name = args[2].toUtf8();
	for (int i = target->metaObject()->methodCount() - 1; i >= 0 && !method.isValid(); --i) {
		if (target->metaObject()->method(i).name() == name) {
			method = target->metaObject()->method(i);
		}
	}
	if (!method.isValid() || method.parameterCount() > 4) {
		return quick.fail(QStringLiteral("%1 has no function %2").arg(args[1], args[2]));
	}
	// numbers as numbers; more arguments than it takes: the last ones as a list
	QVariantList values;
	for (const QString& arg : args.mid(3)) {
		bool number = false;
		const double value = arg.toDouble(&number);
		values << (number ? QVariant(value) : QVariant(arg));
	}
	const int count = method.parameterCount();
	if (count > 0 && values.size() > count) {
		const QVariantList rest = values.mid(count - 1);
		values = values.mid(0, count - 1);
		values << QVariant(rest);
	}
	while (values.size() < count) {
		values << QVariant();
	}
	// queued: a function that opens a window (a question) does not block the script
	QMetaObject::invokeMethod(target, [target, method, values, call = args.mid(1, 2).join(u'.')] {
		QVariant result;
		const auto arg = [&values](int i) { return Q_ARG(QVariant, values.value(i)); };
		bool done = false;
		switch (values.size()) {
		case 0: done = method.invoke(target, Qt::DirectConnection, Q_RETURN_ARG(QVariant, result)); break;
		case 1: done = method.invoke(target, Qt::DirectConnection, Q_RETURN_ARG(QVariant, result), arg(0)); break;
		case 2: done = method.invoke(target, Qt::DirectConnection, Q_RETURN_ARG(QVariant, result), arg(0), arg(1)); break;
		case 3: done = method.invoke(target, Qt::DirectConnection, Q_RETURN_ARG(QVariant, result), arg(0), arg(1), arg(2)); break;
		default: done = method.invoke(target, Qt::DirectConnection, Q_RETURN_ARG(QVariant, result), arg(0), arg(1), arg(2), arg(3)); break;
		}
		qCInfo(lcAutomation).noquote() << QStringLiteral("%1: %2").arg(call, done ? result.toString() : QStringLiteral("not called"));
	}, Qt::QueuedConnection);
	return true;
}

// no smaller than the window allows, as the window systems do
bool resize(AutomationQuick& quick, const QStringList& args) {
	int width = 0, height = 0;
	if (!toInts(args, 1, {&width, &height})) {
		return quick.usage();
	}
	quick.window()->resize(QSize(width, height).expandedTo(quick.window()->minimumSize()));
	return true;
}

// a dialog window says no (DialogWindow.reject()), others just close
bool close(AutomationQuick& quick, const QStringList&) {
	if (quick.window()->metaObject()->indexOfMethod("reject()") >= 0) {
		return invoke(quick.window(), "reject");
	}
	quick.window()->close();
	return true;
}

}

std::span<const AutomationQuickCommand> AutomationQuickCommands::controls() {
	static const AutomationQuickCommand commands[] = {
		{"set-control", "NAME VALUE", 2, -1, setControl},
		{"set-enabled", "NAME on/off", 2, 2, setEnabled},
		{"tab", "NAME INDEX", 2, 2, tab},
		{"click-tab", "NAME INDEX", 2, 2, clickTab},
		{"close-tab", "NAME INDEX", 2, 2, closeTab},
		{"move-tab", "NAME FROM TO", 3, 3, moveTab},
		{"select-command", "INDEX", 1, 1, selectCommand},
		{"action", "NAME [on/off]", 1, 2, action},
		{"call", "NAME FUNCTION [ARGUMENT]...", 2, -1, call},
		{"resize", "WIDTH HEIGHT", 2, 2, resize},
		{"close", "", 0, 0, close},
	};
	return commands;
}
