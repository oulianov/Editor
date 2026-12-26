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

#include "event_command_defaults.h"
#include "model/command_registry.h"
#include <algorithm>

using lcf::rpg::EventCommand;

namespace {
EventCommand line(EventCommand::Code code, int indent, std::vector<int32_t> parameters = {}, const char* text = "") {
	EventCommand cmd;
	cmd.code = static_cast<int32_t>(code);
	cmd.indent = indent;
	cmd.string = lcf::DBString(text);
	cmd.parameters = lcf::DBArray<int32_t>(parameters.begin(), parameters.end());
	return cmd;
}
}

std::vector<int32_t> EventCommandDefaults::parameters(Code code) {
	const auto* row = CommandRegistry::find(code);
	return row ? std::vector<int32_t>(row->parameters.begin(), row->parameters.end()) : std::vector<int32_t>();
}

std::vector<EventCommand> EventCommandDefaults::make(Code code, int indent) {
	auto params = parameters(code);
	switch (code) {
		case Code::ConditionalBranch:
			// with the "else" branch, like RPG Maker
			return { line(code, indent, params), line(Code::END, indent + 1),
				line(Code::ElseBranch, indent), line(Code::END, indent + 1),
				line(Code::EndBranch, indent) };
		case Code::ConditionalBranch_B:
			return { line(code, indent, params), line(Code::END, indent + 1),
				line(Code::ElseBranch_B, indent), line(Code::END, indent + 1),
				line(Code::EndBranch_B, indent) };
		case Code::Loop:
			return { line(code, indent), line(Code::END, indent + 1), line(Code::EndLoop, indent) };
		case Code::ShowChoice:
			return { line(code, indent, {0}, "Yes/No"),
				line(Code::ShowChoiceOption, indent, {0}, "Yes"), line(Code::END, indent + 1),
				line(Code::ShowChoiceOption, indent, {1}, "No"), line(Code::END, indent + 1),
				line(Code::ShowChoiceEnd, indent) };
		default: {
			const auto* row = CommandRegistry::find(code);
			return { line(code, indent, params, row ? row->text : "") };
		}
	}
}

bool EventCommandDefaults::isStructural(Code code) {
	return CommandRegistry::isStructural(static_cast<int>(code));
}

std::pair<int, int> EventCommandDefaults::range(const std::vector<EventCommand>& commands, int index) {
	using CommandRegistry::Shape;
	const int size = static_cast<int>(commands.size());
	if (index < 0 || index >= size) {
		return {index, index};
	}
	const auto& cmd = commands[index];
	if (CommandRegistry::isStructural(cmd.code)) {
		return {index, index};
	}

	const auto code = static_cast<Code>(cmd.code);
	const auto shape = CommandRegistry::shapeOf(cmd.code);
	int last = index + 1;
	if (shape == Shape::Plain) {
		// with the next lines of its text
		while (last < size && CommandRegistry::isPartOf(commands[last].code, Shape::NextLine, code)) {
			++last;
		}
		return {index, last};
	}
	if (shape == Shape::HandlerBlock && !(last < size && commands[last].indent == cmd.indent
			&& CommandRegistry::isPartOf(commands[last].code, Shape::Branch, code))) {
		// a block only with its handlers
		return {index, last};
	}
	while (last < size && !(commands[last].indent == cmd.indent
			&& CommandRegistry::isPartOf(commands[last].code, Shape::BlockEnd, code))) {
		++last;
	}
	return {index, std::min(last + 1, size)};
}
