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

#include <span>
#include "automation.h"

/**
 * A command of the scripts (docs/Automation.adoc). To add one: its function
 * and a line in the table of its topic.
 */
struct AutomationCommand {
	const char* name;
	/** The arguments, as usage() shows them ("ID [NAME]") */
	const char* arguments;
	/** How many arguments it takes, the name apart; max -1: any number more */
	int min;
	int max;
	/** args: the words of the line, args[0] the name. False when it failed */
	bool (*run)(Automation& script, const QStringList& args);
};

/** The commands by topic, each in its file (automation_window.cpp...) */
namespace AutomationCommands {
	/** Logs, leaks, locks: run first, whichever window is in front */
	std::span<const AutomationCommand> diagnostics();
	/** The main window: its maps, its tree, its docks, its actions */
	std::span<const AutomationCommand> window();
	/** Questions and pickers opened on their own, their answers */
	std::span<const AutomationCommand> dialogs();
	/** Projects opened, copied and created; their files changed apart from the Editor */
	std::span<const AutomationCommand> project();
	/** How the game runs: its Player, RTP, soundfont, patches and ini files */
	std::span<const AutomationCommand> game();
	/** The data of a project through the editors, unchanged */
	std::span<const AutomationCommand> checks();
	/** The dungeon generator */
	std::span<const AutomationCommand> dungeon();
}

/** Whether text is a number, put in value */
inline bool toInt(const QString& text, int& value) {
	bool ok = false;
	value = text.toInt(&ok);
	return ok;
}
