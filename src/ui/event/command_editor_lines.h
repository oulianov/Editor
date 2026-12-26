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

#include <vector>
#include <lcf/rpg/eventcommand.h>

class CommandEditSession;
class QWindow;

/**
 * The lines of the list a command owns, for its editor: the next lines of a
 * message or comment, the branches of a block (its choices, its else, its
 * handlers). alone: a command without a list, only its own line.
 */
namespace CommandEditorLines {
	/**
	 * Gives the session of the editor of commands[index] what its lines hold:
	 * its text, and its extras: the texts of the choices, the else, the
	 * expressions of a Call Command
	 */
	void read(CommandEditSession& session, const std::vector<lcf::rpg::EventCommand>& commands, int index, bool alone);

	/**
	 * OK: the command edited and the lines it owns into the list
	 *
	 * @param over The window of its questions when no window is in front
	 * @return false: something was refused, the editor stays open
	 */
	bool apply(QWindow* over, std::vector<lcf::rpg::EventCommand>& list, int index, CommandEditSession& session, bool alone);
}
