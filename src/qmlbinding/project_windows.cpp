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

#include "project_windows.h"
#include "common/editor_settings.h"
#include "model/game_patches.h"
#include "model/game_runner.h"
#include "model/launcher_download.h"
#include "model/project.h"
#include "model/project_list.h"
#include "model/project_settings.h"
#include "qml_dialog_service.h"
#include "qml_host.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QQuickWindow>

namespace {

/** The folder of the games as the windows show it: ending with "/" */
QString withSlash(QString folder) {
	if (!folder.isEmpty() && !folder.endsWith(QLatin1Char('/'))) {
		folder += QLatin1Char('/');
	}
	return folder;
}

} // namespace

std::optional<ProjectWindows::NewProject> ProjectWindows::newProject(QWindow* over, const QString& def_dir)
{
	// what each add-on does, as Project Settings says it
	QVariantMap texts;
	for (const auto& patch : GamePatches::list()) {
		texts.insert(QString::fromLatin1(patch.key), QCoreApplication::translate("GamePatches", patch.text));
	}
	// what this computer lacks to run a new game: offered for download
	bool rtp = false;
	for (const QString& folder : EditorSettings::instance().rtpFolders()) {
		rtp = rtp || QDir(folder).exists();
	}
	std::optional<NewProject> chosen;
	QmlHost::exec(QStringLiteral("NewProjectWindow"), over,
			{{QStringLiteral("defDir"), withSlash(def_dir)}, {QStringLiteral("addOnTexts"), texts},
			 {QStringLiteral("rtpMissing"), !rtp}, 			 // none found, and easyrpg.org has one for this computer
			 {QStringLiteral("playerMissing"), GameRunner::findPlayer().isEmpty() && Launchers::hostUnavailable().isEmpty()}},
			[&chosen](QQuickWindow* window) {
		if (QmlHost::result(window, "result").toInt() != 1) {
			return;
		}
		NewProject project;
		project.folder = QmlHost::result(window, "gameFolder").toString();
		project.title = QmlHost::result(window, "gameTitle").toString();
		if (project.title.isEmpty()) {
			project.title = QCoreApplication::translate("NewProjectDialog", "Untitled");
		}
		project.format = QmlHost::result(window, "format").toInt();
		project.tileSize = QmlHost::result(window, "tileSize").toInt();
		project.defDir = QmlHost::result(window, "defDir").toString();
		project.patches = QmlHost::result(window, "patches").toStringList();
		project.downloadRtp = QmlHost::result(window, "downloadRtp").toBool();
		project.downloadPlayer = QmlHost::result(window, "downloadPlayer").toBool();
		chosen = project;
	});
	return chosen;
}

ProjectWindows::OpenProject ProjectWindows::openProject(QWindow* over, const QString& def_dir, const QString& open_path)
{
	ProjectListModel projects;
	projects.setOpenPath(open_path);
	projects.setSettingsEditor([](Project& project) {
		// over the Open Project window, modal
		return editSettings(QGuiApplication::modalWindow(), project);
	});
	projects.setFolder(withSlash(def_dir));
	// a path typed that is no folder is not kept: the last folder shown that is one
	QString def_folder = withSlash(def_dir);
	QObject::connect(&projects, &ProjectListModel::folderChanged, [&projects, &def_folder] {
		if (projects.folderExists()) {
			def_folder = withSlash(projects.folder());
		}
	});

	OpenProject chosen;
	const int result = QmlHost::exec(QStringLiteral("OpenProjectWindow"), over,
		{{QStringLiteral("projects"), QVariant::fromValue(&projects)}});
	chosen.defDir = def_folder;
	// 2: Import... was clicked
	if (result == 2) {
		chosen.choice = OpenProject::Choice::Import;
	} else if (result == 1 && !projects.currentPath().isEmpty()) {
		chosen.choice = OpenProject::Choice::Open;
		chosen.folder = projects.currentPath();
	}
	return chosen;
}

ProjectWindows::ImportProject ProjectWindows::importProject(QWindow* over, const QString& def_dir)
{
	ImportProject chosen;
	chosen.defDir = withSlash(def_dir);
	QmlHost::exec(QStringLiteral("ImportProjectWindow"), over, {{QStringLiteral("defDir"), chosen.defDir}},
			[&chosen](QQuickWindow* window) {
		chosen.accepted = QmlHost::result(window, "result").toInt() == 1;
		chosen.defDir = QmlHost::result(window, "defDir").toString();
		chosen.folder = QmlHost::result(window, "gameFolder").toString();
		chosen.sourceFolder = QmlHost::result(window, "sourceFolder").toString();
		chosen.convertXyz = QmlHost::result(window, "convertXyz").toBool();
	});
	return chosen;
}

std::optional<ProjectConvert::Options> ProjectWindows::convertProject(QWindow* over, const Project& project)
{
	int maps = 0;
	for (const auto& info : project.treeMap().maps) {
		maps += info.ID > 0 && info.type == lcf::rpg::TreeMap::MapType_map;
	}
	const QString backup = project.projectDir().filePath(ProjectConvert::backupFolderName());
	std::optional<ProjectConvert::Options> options;
	QmlHost::exec(QStringLiteral("ConvertProjectWindow"), over, {
		{QStringLiteral("maps"), maps},
		{QStringLiteral("backupPath"), QDir::toNativeSeparators(backup)},
	}, [&options](QQuickWindow* window) {
		if (QmlHost::result(window, "result").toInt() != 1) {
			return;
		}
		ProjectConvert::Options chosen;
		chosen.keep2kBattleSystem = QmlHost::result(window, "keepBattle").toBool();
		chosen.keep2kExperience = QmlHost::result(window, "keepExperience").toBool();
		options = chosen;
	});
	return options;
}

void ProjectWindows::convertResult(QWindow* over, const QString& error, const QString& backup)
{
	QmlDialogService dialogs(over);
	if (!error.isEmpty()) {
		dialogs.error(QCoreApplication::translate("ConvertProjectDialog", "Convert to RPG Maker 2003"),
			QCoreApplication::translate("ConvertProjectDialog", "The project was not converted.\n\n%1").arg(error));
		return;
	}
	dialogs.information(QCoreApplication::translate("ConvertProjectDialog", "Convert to RPG Maker 2003"),
		QCoreApplication::translate("ConvertProjectDialog", "The project is now an RPG Maker 2003 project.\n\n"
			"The files of RPG Maker 2000 are in:\n%1").arg(QDir::toNativeSeparators(backup)));
}

QString ProjectWindows::editSettings(QWindow* over, Project& project)
{
	// the project is not open: its folder is renamed here, not reopened
	ProjectSettings settings(project, false);
	if (QmlHost::exec(QStringLiteral("ProjectSettingsWindow"), over,
			{{QStringLiteral("settings"), QVariant::fromValue(&settings)}}) != 1) {
		return QString();
	}
	QStringList errors;
	if (const QString error = settings.write(project); !error.isEmpty()) {
		errors << error;
	}
	if (settings.renamesFolder() && settings.renameFolder().isEmpty()) {
		errors << QCoreApplication::translate("OpenProjectDialog", "The folder could not be renamed.");
	}
	return errors.join(QStringLiteral("\n\n"));
}
