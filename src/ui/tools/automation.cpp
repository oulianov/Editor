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

#include "automation_commands.h"
#include "core.h"
#include "common/logging.h"
#include <QCoreApplication>
#include <QFile>
#include <QQuickWindow>
#include <QTimer>
#include <algorithm>

namespace {

// Time for layouts and paints to settle between two commands
constexpr int step_delay = 100;

// The words of a script line; "a b" is one word and "" an empty one
// (to clear a field), which QProcess::splitCommand would drop
QStringList splitLine(const QString& line) {
	QStringList words;
	QString word;
	bool quoted = false;
	bool started = false;
	for (const QChar c : line) {
		if (c == '"') {
			quoted = !quoted;
			started = true;
		} else if (c.isSpace() && !quoted) {
			if (started) {
				words << word;
			}
			word.clear();
			started = false;
		} else {
			word += c;
			started = true;
		}
	}
	if (started) {
		words << word;
	}
	return words;
}

// The command of a name in a table, null for none
const AutomationCommand* find(std::span<const AutomationCommand> commands, const QString& name) {
	const auto found = std::ranges::find_if(commands, [&](const AutomationCommand& command) { return name == QLatin1String(command.name); });
	return found == commands.end() ? nullptr : &*found;
}

}

Automation::Automation(QmlShell& window, const QString& script_file, QObject* parent) :
	QObject(parent), m_window(window), m_quick([this](const QString& message) { fail(message); }), m_file(script_file)
{
	QFile file(script_file);
	if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		m_lines = QString::fromUtf8(file.readAll()).split('\n');
		m_valid = true;
	}
}

bool Automation::isValid() const {
	return m_valid;
}

void Automation::start() {
	QTimer::singleShot(step_delay, this, &Automation::step);
}

void Automation::fail(const QString& message) {
	m_failures++;
	qCWarning(lcAutomation).noquote() << QString("%1:%2: %3").arg(m_file).arg(m_line).arg(message);
}

bool Automation::usage() {
	const QString arguments = QString::fromLatin1(m_command->arguments);
	fail(QStringLiteral("usage: ") + QString::fromLatin1(m_command->name) + (arguments.isEmpty() ? QString() : u' ' + arguments));
	return false;
}

bool Automation::requireProject() {
	if (core().project()) {
		return true;
	}
	fail(QStringLiteral("no project"));
	return false;
}

void Automation::step() {
	while (m_line < m_lines.size()) {
		QString line = m_lines[m_line++].trimmed();
		if (line.isEmpty() || line.startsWith('#')) {
			continue;
		}
		QStringList args = splitLine(line);
		// a folder of the script's own, empty when it starts (main.cpp)
		const QString script_dir = qEnvironmentVariable("EASYRPG_EDITOR_SCRIPT_DIR");
		for (QString& arg : args) {
			if (!script_dir.isEmpty()) {
				arg.replace(QStringLiteral("$SCRIPT_DIR"), script_dir);
			}
		}
		qCInfo(lcAutomation).noquote() << QString("%1:%2: %3").arg(m_file).arg(m_line).arg(line);

		if (args[0] == "quit") {
			break;
		}

		int delay = step_delay;
		if (args[0] == "wait" && (args.size() != 2 || !toInt(args[1], delay))) {
			fail("usage: wait MILLISECONDS");
			delay = step_delay;
		}
		// Schedule the next command first: commands opening a dialog only
		// return when it is closed, the script goes on inside the dialog
		QTimer::singleShot(delay, this, &Automation::step);
		const int failures = m_failures;
		if (args[0] != "wait" && !run(args)) {
			fail("failed: " + line);
			// one failure per line, even when the command explained it first
			m_failures = std::max(m_failures - 1, failures + 1);
		}
		return;
	}

	qCInfo(lcAutomation).noquote() << QString("%1: done, %2 failure(s)").arg(m_file).arg(m_failures);
	QCoreApplication::exit(std::min(m_failures, 125));
}

bool Automation::run(const QStringList& args) {
	if (const AutomationCommand* command = find(AutomationCommands::diagnostics(), args[0])) {
		return runCommand(*command, args);
	}
	// a window of the QML interface in front: its own commands
	if (QQuickWindow* quick = AutomationQuickDriver::frontWindow()) {
		bool handled = false;
		const bool ok = m_quick.run(quick, args, &handled);
		if (handled) {
			return ok;
		}
	}
	for (const auto& topic : {AutomationCommands::window(), AutomationCommands::dialogs(), AutomationCommands::project(),
			AutomationCommands::game(), AutomationCommands::checks(), AutomationCommands::dungeon()}) {
		if (const AutomationCommand* command = find(topic, args[0])) {
			return runCommand(*command, args);
		}
	}
	fail("unknown command or wrong arguments");
	return false;
}

bool Automation::runCommand(const AutomationCommand& command, const QStringList& args) {
	m_command = &command;
	const qsizetype count = args.size() - 1;
	if (count < command.min || (command.max >= 0 && count > command.max)) {
		return usage();
	}
	return command.run(*this, args);
}
