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

#include <QStringList>
#include <functional>

class QQuickWindow;

/**
 * The commands of the scripts (docs/Automation.adoc) on the windows of the
 * QML interface: items found by their objectName (or the text of a button),
 * the mouse and the keys sent as the window system sends them, texts and
 * states read from the properties of the Qt Quick Controls.
 *
 * The commands are in tables, by topic (automation_quick_commands.h).
 */
class AutomationQuickDriver
{
public:
	/** Reports a failure of the script (with its line) */
	using Fail = std::function<void(const QString&)>;

	explicit AutomationQuickDriver(Fail fail);

	/**
	 * The window the user works in: a modal one, else the last one
	 * QmlHost opened that is shown
	 */
	static QQuickWindow* frontWindow();

	/**
	 * Runs a command on window
	 *
	 * @param handled false when the command is not one of the windows'
	 *  (it is left to the commands of Automation)
	 * @return Whether it succeeded
	 */
	bool run(QQuickWindow* window, const QStringList& args, bool* handled);

private:
	Fail m_fail;
	/** The time of the last input event sent */
	ulong m_timestamp = 0;
};
