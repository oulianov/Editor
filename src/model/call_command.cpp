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

#include "call_command.h"
#include "model/command_catalog.h"
#include "model/command_origin.h"
#include "model/command_schema.h"
#include "model/event_branches.h"
#include "model/event_command_defaults.h"
#include "stringizer.h"

#include <QCoreApplication>
#include <QStringList>
#include <algorithm>
#include <cstdint>
#include <string_view>

using namespace CommandSchema;

namespace {
using Command = CallCommand::Command;
using Code = CallCommand::Code;
using Given = CallCommand::Given;

/** The first value (Given::Values) */
constexpr int firstValue = 5;

int parameterOf(const Command& command, int index) {
	return index >= 0 && index < static_cast<int>(command.parameters.size()) ? command.parameters[index] : 0;
}

int nibble(int bits, int slot) {
	return static_cast<int>((static_cast<uint32_t>(bits) >> (slot * 4)) & 15);
}

/** The values written in a Call Command (not more than its parameters) */
int valueCount(const Command& call) {
	if (CallCommand::given(call) != Given::Values) {
		return 0;
	}
	return std::clamp(parameterOf(call, 3), 0, std::max(0, static_cast<int>(call.parameters.size()) - firstValue));
}

/** The mode of a value: 0 a constant, 1 a variable, 2 a variable pointer */
int modeOf(const Command& call, int value) {
	return nibble(parameterOf(call, parameterOf(call, 2) + value / 4), value % 4);
}

/** The commands that always have a block, and Call Command itself */
bool isBlock(Code code) {
	switch (code) {
		case Code::ConditionalBranch:
		case Code::ConditionalBranch_B:
		case Code::Loop:
		case Code::ShowChoice:
			return true;
		default:
			return false;
	}
}

/** The name of a kind of command, empty for none (the catalog's entry of the battle commands is none) */
QString nameOf(int code) {
	return code > static_cast<int>(Code::END) ? CommandCatalog::commandName(static_cast<Code>(code)) : QString();
}

QString blockReason() {
	return QCoreApplication::translate("ManiacCommandWidget",
		"This command has a block (its branches, its handlers...): only a command of one line can be called");
}

/** A command with its block or its next lines cannot be called, whatever calls it */
QString codeReason(const Command& command) {
	const auto code = static_cast<Code>(command.code);
	if (isBlock(code) || !EventBranches::handlers(command).empty()) {
		return blockReason();
	}
	if (!CallCommand::isCallable(command.code)) {
		return QCoreApplication::translate("ManiacCommandWidget", "This command cannot be called: %1")
			.arg(CallCommand::codeText(command.code));
	}
	return {};
}

/** A variable with its name: V[0005:Zoom], or V[V[0005:Zoom]] (a pointer) */
QString variableText(int mode, int id) {
	const QString number = Stringizer::idNumber(id);
	const QString name = Stringizer::varName(id);
	const QString variable = name.isEmpty() ? QStringLiteral("V[%1]").arg(number) : QStringLiteral("V[%1:%2]").arg(number, name);
	return mode == 2 ? QStringLiteral("V[%1]").arg(variable) : variable;
}

/** A label without its mnemonic ("Set e&qual") nor its colon */
QString plain(const Label& label) {
	QString text = label.translated();
	text.replace(QStringLiteral("&&"), QStringLiteral("\1")).remove(u'&').replace(u'\1', u'&');
	text = text.trimmed();
	while (text.endsWith(u':')) {
		text = text.chopped(1).trimmed();
	}
	return text;
}

/*
 * The values, named by the fields of the schema of the command called
 */

/** The command called with its constants: the others are not known (0 in command) */
struct Called {
	Command command;
	std::vector<bool> known;

	bool isKnown(int index) const {
		// one that is not there reads its default
		return index < 0 || index >= static_cast<int>(known.size()) || known[index];
	}
};

enum class Applies { No, ByVariable, Yes };

/** The conditions hold for the constants (ByVariable: one is on a value a variable gives) */
Applies holdsFor(const Schema& schema, const std::vector<Condition>& conditions, const Called& called) {
	Applies result = Applies::Yes;
	for (const auto& one : conditions) {
		const Field* field = schema.field(one.field);
		if (field && field->isNumber() && !called.isKnown(field->index)) {
			result = Applies::ByVariable;
		} else if (!CommandSchema::holds(schema, {one}, called.command)) {
			return Applies::No;
		}
	}
	return result;
}

/** The field of another mode takes the place of a value (Field::replaces) */
Applies isReplaced(const Schema& schema, const Field& field, const Called& called) {
	Applies result = Applies::No;
	for (const auto& other : schema.fields) {
		if (other.replaces && std::string_view(other.replaces) == field.id) {
			result = std::max(result, holdsFor(schema, other.visible, called));
		}
	}
	return result;
}

/** What the fields of a schema are called, by position: the label of each,
 *  else of what it is a part of (the radio button before it, its section);
 *  and the title of its section */
struct Names {
	std::vector<QString> names;
	std::vector<QString> sections;
};

Names namesOf(const Schema& schema) {
	std::vector<QString> names;
	std::vector<QString> sections;
	QString section;
	QString row;
	for (const auto& field : schema.fields) {
		if (field.kind == Kind::Section) {
			section = plain(field.label);
			row.clear();
			names.push_back(section);
			sections.push_back(section);
			continue;
		}
		// the box of a mode, in the picture commands: named after its value (below)
		const bool given = field.label.text && std::string_view(field.label.text) == "Given as";
		QString name = given ? QString() : plain(field.label);
		if (name.isEmpty()) {
			name = (field.flags & Flag::Inline) && !row.isEmpty() ? row : section;
		}
		if (name.isEmpty() && field.kind == Kind::MoveRoute) {
			name = QCoreApplication::translate("ManiacCommandWidget", "Moves");
		}
		if (!(field.flags & Flag::Inline)) {
			row = name;
		}
		names.push_back(name);
		sections.push_back(section);
	}

	// how a value is given (a number, a variable...): the field of the mode
	// has the name of the values it chooses among
	std::vector<QString> result = names;
	for (size_t i = 0; i < schema.fields.size(); ++i) {
		const Field& mode = schema.fields[i];
		if (mode.kind != Kind::Choice) {
			continue;
		}
		const bool given = mode.label.text && std::string_view(mode.label.text) == "Given as";
		QStringList values;
		for (size_t k = 0; k < schema.fields.size(); ++k) {
			const Field& value = schema.fields[k];
			const bool chosen = value.hasValue() && std::any_of(value.visible.begin(), value.visible.end(),
				[&](const Condition& one) { return std::string_view(one.field) == mode.id; });
			if (chosen && !values.contains(names[k])) {
				values.append(names[k]);
			}
		}
		if (given && values.size() == 1) {
			result[i] = values.front();
		}
		if (given || values.contains(names[i])) {
			result[i] = QCoreApplication::translate("ManiacCommandWidget", "%1 (mode)").arg(result[i]);
		}
	}
	return {result, sections};
}

/** What a value chooses in its field: an item, an entry of the database */
QString meaningOf(const Field& field, int value) {
	for (const auto& item : field.items) {
		if (item.value == value) {
			return plain(item.text);
		}
	}
	QString name;
	switch (field.kind) {
		case Kind::Switch: name = Stringizer::switchName(value); break;
		case Kind::Variable: name = Stringizer::varName(value); break;
		case Kind::StringId: name = Stringizer::stringVarName(value); break;
		case Kind::Item: name = Stringizer::itemName(value); break;
		case Kind::Actor: name = Stringizer::heroName(value); break;
		case Kind::Skill: name = Stringizer::skillName(value); break;
		case Kind::State: name = Stringizer::stateName(value); break;
		case Kind::Troop: name = Stringizer::troopName(value); break;
		case Kind::Terrain: name = Stringizer::terrainName(value); break;
		case Kind::Animation: name = Stringizer::animationName(value); break;
		case Kind::CommonEvent: name = Stringizer::commonEventName(value); break;
		case Kind::Class: name = Stringizer::className(value); break;
		case Kind::BattleCommand: name = Stringizer::battleCommandName(value); break;
		case Kind::Map: name = Stringizer::mapName(value); break;
		default: break;
	}
	// one that is not there: "<0?>"
	return name.startsWith(u'<') && name.endsWith(QStringLiteral("?>")) ? QString() : name;
}

CallCommand::Parameter describe(const Schema& schema, const Names& labels, const Called& called, int index) {
	const std::vector<QString>& names = labels.names;
	/** Some bits of the parameter: the field on them, or all it can be */
	struct Part {
		uint32_t mask;
		int shift;
		QStringList names;
		const Field* field;
		QString section;
	};
	std::vector<Part> parts;
	QString tail;
	// the fields shown, those greyed, then those a variable may show
	enum class Pass { Shown, Greyed, ByVariable };
	for (const Pass pass : {Pass::Shown, Pass::Greyed, Pass::ByVariable}) {
		const size_t before = parts.size();
		for (size_t i = 0; i < schema.fields.size(); ++i) {
			const Field& field = schema.fields[i];
			// RPG Maker's field of a value the Maniac Patch has its own for
			if (!field.hasValue() || field.index < 0 || (field.flags & Flag::NotManiac)) {
				continue;
			}
			// a value whose mode (a variable...) has a field in its place
			const Applies replaced = isReplaced(schema, field, called);
			const Applies visible = replaced == Applies::Yes ? Applies::No : holdsFor(schema, field.visible, called);
			if (visible == Applies::No || (visible == Applies::ByVariable) != (pass == Pass::ByVariable)) {
				continue;
			}
			if (pass != Pass::ByVariable
				&& (holdsFor(schema, field.enabled, called) == Applies::No) != (pass == Pass::Greyed)) {
				continue;
			}
			if (field.isTail()) {
				if (index >= field.index && tail.isEmpty()) {
					tail = names[i];
				}
				continue;
			}
			if (field.index != index || names[i].isEmpty()) {
				continue;
			}
			const auto same = std::find_if(parts.begin(), parts.end(), [&](const Part& part) { return (part.mask & field.mask()) != 0; });
			if (same == parts.end()) {
				parts.push_back({field.mask(), field.shift, {names[i]}, replaced == Applies::No ? &field : nullptr, labels.sections[i]});
			} else if (pass == Pass::ByVariable && static_cast<size_t>(same - parts.begin()) >= before) {
				same->field = nullptr;
				if (!same->names.contains(names[i])) {
					same->names.append(names[i]);
				}
			}
		}
	}
	if (parts.empty()) {
		return {tail, {}, tail};
	}
	std::stable_sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.shift < b.shift; });

	CallCommand::Parameter result;
	QStringList all;
	QStringList lines;
	for (const Part& part : parts) {
		const QString name = part.names.join(QStringLiteral(" / "));
		const QString meaning = part.field && called.isKnown(index)
			? meaningOf(*part.field, CommandSchema::read(*part.field, called.command)) : QString();
		if (!all.contains(name)) {
			all.append(name);
		}
		// a label can need its section ("Transparency: Top Half")
		QStringList line = {name};
		if (!part.section.isEmpty() && !name.startsWith(part.section)) {
			line.prepend(part.section);
		}
		if (!meaning.isEmpty()) {
			line.append(meaning);
		}
		lines.append(line.join(QStringLiteral(": ")));
		if (parts.size() == 1) {
			result.meaning = meaning;
		}
	}
	result.name = all.join(QStringLiteral(", "));
	result.details = lines.join(u'\n');
	return result;
}
}

CallCommand::Given CallCommand::given(const Command& call) {
	return static_cast<Given>(nibble(parameterOf(call, 0), 1));
}

bool CallCommand::isCallable(int code) {
	return !nameOf(code).isEmpty() && !isBlock(static_cast<Code>(code)) && code != static_cast<int>(Code::Maniac_CallCommand);
}

std::vector<CallCommand::Code> CallCommand::callable() {
	std::vector<Code> codes;
	const auto add = [&](const CommandCatalog::Page& page) {
		for (const auto& entry : page.entries) {
			if (isCallable(static_cast<int>(entry.code)) && CommandOrigin::available(CommandOrigin::ofCode(entry.code))) {
				codes.push_back(entry.code);
			}
		}
	};
	for (const CommandCatalog::Page* page : CommandCatalog::pages(false, true, true)) {
		add(*page);
	}
	// a map event can be given those of the battles too
	add(CommandCatalog::battlePage());
	std::sort(codes.begin(), codes.end());
	codes.erase(std::unique(codes.begin(), codes.end()), codes.end());
	return codes;
}

QString CallCommand::codeText(int code) {
	if (code == 0) {
		return QCoreApplication::translate("DatabaseSplitWidget", "(None)");
	}
	QString name = nameOf(code);
	if (name.isEmpty()) {
		name = QCoreApplication::translate("ManiacCommandWidget", "Unknown command");
	} else if (code == static_cast<int>(Code::ShowBattleAnimation_B) || code == static_cast<int>(Code::ConditionalBranch_B)) {
		// the names of the commands of the map
		name = QCoreApplication::translate("ManiacCommandWidget", "%1 (battle)").arg(name);
	}
	return QStringLiteral("%1: %2").arg(code).arg(name);
}

QString CallCommand::whyNotCall(const std::vector<Command>& commands, int index) {
	if (index < 0 || index >= static_cast<int>(commands.size())) {
		return QCoreApplication::translate("ManiacCommandWidget", "No command is there");
	}
	const Command& command = commands[index];
	if (const QString reason = codeReason(command); !reason.isEmpty()) {
		return reason;
	}
	const auto [first, end] = EventCommandDefaults::range(commands, index);
	if (end - first > 1) {
		const bool lines = std::all_of(commands.begin() + first + 1, commands.begin() + end,
			[&](const Command& one) { return one.indent == command.indent && EventCommandDefaults::isStructural(static_cast<Code>(one.code)); })
			&& EventBranches::closingOf(static_cast<Code>(command.code)) == Code::END;
		return lines ? QCoreApplication::translate("ManiacCommandWidget",
			"This command has several lines of text: only a command of one line can be called") : blockReason();
	}
	return {};
}

CallCommand::Command CallCommand::toCall(const Command& command) {
	const int count = static_cast<int>(command.parameters.size());
	std::vector<int32_t> parameters = {static_cast<int32_t>(Given::Values) << 4, command.code, firstValue + count, count, 0};
	parameters.insert(parameters.end(), command.parameters.begin(), command.parameters.end());
	// all constants
	parameters.resize(parameters.size() + static_cast<size_t>((count + 3) / 4), 0);

	Command call = command;
	call.code = static_cast<int32_t>(Code::Maniac_CallCommand);
	call.parameters = lcf::DBArray<int32_t>(parameters.begin(), parameters.end());
	return call;
}

int CallCommand::firstCallable(const std::vector<Command>& commands) {
	for (int i = 0; i < static_cast<int>(commands.size()); ++i) {
		if (whyNotCall(commands, i).isEmpty()) {
			return i;
		}
	}
	return -1;
}

QString CallCommand::whyNotCommand(const Command& call) {
	const int modes = parameterOf(call, 0);
	if (nibble(modes, 0) != 0) {
		return QCoreApplication::translate("ManiacCommandWidget", "The command code is in a variable: %1")
			.arg(variableText(nibble(modes, 0), parameterOf(call, 1)));
	}
	if (nibble(modes, 3) != 0) {
		return QCoreApplication::translate("ManiacCommandWidget", "The text is in a string variable");
	}
	switch (given(call)) {
		case Given::Values:
			break;
		case Given::Expressions:
			return QCoreApplication::translate("ManiacCommandWidget", "The parameters are expressions");
		default:
			// none: a command without parameters
			if (nibble(modes, 2) != 0 || parameterOf(call, 3) > 0) {
				return QCoreApplication::translate("ManiacCommandWidget", "The parameters are in variables");
			}
			break;
	}
	if (parameterOf(call, 1) == 0) {
		return QCoreApplication::translate("ManiacCommandWidget", "No command is chosen");
	}
	const int count = valueCount(call);
	for (int i = 0; i < count; ++i) {
		const int mode = modeOf(call, i);
		if (mode == 0) {
			continue;
		}
		const QString name = parameters(call)[i].name;
		const QString variable = variableText(mode, parameterOf(call, firstValue + i));
		return name.isEmpty() ? QCoreApplication::translate("ManiacCommandWidget", "Parameter %1 is in a variable: %2").arg(i).arg(variable)
			: QCoreApplication::translate("ManiacCommandWidget", "Parameter %1 (%2) is in a variable: %3").arg(i).arg(name, variable);
	}

	Command called;
	called.code = parameterOf(call, 1);
	const auto first = call.parameters.begin() + std::min<size_t>(firstValue, call.parameters.size());
	called.parameters = lcf::DBArray<int32_t>(first, first + count);
	return codeReason(called);
}

std::optional<CallCommand::Command> CallCommand::toCommand(const Command& call) {
	if (!whyNotCommand(call).isEmpty()) {
		return std::nullopt;
	}
	Command command = call;
	command.code = parameterOf(call, 1);
	const auto first = call.parameters.begin() + std::min<size_t>(firstValue, call.parameters.size());
	command.parameters = lcf::DBArray<int32_t>(first, first + valueCount(call));
	return command;
}

std::vector<CallCommand::Parameter> CallCommand::parameters(const Command& call) {
	const int count = valueCount(call);
	std::vector<Parameter> result(static_cast<size_t>(count));
	// a code in a variable: any command
	const Schema* schema = nibble(parameterOf(call, 0), 0) == 0 ? CommandSchema::find(static_cast<Code>(parameterOf(call, 1))) : nullptr;
	if (!schema || count == 0) {
		return result;
	}
	Called called;
	called.command.code = parameterOf(call, 1);
	std::vector<int32_t> values;
	for (int i = 0; i < count; ++i) {
		const bool constant = modeOf(call, i) == 0;
		called.known.push_back(constant);
		values.push_back(constant ? parameterOf(call, firstValue + i) : 0);
	}
	called.command.parameters = lcf::DBArray<int32_t>(values.begin(), values.end());
	const Names names = namesOf(*schema);
	for (int i = 0; i < count; ++i) {
		result[static_cast<size_t>(i)] = describe(*schema, names, called, i);
	}
	return result;
}
