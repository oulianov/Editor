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

#include <QString>
#include <lcf/rpg/eventcommand.h>
#include <optional>
#include <vector>

/**
 * Call Command (Maniac Patch) and the command it calls: one made from the
 * other, and what its values are in the command called.
 *
 * A command becomes a Call Command of its code, its string (a literal text)
 * and its parameters (values written in it, all constants), as the Maniac
 * Patch and EasyRPG Player read them (Game_Interpreter::ResolveEventCommand):
 * parameter 0 the modes (nibble 0 the code's, 1 where the values are, 2 the
 * count's, 3 the text's), 1 the code, 2 the parameter of the first modes of
 * the values, 3 their count, 4 the string of the text, then the values and
 * their modes, four per parameter. Such a Call Command becomes the command
 * again, the same: its code, its string, its parameters, its indent.
 *
 * Only a command of one line can be called: not those of a block (a
 * branch, a loop, choices, a shop with its handlers...), whose other lines
 * a Call Command does not have, nor a message of several lines.
 */
namespace CallCommand {
	using Command = lcf::rpg::EventCommand;
	using Code = Command::Code;

	/** Where the parameters come from: nibble 1 of parameter 0 */
	enum class Given {
		Variables = 0,
		VariablesPointer = 1,
		Values = 3,
		Expressions = 4,
	};
	Given given(const Command& call);

	/** A command of the Event Commands window that can be called: not one
	 *  that always has a block, nor Call Command itself */
	bool isCallable(int code);
	/** Those the game open runs, by their codes */
	std::vector<Code> callable();
	/** A command by its code: "11110: Show Picture", "(None)" for 0,
	 *  "1234: Unknown command" */
	QString codeText(int code);

	/** Why the command at index cannot be made a Call Command (its lines,
	 *  its block); empty when it can */
	QString whyNotCall(const std::vector<Command>& commands, int index);
	/** The Call Command of a command (one whyNotCall() allows) */
	Command toCall(const Command& command);
	/** The first line of commands that can be made a Call Command, -1 for none */
	int firstCallable(const std::vector<Command>& commands);

	/** Why a Call Command cannot be made the command it calls (the value
	 *  that is not a constant, with its name); empty when it can */
	QString whyNotCommand(const Command& call);
	/** The command a Call Command calls, nothing when whyNotCommand() */
	std::optional<Command> toCommand(const Command& call);

	/** A value of a Call Command: a parameter of the command called */
	struct Parameter {
		/** What it is there: the labels of its fields (CommandSchema), empty when not known */
		QString name;
		/** A constant of one field: the item it chooses, the entry of the database it names; else empty */
		QString meaning;
		/** Its fields, one per line, each after its section and with what it
		 *  has ("Display: Origin: Center") */
		QString details;
	};
	/** The values written in a Call Command (Given::Values), in their order.
	 *  Which fields they are follows the values, as in the editor of the
	 *  command called; one that depends on a variable is all it can be
	 *  ("Power / Angle"). The names are those of the database shown
	 *  (Stringizer::DatabaseScope) */
	std::vector<Parameter> parameters(const Command& call);
}
