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
#include "core.h"
#include "common/dbstring.h"
#include "common/logging.h"
#include "controller/project_controller.h"
#include "model/map_tools.h"
#include "model/project.h"
#include "qmlbinding/json_t.h"
#include "ui/shell/qml_shell.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <algorithm>
#include <array>
#include <functional>
#include <lcf/ldb/reader.h>
#include <lcf/lmt/reader.h>
#include <lcf/lmu/reader.h>
#include <lcf/reader_util.h>
#include <memory>

namespace {

bool databaseFile(Automation& script, const QStringList& args) {
	// as another program (rpgsync) reads and writes it, apart from the Editor;
	// expect-database: the one of the project, as read (again)
	auto project = core().project();
	const bool in_project = args[0] == "expect-database";
	std::unique_ptr<lcf::rpg::Database> database = project && !in_project ? project->readDatabase() : nullptr;
	if (!project || (!in_project && !database)) {
		script.fail("cannot read the database file");
		return false;
	}
	JsonT<lcf::rpg::Database> json;
	json.setData(in_project ? &project->database() : database.get());
	const QString& pointer = args[1];
	const QString value = args.mid(2).join(u' ');
	if (!json.exists(pointer)) {
		script.fail("no value " + pointer + " in the database");
		return false;
	}
	if (args[0] != "edit-database-file") {
		const QString shown = json.value(pointer).toString();
		if (shown != value) {
			script.fail(QStringLiteral("the database %1 has \"%2\" at %3, not \"%4\"")
				.arg(in_project ? QStringLiteral("of the project") : QStringLiteral("file"), shown, pointer, value));
			return false;
		}
		return true;
	}
	// a number for the numbers
	const QVariant current = json.value(pointer);
	bool number = false;
	const int as_number = value.toInt(&number);
	if (!json.set(pointer, current.typeId() == QMetaType::QString || !number ? QVariant(value) : QVariant(as_number))) {
		script.fail("cannot write " + value + " at " + pointer);
		return false;
	}
	const std::string path = project->databaseFile().toStdString();
	const bool saved = project->projectType() == FileFinder::ProjectType::Legacy
		? lcf::LDB_Reader::Save(path, *database, project->encoding().toStdString())
		: lcf::LDB_Reader::SaveXml(path, *database);
	if (!saved) {
		script.fail("cannot write the database file");
		return false;
	}
	qCInfo(lcAutomation).noquote() << "database file changed:" << pointer << "=" << value;
	return true;
}

bool treeFile(Automation& script, const QStringList& args) {
	// as another program (rpgsync) reads and writes it, apart from the Editor
	auto project = core().project();
	std::unique_ptr<lcf::rpg::TreeMap> tree = project ? project->readTreeMap() : nullptr;
	if (!tree) {
		script.fail("cannot read the map tree file");
		return false;
	}
	auto entry = [&tree](int id) -> lcf::rpg::MapInfo* {
		for (auto& map : tree->maps) {
			if (map.ID == id)
				return &map;
		}
		return nullptr;
	};
	const QString& op = args[1];
	int id = 0, other = 0;
	lcf::rpg::MapInfo* map = args.size() >= 3 && toInt(args[2], id) && id > 0 ? entry(id) : nullptr;
	QString usage;
	if (op == "rename" && args.size() == 4 && map) {
		map->name = ToDBString(args[3]);
	} else if (op == "expanded" && args.size() == 4 && map && (args[3] == "on" || args[3] == "off")) {
		map->expanded_node = args[3] == "on";
	} else if (op == "add" && (args.size() == 3 || args.size() == 4) && toInt(args[2], other)
			&& (other == 0 || entry(other))) {
		// a new map, last under its parent, with a blank map file
		id = 1;
		while (entry(id) || QFileInfo::exists(project->mapFile(id)))
			id++;
		lcf::rpg::MapInfo info;
		info.ID = id;
		info.name = ToDBString(args.size() == 4 ? args[3] : QString("MAP%1").arg(id, 4, 10, QChar(u'0')));
		info.parent_map = other;
		info.type = lcf::rpg::TreeMap::MapType_map;
		tree->maps.push_back(info);
		std::sort(tree->maps.begin(), tree->maps.end(),
			[](const lcf::rpg::MapInfo& a, const lcf::rpg::MapInfo& b) { return a.ID < b.ID; });
		tree->tree_order.push_back(id);
		lcf::rpg::Map blank = MapTools::newMap();
		const std::string file = project->mapFile(id).toStdString();
		const auto engine = lcf::GetEngineVersion(project->database());
		if (project->projectType() == FileFinder::ProjectType::EasyRpg
				? !lcf::LMU_Reader::SaveXml(file, blank, engine)
				: !lcf::LMU_Reader::Save(file, blank, engine, project->encoding().toStdString())) {
			script.fail("cannot write the map file");
			return false;
		}
	} else if (op == "remove" && args.size() == 3 && map) {
		// with what it holds; its files stay
		std::vector<int> gone{id};
		for (size_t i = 0; i < gone.size(); i++) {
			for (const auto& child : tree->maps) {
				if (child.ID != 0 && child.parent_map == gone[i])
					gone.push_back(child.ID);
			}
		}
		auto removed = [&gone](int map_id) { return std::find(gone.begin(), gone.end(), map_id) != gone.end(); };
		tree->maps.erase(std::remove_if(tree->maps.begin(), tree->maps.end(),
			[&](const lcf::rpg::MapInfo& info) { return removed(info.ID); }), tree->maps.end());
		tree->tree_order.erase(std::remove_if(tree->tree_order.begin(), tree->tree_order.end(), removed),
			tree->tree_order.end());
	} else if (op == "move" && args.size() == 4 && map && toInt(args[3], other) && other != id
			&& (other == 0 || entry(other))) {
		// last under its new parent (not under itself)
		for (int above = other; above != 0; above = entry(above) ? entry(above)->parent_map : 0) {
			if (above == id) {
				script.fail("a map cannot go under itself");
				return false;
			}
		}
		map->parent_map = other;
		auto& order = tree->tree_order;
		order.erase(std::remove(order.begin(), order.end(), id), order.end());
		order.push_back(id);
	} else if (op != "rewrite" || args.size() != 2) {
		script.fail("usage: edit-tree-file rename ID NAME | expanded ID on|off | add PARENT [NAME] | remove ID | move ID PARENT | rewrite");
		return false;
	}
	if (op == "add" || op == "remove" || op == "move") {
		// the tree order as RPG Maker writes it: depth first, the children
		// in their order, with their depths
		std::vector<int32_t> order{0};
		std::function<void(int, int)> walk = [&](int parent, int depth) {
			for (int32_t child : tree->tree_order) {
				lcf::rpg::MapInfo* info = child != 0 ? entry(child) : nullptr;
				if (info && info->parent_map == parent) {
					info->indentation = depth;
					order.push_back(child);
					walk(child, depth + 1);
				}
			}
		};
		walk(0, 1);
		tree->tree_order = order;
	}
	const std::string path = project->treeMapFile().toStdString();
	const auto engine = lcf::GetEngineVersion(project->database());
	const bool saved = project->projectType() == FileFinder::ProjectType::Legacy
		? lcf::LMT_Reader::Save(path, *tree, engine, project->encoding().toStdString())
		: lcf::LMT_Reader::SaveXml(path, *tree, engine);
	if (!saved) {
		script.fail("cannot write the map tree file");
		return false;
	}
	qCInfo(lcAutomation).noquote() << "map tree file changed:" << args.mid(1).join(u' ') << (op == "add" ? QString("(map %1)").arg(id) : QString());
	return true;
}

// the project's files (not its pictures and sounds) in a folder of
// their own: what is saved goes there
bool openProjectCopy(Automation& script, const QStringList&) {
	if (!script.requireProject()) {
		return false;
	}
	const QDir source = core().project()->projectDir();
	// a copy of a copy: the first one goes once the project left it
	auto copy = std::make_unique<QTemporaryDir>();
	if (!copy->isValid()) {
		script.fail("cannot make a temporary folder");
		return false;
	}
	for (const QFileInfo& file : source.entryInfoList(QDir::Files | QDir::Hidden)) {
		if (!QFile::copy(file.absoluteFilePath(), copy->filePath(file.fileName()))) {
			script.fail("cannot copy " + file.fileName());
			return false;
		}
	}
	script.window().LoadProject(copy->path());
	const bool opened = core().project() && core().project()->projectDir() == QDir(copy->path());
	script.setProjectCopy(std::move(copy));
	return opened;
}

// a new game written as New Project does: its format, its add-ons
bool createProject(Automation& script, const QStringList& args) {
	const QStringList formats = {QStringLiteral("2003"), QStringLiteral("2000"), QStringLiteral("xml")};
	const int format = static_cast<int>(formats.indexOf(args[2]));
	const QDir folder(args[1]);
	if (format < 0 || folder.exists()) {
		script.fail(format < 0 ? "no format " + args[2] : args[1] + " exists");
		return false;
	}
	folder.mkpath(QStringLiteral("."));
	const QString error = Project::create(folder, folder.dirName(), static_cast<Project::Format>(format), args.mid(3));
	if (!error.isEmpty()) {
		script.fail(error);
		return false;
	}
	return true;
}

// without a folder: the project open, opened again (none open: the
// copy the script made)
bool openProject(Automation& script, const QStringList& args) {
	const QString folder = args.size() == 2 ? args[1]
		: core().project() ? core().project()->projectDir().absolutePath()
		: script.projectCopy() ? script.projectCopy()->path() : QString();
	if (folder.isEmpty()) {
		script.fail("no project open");
		return false;
	}
	script.window().LoadProject(folder);
	return core().project() != nullptr;
}

// as when another program changed the map tree
bool reloadTree(Automation& script, const QStringList&) {
	return script.window().projectController()->reloadTreeMap();
}

// the project copied in the script's folder: what the script writes
// in it (settings of the export...) stays there
bool openCopy(Automation& script, const QStringList&) {
	const QString script_dir = qEnvironmentVariable("EASYRPG_EDITOR_SCRIPT_DIR");
	if (!core().project() || script_dir.isEmpty()) {
		script.fail("no project, or no folder of the script");
		return false;
	}
	const QDir from = core().project()->projectDir();
	const QString to = QDir(script_dir).filePath(from.dirName());
	QDirIterator it(from.absolutePath(), QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
	while (it.hasNext()) {
		const QString file = it.next();
		const QString target = QDir(to).filePath(from.relativeFilePath(file));
		if (!QDir().mkpath(QFileInfo(target).absolutePath()) || !QFile::copy(file, target)) {
			script.fail("cannot copy " + file);
			return false;
		}
	}
	script.window().LoadProject(to);
	return core().project() && core().project()->projectDir().absolutePath() == QDir(to).absolutePath();
}

// the project open: none, or one whose folder has the text
bool expectProject(Automation& script, const QStringList& args) {
	const QString folder = core().project() ? core().project()->projectDir().absolutePath() : QString();
	const bool none = args[1] == QLatin1String("none");
	if (none ? !folder.isEmpty() : !folder.contains(args[1])) {
		script.fail(QStringLiteral("the project open is \"%1\"").arg(folder));
		return false;
	}
	return true;
}

bool expectStart(Automation& script, const QStringList& args) {
	int map = 0, x = 0, y = 0;
	if (!script.requireProject()) {
		return false;
	}
	if (!toInt(args[2], map) || !toInt(args[3], x) || !toInt(args[4], y)) {
		return script.usage();
	}
	const auto& start = core().project()->treeMap().start;
	const QMap<QString, std::array<int, 3>> positions = {
		{"party", {start.party_map_id, start.party_x, start.party_y}},
		{"boat", {start.boat_map_id, start.boat_x, start.boat_y}},
		{"ship", {start.ship_map_id, start.ship_x, start.ship_y}},
		{"airship", {start.airship_map_id, start.airship_x, start.airship_y}},
	};
	if (!positions.contains(args[1])) {
		return script.usage();
	}
	const auto& pos = positions[args[1]];
	if (pos[0] != map || pos[1] != x || pos[2] != y) {
		script.fail(QString("%1 starts at map %2 (%3,%4)").arg(args[1]).arg(pos[0]).arg(pos[1]).arg(pos[2]));
		return false;
	}
	return true;
}

}

std::span<const AutomationCommand> AutomationCommands::project() {
	static const AutomationCommand commands[] = {
		{"open-project", "[FOLDER]", 0, 1, openProject},
		{"open-project-copy", "", 0, 0, openProjectCopy},
		{"open-copy", "", 0, 0, openCopy},
		{"expect-project", "TEXT/none", 1, 1, expectProject},
		{"create-project", "FOLDER 2003/2000/xml [PATCH]...", 2, -1, createProject},
		{"reload-tree", "", 0, 0, reloadTree},
		{"edit-tree-file", "OPERATION...", 1, -1, treeFile},
		{"edit-database-file", "POINTER VALUE", 2, -1, databaseFile},
		{"expect-database-file", "POINTER VALUE", 2, -1, databaseFile},
		{"expect-database", "POINTER VALUE", 2, -1, databaseFile},
		{"expect-start", "party/boat/ship/airship MAP X Y", 4, 4, expectStart},
	};
	return commands;
}
