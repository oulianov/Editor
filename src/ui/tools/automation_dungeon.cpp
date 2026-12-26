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

#include "automation_commands.h"
#include "common/logging.h"
#include "model/dungeon_generator.h"
#include "model/map_tools.h"
#include <vector>

namespace {

// The map of the last generate-dungeon, for the expect-dungeon-* commands
struct GeneratedDungeon {
	lcf::rpg::Map map;
	std::vector<DungeonGenerator::Point> keep;
	uint32_t seed = 0;
};
GeneratedDungeon& lastDungeon() {
	static GeneratedDungeon dungeon;
	return dungeon;
}

// A map with the generator settings of RPG Maker's new maps and the tiles
// of the RTP dungeon chipset (as in TestGame-2003's dungeon maps)
lcf::rpg::Map dungeonSettings(int mode, int width, int height) {
	lcf::rpg::Map map = MapTools::newMap();
	map.width = width;
	map.height = height;
	map.generator_flag = true;
	map.generator_mode = mode;
	map.generator_tile_ids = {4499, 5052, 5046, 4149, 5034, 4199,
		10016, 10017, 10022, 10023, 10054, 10055, 10060, 10061, 10012, 10013, 10018, 10019};
	return map;
}

// generate-dungeon MODE W H SEED [granularity=1|2] [upper-wall=0|1] [surround=0|1]
//   [room=WxH] [floor-b=0|1] [floor-c=0|1] [extra-b=0|1] [extra-c=0|1] [keep=X,Y]...
// MODE: 0 winding passage, 1 rooms, 2 maze, 3 open room. Logs the dungeon as text.
bool generateDungeon(Automation& script, const QStringList& args) {
	int mode = 0, w = 0, h = 0, seed = 0;
	if (!toInt(args[1], mode) || mode < 0 || mode > 3 || !toInt(args[2], w) || !toInt(args[3], h) || !toInt(args[4], seed)) {
		return script.usage();
	}
	GeneratedDungeon& dungeon = lastDungeon();
	dungeon.map = dungeonSettings(mode, w, h);
	dungeon.keep.clear();
	dungeon.seed = static_cast<uint32_t>(seed);
	lcf::rpg::Map& map = dungeon.map;
	for (const QString& option : args.mid(5)) {
		const QString key = option.section('=', 0, 0);
		const QString value = option.section('=', 1);
		const bool on = value != "0";
		if (key == "granularity")
			map.generator_tiles = value == "2" ? lcf::rpg::Map::GeneratorTiles_two : lcf::rpg::Map::GeneratorTiles_one;
		else if (key == "upper-wall")
			map.generator_upper_wall = on;
		else if (key == "surround")
			map.generator_surround = on;
		else if (key == "floor-b")
			map.generator_floor_b = on;
		else if (key == "floor-c")
			map.generator_floor_c = on;
		else if (key == "extra-b")
			map.generator_extra_b = on;
		else if (key == "extra-c")
			map.generator_extra_c = on;
		else if (key == "room") {
			map.generator_width = value.section('x', 0, 0).toInt();
			map.generator_height = value.section('x', 1).toInt();
		} else if (key == "keep")
			dungeon.keep.push_back({value.section(',', 0, 0).toInt(), value.section(',', 1).toInt()});
		else {
			script.fail("unknown option " + option);
			return false;
		}
	}
	DungeonGenerator::generate(map, dungeon.seed, dungeon.keep);
	qCInfo(lcAutomation).noquote() << "dungeon:\n" + QString::fromStdString(DungeonGenerator::toText(map));
	return true;
}

// every floor cell reachable from the others, the keep cells too, the border closed
bool expectDungeonConnected(Automation& script, const QStringList&) {
	const std::string problems = DungeonGenerator::check(lastDungeon().map, lastDungeon().keep);
	if (!problems.empty()) {
		script.fail(QString::fromStdString(problems));
		return false;
	}
	return true;
}

// every mode and option, 3 sizes, seeds 0..N-1: generate twice (same result), check
bool expectDungeonsValid(Automation& script, const QStringList& args) {
	int seeds = 0;
	if (!toInt(args[1], seeds)) {
		return script.usage();
	}
	int runs = 0, failures = 0;
	const int sizes[3][2] = {{20, 15}, {57, 43}, {120, 90}};
	for (int mode = 0; mode < 4; mode++)
	for (int options = 0; options < 8; options++)
	for (const auto& size : sizes)
	for (int seed = 0; seed < seeds; seed++) {
		lcf::rpg::Map map = dungeonSettings(mode, size[0], size[1]);
		map.generator_tiles = options & 1 ? lcf::rpg::Map::GeneratorTiles_two : lcf::rpg::Map::GeneratorTiles_one;
		map.generator_upper_wall = options & 2;
		map.generator_surround = options & 4;
		map.generator_width = 2 + seed % 7;
		map.generator_height = 2 + seed % 5;
		const std::vector<DungeonGenerator::Point> keep = {{5, 5}, {size[0] - 1, size[1] - 1}};
		lcf::rpg::Map again = map;
		DungeonGenerator::generate(map, static_cast<uint32_t>(seed), keep);
		DungeonGenerator::generate(again, static_cast<uint32_t>(seed), keep);
		std::string problems = DungeonGenerator::check(map, keep);
		if (again.lower_layer != map.lower_layer || again.upper_layer != map.upper_layer)
			problems += " not deterministic";
		runs++;
		if (!problems.empty() && failures++ < 5)
			qCWarning(lcAutomation).noquote() << QString("dungeon mode %1 options %2 size %3x%4 seed %5: %6\n%7")
				.arg(mode).arg(options).arg(size[0]).arg(size[1]).arg(seed)
				.arg(QString::fromStdString(problems), QString::fromStdString(DungeonGenerator::toText(map)));
	}
	qCInfo(lcAutomation).noquote() << QString("dungeons: %1 generated, %2 invalid").arg(runs).arg(failures);
	if (failures > 0) {
		script.fail(QString("%1 invalid dungeons").arg(failures));
		return false;
	}
	return true;
}

}

std::span<const AutomationCommand> AutomationCommands::dungeon() {
	static const AutomationCommand commands[] = {
		{"generate-dungeon", "MODE W H SEED [OPTION=VALUE]...", 4, -1, generateDungeon},
		{"expect-dungeon-connected", "", 0, 0, expectDungeonConnected},
		{"expect-dungeons-valid", "SEEDS", 1, 1, expectDungeonsValid},
	};
	return commands;
}
