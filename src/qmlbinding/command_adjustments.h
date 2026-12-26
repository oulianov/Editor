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

#include <lcf/rpg/eventcommand.h>

#include "model/command_schema.h"

namespace lcf::rpg {
	class Database;
}
class VariableExpressions;

/**
 * What an editor changes itself after a value of its command was written:
 * the values of the fields the change shows, the suggestions of some commands.
 */
namespace CommandAdjustments {
	/**
	 * - Another operand of Control Variables: its values start from 0, its
	 *   expressions are placed again.
	 * - A field the change shows (a mode chosen) gets its default value,
	 *   unless it shows the value of a field shown before under another label.
	 * - A hero's name when the hero changes, the formation of a specific
	 *   background, no item to unequip, the first battle command to add.
	 *
	 * @param schema Of the command edited, nullptr for none
	 * @param before The command before the write
	 * @param index The parameter written, -1 for none (the string...): its fields keep what was written
	 * @param database Of the project, nullptr without one
	 * @param rpg2k3 The database is RPG Maker 2003's
	 */
	void apply(const CommandSchema::Schema* schema, lcf::rpg::EventCommand& command, const lcf::rpg::EventCommand& before,
		int index, const lcf::rpg::Database* database, bool rpg2k3, VariableExpressions& expressions);
}
