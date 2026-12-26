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

#include "command_catalog.h"
#include "model/command_registry.h"
#include <QCoreApplication>
#include <algorithm>
#include <initializer_list>

namespace CommandCatalog {

namespace {

/** The gap between two groups of buttons */
constexpr Code gap = Code::END;

/** A button: the name and the origin are the command's (CommandRegistry) */
Entry entryOf(Code code)
{
	if (code == battleCommands) {
		return {code, QT_TRANSLATE_NOOP("EventCommandPalette", "Battle Event Commands"), false};
	}
	using CommandRegistry::Origin;
	const auto* row = CommandRegistry::find(code);
	if (!row) {
		return {code, nullptr, false};
	}
	return {code, row->name, row->origin == Origin::Rpg2003 || row->origin == Origin::Rpg2003E,
		row->origin == Origin::Maniac, row->origin == Origin::EasyRpg};
}

Page pageOf(const char* title, std::initializer_list<Code> codes)
{
	Page page{title, {}};
	for (Code code : codes) {
		page.entries.push_back(entryOf(code));
	}
	return page;
}

}

// The pages and order of RPG Maker 2003
const std::vector<Page>& mapPages()
{
	static const std::vector<Page> pages = {
		pageOf(QT_TRANSLATE_NOOP("EventCommandPalette", "Messages && Party"), {
			Code::ShowMessage, Code::MessageOptions, Code::ChangeFaceGraphic, Code::ShowChoice,
			Code::InputNumber,
			gap,
			Code::ControlSwitches, Code::ControlVars, Code::TimerOperation, Code::ChangeGold,
			Code::ChangeItems, Code::ChangePartyMembers,
			gap,
			Code::EnemyEncounter, Code::OpenShop, Code::ShowInn, Code::EnterHeroName,
			gap,
			Code::ChangeVehicleGraphic, Code::ChangeSystemBGM, Code::ChangeSystemSFX,
			Code::ChangeSystemGraphics, Code::ChangeScreenTransitions,
			gap,
			Code::ChangeExp, Code::ChangeLevel, Code::ChangeParameters, Code::ChangeSkills,
			Code::ChangeEquipment, Code::ChangeHP, Code::ChangeSP, Code::ChangeCondition,
			Code::FullHeal, Code::SimulatedAttack, Code::ChangeClass, Code::ChangeBattleCommands,
			gap,
			Code::ChangeHeroName, Code::ChangeHeroTitle, Code::ChangeSpriteAssociation,
			Code::ChangeActorFace,
		}),
		pageOf(QT_TRANSLATE_NOOP("EventCommandPalette", "Map && Screen"), {
			Code::Teleport, Code::MemorizeLocation, Code::RecallToLocation, Code::EnterExitVehicle,
			Code::SetVehicleLocation, Code::ChangeEventLocation, Code::TradeEventLocations,
			Code::StoreTerrainID, Code::StoreEventID,
			gap,
			Code::EraseScreen, Code::ShowScreen, Code::TintScreen, Code::FlashScreen,
			Code::ShakeScreen, Code::PanScreen, Code::WeatherEffects,
			gap,
			Code::ShowPicture, Code::MovePicture, Code::ErasePicture, Code::ShowBattleAnimation,
			Code::PlayerVisibility, Code::FlashSprite,
			gap,
			Code::MoveEvent, Code::ProceedWithMovement, Code::HaltAllMovement, Code::Wait,
			gap,
			Code::PlayBGM, Code::FadeOutBGM, Code::MemorizeBGM, Code::PlayMemorizedBGM,
			Code::PlaySound, Code::PlayMovie,
			gap,
			Code::KeyInputProc, Code::ChangeMapTileset, Code::ChangePBG, Code::ChangeEncounterSteps,
			Code::TileSubstitution,
			gap,
			Code::TeleportTargets, Code::ChangeTeleportAccess, Code::EscapeTarget,
			Code::ChangeEscapeAccess,
		}),
		pageOf(QT_TRANSLATE_NOOP("EventCommandPalette", "Flow && System"), {
			Code::OpenSaveMenu, Code::ChangeSaveAccess, Code::OpenMainMenu,
			Code::ChangeMainMenuAccess,
			gap,
			Code::ConditionalBranch, Code::Label, Code::JumpToLabel, Code::Loop, Code::BreakLoop,
			Code::EndEventProcessing, Code::EraseEvent, Code::CallEvent,
			gap,
			Code::Comment, Code::GameOver, Code::ReturntoTitleScreen,
			gap,
			Code::OpenLoadMenu, Code::ExitGame, Code::ToggleAtbMode, Code::ToggleFullscreen,
			Code::OpenVideoOptions,
			gap,
			// RPG Maker 2003 offers them in battle pages only: last, after its own additions
			battleCommands,
		}),
	};
	return pages;
}

// The commands of EasyRPG Player's extensions, by theme (EasyRPG Player's
// wiki: user:player:easyrpg-commands). The movement ones are of map events
// only; Clone and Destroy Map Event change the map: not in battles
const Page& easyRpgPage(bool battle)
{
	static const Page map = pageOf(QT_TRANSLATE_NOOP("EventCommandPalette", "EasyRPG Player"), {
		Code::EasyRpg_TriggerEventAt, Code::EasyRpg_CloneMapEvent, Code::EasyRpg_DestroyMapEvent,
		gap,
		Code::EasyRpg_Pathfinder, Code::EasyRpg_WaitForSingleMovement,
		gap,
		Code::EasyRpg_ProcessJson, Code::EasyRpg_SetInterpreterFlag,
	});
	static const Page fight = pageOf(map.title, {
		Code::EasyRpg_ProcessJson, Code::EasyRpg_SetInterpreterFlag,
	});
	return battle ? fight : map;
}

// The Maniac Patch commands, by theme
const Page& maniacPage()
{
	static const Page page = pageOf(QT_TRANSLATE_NOOP("EventCommandPalette", "Maniac Patch"), {
		Code::Maniac_GetSaveInfo, Code::Maniac_Save, Code::Maniac_Load, Code::Maniac_EndLoadProcess,
		Code::Maniac_ControlGlobalSave,
		gap,
		Code::Maniac_GetMousePosition, Code::Maniac_SetMousePosition, Code::Maniac_KeyInputProcEx,
		gap,
		Code::Maniac_ShowStringPicture, Code::Maniac_GetPictureInfo, Code::Maniac_ChangePictureId,
		Code::Maniac_EditPicture, Code::Maniac_WritePicture,
		gap,
		Code::Maniac_RewriteMap, Code::Maniac_EditTile, Code::Maniac_Zoom,
		Code::Maniac_AddMoveRoute,
		gap,
		Code::Maniac_ControlVarArray, Code::Maniac_ControlSelfVariable, Code::Maniac_ControlStrings,
		Code::Maniac_GetGameInfo, Code::Maniac_SetGameOption, Code::Maniac_ControlMediaOption,
		Code::Maniac_CallCommand, Code::Maniac_ControlTextProcessing, Code::Maniac_Script,
		Code::Maniac_Console,
		gap,
		Code::Maniac_ControlBattle, Code::Maniac_ControlAtbGauge,
		Code::Maniac_ChangeBattleCommandEx, Code::Maniac_GetBattleInfo,
	});
	return page;
}

// The battle event commands of RPG Maker 2003 (its 37 buttons, in its order)
const Page& battlePage()
{
	static const Page page = pageOf(QT_TRANSLATE_NOOP("EventCommandPalette", "Battle Event Commands"), {
		Code::ShowMessage, Code::ChangeFaceGraphic, Code::ShowChoice, Code::InputNumber,
		gap,
		Code::ControlSwitches, Code::ControlVars, Code::ChangeGold, Code::ChangeItems,
		Code::ChangePartyMembers,
		gap,
		Code::ChangeLevel, Code::ChangeSkills, Code::ChangeEquipment, Code::ChangeHP,
		Code::ChangeSP, Code::ChangeCondition, Code::FullHeal,
		gap,
		Code::ChangeMonsterHP, Code::ChangeMonsterMP, Code::ChangeMonsterCondition,
		Code::ShowHiddenMonster, Code::ChangeBattleBG,
		gap,
		Code::TintScreen, Code::FlashScreen, Code::ShakeScreen, Code::ShowBattleAnimation_B,
		gap,
		Code::EnableCombo, Code::ForceFlee,
		gap,
		Code::Wait, Code::PlayBGM, Code::FadeOutBGM, Code::PlaySound,
		gap,
		Code::ConditionalBranch_B, Code::EndEventProcessing, Code::CallCommonEvent, Code::Comment,
		Code::GameOver, Code::TerminateBattle,
	});
	return page;
}

// RPG Maker 2003's pages, its commands of switches, variables and the timer
// moved to Flow & System: the commands of the game's state with its
// conditions, where they are looked for (they are on Messages & Party in RPG
// Maker 2003)
const std::vector<Page>& mapPagesByTopic()
{
	static const std::vector<Page> pages = [] {
		const std::vector<Code> moved = {Code::ControlSwitches, Code::ControlVars, Code::TimerOperation};
		std::vector<Page> by_topic = mapPages();
		std::vector<Entry> state;
		auto& first = by_topic[0].entries;
		for (auto it = first.begin(); it != first.end();) {
			if (std::find(moved.begin(), moved.end(), it->code) != moved.end()) {
				state.push_back(*it);
				it = first.erase(it);
			} else {
				++it;
			}
		}
		state.push_back(entryOf(gap));
		auto& flow = by_topic[2].entries;
		flow.insert(flow.begin(), state.begin(), state.end());
		return by_topic;
	}();
	return pages;
}

std::vector<const Page*> pages(bool battle, bool maniac, bool easyrpg, bool byTopic)
{
	std::vector<const Page*> shown;
	if (battle) {
		shown.push_back(&battlePage());
		if (easyrpg) {
			shown.push_back(&easyRpgPage(true));
		}
		if (maniac) {
			shown.push_back(&maniacPage());
		}
		return shown;
	}
	for (const auto& page : byTopic ? mapPagesByTopic() : mapPages()) {
		shown.push_back(&page);
	}
	shown.push_back(&easyRpgPage());
	shown.push_back(&maniacPage());
	return shown;
}

QString translate(const char* text)
{
	return QCoreApplication::translate("EventCommandPalette", text);
}

QString commandName(Code code)
{
	const char* name = entryOf(code).name;
	return name ? translate(name) : QString();
}

}
