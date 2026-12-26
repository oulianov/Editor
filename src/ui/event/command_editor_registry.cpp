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

#include "command_editor_registry.h"
#include "command_editor_lines.h"
#include "model/command_access.h"
#include "model/command_schema.h"
#include "model/game_setup.h"
#include "qmlbinding/command_edit_session.h"
#include "qmlbinding/qml_host.h"
#include "qmlbinding/pickers.h"

#include <QCoreApplication>
#include <QQuickWindow>
#include <QScopeGuard>
#include <utility>

using CommandAccess::param;
using CommandAccess::setParam;

namespace {
using Code = lcf::rpg::EventCommand::Code;
using Command = lcf::rpg::EventCommand;

/** The hand-written editors (the QML files of src/ui/commands) */
const std::vector<std::pair<Code, const char*>>& editors() {
	static const std::vector<std::pair<Code, const char*>> list = {
		{Code::ShowMessage, "ShowMessageEditor"},
		{Code::Comment, "CommentEditor"},
		{Code::ShowChoice, "ShowChoiceEditor"},
		{Code::ConditionalBranch, "ConditionalBranchEditor"},
		{Code::ConditionalBranch_B, "ConditionalBranchEditor"},
		{Code::EnemyEncounter, "EnemyEncounterEditor"},
		{Code::OpenShop, "OpenShopEditor"},
		{Code::ShowPicture, "PictureEditor"},
		{Code::MovePicture, "PictureEditor"},
		{Code::ErasePicture, "ErasePictureEditor"},
		{Code::MoveEvent, "MoveEventEditor"},
		{Code::ControlVars, "VariableOperationsEditor"},
		{Code::ChangeFaceGraphic, "ChangeFaceGraphicEditor"},
		{Code::ChangeActorFace, "ChangeActorFaceEditor"},
		{Code::ChangeSpriteAssociation, "ChangeActorGraphicEditor"},
		{Code::ChangeVehicleGraphic, "ChangeVehicleGraphicEditor"},
		{Code::ShowBattleAnimation_B, "ShowBattleAnimationEditor"},
		{Code::KeyInputProc, "KeyInputProcEditor"},
		{Code::Maniac_ControlStrings, "ControlStringsEditor"},
		{Code::Maniac_ControlTextProcessing, "ControlTextProcessingEditor"},
		{Code::Maniac_ShowStringPicture, "ShowStringPictureEditor"},
		{Code::Maniac_Script, "ScriptEditor"},
		{Code::Maniac_Console, "ConsoleEditor"},
		{Code::Maniac_CallCommand, "CallCommandEditor"},
		{Code::EasyRpg_Pathfinder, "PathfinderEditor"},
		{Code::EasyRpg_SetInterpreterFlag, "SetInterpreterFlagEditor"},
		{Code::EasyRpg_ProcessJson, "ProcessJsonEditor"},
	};
	return list;
}

QVariantList eventsOf(const CommandEditorRegistry::Context& context) {
	QVariantList list;
	if (context.mapEvents) {
		for (const auto& event : *context.mapEvents) {
			list.append(CommandEditSession::eventChoice(event));
		}
	} else if (context.events) {
		for (auto it = context.events->cbegin(); it != context.events->cend(); ++it) {
			list.append(CommandEditSession::eventChoice(*it.value()));
		}
	}
	return list;
}

/**
 * Teleport: RPG Maker 2003's Select Teleport Location, the map location
 * picker itself (its editor has nothing else), with the Character Facing
 * when the game runs RPG Maker 2003's commands. OK writes the map, the cell
 * and the facing
 */
bool pickTeleport(QWindow* over, Command& command) {
	// Game_Interpreter_Map::CommandTeleport
	const bool facing = GameSetup::instance().commands2k3();
	Pickers::LocationRequest request;
	request.current = {param(command, 0), param(command, 1), param(command, 2), param(command, 3)};
	request.facing = facing;
	request.title = QCoreApplication::translate("LocationCommandWidget", "Select Teleport Location");
	const auto chosen = Pickers::pickLocation(over, request);
	if (!chosen) {
		return false;
	}
	setParam(command, 0, chosen->map);
	setParam(command, 1, chosen->x);
	setParam(command, 2, chosen->y);
	if (facing || command.parameters.size() > 3) {
		setParam(command, 3, chosen->direction);
	}
	return true;
}

/** The window of an editor on a session, until it is closed; whether by OK */
bool execEditor(QWindow* over, CommandEditSession* session, const QString& type) {
	return QmlHost::exec(QStringLiteral("CommandEditorWindow"), over, {
		{QStringLiteral("session"), QVariant::fromValue(session)},
		{QStringLiteral("editorType"), type},
	}) == QmlHost::Accepted;
}

bool run(QWindow* over, ProjectData& project, std::vector<Command>& commands, int index,
	const CommandEditorRegistry::Context& context, bool alone)
{
	const auto code = static_cast<Code>(commands[index].code);
	const QString type = CommandEditorRegistry::editorOf(code);
	if (type.isEmpty()) {
		// nothing to set
		return true;
	}
	if (code == Code::Teleport) {
		return pickTeleport(over, commands[index]);
	}
	std::vector<Command> result;
	// deleted after the window (the bindings of its editor read it until then)
	auto* session = makeSession(over, project, commands, index, context, alone, &result).release();
	const auto cleanup = qScopeGuard([session] { session->deleteLater(); });
	if (!execEditor(over, session, type)) {
		return false;
	}
	commands = std::move(result);
	return true;
}
}

QString CommandEditorRegistry::handWrittenEditorOf(Code code) {
	for (const auto& [one, type] : editors()) {
		if (one == code) {
			return QString::fromLatin1(type);
		}
	}
	return {};
}

QString CommandEditorRegistry::editorOf(Code code) {
	if (!CommandSchema::hasEditor(code)) {
		return {};
	}
	if (QString type = handWrittenEditorOf(code); !type.isEmpty()) {
		return type;
	}
	const CommandSchema::Schema* schema = CommandSchema::find(code);
	if (schema && !schema->custom) {
		return QStringLiteral("SchemaForm");
	}
	return QStringLiteral("RawCommandEditor");
}

std::unique_ptr<CommandEditSession> CommandEditorRegistry::makeSession(QWindow* over, ProjectData& project, const std::vector<Command>& commands,
	int index, const Context& context, bool alone, std::vector<Command>* result)
{
	const Command& command = commands[static_cast<size_t>(index)];
	auto session = std::make_unique<CommandEditSession>(command);
	session->setProject(&project);
	session->setContext(context.battle, context.isNew, context.mapId, eventsOf(context));
	if (context.troopMembers >= 0) {
		session->setExtra(QStringLiteral("troopMembers"), context.troopMembers);
	}
	CommandEditorLines::read(*session, commands, index, alone);
	if (result) {
		session->setAcceptor([over, &commands, index, alone, result](CommandEditSession& edited) {
			*result = commands;
			return CommandEditorLines::apply(over, *result, index, edited, alone);
		});
	}
	return session;
}

bool CommandEditorRegistry::edit(QWindow* over, ProjectData& project, std::vector<Command>& commands, int index,
	const Context& context)
{
	if (index < 0 || index >= static_cast<int>(commands.size())) {
		return false;
	}
	return run(over, project, commands, index, context, false);
}

bool CommandEditorRegistry::edit(QWindow* over, ProjectData& project, Command& command, const Context& context) {
	std::vector<Command> alone{command};
	if (!run(over, project, alone, 0, context, true)) {
		return false;
	}
	command = alone.front();
	return true;
}

bool CommandEditorRegistry::editRaw(QWindow* over, ProjectData& project, Command& command, bool warn) {
	auto* session = new CommandEditSession(command);
	const auto cleanup = qScopeGuard([session] { session->deleteLater(); });
	session->setProject(&project);
	session->setExtra(QStringLiteral("warn"), warn);
	if (!execEditor(over, session, QStringLiteral("RawCommandEditor"))) {
		return false;
	}
	command = session->command();
	return true;
}
