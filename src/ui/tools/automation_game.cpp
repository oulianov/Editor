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
#include "common/ini_file.h"
#include "common/logging.h"
#include "common/soundfont.h"
#include "model/game_patches.h"
#include "model/game_runner.h"
#include "model/game_setup.h"
#include "model/project.h"
#include "model/project_soundfont.h"
#include "model/resource_library.h"
#include <QDir>
#include <QMap>
#include <algorithm>
#include <optional>

namespace {

// the Player test play runs: none, or one whose path has the text
bool expectPlayer(Automation& script, const QStringList& args) {
	const QString player = GameRunner::findPlayer();
	const bool none = args[1] == QLatin1String("none");
	if (none ? !player.isEmpty() : !player.contains(args[1])) {
		script.fail(QStringLiteral("the Player found is \"%1\"").arg(player));
		return false;
	}
	return true;
}

// the RTP folders of the project open, in the order its files are
// looked for (Core::rtpDirs, as test play passes them)
bool expectRtp(Automation& script, const QStringList& args) {
	const QStringList expected = args.size() == 2 && args[1] == QLatin1String("none") ? QStringList() : args.mid(1);
	QStringList clean;
	for (const QString& folder : expected) {
		clean << QDir::cleanPath(folder);
	}
	if (core().rtpDirs() != clean) {
		script.fail(QStringLiteral("the RTP folders are \"%1\"").arg(core().rtpDirs().join(QStringLiteral("\", \""))));
		return false;
	}
	return true;
}

// the game soundfont as Project Settings sets it on OK (the copy waited for)
bool projectSoundfont(Automation& script, const QStringList& args) {
	if (!script.requireProject()) {
		return false;
	}
	ProjectSoundfont soundfont(core().project()->projectDir().absolutePath());
	if (args[1] == QLatin1String("set") && args.size() >= 3) {
		const QString file = args.mid(2).join(QLatin1Char(' '));
		if (const QString refused = soundfont.check(file); !refused.isEmpty()) {
			script.fail(QStringLiteral("%1 is refused: %2").arg(file, refused));
			return false;
		}
		soundfont.choose(file);
	} else if (args[1] == QLatin1String("remove") && args.size() == 2) {
		soundfont.remove();
	} else {
		return script.usage();
	}
	if (const QString error = soundfont.applyAndWait(); !error.isEmpty()) {
		script.fail(error);
		return false;
	}
	qCInfo(lcAutomation).noquote() << "game soundfont:" << soundfont.summary();
	return true;
}

// the game soundfont of the project open: its name as Project Settings shows it, or none
bool expectProjectSoundfont(Automation& script, const QStringList& args) {
	const QString folder = core().project() ? core().project()->projectDir().absolutePath() : QString();
	const QString file = Soundfonts::gameSoundfont(folder);
	const QString expected = args.mid(1).join(QLatin1Char(' '));
	const QString original = Soundfonts::originalName(folder);
	const QString name = file.isEmpty() ? QString()
		: ProjectSoundfont::displayName(Soundfonts::instance().info(file), original, file);
	const bool none = expected == QLatin1String("none");
	if (none ? !file.isEmpty() : (name != expected && original != expected)) {
		script.fail(file.isEmpty() ? QStringLiteral("the game has no soundfont")
			: QStringLiteral("the game soundfont is \"%1\" (copied from \"%2\")").arg(name, original));
		return false;
	}
	return true;
}

// what the previews play MIDI with now (Soundfonts' Automatic), and its file
bool expectMidiSoundfont(Automation& script, const QStringList& args) {
	Soundfonts& soundfonts = Soundfonts::instance();
	const auto source = soundfonts.automaticSource();
	static const QMap<QString, Soundfonts::Source> names = {
		{QStringLiteral("game"), Soundfonts::Game}, {QStringLiteral("editor"), Soundfonts::EditorDefault},
		{QStringLiteral("system"), Soundfonts::System}, {QStringLiteral("builtin"), Soundfonts::BuiltIn},
		{QStringLiteral("platform"), Soundfonts::Platform}};
	const QString file = soundfonts.path(source);
	const bool sourceMatches = names.value(args[1], Soundfonts::Automatic) == source;
	const bool fileMatches = args.size() < 3 || QDir::cleanPath(file) == QDir::cleanPath(args.mid(2).join(QLatin1Char(' ')));
	if (!sourceMatches || !fileMatches) {
		script.fail(QStringLiteral("MIDI plays with %1 \"%2\"").arg(names.key(source, QStringLiteral("?")), file));
		return false;
	}
	return true;
}

// where the project open finds a file of a folder (CharSet...): the
// game's, else the first RTP folder having it (Project::findFile)
bool expectRtpFile(Automation& script, const QStringList& args) {
	const int known = ResourceLibraryModel::folderOf(args[1]);
	const auto type = known >= 0 ? ResourceLibraryModel::folderType(known) : FileFinder::FileType::Image;
	const QString found = core().project() ? core().project()->findFile(args[1], args[2], type) : QString();
	const bool none = args[3] == QLatin1String("none");
	if (none ? !found.isEmpty() : QDir::cleanPath(found) != QDir::cleanPath(args[3])) {
		script.fail(QStringLiteral("%1/%2 is found at \"%3\"").arg(args[1], args[2], found));
		return false;
	}
	return true;
}

// how the Player runs the game open, as the editors read it (GameSetup)
bool gameSetup(Automation& script, const QStringList& args) {
	const QString& cmd = args[0];
	const QVariantMap values = GameSetup::instance().values();
	auto text = [](const QVariant& value) {
		// a list: its items joined by commas, none: "none"
		if (value.typeId() == QMetaType::QStringList) {
			const QStringList items = value.toStringList();
			return items.isEmpty() ? QStringLiteral("none") : items.join(QLatin1Char(','));
		}
		// a map: KEY=VALUE, by key
		if (value.typeId() == QMetaType::QVariantMap) {
			const QVariantMap map = value.toMap();
			QStringList items;
			for (auto it = map.cbegin(); it != map.cend(); ++it) {
				items << it.key() + QLatin1Char('=') + it.value().toString();
			}
			return items.isEmpty() ? QStringLiteral("none") : items.join(QLatin1Char(','));
		}
		return value.typeId() == QMetaType::Bool ? QString(value.toBool() ? "on" : "off") : value.toString();
	};
	if (cmd == "log-game") {
		QStringList shown;
		for (auto it = values.cbegin(); it != values.cend(); ++it) {
			shown << it.key() + QLatin1Char(' ') + text(it.value());
		}
		qCInfo(lcAutomation).noquote() << "game:" << shown.join(QStringLiteral(", "));
		return true;
	}
	if (!values.contains(args[1])) {
		script.fail(QStringLiteral("no %1: %2").arg(args[1], QStringList(values.keys()).join(QStringLiteral(", "))));
		return false;
	}
	if (text(values.value(args[1])) != args[2]) {
		script.fail(QStringLiteral("%1 is %2").arg(args[1], text(values.value(args[1]))));
		return false;
	}
	return true;
}

// a patch chosen as Project Settings writes it on OK: the patches
// as read, with this one; detect: the [Patch] section removed
bool gamePatch(Automation& script, const QStringList& args) {
	int value = 0;
	if (args.size() == 3 ? !toInt(args[2], value) : args[1] != QLatin1String("detect")) {
		return script.usage();
	}
	if (!script.requireProject()) {
		return false;
	}
	const Project& project = *core().project();
	std::optional<QMap<QString, int>> values;
	if (args.size() == 3) {
		const auto known = std::find_if(GamePatches::list().begin(), GamePatches::list().end(),
			[&](const GamePatches::Patch& patch) { return args[1].compare(QLatin1String(patch.key), Qt::CaseInsensitive) == 0; });
		if (known == GamePatches::list().end()) {
			script.fail("no patch " + args[1]);
			return false;
		}
		values = GamePatches::read(project).values;
		values->insert(QString::fromLatin1(known->key), value);
	}
	if (!GamePatches::write(project, values)) {
		script.fail("EasyRPG.ini cannot be written");
		return false;
	}
	return true;
}

// a value of an ini file of the game written on disk, apart from
// the Editor, as another program does (an empty value removes the key)
bool editIniFile(Automation& script, const QStringList& args) {
	if (!script.requireProject()) {
		return false;
	}
	const QString path = core().project()->findFileOrDefault(args[1]);
	const std::optional<QByteArray> value = args[4].isEmpty() ? std::nullopt : std::optional(args[4].toUtf8());
	if (!IniFile::write(path, args[2].toUtf8(), {{args[3].toUtf8(), value}}, false, false)) {
		script.fail(path + " cannot be written");
		return false;
	}
	return true;
}

// a value of an ini file of the game as written on disk (none: no such key)
bool expectIniFile(Automation& script, const QStringList& args) {
	if (!script.requireProject()) {
		return false;
	}
	const QString path = core().project()->findFileOrDefault(args[1]);
	QString found = QStringLiteral("none");
	for (const auto& [key, value] : IniFile::read(path, args[2].toUtf8())) {
		if (key.trimmed().compare(args[3].toUtf8(), Qt::CaseInsensitive) == 0) {
			found = QString::fromUtf8(value.trimmed());
		}
	}
	if (found != args[4]) {
		script.fail(QStringLiteral("[%1] %2 of %3 is %4").arg(args[2], args[3], args[1], found));
		return false;
	}
	return true;
}

}

std::span<const AutomationCommand> AutomationCommands::game() {
	static const AutomationCommand commands[] = {
		{"expect-player", "TEXT/none", 1, 1, expectPlayer},
		{"expect-rtp", "FOLDER.../none", 1, -1, expectRtp},
		{"expect-rtp-file", "FOLDER NAME PATH/none", 3, 3, expectRtpFile},
		{"project-soundfont", "set FILE/remove", 1, -1, projectSoundfont},
		{"expect-project-soundfont", "NAME/none", 1, -1, expectProjectSoundfont},
		{"expect-midi-soundfont", "game/editor/system/builtin/platform [FILE]", 1, -1, expectMidiSoundfont},
		{"log-game", "", 0, 0, gameSetup},
		{"expect-game", "KEY VALUE", 2, 2, gameSetup},
		{"game-patch", "KEY VALUE/detect", 1, 2, gamePatch},
		{"edit-ini-file", "FILE SECTION KEY VALUE", 4, 4, editIniFile},
		{"expect-ini-file", "FILE SECTION KEY VALUE/none", 4, 4, expectIniFile},
	};
	return commands;
}
