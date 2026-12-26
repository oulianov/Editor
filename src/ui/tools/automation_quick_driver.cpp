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

#include "automation_quick_driver.h"
#include "automation_quick_commands.h"
#include "qmlbinding/qml_host.h"
#include <QGuiApplication>
#include <QQuickWindow>
#include <QtQuick/private/qquickwindow_p.h>

AutomationQuickDriver::AutomationQuickDriver(Fail fail) : m_fail(std::move(fail)) {}

QQuickWindow* AutomationQuickDriver::frontWindow() {
	const auto windows = QmlHost::windows();
	QWindow* modal = QGuiApplication::modalWindow();
	// a QML window over the modal one (its guide) is usable while it is
	// modal: the user works in it
	for (auto it = windows.crbegin(); modal && it != windows.crend(); ++it) {
		for (QWindow* parent = *it; parent; parent = parent->transientParent()) {
			if (parent == modal) {
				return *it;
			}
		}
	}
	// a modal window
	if (modal) {
		return qobject_cast<QQuickWindow*>(modal);
	}
	return windows.isEmpty() ? nullptr : windows.last();
}

bool AutomationQuickDriver::run(QQuickWindow* window, const QStringList& args, bool* handled) {
	// laid out as the next frame will be: a window just shown has not
	// placed its items yet, a click would miss them
	QQuickWindowPrivate::get(window)->polishItems();
	// apart from the last command's events: not a double click
	m_timestamp += 1000;

	for (const auto& topic : {AutomationQuickCommands::input(), AutomationQuickCommands::views(), AutomationQuickCommands::controls(),
			AutomationQuickCommands::expectations(), AutomationQuickCommands::layout(), AutomationQuickCommands::screenshots(),
			AutomationQuickCommands::map(), AutomationQuickCommands::palette()}) {
		for (const AutomationQuickCommand& command : topic) {
			if (args[0] != QLatin1String(command.name)) {
				continue;
			}
			AutomationQuick quick(window, command, m_fail, m_timestamp);
			const qsizetype count = args.size() - 1;
			const bool counted = count >= command.min && (command.max < 0 || count <= command.max);
			const bool ok = counted ? command.run(quick, args) : quick.usage();
			*handled = quick.handled();
			return ok;
		}
	}
	// a command of Automation itself (the project, the main window...)
	*handled = false;
	return false;
}
