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

#include "stringizer.h"
#include "stringizer_p.h"
#include "model/event_command_defaults.h"
#include <vector>

using namespace StringizerParts;

namespace Stringizer
{
	QString stringize(const lcf::rpg::EventCommand& com)
	{
		using C = lcf::rpg::EventCommand::Code;
		// Commands can be shorter than usual (older editors, other tools):
		// the missing parameters read as 0, as in EasyRPG Player
		const size_t usual = EventCommandDefaults::parameters(static_cast<C>(com.code)).size();
		if (com.parameters.size() < usual) {
			lcf::rpg::EventCommand padded = com;
			std::vector<int32_t> parameters(com.parameters.begin(), com.parameters.end());
			parameters.resize(usual);
			padded.parameters = lcf::DBArray<int32_t>(parameters.begin(), parameters.end());
			return stringize(padded);
		}
		switch (static_cast<C>(com.code))
		{
		case C::END:					 return "";
		case C::CallCommonEvent:		 return stringizeCallCommonEvent(com);
		case C::ForceFlee:				 return stringizeForceFlee(com);
		case C::EnableCombo:			 return stringizeEnableCombo(com);
		case C::ChangeClass:			 return stringizeChangeClass(com);
		case C::ChangeBattleCommands:	 return stringizeChangeBattleCommands(com);
		case C::ShowMessage:			 return stringizeShowMessage(com);
		case C::MessageOptions:			 return stringizeMessageOptions(com);
		case C::ChangeFaceGraphic:		 return stringizeChangeFaceGraphic(com);
		case C::ShowChoice:				 return stringizeShowChoice(com);
		case C::InputNumber:			 return stringizeInputNumber(com);
		case C::ControlSwitches:		 return stringizeControlSwitches(com);
		case C::ControlVars:			 return stringizeControlVars(com);
		case C::TimerOperation:			 return stringizeTimerOperation(com);
		case C::ChangeGold:				 return stringizeChangeGold(com);
		case C::ChangeItems:		return stringizeChangeItems(com);
		case C::ChangePartyMembers:		 return stringizeChangePartyMembers(com);
		case C::ChangeExp:				 return stringizeChangeExp(com);
		case C::ChangeLevel:			 return stringizeChangeLevel(com);
		case C::ChangeParameters:		 return stringizeChangeParameters(com);
		case C::ChangeSkills:			 return stringizeChangeSkills(com);
		case C::ChangeEquipment:		 return stringizeChangeEquipment(com);
		case C::ChangeHP:				 return stringizeChangeHP(com);
		case C::ChangeSP:				 return stringizeChangeSP(com);
		case C::ChangeCondition:		 return stringizeChangeCondition(com);
		case C::FullHeal:				 return stringizeFullHeal(com);
		case C::SimulatedAttack:		 return stringizeSimulatedAttack(com);
		case C::ChangeHeroName:			 return stringizeChangeHeroName(com);
		case C::ChangeHeroTitle:		 return stringizeChangeHeroTitle(com);
		case C::ChangeSpriteAssociation: return stringizeChangeSpriteAssociation(com);
		case C::ChangeActorFace:		 return stringizeChangeActorFace(com);
		case C::ChangeVehicleGraphic:	 return stringizeChangeVehicleGraphic(com);
		case C::ChangeSystemBGM:		 return stringizeChangeSystemBGM(com);
		case C::ChangeSystemSFX:		 return stringizeChangeSystemSFX(com);
		case C::ChangeSystemGraphics:	 return stringizeChangeSystemGraphics(com);
		case C::ChangeScreenTransitions: return stringizeChangeScreenTransitions(com);
		case C::EnemyEncounter:			 return stringizeEnemyEncounter(com);
		case C::OpenShop:				 return stringizeOpenShop(com);
		case C::ShowInn:				 return stringizeShowInn(com);
		case C::EnterHeroName:			 return stringizeEnterHeroName(com);
		case C::Teleport:				 return stringizeTeleport(com);
		case C::MemorizeLocation:		 return stringizeMemorizeLocation(com);
		case C::RecallToLocation:		 return stringizeRecallToLocation(com);
		case C::EnterExitVehicle:		 return tr("Enter/Exit Vehicle");
		case C::SetVehicleLocation:		 return stringizeSetVehicleLocation(com);
		case C::ChangeEventLocation:	 return stringizeChangeEventLocation(com);
		case C::TradeEventLocations:	 return stringizeTradeEventLocations(com);
		case C::StoreTerrainID:			 return stringizeStoreTerrainID(com);
		case C::StoreEventID:			 return stringizeStoreEventID(com);
		case C::EraseScreen:			 return stringizeEraseScreen(com);
		case C::ShowScreen:				 return stringizeShowScreen(com);
		case C::TintScreen:				 return stringizeTintScreen(com);
		case C::FlashScreen:			 return stringizeFlashScreen(com);
		case C::ShakeScreen:			 return stringizeShakeScreen(com);
		case C::PanScreen:				 return stringizePanScreen(com);
		case C::WeatherEffects:			 return stringizeWeatherEffects(com);
		case C::ShowPicture:			 return stringizeShowPicture(com);
		case C::MovePicture:			 return stringizeMovePicture(com);
		case C::ErasePicture:			 return stringizeErasePicture(com);
		case C::ShowBattleAnimation:	 return stringizeShowBattleAnimation(com);
		case C::PlayerVisibility:		 return stringizePlayerVisibility(com);
		case C::FlashSprite:			 return stringizeFlashSprite(com);
		case C::MoveEvent:				 return stringizeMoveEvent(com);
		case C::ProceedWithMovement:	 return tr("Proceed With Movement");
		case C::HaltAllMovement:		 return tr("Halt All Movement");
		case C::Wait:					 return stringizeWait(com);
		case C::PlayBGM:				 return stringizePlayBGM(com);
		case C::FadeOutBGM:				 return stringizeFadeOutBGM(com);
		case C::MemorizeBGM:			 return tr("Memorize BGM");
		case C::PlayMemorizedBGM:		 return tr("Play Memorized BGM");
		case C::PlaySound:				 return stringizePlaySound(com);
		case C::PlayMovie:				 return stringizePlayMovie(com);
		case C::KeyInputProc:			 return stringizeKeyInputProc(com);
		case C::ChangeMapTileset:		 return stringizeChangeMapTileset(com);
		case C::ChangePBG:				 return stringizeChangePBG(com);
		case C::ChangeEncounterSteps:	 return stringizeChangeEncounterSteps(com);
		case C::TileSubstitution:		 return stringizeTileSubstitution(com);
		case C::TeleportTargets:		 return stringizeTeleportTargets(com);
		case C::ChangeTeleportAccess:	 return stringizeChangeTeleportAccess(com);
		case C::EscapeTarget:			 return stringizeEscapeTarget(com);
		case C::ChangeEscapeAccess:		 return stringizeChangeEscapeAccess(com);
		case C::OpenSaveMenu:			 return stringizeOpenSaveMenu(com);
		case C::ChangeSaveAccess:		 return stringizeChangeSaveAccess(com);
		case C::OpenMainMenu:			 return tr("Open Main Menu");
		case C::ChangeMainMenuAccess:	 return stringizeChangeMainMenuAccess(com);
		case C::ConditionalBranch:		 return stringizeConditionalBranch(com);
		case C::Label:					 return stringizeLabel(com);
		case C::JumpToLabel:			 return stringizeJumpToLabel(com);
		case C::Loop:					 return stringizeLoop(com);
		case C::BreakLoop:				 return stringizeBreakLoop(com);
		case C::EndEventProcessing:		 return stringizeEndEventProcessing(com);
		case C::EraseEvent:				 return stringizeEraseEvent(com);
		case C::CallEvent:				 return stringizeCallEvent(com);
		case C::Comment:				 return stringizeComment(com);
		case C::GameOver:				 return tr("Game Over");
		case C::ReturntoTitleScreen:	 return tr("Return to Title Screen");
		// RPG Maker 2003 v1.10 (official English release)
		case C::OpenLoadMenu:			 return tr("Call Load Menu");
		case C::ExitGame:				 return tr("Exit Game");
		case C::ToggleAtbMode:			 return tr("Toggle ATB Mode");
		case C::ToggleFullscreen:		 return tr("Toggle Fullscreen");
		case C::OpenVideoOptions:		 return tr("Open Video Options");
		case C::ChangeMonsterHP:		 return stringizeChangeMonsterHP(com);
		case C::ChangeMonsterMP:		 return stringizeChangeMonsterMP(com);
		case C::ChangeMonsterCondition:	 return stringizeChangeMonsterCondition(com);
		case C::ShowHiddenMonster:		 return stringizeShowHiddenMonster(com);
		case C::ChangeBattleBG:			 return stringizeChangeBattleBG(com);
		case C::ShowBattleAnimation_B:	 return stringizeShowBattleAnimation_B(com);
		case C::ConditionalBranch_B:	 return stringizeConditionalBranch_B(com);
		case C::TerminateBattle:		 return tr("Terminate Battle");
		case C::ShowMessage_2:			 return stringizeShowMessage_2(com);
		case C::ShowChoiceOption:		 return stringizeShowChoiceOption(com);
		case C::ShowChoiceEnd:			 return tr("End");
		case C::VictoryHandler:			 return tr("Victory");
		case C::EscapeHandler:			 return tr("Escape");
		case C::DefeatHandler:			 return tr("Defeat");
		case C::EndBattle:				 return tr("End");
		case C::Transaction:			 return tr("Transaction");
		case C::NoTransaction:			 return tr("No Transaction");
		case C::EndShop:				 return tr("End");
		case C::Stay:					 return tr("Stay");
		case C::NoStay:					 return tr("No Stay");
		case C::EndInn:					 return tr("End");
		case C::ElseBranch:				 return tr("Else");
		case C::EndBranch:				 return tr("End");
		case C::EndLoop:				 return tr("End Loop");
		case C::Comment_2:				 return stringizeComment_2(com);
		case C::ElseBranch_B:			 return tr("Else");
		case C::EndBranch_B:			 return tr("End");
		case C::Maniac_GetSaveInfo:
		case C::Maniac_Save:
		case C::Maniac_Load:
		case C::Maniac_EndLoadProcess:
		case C::Maniac_GetMousePosition:
		case C::Maniac_SetMousePosition:
		case C::Maniac_ShowStringPicture:
		case C::Maniac_GetPictureInfo:
		case C::Maniac_ControlBattle:
		case C::Maniac_ControlAtbGauge:
		case C::Maniac_ChangeBattleCommandEx:
		case C::Maniac_GetBattleInfo:
		case C::Maniac_ControlVarArray:
		case C::Maniac_KeyInputProcEx:
		case C::Maniac_RewriteMap:
		case C::Maniac_ControlGlobalSave:
		case C::Maniac_ChangePictureId:
		case C::Maniac_SetGameOption:
		case C::Maniac_CallCommand:
		case C::Maniac_ControlStrings:
		case C::Maniac_GetGameInfo:
		case C::Maniac_EditPicture:
		case C::Maniac_WritePicture:
		case C::Maniac_AddMoveRoute:
		case C::Maniac_EditTile:
		case C::Maniac_ControlTextProcessing:
		case C::Maniac_Script:
		case C::Maniac_Script_2:
		case C::Maniac_Zoom:
		case C::Maniac_Console:
		case C::Maniac_ControlSelfVariable:
		case C::Maniac_ControlMediaOption:	 return stringizeManiac(com);
		case C::EasyRpg_TriggerEventAt:
		case C::EasyRpg_Pathfinder:
		case C::EasyRpg_CallMovementAction:
		case C::EasyRpg_WaitForSingleMovement:
		case C::EasyRpg_AnimateVariable:
		case C::EasyRpg_SetInterpreterFlag:
		case C::EasyRpg_ProcessJson:
		case C::EasyRpg_CloneMapEvent:
		case C::EasyRpg_DestroyMapEvent:
		case C::EasyRpg_StringPictureMenu:	 return stringizeEasyRpg(com);
		default:						 return tr("Unknown Command %1").arg(com.code);
		}
	}
}
