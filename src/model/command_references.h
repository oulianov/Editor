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

#include "command_schema.h"
#include <functional>

/**
 * What an event command refers to: the entries of the database, the
 * variables, the switches, the strings and the files, read in the fields of
 * its schema that are in effect. The one reader of the export, which clears
 * the entries nothing uses, and of the search.
 *
 * The field of a value given in another way is named after the field of the
 * value: "item" is an item, "itemVariable" and "itemPointer" the variable its
 * ID is in ("itemString", "itemName": what names it). This is how the reader
 * knows that a variable gives an item.
 *
 * Not read here: the codes in texts (\V[1], \N[1]), the moves of Move Event
 * (MoveRouteCodec), the code of a Script, the variables Control Text
 * Processing gives its common event but the first ones.
 *
 * An array of the Maniac Patch is the range of its IDs when its length is a
 * constant; else its first ID, with a second reference viaVariable.
 */
namespace CommandReferences {
	struct Reference {
		/** The kind of the entries: one of the database, Variable, Switch,
		 *  StringId, Map; File for a file */
		CommandSchema::Kind kind;
		/** The ID; the variable it is in when viaVariable; 0 for a file */
		int value = 0;
		/** The last ID of a range, else value */
		int last = 0;
		/** The ID or the name of the file comes from a variable, a pointer or
		 *  a string: any entry can be used */
		bool viaVariable = false;
		/** The field of the entry (its folder for a file) */
		const CommandSchema::Field* field = nullptr;
	};

	/** Calls visit for each reference of the command, the same one more than
	 *  once at times. maniac: the game runs the Maniac Patch, which reads
	 *  options where RPG Maker leaves any value. */
	void forEach(const lcf::rpg::EventCommand& command, bool maniac, const std::function<void(const Reference&)>& visit);
}
