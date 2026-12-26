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

#include "command_editor_lines.h"
#include "common/dbstring.h"
#include "model/call_command.h"
#include "model/command_access.h"
#include "model/command_schema.h"
#include "model/event_branches.h"
#include "model/event_command_defaults.h"
#include "model/event_command_list.h"
#include "model/maniac_expression_list.h"
#include "qmlbinding/command_edit_session.h"
#include "qmlbinding/qml_dialog_service.h"
#include "qmlbinding/qml_host.h"

#include <QCoreApplication>
#include <QQuickWindow>
#include <algorithm>
#include <span>

using CommandAccess::nibble;
using CommandAccess::param;
using CommandAccess::setParam;

namespace {
using Code = lcf::rpg::EventCommand::Code;
using Command = lcf::rpg::EventCommand;

/** The next lines of a message, comment or script */
Code nextLineOf(Code code) {
	switch (code) {
		case Code::ShowMessage:
			return Code::ShowMessage_2;
		case Code::Comment:
			return Code::Comment_2;
		case Code::Maniac_Script:
			return Code::Maniac_Script_2;
		default:
			return Code::END;
	}
}

/** The questions of OK over the editor shown */
QmlDialogService dialogsOver(QWindow* fallback) {
	QWindow* front = QmlHost::frontWindow();
	return QmlDialogService(front ? front : fallback);
}

/** Call Command: its parameters are expressions */
bool givesExpressions(const Command& command) {
	return CallCommand::given(command) == CallCommand::Given::Expressions;
}

// Show Choices: the choice lines are numbered 0-3, the cancel branch is 4
constexpr int cancelBranch = 4;
constexpr int cancelHandler = 5;

/** The else line of a Conditional Branch: the line of the block at its indent (END: none) */
Code elseOf(Code code) {
	return code == Code::ConditionalBranch_B ? Code::ElseBranch_B : Code::ElseBranch;
}

int elseLine(const std::vector<Command>& list, int index) {
	const Command& command = list[index];
	const auto [start, end] = EventCommandDefaults::range(list, index);
	const int code = static_cast<int>(elseOf(static_cast<Code>(command.code)));
	for (int i = start + 1; i < end; ++i) {
		if (list[i].indent == command.indent && list[i].code == code) {
			return i;
		}
	}
	return -1;
}

/**
 * OK of Call Command: the expressions typed (one per line) as its
 * parameters from 5, unless they are the ones it had. False: one has an
 * error, shown
 */
bool applyExpressions(QWindow* over, Command& command, CommandEditSession& session, bool before) {
	if (!givesExpressions(command)) {
		return true;
	}
	const QString typed = session.extra(QStringLiteral("expressions")).toString();
	if (before && typed == session.extra(QStringLiteral("originalExpressions")).toString()) {
		return true;
	}
	std::vector<std::string> texts;
	for (const QString& line : typed.split(u'\n')) {
		if (!line.trimmed().isEmpty()) {
			texts.push_back(line.toStdString());
		}
	}
	std::vector<int32_t> words;
	size_t expression = 0;
	size_t error = 0;
	if (!ManiacExpressionList::encode(texts, words, expression, error)) {
		dialogsOver(over).warning(QCoreApplication::translate("ManiacCommandWidget", "Call Command"),
			QCoreApplication::translate("ManiacCommandWidget", "Expression %1 has an error at character %2:\n%3")
				.arg(expression + 1).arg(error + 1).arg(QString::fromStdString(texts[expression])));
		return false;
	}
	auto parameters = CommandAccess::params(command);
	parameters.resize(5, 0);
	parameters.insert(parameters.end(), words.begin(), words.end());
	CommandAccess::setParams(command, parameters);
	return true;
}

/**
 * Control Self Variable setting strings to a text: its length in parameter
 * 6, as the Maniac Patch writes it (when the text changed)
 */
void setSelfTextLength(Command& command, const Command& before) {
	const bool text = param(command, 9) == 0 && (nibble(param(command, 7), 1) & 3) == 1
		&& nibble(param(command, 0), 7) == 0;
	if (text && command.string != before.string) {
		setParam(command, 6, static_cast<int>(ToQString(command.string).toUcs4().size()));
	}
}

/**
 * OK of Show Choices: empty fields are not choices, like in RPG Maker: the
 * next ones move up with their branches. A kept branch is matched by its old
 * number (new ones get numbers no old branch has), then all are renumbered
 */
bool applyChoices(QWindow* over, std::vector<Command>& list, int index, CommandEditSession& session) {
	const Command& original = list[index];
	Command edited = session.command();
	const QStringList texts = session.extra(QStringLiteral("choices")).toStringList();
	const QStringList oldTexts = session.extra(QStringLiteral("originalChoices")).toStringList();
	const QVariantList present = session.extra(QStringLiteral("present")).toList();
	const int cancel = param(edited, 0);
	if (texts == oldTexts && cancel == param(original, 0)) {
		list[index] = edited;
		return true;
	}

	auto dialogs = dialogsOver(over);
	const int indent = edited.indent;
	std::vector<Command> markers;
	QStringList kept;
	int newCancel = cancel;
	for (int i = 0; i < 4 && i < texts.size(); ++i) {
		const QString& text = texts[i];
		if (text.isEmpty()) {
			if (cancel == i + 1) {
				newCancel = 0;
			}
			continue;
		}
		if (cancel == i + 1) {
			newCancel = kept.size() + 1;
		}
		auto marker = EventCommandDefaults::make(Code::ShowChoiceOption, indent).front();
		setParam(marker, 0, present.value(i).toBool() ? i : cancelHandler + 1 + i);
		marker.string = ToDBString(text);
		markers.push_back(marker);
		kept << text;
	}
	if (kept.isEmpty()) {
		dialogs.warning(QCoreApplication::translate("ShowChoiceWidget", "Show Choices"),
			QCoreApplication::translate("ShowChoiceWidget", "Enter at least one choice."));
		return false;
	}
	if (cancel == cancelHandler) {
		auto marker = EventCommandDefaults::make(Code::ShowChoiceOption, indent).front();
		setParam(marker, 0, cancelBranch);
		markers.push_back(marker);
	}
	setParam(edited, 0, newCancel);
	if (texts != oldTexts) {
		// the separator of the summary line depends on the RPG Maker version: the one used is kept
		QStringList old;
		for (const QString& text : oldTexts) {
			if (!text.isEmpty()) {
				old << text;
			}
		}
		const bool comma = old.size() > 1 && ToQString(original.string) == old.join(QStringLiteral(", "));
		edited.string = ToDBString(kept.join(comma ? QStringLiteral(", ") : QStringLiteral("/")));
	}
	if (!EventBranches::apply(list, index, edited, Code::ShowChoiceEnd, markers, dialogs, false, true)) {
		return false;
	}
	const auto [start, end] = EventCommandDefaults::range(list, index);
	int number = 0;
	for (int i = start + 1; i < end; ++i) {
		if (list[i].code == static_cast<int>(Code::ShowChoiceOption) && list[i].indent == indent
			&& !list[i].parameters.empty() && list[i].parameters[0] != cancelBranch) {
			list[i].parameters[0] = number++;
		}
	}
	return true;
}

/** OK of a Conditional Branch: its else added or removed, the commands of the then kept */
bool applyCondition(QWindow* over, std::vector<Command>& list, int index, CommandEditSession& session) {
	const Command& edited = session.command();
	const auto code = static_cast<Code>(edited.code);
	const bool wanted = session.extra(QStringLiteral("else")).toBool();
	const int existing = elseLine(list, index);
	if (wanted == (existing >= 0)) {
		list[index] = edited;
		return true;
	}
	std::vector<Command> markers;
	if (wanted) {
		markers.push_back(EventCommandDefaults::make(elseOf(code), edited.indent).front());
	}
	auto dialogs = dialogsOver(over);
	return EventBranches::apply(list, index, edited, code == Code::ConditionalBranch_B ? Code::EndBranch_B : Code::EndBranch,
		markers, dialogs, true);
}

/**
 * What the editor of a block shows of its branches (the session's extras):
 * the texts of the choices (choices, and present: the choice has its line),
 * whether a Conditional Branch has its else (else)
 */
void readBranches(CommandEditSession& session, const std::vector<Command>& list, int index, bool alone) {
	const Command& command = list[index];
	switch (static_cast<Code>(command.code)) {
		case Code::ShowChoice: {
			QStringList texts(4);
			QVariantList present = {false, false, false, false};
			if (alone) {
				// no lines: the texts of the summary
				const QStringList parts = ToQString(command.string).split(u'/');
				for (int i = 0; i < 4 && i < parts.size(); ++i) {
					texts[i] = parts[i];
				}
			} else {
				const auto [start, end] = EventCommandDefaults::range(list, index);
				for (int i = start + 1; i < end; ++i) {
					const int choice = param(list[i], 0, -1);
					if (list[i].code == static_cast<int>(Code::ShowChoiceOption) && list[i].indent == command.indent
						&& choice >= 0 && choice < 4) {
						present[choice] = true;
						texts[choice] = ToQString(list[i].string);
					}
				}
			}
			session.setExtra(QStringLiteral("choices"), texts);
			session.setExtra(QStringLiteral("originalChoices"), texts);
			session.setExtra(QStringLiteral("present"), present);
			break;
		}
		case Code::ConditionalBranch:
		case Code::ConditionalBranch_B:
			session.setExtra(QStringLiteral("else"), alone ? param(command, 5) != 0 : elseLine(list, index) >= 0);
			break;
		case Code::Maniac_CallCommand: {
			// the expressions of its parameters (from parameter 5), one per line
			QStringList texts;
			bool readable = true;
			if (givesExpressions(command)) {
				const size_t first = std::min<size_t>(5, command.parameters.size());
				std::vector<std::string> decoded;
				readable = ManiacExpressionList::decode(
					std::span<const int32_t>(command.parameters.data() + first, command.parameters.size() - first), decoded);
				for (const auto& one : decoded) {
					texts << QString::fromStdString(one);
				}
			}
			session.setExtra(QStringLiteral("expressions"), readable ? texts.join(u'\n') : QString());
			session.setExtra(QStringLiteral("originalExpressions"), readable ? texts.join(u'\n') : QString());
			session.setExtra(QStringLiteral("expressionsReadable"), readable);
			break;
		}
		default:
			break;
	}
}
} // namespace

void CommandEditorLines::read(CommandEditSession& session, const std::vector<Command>& commands, int index, bool alone) {
	const Command& command = commands[static_cast<size_t>(index)];
	if (const Code next = nextLineOf(static_cast<Code>(command.code)); next != Code::END) {
		QStringList lines = {ToQString(command.string)};
		for (size_t i = static_cast<size_t>(index) + 1; !alone && i < commands.size() && commands[i].code == static_cast<int>(next); ++i) {
			lines << ToQString(commands[i].string);
		}
		session.setLines(lines);
	}
	readBranches(session, commands, index, alone);
}

bool CommandEditorLines::apply(QWindow* over, std::vector<Command>& list, int index, CommandEditSession& session, bool alone) {
	const Command& edited = session.command();
	const auto code = static_cast<Code>(edited.code);
	if (code == Code::Maniac_CallCommand && session.extra(QStringLiteral("convert")).toBool()) {
		// Convert to Command: the command it calls, in its place
		const auto called = CallCommand::toCommand(edited);
		if (!called) {
			return false;
		}
		list[index] = *called;
		return true;
	}
	if (code == Code::Maniac_CallCommand) {
		Command called = edited;
		if (!applyExpressions(over, called, session, givesExpressions(list[index]))) {
			return false;
		}
		list[index] = called;
		return true;
	}
	if (code == Code::Maniac_ControlSelfVariable) {
		Command set = edited;
		setSelfTextLength(set, list[index]);
		list[index] = set;
		return true;
	}
	if (const Code next = nextLineOf(code); next != Code::END) {
		list[index] = edited;
		EventCommandList lines(list, index);
		lines.setLines(next, alone ? QStringList{session.lines().value(0)} : session.lines());
		return true;
	}
	if (alone) {
		list[index] = edited;
		return true;
	}
	switch (code) {
		case Code::ShowChoice:
			return applyChoices(over, list, index, session);
		case Code::ConditionalBranch:
		case Code::ConditionalBranch_B:
			return applyCondition(over, list, index, session);
		case Code::EnemyEncounter:
		case Code::OpenShop:
		case Code::ShowInn: {
			const auto wanted = EventBranches::handlers(edited);
			if (wanted == EventBranches::handlers(list[index])) {
				list[index] = edited;
				return true;
			}
			std::vector<Command> markers;
			for (auto handler : wanted) {
				markers.push_back(EventCommandDefaults::make(handler, edited.indent).front());
			}
			auto dialogs = dialogsOver(over);
			return EventBranches::apply(list, index, edited, EventBranches::closingOf(code), markers, dialogs, false);
		}
		default:
			list[index] = edited;
			// the End Loop of a loop of the Maniac Patch
			CommandSchema::syncBlock(list, index);
			return true;
	}
}
