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

#include <QDir>
#include <QFileInfo>
#include <QList>
#include <QString>
#include <QStringList>

namespace FileFinder {
	enum class FileType {
		Default,
		Image,
		Sound,
		Music,
		Video,
		Font
	};

	enum class ProjectType {
		None,
		/** EasyRPG project */
		EasyRpg,
		/** Legacy (RPG Maker 2k/2k3) project */
		Legacy
	};

	/**
	 * Between the subfolders and the file in the names of the data
	 * ("heroes\Alex" in CharSet): RPG_RT.exe joins the paths of Windows with
	 * it; EasyRPG Player reads it and / on every system. The names chosen in
	 * the Editor have it, both are read. It is what the data has, not what
	 * is shown (ShownName).
	 */
	inline constexpr QLatin1Char Separator('\\');
	/**
	 * A name of the data as every window, list and message shows it: with the
	 * separator of the system, "heroes/Alex" on macOS and Linux, the \ of the
	 * data on Windows. Never written in the data.
	 */
	QString ShownName(const QString& name);
	/** The name of the data for one typed or pasted with / or \: with Separator */
	QString StoredName(const QString& text);

	/**
	 * The file of a folder named as in the data, whatever its case, with the
	 * first extension of its type that has one; empty when there is none. The
	 * name can have subfolders ("heroes\Alex", "heroes/Alex"), .. does not
	 * leave the folder (the base folder, with a subDir), as in the Player.
	 */
	QString Find(const QDir& directory, const QString& filename, FileType type = FileType::Default, QDir::Filter filter = QDir::Files);
	QString Find(const QDir& baseDir, const QString& subDir, const QString& filename, FileType type = FileType::Default, QDir::Filter filter = QDir::Files);
	/** Find lists a folder once for the lookups that follow each other, as
	 *  long as the folder has not changed: after writing, renaming or
	 *  removing files, nothing listed before is used */
	void ForgetListings();

	/** The folders and the file of a name of the data, .. resolved as the Player does (never out of the first folder) */
	QStringList SplitPath(const QString& path);
	/** The same for two names of the same file: any case, / or \ */
	QString ResourceKey(const QString& name);

	/** A file (or a subfolder) of a resource folder: CharSet, Music... */
	struct Resource {
		/** As the data names it: without its extension, after its subfolders ("heroes\Alex") */
		QString name;
		QFileInfo file;
		/** The folder listed it is in, by its place in the list */
		int source = 0;
		/** Its extension's place in the order the Player tries them */
		int rank = 0;
	};
	struct Resources {
		QList<Resource> files;
		/** The subfolders at every level, the empty ones too */
		QList<Resource> folders;
	};

	/**
	 * The files of a resource folder with those of its subfolders, one per
	 * name: those of the first folder (the game's) hide the ones of the next
	 * folders (the RTP's); in one folder, the extension the Player tries first
	 * wins
	 *
	 * @param folders The folder in the game, then in each RTP (empty: none there)
	 * @param extensions Those of its files, in the Player's order (".bmp", ".png"...)
	 */
	Resources ListResources(const QStringList& folders, const QStringList& extensions);

	ProjectType GetProjectType(const QDir& directory);

	bool IsRPG2kProject(const QDir& directory);

	bool IsEasyRpgProject(const QDir& directory);

	QString CombinePath(const QString& path1, const QString& path2);

	/** Replaces the file to by the file from in one step (on Windows too,
	 *  unlike QFile::rename). from must be closed: Windows does not rename an
	 *  open file. A file another program holds open for a moment (an
	 *  antivirus, a backup tool) is tried again for up to a second. error
	 *  gets why it failed, in the system's words. */
	bool ReplaceFile(const QString& from, const QString& to, QString* error = nullptr);

	QStringList GetFiltersForType(FileType type);
};

