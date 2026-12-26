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

#include <cstddef>
#include <cstdint>
#include <vector>
#include <lcf/rpg/eventcommand.h>

/** The parameters of an event command, whatever their count */
namespace CommandAccess {
	/** The parameter at index, fallback when the command has less */
	inline int32_t param(const lcf::rpg::EventCommand& command, std::size_t index, int32_t fallback = 0) {
		return index < command.parameters.size() ? command.parameters[index] : fallback;
	}

	/** All the parameters, to change their count */
	inline std::vector<int32_t> params(const lcf::rpg::EventCommand& command) {
		return {command.parameters.begin(), command.parameters.end()};
	}

	inline void setParams(lcf::rpg::EventCommand& command, const std::vector<int32_t>& parameters) {
		command.parameters = lcf::DBArray<int32_t>(parameters.begin(), parameters.end());
	}

	/** Writes the parameter at index; zeros before it when the command has less */
	inline void setParam(lcf::rpg::EventCommand& command, std::size_t index, int32_t value) {
		if (index >= command.parameters.size()) {
			auto parameters = params(command);
			parameters.resize(index + 1, 0);
			setParams(command, parameters);
		}
		command.parameters[index] = value;
	}

	/** The 4 bits of slot, from the lowest: a mode of the Maniac Patch */
	constexpr int nibble(int32_t bits, int slot) {
		return static_cast<int>((static_cast<uint32_t>(bits) >> (slot * 4)) & 15u);
	}
}
