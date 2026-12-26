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

#include "command_registry.h"
#include <QtGlobal>
#include <unordered_map>

namespace CommandRegistry {

namespace {

using CommandColors::Kind;

/** A row, and what only some commands have: chained after command(), easyRpg() or maniac() */
struct Entry : Row {
	constexpr Entry from(Origin value) const { Entry e = *this; e.origin = value; return e; }
	constexpr Entry block(Shape value, Code end) const { Entry e = *this; e.shape = value; e.partner = end; return e; }
	constexpr Entry line(Shape value, Code of = Code::END) const { Entry e = *this; e.shape = value; e.partner = of; return e; }
	constexpr Entry withText(const char* value) const { Entry e = *this; e.text = value; return e; }
	constexpr Entry withoutSettings() const { Entry e = *this; e.settings = Settings::No; return e; }
	constexpr Entry maniacSettings() const { Entry e = *this; e.settings = Settings::Maniac; return e; }
	/** Never starts with the settings of the last one */
	constexpr Entry alwaysNew() const { Entry e = *this; e.remembered = false; return e; }
};

constexpr Entry command(Code code, const char* name, Parameters parameters, Kind color) {
	return {{code, name, parameters, color}};
}

constexpr Entry easyRpg(Code code, const char* name, Parameters parameters, Kind color = Kind::Extension) {
	return command(code, name, parameters, color).from(Origin::EasyRpg);
}

constexpr Entry maniac(Code code, const char* name, Parameters parameters, Kind color = Kind::Extension) {
	return command(code, name, parameters, color).from(Origin::Maniac);
}

// The parameters are the parameter count and most common values of each
// command in about 190 maps and databases of RPG Maker 2000/2003 games
// (EasyRPG test games, community games), with neutral values where the most
// common one is game specific.
constexpr Entry rows[] = {
	command(Code::END, nullptr, {}, Kind::End).line(Shape::EmptyLine).withoutSettings(),
	// RPG Maker 2003's battle commands: their parameters are not from the games looked at
	command(Code::CallCommonEvent, QT_TRANSLATE_NOOP("EventCommandPalette", "Call Common Event"), {1}, Kind::Flow).from(Origin::Rpg2003),
	command(Code::ForceFlee, QT_TRANSLATE_NOOP("EventCommandPalette", "Force Flee"), {0, 0, 0}, Kind::Scene).from(Origin::Rpg2003),
	command(Code::EnableCombo, QT_TRANSLATE_NOOP("EventCommandPalette", "Enable Combo"), {1, 1, 2}, Kind::Scene).from(Origin::Rpg2003),
	command(Code::ChangeClass, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Class"), {1, 1, 1, 0, 0, 0, 0}, Kind::Party).from(Origin::Rpg2003),
	command(Code::ChangeBattleCommands, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Battle Commands"), {1, 1, 2, 1}, Kind::Party).from(Origin::Rpg2003),
	// RPG Maker 2003 1.10 and later
	command(Code::OpenLoadMenu, QT_TRANSLATE_NOOP("EventCommandPalette", "Call Load Menu"), {}, Kind::Scene).from(Origin::Rpg2003E).withoutSettings(),
	command(Code::ExitGame, QT_TRANSLATE_NOOP("EventCommandPalette", "Exit Game"), {}, Kind::Scene).from(Origin::Rpg2003E).withoutSettings(),
	command(Code::ToggleAtbMode, QT_TRANSLATE_NOOP("EventCommandPalette", "Toggle ATB Mode"), {}, Kind::Scene).from(Origin::Rpg2003E).withoutSettings(),
	command(Code::ToggleFullscreen, QT_TRANSLATE_NOOP("EventCommandPalette", "Toggle Fullscreen"), {}, Kind::Scene).from(Origin::Rpg2003E).withoutSettings(),
	command(Code::OpenVideoOptions, QT_TRANSLATE_NOOP("EventCommandPalette", "Open Video Options"), {}, Kind::Scene).from(Origin::Rpg2003E).withoutSettings(),
	command(Code::ShowMessage, QT_TRANSLATE_NOOP("EventCommandPalette", "Show Message"), {}, Kind::Text).alwaysNew(),
	command(Code::MessageOptions, QT_TRANSLATE_NOOP("EventCommandPalette", "Message Options"), {0, 2, 1, 0}, Kind::Text),
	command(Code::ChangeFaceGraphic, QT_TRANSLATE_NOOP("EventCommandPalette", "Select Face Graphic"), {0, 0, 0}, Kind::Text),
	command(Code::ShowChoice, QT_TRANSLATE_NOOP("EventCommandPalette", "Show Choices"), {0}, Kind::Text).block(Shape::BranchBlock, Code::ShowChoiceEnd).alwaysNew(),
	command(Code::InputNumber, QT_TRANSLATE_NOOP("EventCommandPalette", "Input Number"), {9, 1}, Kind::Text),
	command(Code::ControlSwitches, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Switches"), {0, 10, 10, 0}, Kind::Progress),
	command(Code::ControlVars, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Variables"), {0, 1, 1, 0, 0, 1, 0}, Kind::Progress),
	command(Code::TimerOperation, QT_TRANSLATE_NOOP("EventCommandPalette", "Timer Operations"), {0, 0, 60, 1, 0, 0}, Kind::Progress),
	command(Code::ChangeGold, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Money"), {0, 0, 162}, Kind::Party),
	command(Code::ChangeItems, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Items"), {0, 0, 7, 0, 1}, Kind::Party),
	command(Code::ChangePartyMembers, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Party"), {0, 0, 4}, Kind::Party),
	command(Code::ChangeExp, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Experience"), {1, 0, 0, 0, 80, 1}, Kind::Party),
	command(Code::ChangeLevel, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Level"), {1, 1, 0, 0, 1, 1}, Kind::Party),
	command(Code::ChangeParameters, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Parameters"), {1, 1, 0, 0, 1, 1}, Kind::Party),
	command(Code::ChangeSkills, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Skills"), {1, 1, 0, 0, 2}, Kind::Party),
	command(Code::ChangeEquipment, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Equipment"), {1, 1, 0, 0, 1}, Kind::Party),
	command(Code::ChangeHP, QT_TRANSLATE_NOOP("EventCommandPalette", "Change HP"), {1, 1, 1, 0, 1, 1}, Kind::Party),
	command(Code::ChangeSP, QT_TRANSLATE_NOOP("EventCommandPalette", "Change MP"), {1, 1, 1, 0, 90}, Kind::Party),
	command(Code::ChangeCondition, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Condition"), {1, 1, 0, 2}, Kind::Party),
	command(Code::FullHeal, QT_TRANSLATE_NOOP("EventCommandPalette", "Full Recovery"), {0, 0}, Kind::Party),
	command(Code::SimulatedAttack, QT_TRANSLATE_NOOP("EventCommandPalette", "Damage Hero"), {1, 1, 100, 0, 0, 0, 1, 1}, Kind::Party),
	command(Code::ChangeHeroName, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Hero Name"), {13}, Kind::Party),
	command(Code::ChangeHeroTitle, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Hero Title"), {1}, Kind::Party),
	command(Code::ChangeSpriteAssociation, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Hero Graphic"), {1, 0, 1}, Kind::Party),
	command(Code::ChangeActorFace, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Hero Face"), {1, 15}, Kind::Party),
	command(Code::ChangeVehicleGraphic, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Vehicle Graphic"), {0, 0}, Kind::Party),
	command(Code::ChangeSystemBGM, QT_TRANSLATE_NOOP("EventCommandPalette", "Change System BGM"), {0, 0, 100, 100, 50}, Kind::Scene),
	command(Code::ChangeSystemSFX, QT_TRANSLATE_NOOP("EventCommandPalette", "Change System SE"), {0, 100, 100, 50}, Kind::Scene),
	command(Code::ChangeSystemGraphics, QT_TRANSLATE_NOOP("EventCommandPalette", "Change System Graphics"), {0, 0}, Kind::Scene),
	command(Code::ChangeScreenTransitions, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Screen Transitions"), {0, 0}, Kind::Scene),
	command(Code::EnemyEncounter, QT_TRANSLATE_NOOP("EventCommandPalette", "Start Combat"), {0, 1, 0, 0, 0, 0, 0, 1, 0}, Kind::Scene).block(Shape::HandlerBlock, Code::EndBattle),
	command(Code::OpenShop, QT_TRANSLATE_NOOP("EventCommandPalette", "Call Shop"), {0, 0, 0, 0}, Kind::Scene).block(Shape::HandlerBlock, Code::EndShop),
	command(Code::ShowInn, QT_TRANSLATE_NOOP("EventCommandPalette", "Call Inn"), {0, 100, 0}, Kind::Scene).block(Shape::HandlerBlock, Code::EndInn),
	command(Code::EnterHeroName, QT_TRANSLATE_NOOP("EventCommandPalette", "Enter Hero Name"), {1, 0, 0}, Kind::Scene),
	command(Code::Teleport, QT_TRANSLATE_NOOP("EventCommandPalette", "Teleport"), {1, 0, 0, 0}, Kind::Movement),
	command(Code::MemorizeLocation, QT_TRANSLATE_NOOP("EventCommandPalette", "Memorize Location"), {1, 2, 3}, Kind::Movement),
	command(Code::RecallToLocation, QT_TRANSLATE_NOOP("EventCommandPalette", "Recall to Location"), {1, 2, 3}, Kind::Movement),
	command(Code::EnterExitVehicle, QT_TRANSLATE_NOOP("EventCommandPalette", "Enter/Exit Vehicle"), {}, Kind::Movement).withoutSettings(),
	command(Code::SetVehicleLocation, QT_TRANSLATE_NOOP("EventCommandPalette", "Set Vehicle Location"), {0, 0, 1, 0, 0, 0}, Kind::Movement),
	command(Code::ChangeEventLocation, QT_TRANSLATE_NOOP("EventCommandPalette", "Set Event Location"), {10005, 0, 1, 0, 0, 0}, Kind::Movement),
	command(Code::TradeEventLocations, QT_TRANSLATE_NOOP("EventCommandPalette", "Swap Event Locations"), {1, 10001, 0, 0, 0}, Kind::Movement),
	command(Code::StoreTerrainID, QT_TRANSLATE_NOOP("EventCommandPalette", "Get Terrain ID"), {1, 3, 4, 1}, Kind::Progress),
	command(Code::StoreEventID, QT_TRANSLATE_NOOP("EventCommandPalette", "Get Event ID"), {1, 3, 4, 2}, Kind::Progress),
	command(Code::EraseScreen, QT_TRANSLATE_NOOP("EventCommandPalette", "Erase Screen"), {-1}, Kind::Screen),
	command(Code::ShowScreen, QT_TRANSLATE_NOOP("EventCommandPalette", "Show Screen"), {-1}, Kind::Screen),
	command(Code::TintScreen, QT_TRANSLATE_NOOP("EventCommandPalette", "Tint Screen"), {100, 100, 100, 100, 5, 0}, Kind::Screen),
	command(Code::FlashScreen, QT_TRANSLATE_NOOP("EventCommandPalette", "Flash Screen"), {26, 31, 20, 18, 5, 0, 0}, Kind::Screen),
	command(Code::ShakeScreen, QT_TRANSLATE_NOOP("EventCommandPalette", "Shake Screen"), {5, 5, 5, 1}, Kind::Screen),
	command(Code::PanScreen, QT_TRANSLATE_NOOP("EventCommandPalette", "Pan Screen"), {2, 0, 1, 4, 1}, Kind::Screen),
	command(Code::WeatherEffects, QT_TRANSLATE_NOOP("EventCommandPalette", "Weather Effects"), {0, 1}, Kind::Screen),
	command(Code::ShowPicture, QT_TRANSLATE_NOOP("EventCommandPalette", "Show Picture"), {1, 0, 160, 120, 0, 100, 0, 1, 100, 100, 100, 100, 0, 60}, Kind::Screen).alwaysNew(),
	command(Code::MovePicture, QT_TRANSLATE_NOOP("EventCommandPalette", "Move Picture"), {1, 0, 160, 120, 0, 100, 0, 0, 100, 100, 100, 100, 0, 60, 10, 1}, Kind::Screen).alwaysNew(),
	command(Code::ErasePicture, QT_TRANSLATE_NOOP("EventCommandPalette", "Erase Picture"), {1}, Kind::Screen),
	command(Code::ShowBattleAnimation, QT_TRANSLATE_NOOP("EventCommandPalette", "Show Battle Animation"), {1, 10001, 1, 0}, Kind::Movement),
	command(Code::PlayerVisibility, QT_TRANSLATE_NOOP("EventCommandPalette", "Hero Transparency"), {1}, Kind::Movement),
	command(Code::FlashSprite, QT_TRANSLATE_NOOP("EventCommandPalette", "Flash Event"), {10001, 31, 31, 31, 31, 30, 0}, Kind::Movement),
	command(Code::MoveEvent, QT_TRANSLATE_NOOP("EventCommandPalette", "Move Event"), {10001, 8, 0, 0}, Kind::Movement),
	command(Code::ProceedWithMovement, QT_TRANSLATE_NOOP("EventCommandPalette", "Wait Until Moved"), {}, Kind::Movement).withoutSettings(),
	command(Code::HaltAllMovement, QT_TRANSLATE_NOOP("EventCommandPalette", "Stop All Movement"), {}, Kind::Movement).withoutSettings(),
	command(Code::Wait, QT_TRANSLATE_NOOP("EventCommandPalette", "Wait"), {0, 0}, Kind::Screen),
	command(Code::PlayBGM, QT_TRANSLATE_NOOP("EventCommandPalette", "Play BGM"), {0, 100, 100, 50}, Kind::Audio),
	command(Code::FadeOutBGM, QT_TRANSLATE_NOOP("EventCommandPalette", "Fade Out BGM"), {1000}, Kind::Audio),
	command(Code::MemorizeBGM, QT_TRANSLATE_NOOP("EventCommandPalette", "Memorize BGM"), {}, Kind::Audio).withoutSettings(),
	command(Code::PlayMemorizedBGM, QT_TRANSLATE_NOOP("EventCommandPalette", "Play Memorized BGM"), {}, Kind::Audio).withoutSettings(),
	command(Code::PlaySound, QT_TRANSLATE_NOOP("EventCommandPalette", "Play Sound Effect"), {100, 100, 50}, Kind::Audio),
	command(Code::PlayMovie, QT_TRANSLATE_NOOP("EventCommandPalette", "Play Movie"), {0, 0, 0, 320, 240}, Kind::Audio),
	// The ten-parameter layout is supported by both engines
	command(Code::KeyInputProc, QT_TRANSLATE_NOOP("EventCommandPalette", "Key Input Processing"), {1, 0, 0, 1, 1, 0, 1, 1, 1, 1}, Kind::Progress),
	command(Code::ChangeMapTileset, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Chipset"), {1}, Kind::Scene),
	command(Code::ChangePBG, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Panorama"), {1, 1, 0, 5, 0, 0}, Kind::Scene),
	command(Code::ChangeEncounterSteps, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Encounter Rate"), {1}, Kind::Scene),
	command(Code::TileSubstitution, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Single Tile"), {0, 115, 1}, Kind::Scene),
	command(Code::TeleportTargets, QT_TRANSLATE_NOOP("EventCommandPalette", "Set Teleport Location"), {0, 1, 0, 0, 0, 1}, Kind::Scene),
	command(Code::ChangeTeleportAccess, QT_TRANSLATE_NOOP("EventCommandPalette", "Enable Teleport"), {1}, Kind::Scene),
	command(Code::EscapeTarget, QT_TRANSLATE_NOOP("EventCommandPalette", "Set Escape Location"), {1, 0, 0, 0, 1}, Kind::Scene),
	command(Code::ChangeEscapeAccess, QT_TRANSLATE_NOOP("EventCommandPalette", "Enable Escape"), {1}, Kind::Scene),
	command(Code::OpenSaveMenu, QT_TRANSLATE_NOOP("EventCommandPalette", "Call Save Menu"), {5, 0}, Kind::Scene).maniacSettings(),
	command(Code::ChangeSaveAccess, QT_TRANSLATE_NOOP("EventCommandPalette", "Enable Saving"), {1}, Kind::Scene),
	command(Code::OpenMainMenu, QT_TRANSLATE_NOOP("EventCommandPalette", "Call System Menu"), {}, Kind::Scene).withoutSettings(),
	command(Code::ChangeMainMenuAccess, QT_TRANSLATE_NOOP("EventCommandPalette", "Enable System Menu"), {1}, Kind::Scene),
	command(Code::ConditionalBranch, QT_TRANSLATE_NOOP("EventCommandPalette", "Conditional Branch"), {0, 1, 0, 0, 0, 1}, Kind::Flow).block(Shape::Block, Code::EndBranch),
	command(Code::Label, QT_TRANSLATE_NOOP("EventCommandPalette", "Label"), {1}, Kind::Flow),
	command(Code::JumpToLabel, QT_TRANSLATE_NOOP("EventCommandPalette", "Go to Label"), {1}, Kind::Flow),
	command(Code::Loop, QT_TRANSLATE_NOOP("EventCommandPalette", "Loop"), {}, Kind::Flow).block(Shape::Block, Code::EndLoop).maniacSettings(),
	command(Code::BreakLoop, QT_TRANSLATE_NOOP("EventCommandPalette", "Break Loop"), {}, Kind::Flow).maniacSettings(),
	command(Code::EndEventProcessing, QT_TRANSLATE_NOOP("EventCommandPalette", "End Event Processing"), {}, Kind::Flow).maniacSettings(),
	command(Code::EraseEvent, QT_TRANSLATE_NOOP("EventCommandPalette", "Erase Event"), {0, 0, 0}, Kind::Flow).maniacSettings(),
	command(Code::CallEvent, QT_TRANSLATE_NOOP("EventCommandPalette", "Call Event"), {0, 1, 0}, Kind::Flow),
	command(Code::Comment, QT_TRANSLATE_NOOP("EventCommandPalette", "Comment"), {}, Kind::Comment).alwaysNew(),
	command(Code::GameOver, QT_TRANSLATE_NOOP("EventCommandPalette", "Game Over"), {}, Kind::Scene).withoutSettings(),
	command(Code::ReturntoTitleScreen, QT_TRANSLATE_NOOP("EventCommandPalette", "Return to Title Screen"), {}, Kind::Scene).withoutSettings(),
	command(Code::ChangeMonsterHP, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Enemy HP"), {0, 1, 0, 1, 0}, Kind::Party),
	command(Code::ChangeMonsterMP, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Enemy MP"), {0, 0, 0, 1}, Kind::Party),
	command(Code::ChangeMonsterCondition, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Enemy Condition"), {0, 0, 1}, Kind::Party),
	command(Code::ShowHiddenMonster, QT_TRANSLATE_NOOP("EventCommandPalette", "Show Hidden Enemy"), {0}, Kind::Party),
	command(Code::ChangeBattleBG, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Battle Background"), {}, Kind::Screen),
	command(Code::ShowBattleAnimation_B, QT_TRANSLATE_NOOP("EventCommandPalette", "Show Battle Animation"), {1, -1, 1}, Kind::Movement),
	command(Code::ConditionalBranch_B, QT_TRANSLATE_NOOP("EventCommandPalette", "Conditional Branch"), {1, 1, 0, 0, 0, 1}, Kind::Flow).block(Shape::Block, Code::EndBranch_B),
	command(Code::TerminateBattle, QT_TRANSLATE_NOOP("EventCommandPalette", "End Battle"), {}, Kind::Scene).withoutSettings(),
	// The lines of the structure of a block, and the next lines of a text
	command(Code::ShowMessage_2, nullptr, {}, Kind::Text).line(Shape::NextLine, Code::ShowMessage),
	command(Code::ShowChoiceOption, nullptr, {0}, Kind::Block).line(Shape::Branch, Code::ShowChoice).withoutSettings(),
	command(Code::ShowChoiceEnd, nullptr, {}, Kind::Block).line(Shape::BlockEnd, Code::ShowChoice).withoutSettings(),
	command(Code::VictoryHandler, nullptr, {}, Kind::Block).line(Shape::Branch, Code::EnemyEncounter).withoutSettings(),
	command(Code::EscapeHandler, nullptr, {}, Kind::Block).line(Shape::Branch, Code::EnemyEncounter).withoutSettings(),
	command(Code::DefeatHandler, nullptr, {}, Kind::Block).line(Shape::Branch, Code::EnemyEncounter).withoutSettings(),
	command(Code::EndBattle, nullptr, {}, Kind::Block).line(Shape::BlockEnd, Code::EnemyEncounter).withoutSettings(),
	command(Code::Transaction, nullptr, {}, Kind::Block).line(Shape::Branch, Code::OpenShop).withoutSettings(),
	command(Code::NoTransaction, nullptr, {}, Kind::Block).line(Shape::Branch, Code::OpenShop).withoutSettings(),
	command(Code::EndShop, nullptr, {}, Kind::Block).line(Shape::BlockEnd, Code::OpenShop).withoutSettings(),
	command(Code::Stay, nullptr, {}, Kind::Block).line(Shape::Branch, Code::ShowInn).withoutSettings(),
	command(Code::NoStay, nullptr, {}, Kind::Block).line(Shape::Branch, Code::ShowInn).withoutSettings(),
	command(Code::EndInn, nullptr, {}, Kind::Block).line(Shape::BlockEnd, Code::ShowInn).withoutSettings(),
	command(Code::ElseBranch, nullptr, {}, Kind::Block).line(Shape::Branch, Code::ConditionalBranch).withoutSettings(),
	command(Code::EndBranch, nullptr, {}, Kind::Block).line(Shape::BlockEnd, Code::ConditionalBranch).withoutSettings(),
	command(Code::EndLoop, nullptr, {}, Kind::Block).line(Shape::BlockEnd, Code::Loop).withoutSettings(),
	command(Code::Comment_2, nullptr, {}, Kind::Comment).line(Shape::NextLine, Code::Comment),
	command(Code::ElseBranch_B, nullptr, {}, Kind::Block).line(Shape::Branch, Code::ConditionalBranch_B).withoutSettings(),
	command(Code::EndBranch_B, nullptr, {}, Kind::Block).line(Shape::BlockEnd, Code::ConditionalBranch_B).withoutSettings(),
	// EasyRPG Player's commands, as its test game writes them: each value after
	// its mode (0: a constant). Trigger Event At: the cell 0,0, the event
	// turning to the hero
	easyRpg(Code::EasyRpg_TriggerEventAt, QT_TRANSLATE_NOOP("EventCommandPalette", "Trigger Event At"), {0, 0, 0, 0, 1}),
	// This Event to 0,0: 500 tries, no step limit, no flag, no event ignored,
	// the move frequency 3 (the Player's default)
	easyRpg(Code::EasyRpg_Pathfinder, QT_TRANSLATE_NOOP("EventCommandPalette", "Pathfinder"), {0, 10005, 0, 0, 0, 0, 0, 500, 0, -1, 0, 0, 0, 0, 3}),
	// Known by EasyRPG Player, not offered by the palette
	easyRpg(Code::EasyRpg_CallMovementAction, nullptr, {}),
	// This Event, waiting until its route ends, no result
	easyRpg(Code::EasyRpg_WaitForSingleMovement, QT_TRANSLATE_NOOP("EventCommandPalette", "Wait for Single Movement"), {0, 10005, 0, 0, 0, 0}),
	// Not offered by the palette
	easyRpg(Code::EasyRpg_AnimateVariable, nullptr, {}),
	// On; the text is the name of the patch
	easyRpg(Code::EasyRpg_SetInterpreterFlag, QT_TRANSLATE_NOOP("EventCommandPalette", "Set Interpreter Flag"), {0, 1}).withText("maniac"),
	// Get Value: the JSON in T[1], its root (the text "/", parameter 9: its
	// length) into V[1]
	easyRpg(Code::EasyRpg_ProcessJson, QT_TRANSLATE_NOOP("EventCommandPalette", "Process JSON"), {0, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0}).withText("/"),
	// Event 1 of the current map to 0,0, the next free ID, its own name
	easyRpg(Code::EasyRpg_CloneMapEvent, QT_TRANSLATE_NOOP("EventCommandPalette", "Clone Map Event"), {0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}),
	// This Event
	easyRpg(Code::EasyRpg_DestroyMapEvent, QT_TRANSLATE_NOOP("EventCommandPalette", "Destroy Map Event"), {0, 10005}),
	// Not offered by the palette
	easyRpg(Code::EasyRpg_StringPictureMenu, nullptr, {}),
	// The Maniac Patch: the parameters EasyRPG Player reads, modes 0 (constants)
	maniac(Code::Maniac_GetSaveInfo, QT_TRANSLATE_NOOP("EventCommandPalette", "Get Save Info"), {0, 1, 1, 2, 3, 4, 1, 0, 0, 0, 0, 0}),
	maniac(Code::Maniac_Save, QT_TRANSLATE_NOOP("EventCommandPalette", "Save Game"), {0, 1, 0, 1}),
	maniac(Code::Maniac_Load, QT_TRANSLATE_NOOP("EventCommandPalette", "Load Game"), {0, 1, 0, 0}),
	maniac(Code::Maniac_EndLoadProcess, QT_TRANSLATE_NOOP("EventCommandPalette", "End Load Process"), {}).withoutSettings(),
	maniac(Code::Maniac_GetMousePosition, QT_TRANSLATE_NOOP("EventCommandPalette", "Get Mouse Position"), {1, 2, 0, 0}),
	maniac(Code::Maniac_SetMousePosition, QT_TRANSLATE_NOOP("EventCommandPalette", "Set Mouse Position"), {0, 160, 120, 0}),
	// The text: the string, the system graphic and the font, each after its mode + 1
	maniac(Code::Maniac_ShowStringPicture, QT_TRANSLATE_NOOP("EventCommandPalette", "Show String Picture"), {0, 1, 160, 120, 100, 0, 100, 100, 100, 100, 0, 0, 0, 256, 0, 7, 7, 0, 0, 0, 12, 0, 0, 100}).withText("\x01\x01\x01"),
	maniac(Code::Maniac_GetPictureInfo, QT_TRANSLATE_NOOP("EventCommandPalette", "Get Picture Info"), {0, 0, 0, 1, 1, 2, 3, 4, 1}),
	maniac(Code::Maniac_ControlBattle, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Battle"), {0, 0, 1, 1}),
	maniac(Code::Maniac_ControlAtbGauge, QT_TRANSLATE_NOOP("EventCommandPalette", "Control ATB Gauge"), {0, 0, 1, 0, 0, 0, 0}),
	maniac(Code::Maniac_ChangeBattleCommandEx, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Battle Commands Ex"), {0, 0}),
	maniac(Code::Maniac_GetBattleInfo, QT_TRANSLATE_NOOP("EventCommandPalette", "Get Battle Info"), {0, 0, 0, 1, 1}),
	maniac(Code::Maniac_ControlVarArray, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Variable Array"), {0, 0, 1, 1, 1}, Kind::Progress),
	maniac(Code::Maniac_KeyInputProcEx, QT_TRANSLATE_NOOP("EventCommandPalette", "Key Input Processing Ex"), {0, 1, 0, 0}),
	maniac(Code::Maniac_RewriteMap, QT_TRANSLATE_NOOP("EventCommandPalette", "Rewrite Map"), {0, 0, 0, 0, 0, 0, 1, 1, 0}),
	maniac(Code::Maniac_ControlGlobalSave, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Global Save"), {0, 0, 0, 1, 1, 1}),
	maniac(Code::Maniac_ChangePictureId, QT_TRANSLATE_NOOP("EventCommandPalette", "Change Picture ID"), {0, 0, 1, 1, 1, 0}),
	maniac(Code::Maniac_SetGameOption, QT_TRANSLATE_NOOP("EventCommandPalette", "Set Game Option"), {0, 0, 0, 0}),
	maniac(Code::Maniac_CallCommand, QT_TRANSLATE_NOOP("EventCommandPalette", "Call Command"), {0, 0, 1, 0, 0}),
	maniac(Code::Maniac_ControlStrings, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Strings"), {0, 1, 0, 0, 0, 0, 0, 0}, Kind::Progress),
	maniac(Code::Maniac_GetGameInfo, QT_TRANSLATE_NOOP("EventCommandPalette", "Get Game Info"), {0, 0, 1, 0, 0, 0, 0, 1}),
	maniac(Code::Maniac_EditPicture, QT_TRANSLATE_NOOP("EventCommandPalette", "Edit Picture"), {0, 1, 0, 0, 0, 0, 1, 0}),
	maniac(Code::Maniac_WritePicture, QT_TRANSLATE_NOOP("EventCommandPalette", "Write Picture"), {0, 0, 1, 0, 0}),
	// Move up, one step
	maniac(Code::Maniac_AddMoveRoute, QT_TRANSLATE_NOOP("EventCommandPalette", "Add Move Route"), {0, 0, 0, 1}),
	// The chipset of the map, its current animation frame
	maniac(Code::Maniac_EditTile, QT_TRANSLATE_NOOP("EventCommandPalette", "Edit Tile"), {0, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, -1}),
	maniac(Code::Maniac_ControlTextProcessing, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Text Processing"), {0, 0, 0, 0, 0, 0, 0}),
	// The code in the string and its next lines, no value returned
	maniac(Code::Maniac_Script, QT_TRANSLATE_NOOP("EventCommandPalette", "Script"), {0, 0, 0, 0, 0}).alwaysNew(),
	maniac(Code::Maniac_Script_2, nullptr, {}).line(Shape::NextLine, Code::Maniac_Script),
	maniac(Code::Maniac_Zoom, QT_TRANSLATE_NOOP("EventCommandPalette", "Zoom"), {0, 160, 120, 100, 0, 0, 0}),
	// Open
	maniac(Code::Maniac_Console, QT_TRANSLATE_NOOP("EventCommandPalette", "Console"), {0, 0, 0, 0, 0}),
	// Set the switch 1 of the current event ON (the first one a number:
	// mode 1; the Maniac Patch writes 15 in the modes unused, 0 here so
	// that another owner shows its event as a constant)
	maniac(Code::Maniac_ControlSelfVariable, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Self Variable"), {0x00001003, 1, 1, 1, 1, 1, 1, 32, 1}),
	// Get the screen mode in V[1]
	maniac(Code::Maniac_ControlMediaOption, QT_TRANSLATE_NOOP("EventCommandPalette", "Control Media Option"), {0, 0, 0, 1}),
};

constexpr const Entry* rowOf(int code) {
	for (const Entry& row : rows) {
		if (static_cast<int>(row.code) == code) {
			return &row;
		}
	}
	return nullptr;
}

constexpr bool everyCommandHasOneRow() {
	for (const auto& tag : lcf::rpg::EventCommand::kCodeTags) {
		if (!rowOf(tag.value)) {
			return false;
		}
	}
	for (const Entry& row : rows) {
		if (rowOf(static_cast<int>(row.code)) != &row) {
			return false;
		}
	}
	return true;
}

constexpr bool blocksAreClosed() {
	for (const Entry& row : rows) {
		const Entry* partner = rowOf(static_cast<int>(row.partner));
		switch (row.shape) {
			case Shape::Block:
			case Shape::BranchBlock:
			case Shape::HandlerBlock:
				if (partner->shape != Shape::BlockEnd || partner->partner != row.code) {
					return false;
				}
				break;
			case Shape::BlockEnd:
				if (partner->partner != row.code) {
					return false;
				}
				break;
			case Shape::Branch:
				if (partner->shape != Shape::Block && partner->shape != Shape::BranchBlock && partner->shape != Shape::HandlerBlock) {
					return false;
				}
				break;
			case Shape::NextLine:
				if (partner->shape != Shape::Plain) {
					return false;
				}
				break;
			case Shape::Plain:
			case Shape::EmptyLine:
				break;
		}
	}
	return true;
}

static_assert(everyCommandHasOneRow(), "a command of liblcf (EventCommand::Code) has no row, or two");
static_assert(blocksAreClosed(), "a block and its lines do not name each other");

}

const Row* find(int code) {
	static const std::unordered_map<int, const Row*> by_code = [] {
		std::unordered_map<int, const Row*> map;
		for (const Entry& row : rows) {
			map.emplace(static_cast<int>(row.code), &row);
		}
		return map;
	}();
	const auto it = by_code.find(code);
	return it == by_code.end() ? nullptr : it->second;
}

Shape shapeOf(int code) {
	const Row* row = find(code);
	return row ? row->shape : Shape::Plain;
}

bool isStructural(int code) {
	switch (shapeOf(code)) {
		case Shape::Branch:
		case Shape::BlockEnd:
		case Shape::NextLine:
		case Shape::EmptyLine:
			return true;
		default:
			return false;
	}
}

bool opensList(int code) {
	const Shape shape = shapeOf(code);
	return shape == Shape::Block || shape == Shape::Branch;
}

bool isPartOf(int code, Shape shape, Code partner) {
	const Row* row = find(code);
	return row && row->shape == shape && row->partner == partner;
}

}
