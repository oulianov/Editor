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

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <lcf/rpg/eventcommand.h>
#include "model/command_colors.h"

/**
 * What the Editor knows of each event command, by its code: one row per
 * command (command_registry.cpp). The palette (CommandCatalog), the new
 * commands and the blocks (EventCommandDefaults, EventBranches, the command
 * list), the colors (CommandColors) and the origins (CommandOrigin) read it.
 * The settings of a command are described by CommandSchema, its line in the
 * list by the Stringizer.
 */
namespace CommandRegistry {
	using Code = lcf::rpg::EventCommand::Code;

	/** Where a command comes from (CommandOrigin has the names the interface uses) */
	enum class Origin : std::uint8_t {
		Rpg2000,   ///< RPG Maker 2000 and 2003
		Rpg2003,   ///< RPG Maker 2003 (its battles, its classes)
		Rpg2003E,  ///< RPG Maker 2003 1.10 and later
		Maniac,    ///< the Maniac Patch
		EasyRpg,   ///< EasyRPG Player's extensions
	};

	/** The place of a line in the command list */
	enum class Shape : std::uint8_t {
		Plain,         ///< a command of one line, with the next lines of its text if any
		Block,         ///< its block starts on the next line, until partner
		BranchBlock,   ///< its block starts with a Branch, until partner
		HandlerBlock,  ///< the same, only when a Branch of it follows: else a plain command
		Branch,        ///< starts a branch of the block of partner (else, a choice, a handler)
		BlockEnd,      ///< closes the block of partner
		NextLine,      ///< a next line of the text of partner
		EmptyLine,     ///< the end of the commands of a branch (Code::END)
	};

	/** Whether a command has settings to edit */
	enum class Settings : std::uint8_t {
		Yes,
		No,
		Maniac,  ///< only in a game with the Maniac Patch (Loop, Erase Event...)
	};

	/** The parameters of a new command */
	struct Parameters {
		std::array<int32_t, 24> values{};
		std::size_t count = 0;

		constexpr Parameters() = default;
		/** More than values holds does not compile (the rows are constants) */
		constexpr Parameters(std::initializer_list<int32_t> list) {
			for (const int32_t value : list) {
				values[count++] = value;
			}
		}
		constexpr const int32_t* begin() const { return values.data(); }
		constexpr const int32_t* end() const { return values.data() + count; }
	};

	struct Row {
		Code code;
		/** Its name in the palette (QT_TRANSLATE_NOOP, context
		 *  EventCommandPalette); nullptr for one the palette does not have */
		const char* name;
		Parameters parameters;
		CommandColors::Kind color;
		Origin origin = Origin::Rpg2000;
		Settings settings = Settings::Yes;
		Shape shape = Shape::Plain;
		/** The other line of the shape: the end of a block, or the command
		 *  a structure line belongs to; Code::END for none */
		Code partner = Code::END;
		/** The text of a new command */
		const char* text = "";
		/** A new command starts with the settings of the last one of its kind */
		bool remembered = true;
	};

	/** The row of a code, nullptr for an unknown one; O(1) */
	const Row* find(int code);
	inline const Row* find(Code code) { return find(static_cast<int>(code)); }

	/** The shape of a line, Plain for an unknown code */
	Shape shapeOf(int code);
	/** The line is a part of its command: not selected or removed alone */
	bool isStructural(int code);
	/** The line starts a list of commands, one indent deeper */
	bool opensList(int code);
	/** The line of this code is one of shape, of the command partner */
	bool isPartOf(int code, Shape shape, Code partner);
}
