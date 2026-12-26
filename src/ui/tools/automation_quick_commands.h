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

#pragma once

#include <QEvent>
#include <QPointF>
#include <QRectF>
#include <QStringList>
#include <initializer_list>
#include <span>
#include "automation_commands.h"
#include "automation_quick_driver.h"

class AutomationQuick;
class QQuickItem;
class QQuickWindow;

/**
 * A command of the scripts on the window in front (docs/Automation.adoc). To
 * add one: its function and a line in the table of its topic.
 */
struct AutomationQuickCommand {
	const char* name;
	/** The arguments, as usage() shows them ("NAME X Y [right]") */
	const char* arguments;
	/** How many arguments it takes, the name apart; max -1: any number more */
	int min;
	int max;
	/** args: the words of the line, args[0] the name. False when it failed */
	bool (*run)(AutomationQuick& quick, const QStringList& args);
};

/** The commands by topic, each in its file (automation_quick_input.cpp...) */
namespace AutomationQuickCommands {
	/** The mouse on controls and lines, the keys, the menus */
	std::span<const AutomationQuickCommand> input();
	/** The mouse on points of an item and on cells of a map or tile view */
	std::span<const AutomationQuickCommand> views();
	/** Controls, tabs and actions set or called, the window itself */
	std::span<const AutomationQuickCommand> controls();
	/** What the window must show */
	std::span<const AutomationQuickCommand> expectations();
	/** Its layout: sizes, spaces, disabled controls */
	std::span<const AutomationQuickCommand> layout();
	/** Its pictures */
	std::span<const AutomationQuickCommand> screenshots();
	/** The Qt Quick map canvas */
	std::span<const AutomationQuickCommand> map();
	/** The palette of the map canvas */
	std::span<const AutomationQuickCommand> palette();
}

/**
 * A command run on a window: what the functions of the commands share, to
 * find items, report failures and send the mouse and the keys.
 */
class AutomationQuick
{
public:
	/** @param timestamp The time of the last input event sent, moved on */
	AutomationQuick(QQuickWindow* window, const AutomationQuickCommand& command, const AutomationQuickDriver::Fail& fail, ulong& timestamp);

	QQuickWindow* window() const { return m_window; }

	/** Reports a failure; always false, for the command to return */
	bool fail(const QString& message);
	/** The arguments of the command are wrong: fails, saying what it takes */
	bool usage();
	/** Leaves the line to the commands of Automation, unknown when none has its name; always false */
	bool leave();
	/** False once left */
	bool handled() const { return m_handled; }

	/** An item by its name or the text of a button; null when there is none */
	QQuickItem* item(const QString& name) const;
	/** The same; there is none: fails, "no KIND NAME" */
	QQuickItem* require(const QString& name, const char* kind = "item");
	/** The same, shown: fails when it is hidden too */
	QQuickItem* requireShown(const QString& name);
	/** A tab bar: left when no item has the name, fails for another control */
	QQuickItem* requireTabBar(const QString& name);

	/** Gives window the focus of the application, as the window system does */
	static void activate(QQuickWindow* window);
	/** Scrolls what item is in (a Flickable) to show rect, of the item */
	static void scrollTo(QQuickItem* item, const QRectF& rect);
	/** A key pressed and released, queued */
	static void sendKey(QQuickWindow* window, int key, Qt::KeyboardModifiers modifiers, const QString& text = QString());

	/** A point of the scene of a window as the window system gives it (QT_SCALE_FACTOR scales it) */
	struct NativePoint {
		QPointF local;
		QPointF global;
	};
	static NativePoint native(const QQuickWindow* window, const QPointF& scene);
	/** The time of the next input event */
	ulong nextTime() { return m_timestamp += 10; }

	/**
	 * A mouse event at a point of the scene of a window, queued: a click
	 * opening a modal window does not block the script
	 *
	 * @param buttons The buttons held after it
	 * @param button The one pressed or released
	 */
	void mouse(QQuickWindow* window, const QPointF& scene, Qt::MouseButtons buttons, Qt::MouseButton button, QEvent::Type type,
		Qt::KeyboardModifiers modifiers = Qt::NoModifier);
	/** The same, delivered at once */
	void mouseNow(QQuickWindow* window, const QPointF& scene, Qt::MouseButtons buttons, Qt::MouseButton button, QEvent::Type type,
		Qt::KeyboardModifiers modifiers = Qt::NoModifier);
	/** Clicks the middle of an item, scrolled into view first */
	void click(QQuickItem* item, bool twice = false);

private:
	QQuickWindow* m_window;
	const AutomationQuickCommand& m_command;
	const AutomationQuickDriver::Fail& m_fail;
	ulong& m_timestamp;
	bool m_handled = true;
};

/** The words of a line from first on, as one text */
inline QString textFrom(const QStringList& args, qsizetype first) {
	return args.mid(first).join(u' ');
}

/** Whether the arguments from first on are integers, put in values */
inline bool toInts(const QStringList& args, qsizetype first, std::initializer_list<int*> values) {
	for (int* value : values) {
		if (first >= args.size() || !toInt(args[first++], *value)) {
			return false;
		}
	}
	return true;
}

/** Whether text is "on" or "off" */
inline bool isOnOff(const QString& text) {
	return text == QLatin1String("on") || text == QLatin1String("off");
}
