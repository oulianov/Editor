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

#include "stringizer.h"
#include <lcf/rpg/eventcommand.h>
#include <QString>
#include <QStringList>
#include <cstddef>

/*
 * What the files of the Stringizer share, for them only: the others include
 * stringizer.h.
 *
 * The texts are translated by Stringizer::tr, written in full: lupdate only
 * finds their context this way.
 */

namespace StringizerParts
{
	/** The database the names are read from (Stringizer::Scope) */
	const lcf::rpg::Database& database();

	/** A parameter of the command, fallback when it has less */
	inline int parameter(const lcf::rpg::EventCommand& com, size_t index, int fallback = 0)
	{
		return index < com.parameters.size() ? com.parameters[index] : fallback;
	}

	/** The parameters of a command, read as parameter() reads them: p(3), p(5, 100) */
	struct Parameters
	{
		const lcf::rpg::EventCommand& com;

		int operator()(size_t index, int fallback = 0) const
		{
			return parameter(com, index, fallback);
		}
	};

	/** Maniac Patch: the mode of a value in the 4 bits of slot of a parameter */
	inline int modeOf(int modes, int slot)
	{
		return (modes >> (slot * 4)) & 15;
	}

	/** V[0012], or with its name V[0012:Name] */
	QString variable(int id, bool show_name = false);
	/** A string variable: T[0012:Name] */
	QString stringVariable(int id);
	QString valueOrVariable(bool is_variable, int value);
	/** A value given by a mode: 0 constant, 1 V[x], 2 V[V[x]], 3 S[x], 4 S[V[x]]
	 *  (ValueOrVariable of EasyRPG Player) */
	QString modeValue(int mode, int value);
	/** A value of RPG Maker, or with the Maniac Patch the one in a variable
	 *  or a variable pointer (mode 0: the value itself, shown by given) */
	QString valueOr(int mode, int value, const QString& given);
	/** A text of the command, or with the Maniac Patch a string variable:
	 *  T[x] (mode 1) or T[V[x]] (mode 2) */
	QString textOr(int mode, int id, const QString& text);
	/** A string given by a mode: 0 the first line of the text, quoted, 1 T[x], 2 T[V[x]] */
	QString maniacString(int mode, int value, const QString& text);
	/** A map: its id and its name */
	QString map(int id);
	/** The hero, a vehicle, this event or an event of the map */
	QString characterName(int id);
	QString formatTime(int seconds);
	/** A Maniac Patch expression: count words of bytecode from first */
	QString expression(const lcf::rpg::EventCommand& com, size_t first, size_t count);
	/** ==, >=, <=, >, <, != */
	QString comparison(int op);
	/** The name of value (from 0), "Unknown" out of the list */
	QString choiceName(const QStringList& names, int value);

	// stringizer_rpgmaker.cpp
	QString stringizeChangeClass(const lcf::rpg::EventCommand& com);
	QString stringizeChangeBattleCommands(const lcf::rpg::EventCommand& com);
	QString stringizeShowMessage(const lcf::rpg::EventCommand& com);
	QString stringizeMessageOptions(const lcf::rpg::EventCommand& com);
	QString stringizeChangeFaceGraphic(const lcf::rpg::EventCommand& com);
	QString stringizeShowChoice(const lcf::rpg::EventCommand& com);
	QString stringizeInputNumber(const lcf::rpg::EventCommand& com);
	QString stringizeControlSwitches(const lcf::rpg::EventCommand& com);
	QString stringizeControlVars(const lcf::rpg::EventCommand& com);
	QString stringizeTimerOperation(const lcf::rpg::EventCommand& com);
	QString stringizeChangeGold(const lcf::rpg::EventCommand& com);
	QString stringizeChangeItems(const lcf::rpg::EventCommand& com);
	QString stringizeChangePartyMembers(const lcf::rpg::EventCommand& com);
	QString stringizeChangeExp(const lcf::rpg::EventCommand& com);
	QString stringizeChangeLevel(const lcf::rpg::EventCommand& com);
	QString stringizeChangeParameters(const lcf::rpg::EventCommand& com);
	QString stringizeChangeSkills(const lcf::rpg::EventCommand& com);
	QString stringizeChangeEquipment(const lcf::rpg::EventCommand& com);
	QString stringizeChangeHP(const lcf::rpg::EventCommand& com);
	QString stringizeChangeSP(const lcf::rpg::EventCommand& com);
	QString stringizeChangeCondition(const lcf::rpg::EventCommand& com);
	QString stringizeFullHeal(const lcf::rpg::EventCommand& com);
	QString stringizeSimulatedAttack(const lcf::rpg::EventCommand& com);
	QString stringizeChangeHeroName(const lcf::rpg::EventCommand& com);
	QString stringizeChangeHeroTitle(const lcf::rpg::EventCommand& com);
	QString stringizeChangeSpriteAssociation(const lcf::rpg::EventCommand& com);
	QString stringizeChangeActorFace(const lcf::rpg::EventCommand& com);
	QString stringizeChangeVehicleGraphic(const lcf::rpg::EventCommand& com);
	QString stringizeChangeSystemBGM(const lcf::rpg::EventCommand& com);
	QString stringizeChangeSystemSFX(const lcf::rpg::EventCommand& com);
	QString stringizeChangeSystemGraphics(const lcf::rpg::EventCommand& com);
	QString stringizeChangeScreenTransitions(const lcf::rpg::EventCommand& com);
	QString stringizeEnemyEncounter(const lcf::rpg::EventCommand& com);
	QString stringizeOpenShop(const lcf::rpg::EventCommand& com);
	QString stringizeShowInn(const lcf::rpg::EventCommand& com);
	QString stringizeEnterHeroName(const lcf::rpg::EventCommand& com);
	QString stringizeTeleport(const lcf::rpg::EventCommand& com);
	QString stringizeMemorizeLocation(const lcf::rpg::EventCommand& com);
	QString stringizeRecallToLocation(const lcf::rpg::EventCommand& com);
	QString stringizeSetVehicleLocation(const lcf::rpg::EventCommand& com);
	QString stringizeChangeEventLocation(const lcf::rpg::EventCommand& com);
	QString stringizeTradeEventLocations(const lcf::rpg::EventCommand& com);
	QString stringizeStoreTerrainID(const lcf::rpg::EventCommand& com);
	QString stringizeStoreEventID(const lcf::rpg::EventCommand& com);

	// stringizer_rpgmaker_scene.cpp
	QString stringizeEraseScreen(const lcf::rpg::EventCommand& com);
	QString stringizeShowScreen(const lcf::rpg::EventCommand& com);
	QString stringizeTintScreen(const lcf::rpg::EventCommand& com);
	QString stringizeFlashScreen(const lcf::rpg::EventCommand& com);
	QString stringizeShakeScreen(const lcf::rpg::EventCommand& com);
	QString stringizePanScreen(const lcf::rpg::EventCommand& com);
	QString stringizeWeatherEffects(const lcf::rpg::EventCommand& com);
	QString stringizeShowPicture(const lcf::rpg::EventCommand& com);
	QString stringizeMovePicture(const lcf::rpg::EventCommand& com);
	QString stringizeErasePicture(const lcf::rpg::EventCommand& com);
	QString stringizeShowBattleAnimation(const lcf::rpg::EventCommand& com);
	QString stringizePlayerVisibility(const lcf::rpg::EventCommand& com);
	QString stringizeFlashSprite(const lcf::rpg::EventCommand& com);
	QString stringizeMoveEvent(const lcf::rpg::EventCommand& com);
	QString stringizeWait(const lcf::rpg::EventCommand& com);
	QString stringizePlayBGM(const lcf::rpg::EventCommand& com);
	QString stringizeFadeOutBGM(const lcf::rpg::EventCommand& com);
	QString stringizePlaySound(const lcf::rpg::EventCommand& com);
	QString stringizePlayMovie(const lcf::rpg::EventCommand& com);
	QString stringizeKeyInputProc(const lcf::rpg::EventCommand& com);
	QString stringizeChangeMapTileset(const lcf::rpg::EventCommand& com);
	QString stringizeChangePBG(const lcf::rpg::EventCommand& com);
	QString stringizeChangeEncounterSteps(const lcf::rpg::EventCommand& com);
	QString stringizeTileSubstitution(const lcf::rpg::EventCommand& com);
	QString stringizeTeleportTargets(const lcf::rpg::EventCommand& com);
	QString stringizeChangeTeleportAccess(const lcf::rpg::EventCommand& com);
	QString stringizeEscapeTarget(const lcf::rpg::EventCommand& com);
	QString stringizeChangeEscapeAccess(const lcf::rpg::EventCommand& com);
	QString stringizeChangeSaveAccess(const lcf::rpg::EventCommand& com);
	QString stringizeChangeMainMenuAccess(const lcf::rpg::EventCommand& com);
	QString stringizeConditionalBranch(const lcf::rpg::EventCommand& com);
	QString stringizeLabel(const lcf::rpg::EventCommand& com);
	QString stringizeJumpToLabel(const lcf::rpg::EventCommand& com);
	QString stringizeCallCommonEvent(const lcf::rpg::EventCommand& com);
	QString stringizeCallEvent(const lcf::rpg::EventCommand& com);
	QString stringizeLoop(const lcf::rpg::EventCommand& com);
	QString stringizeBreakLoop(const lcf::rpg::EventCommand& com);
	QString stringizeEndEventProcessing(const lcf::rpg::EventCommand& com);
	QString stringizeEraseEvent(const lcf::rpg::EventCommand& com);
	QString stringizeOpenSaveMenu(const lcf::rpg::EventCommand& com);
	QString stringizeComment(const lcf::rpg::EventCommand& com);
	QString stringizeForceFlee(const lcf::rpg::EventCommand& com);
	QString stringizeEnableCombo(const lcf::rpg::EventCommand& com);
	QString stringizeChangeMonsterHP(const lcf::rpg::EventCommand& com);
	QString stringizeChangeMonsterMP(const lcf::rpg::EventCommand& com);
	QString stringizeChangeMonsterCondition(const lcf::rpg::EventCommand& com);
	QString stringizeShowHiddenMonster(const lcf::rpg::EventCommand& com);
	QString stringizeChangeBattleBG(const lcf::rpg::EventCommand& com);
	QString stringizeShowBattleAnimation_B(const lcf::rpg::EventCommand& com);
	QString stringizeConditionalBranch_B(const lcf::rpg::EventCommand& com);
	QString stringizeShowMessage_2(const lcf::rpg::EventCommand& com);
	QString stringizeShowChoiceOption(const lcf::rpg::EventCommand& com);
	QString stringizeComment_2(const lcf::rpg::EventCommand& com);

	// stringizer_maniac.cpp: any command of the Maniac Patch
	QString stringizeManiac(const lcf::rpg::EventCommand& com);

	// stringizer_easyrpg.cpp: any command of EasyRPG Player
	QString stringizeEasyRpg(const lcf::rpg::EventCommand& com);
}
