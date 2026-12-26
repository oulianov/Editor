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

#include "command_list_editor.h"
#include "command_editing.h"
#include "model/script_link.h"
#include "model/call_command.h"
#include "model/command_catalog.h"
#include "model/command_colors.h"
#include "model/event_command_defaults.h"
#include "model/event_command_list_model.h"
#include "controller/event_editor_controller.h"
#include "model/project.h"
#include "model/project_data.h"
#include "qmlbinding/database_entry.h"
#include "qmlbinding/database_session.h"
#include "qmlbinding/project_data_gadget.h"
#include "qmlbinding/qml_dialog_service.h"
#include "stringizer.h"
#include "qmlbinding/pickers.h"
#include <QPalette>
#include <QPointer>
#include <QWindow>
#include <QQuickItem>
#include <QUndoStack>
#include <algorithm>
#include <utility>

namespace {
using Cmd = lcf::rpg::EventCommand::Code;

QVariantList range(int first, int end)
{
	return {first, end};
}
}

CommandListEditor::CommandListEditor(QObject* parent) :
	QObject(parent), m_model(new EventCommandListModel(this))
{
	// the lines of an event name the events of its map (common events and
	// battle pages have none)
	m_model->setEvents([this] { return m_controller ? m_controller->mapEvents() : nullptr; });
	connect(m_model, &EventCommandListModel::commandsChanged, this, &CommandListEditor::linesChanged);
	connect(m_model->undoStack(), &QUndoStack::canUndoChanged, this, &CommandListEditor::undoChanged);
	connect(m_model->undoStack(), &QUndoStack::canRedoChanged, this, &CommandListEditor::undoChanged);
}

CommandListEditor::~CommandListEditor() = default;

EventCommandListModel* CommandListEditor::model() const
{
	return m_model;
}

ProjectDataGadget* CommandListEditor::projectData() const
{
	return m_gadget;
}

void CommandListEditor::setProjectData(ProjectDataGadget* gadget)
{
	if (m_gadget != gadget) {
		m_gadget = gadget;
		emit projectChanged();
	}
}

DatabaseSession* CommandListEditor::session() const
{
	return m_session;
}

void CommandListEditor::setSession(DatabaseSession* session)
{
	if (m_session != session) {
		disconnect(m_namesConnection);
		disconnect(m_sessionGone);
		m_session = session;
		// the lines name the entries of the window's copy, as it has them
		// before Apply (a variable added or renamed there), again at each
		// change of it
		m_model->setDatabase(session ? &session->copy().database() : nullptr);
		if (session) {
			m_namesConnection = connect(&session->json(), &Json::valueChanged, m_model, &EventCommandListModel::refreshNames);
			// the window closes: its copy goes with the session, the lines
			// shown from it first (destroyed() would come once the copy is
			// gone: its lines could not be read any more)
			m_sessionGone = connect(session, &DatabaseSession::closing, this, [this] {
				disconnect(m_namesConnection);
				disconnect(m_sessionGone);
				m_session = nullptr;
				setCommands(nullptr);
				m_model->setDatabase(nullptr);
			});
		}
		emit projectChanged();
	}
}

ProjectData* CommandListEditor::project() const
{
	if (m_session) {
		return &m_session->copy();
	}
	return m_gadget ? m_gadget->projectData() : nullptr;
}

bool CommandListEditor::battle() const
{
	return m_battle;
}

void CommandListEditor::setBattle(bool battle)
{
	if (m_battle != battle) {
		m_battle = battle;
		emit battleChanged();
	}
}

QStringList CommandListEditor::scriptLocation() const
{
	return m_scriptLocation;
}

void CommandListEditor::setScriptLocation(const QStringList& location)
{
	if (m_scriptLocation != location) {
		m_scriptLocation = location;
		emit scriptLocationChanged();
	}
}

int CommandListEditor::lineCount() const
{
	return commands() ? static_cast<int>(commands()->size()) : 0;
}

bool CommandListEditor::canUndo() const
{
	return m_controller ? m_controller->canUndo() : m_model->undoStack()->canUndo();
}

bool CommandListEditor::canRedo() const
{
	return m_controller ? m_controller->canRedo() : m_model->undoStack()->canRedo();
}

std::vector<lcf::rpg::EventCommand>* CommandListEditor::commands() const
{
	return m_model->commands();
}

QString CommandListEditor::projectDir() const
{
	const ProjectData* data = project();
	return data && data->hasProject() ? data->project().projectDir().absolutePath() : QString();
}

void CommandListEditor::setCommands(std::vector<lcf::rpg::EventCommand>* commands)
{
	m_model->setCommands(commands);
	emit undoChanged();
}

void CommandListEditor::showEventPage(EventEditorController* controller, int page)
{
	leaveEventPage();
	m_controller = controller;
	m_page = page;
	m_troop = -1;
	if (controller) {
		// the pages moved (one added, removed...): their commands too
		connect(controller, &EventEditorController::pagesChanged, this, &CommandListEditor::followEventPage);
		connect(controller, &EventEditorController::commandsRestored, this, [this](int index) {
			if (index == m_page) {
				followEventPage();
			}
		});
		connect(controller, &EventEditorController::historyChanged, this, &CommandListEditor::undoChanged);
		m_model->setRecorder([this](EventCommandListModel::Commands before, EventCommandListModel::Commands after) {
			if (m_controller) {
				m_controller->recordCommands(m_page, std::move(before), std::move(after));
			}
		});
	}
	followEventPage();
}

void CommandListEditor::leaveEventPage()
{
	if (m_controller) {
		disconnect(m_controller, nullptr, this, nullptr);
	}
	m_controller = nullptr;
	m_model->setRecorder({});
}

void CommandListEditor::followEventPage()
{
	// shown again even at the same place: the pages were replaced (a page
	// cleared, the event read again)
	auto* commands = m_controller ? m_controller->commands(m_page) : nullptr;
	setCommands(commands);
	setScriptLocation(m_controller && m_controller->mapId() > 0 && commands ? m_controller->scriptLocation(m_page) : QStringList());
}

void CommandListEditor::showTroopPage(int troop, int page)
{
	leaveEventPage();
	m_troop = troop;
	ProjectData* data = project();
	std::vector<lcf::rpg::EventCommand>* commands = nullptr;
	QStringList location;
	if (data && troop >= 0 && troop < static_cast<int>(data->database().troops.size())) {
		auto& pages = data->database().troops[static_cast<size_t>(troop)].pages;
		if (page >= 0 && page < static_cast<int>(pages.size())) {
			commands = &pages[static_cast<size_t>(page)].event_commands;
			// its script (rpgsync): the page of the troop, in order
			location = {QStringLiteral("--troop"), QString::number(data->database().troops[static_cast<size_t>(troop)].ID),
				QStringLiteral("--page"), QString::number(page + 1)};
		}
	}
	setCommands(commands);
	setScriptLocation(location);
}

void CommandListEditor::showCommonEvent(JsonView* entry)
{
	leaveEventPage();
	m_troop = -1;
	const DatabaseEntry found = DatabaseEntry::of(entry);
	if (found.session) {
		setSession(found.session);
	}
	std::vector<lcf::rpg::EventCommand>* commands = nullptr;
	QStringList location;
	if (found.valid() && found.list == QLatin1String("commonevents")
			&& found.index < static_cast<int>(found.project->database().commonevents.size())) {
		auto& event = found.project->database().commonevents[static_cast<size_t>(found.index)];
		commands = &event.event_commands;
		location = {QStringLiteral("--common-event"), QString::number(event.ID)};
	}
	setCommands(commands);
	setScriptLocation(location);
}

bool CommandListEditor::validLine(int line) const
{
	return commands() && line >= 0 && line < lineCount();
}

bool CommandListEditor::isSelectable(int line) const
{
	return m_model->isSelectable(line);
}

bool CommandListEditor::isCommandLine(int line) const
{
	return m_model->isCommandLine(line);
}

int CommandListEditor::commandStart(int line) const
{
	return m_model->commandStart(line);
}

QVariantList CommandListEditor::commandRange(int line) const
{
	const auto [first, end] = m_model->commandRange(line);
	return range(first, end);
}

QVariantList CommandListEditor::wholeCommands(int first, int end) const
{
	const auto [from, to] = m_model->wholeCommands(first, end);
	return range(from, to);
}

bool CommandListEditor::hasEditor(int line) const
{
	return validLine(line) && EventCommandListModel::hasEditor(
		static_cast<Cmd>((*commands())[static_cast<size_t>(m_model->commandStart(line))].code));
}

bool CommandListEditor::isEmptyLine(int line) const
{
	return commands() && (line == lineCount() || (validLine(line) && static_cast<Cmd>((*commands())[static_cast<size_t>(line)].code) == Cmd::END));
}

int CommandListEditor::troopMembers() const
{
	const ProjectData* data = project();
	if (!data || m_troop < 0 || m_troop >= static_cast<int>(data->database().troops.size())) {
		return -1;
	}
	return static_cast<int>(data->database().troops[static_cast<size_t>(m_troop)].members.size());
}

int CommandListEditor::code(int line) const
{
	return validLine(line) ? (*commands())[static_cast<size_t>(line)].code : 0;
}

bool CommandListEditor::editIn(QWindow* over, ProjectData& project, int index, bool is_new)
{
	const auto* list = commands();
	std::vector<lcf::rpg::EventCommand> edited = *list;
	if (!CommandEditing::edit(over, project, edited[static_cast<size_t>(index)],
			{&edited, index, is_new, m_battle, troopMembers(), m_controller ? m_controller->mapEvents() : nullptr}) || !commands() || commands() != list) {
		return false;
	}
	*commands() = std::move(edited);
	return true;
}

int CommandListEditor::insertCommand(int index, QQuickItem* from)
{
	ProjectData* data = project();
	if (!commands() || !data) {
		return -1;
	}
	// before the line selected, as RPG Maker does; out of the list: at its end
	if (index < 0 || index > lineCount()) {
		index = lineCount();
	}
	QWindow* over = Pickers::windowOf(from);
	const auto code = CommandEditing::pickCommand(over, *data, m_battle);
	// the list may have gone with its window meanwhile
	if (!code || !commands()) {
		return -1;
	}
	index = std::min(index, lineCount());
	const int indent = index < lineCount() ? (*commands())[static_cast<size_t>(index)].indent : 0;
	// the settings of the last one, as left in its window
	m_model->insertLines(index, EventCommandListModel::newCommand(projectDir(), *code, indent));

	// set up now; Cancel takes it back
	const bool kept = editIn(over, *data, index, true);
	// the list went with its window meanwhile: nothing to take back
	if (!commands()) {
		return -1;
	}
	if (kept) {
		m_model->rememberCommand(index, projectDir());
	}
	auto lines = EventCommandDefaults::range(*commands(), index);
	lines.second = std::max(lines.second, lines.first + 1);
	if (!kept) {
		m_model->removeLines(lines);
		lines.second = lines.first;
	} else {
		m_model->commandsEdited();
	}
	// as in RPG Maker, the line stays the one after the new command: Enter
	// again inserts the next one under it
	return lines.second;
}

int CommandListEditor::editCommand(int line, QQuickItem* from)
{
	ProjectData* data = project();
	if (!commands() || !data || line < 0 || line > lineCount()) {
		return -1;
	}
	// an empty line closing a block, or the end of the page: a command is inserted there
	if (isEmptyLine(line)) {
		return insertCommand(line, from);
	}
	// the next lines of a message or a comment edit its first line
	const int start = m_model->commandStart(line);
	if (!EventCommandListModel::hasEditor(static_cast<Cmd>((*commands())[static_cast<size_t>(start)].code))) {
		return line;
	}
	const bool changed = editIn(Pickers::windowOf(from), *data, start, false);
	if (!commands()) {
		return -1;
	}
	if (!changed) {
		return line;
	}
	// the lines were changed in place: shown and recorded now
	m_model->rememberCommand(start, projectDir());
	m_model->commandsEdited();
	return std::min(line, lineCount());
}

int CommandListEditor::addRaw(int line, QQuickItem* from)
{
	ProjectData* data = project();
	if (!commands() || !data) {
		return -1;
	}
	lcf::rpg::EventCommand command;
	if (!CommandEditing::editRaw(Pickers::windowOf(from), *data, command, false) || !commands()) {
		return -1;
	}
	// after the line, past the next lines of its message, comment or script
	int index = lineCount();
	if (validLine(line)) {
		index = line + 1;
		while (index < lineCount()) {
			const auto next = static_cast<Cmd>((*commands())[static_cast<size_t>(index)].code);
			if (next != Cmd::ShowMessage_2 && next != Cmd::Comment_2 && next != Cmd::Maniac_Script_2) {
				break;
			}
			++index;
		}
	}
	return m_model->insertLines(index, {command});
}

int CommandListEditor::editRaw(int line, QQuickItem* from)
{
	ProjectData* data = project();
	if (!data || !validLine(line)) {
		return -1;
	}
	// a copy: the list may go with its window meanwhile
	lcf::rpg::EventCommand command = (*commands())[static_cast<size_t>(line)];
	const bool changed = CommandEditing::editRaw(Pickers::windowOf(from), *data, command, false);
	if (!commands()) {
		return -1;
	}
	if (changed && validLine(line)) {
		(*commands())[static_cast<size_t>(line)] = command;
	}
	m_model->commandsEdited();
	return std::min(line, lineCount());
}

QVariantMap CommandListEditor::conversion(int line) const
{
	if (!validLine(line)) {
		return {};
	}
	const int start = m_model->commandStart(line);
	const auto& command = (*commands())[static_cast<size_t>(start)];
	const auto code = static_cast<Cmd>(command.code);
	if (EventCommandDefaults::isStructural(code)) {
		return {};
	}
	// the names of a database window's copy and of the event's map, as the lines
	const auto names = m_model->nameScope();
	const bool call = code != Cmd::Maniac_CallCommand;
	QString name = CommandCatalog::commandName(Cmd::Maniac_CallCommand);
	if (!call) {
		// the command called, when its code is a constant
		const auto& parameters = command.parameters;
		const bool constant = parameters.size() > 1 && (parameters[0] & 15) == 0;
		name = constant && CallCommand::isCallable(parameters[1]) ? CommandCatalog::commandName(static_cast<Cmd>(parameters[1])) : QString();
	}
	return {{QStringLiteral("name"), name}, {QStringLiteral("call"), call},
		{QStringLiteral("reason"), call ? CallCommand::whyNotCall(*commands(), start) : CallCommand::whyNotCommand(command)}};
}

int CommandListEditor::convertCommand(int line)
{
	const QVariantMap wanted = conversion(line);
	if (wanted.isEmpty() || !wanted.value(QStringLiteral("reason")).toString().isEmpty()) {
		return -1;
	}
	const int start = m_model->commandStart(line);
	const lcf::rpg::EventCommand& command = (*commands())[static_cast<size_t>(start)];
	const auto converted = wanted.value(QStringLiteral("call")).toBool() ? CallCommand::toCall(command) : CallCommand::toCommand(command);
	if (!converted) {
		return -1;
	}
	// one change of the list: one step of undo
	m_model->replaceLines({start, start + 1}, {*converted});
	return start;
}

int CommandListEditor::removeLines(int first, int end)
{
	// a line of the structure of a block alone: nothing (its block goes with its command)
	if (!commands() || first >= end) {
		return -1;
	}
	// one change of the list: one step of undo
	m_model->removeLines({first, end});
	return std::min(first, lineCount());
}

int CommandListEditor::copyLines(int first, int end, bool cut)
{
	if (!commands() || first >= end) {
		return -1;
	}
	m_model->copyLines({first, end}, cut);
	return cut ? std::min(first, lineCount()) : -1;
}

int CommandListEditor::paste(int index)
{
	return m_model->paste(index);
}

bool CommandListEditor::canPaste()
{
	return EventCommandListModel::canPaste();
}

void CommandListEditor::undo()
{
	if (m_controller) {
		m_controller->undo();
	} else {
		m_model->undoStack()->undo();
	}
}

void CommandListEditor::redo()
{
	if (m_controller) {
		m_controller->redo();
	} else {
		m_model->undoStack()->redo();
	}
}

QString CommandListEditor::scriptUnavailableReason() const
{
	return ScriptLink::unavailableReason();
}

void CommandListEditor::openScript(int line, QQuickItem* from)
{
	if (m_scriptLocation.isEmpty()) {
		return;
	}
	QPointer<QWindow> over = Pickers::windowOf(from);
	// the line of the command (a message opens at its first line)
	ScriptLink::open(this, m_scriptLocation, validLine(line) ? m_model->commandStart(line) : -1,
		[over](const QString& error) {
			QmlDialogService(over).warning(ScriptLink::title(), error);
		});
}

QVariantList CommandListEditor::lineColors(const QColor& base, const QColor& text, const QColor& disabled, bool colored) const
{
	using CommandColors::Kind;
	QPalette palette;
	palette.setColor(QPalette::Base, base);
	palette.setColor(QPalette::Text, text);
	QVariantList colors;
	for (int i = 0; i < static_cast<int>(Kind::Count); ++i) {
		const auto kind = static_cast<Kind>(i);
		if (kind == Kind::End && !colored) {
			// the empty lines are dimmed when commands are not colored
			colors.append(disabled);
		} else if (colored && kind != Kind::Text && kind != Kind::End) {
			colors.append(CommandColors::color(kind, palette));
		} else {
			colors.append(text);
		}
	}
	return colors;
}

QColor CommandListEditor::stripeColor(const QColor& base) const
{
	QPalette palette;
	palette.setColor(QPalette::Base, base);
	return CommandColors::stripeColor(palette);
}

QString CommandListEditor::firstLineLabel(int code) const
{
	switch (static_cast<Cmd>(code)) {
		case Cmd::ShowMessage_2:
			return Stringizer::tr("Message");
		case Cmd::Comment_2:
			return Stringizer::tr("Comment");
		case Cmd::Maniac_Script_2:
			return Stringizer::tr("Script");
		default:
			return QString();
	}
}
