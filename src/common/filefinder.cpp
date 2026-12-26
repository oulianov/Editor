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

#include "common/dbstring.h"
#include "defines.h"
#include "filefinder.h"
#include <QDateTime>
#include <QHash>
#include <QMutex>
#include <QSet>
#include <QThread>
#include <chrono>
#include <filesystem>
#include <memory>
#include <system_error>

namespace {
	/**
	 * The entries of a folder, listed once for the lookups that follow each
	 * other (every map of a game, every picture of a page): listing a folder
	 * costs milliseconds, and a game is searched hundreds of times in a row.
	 */
	struct Listing {
		/** When the folder last changed, as read just before it was listed */
		QDateTime modified;
		std::chrono::steady_clock::time_point taken;
		/** Listed so soon after the folder changed that a later change may
		 *  have the same date: a name it does not have is not trusted */
		bool unsettled = false;
		QStringList entries;
		/** A name, case folded: the first entry of that name */
		QHash<QString, qsizetype> byName;
	};
	QMutex listingsMutex;
	QHash<QString, std::shared_ptr<const Listing>> listings;

	/** As a case insensitive comparison folds it (QString::compare) */
	QString folded(const QString& name) {
		QString result;
		result.reserve(name.size());
		for (qsizetype i = 0; i < name.size(); ++i) {
			char32_t character = name[i].unicode();
			if (name[i].isHighSurrogate() && i + 1 < name.size() && name[i + 1].isLowSurrogate()) {
				character = QChar::surrogateToUcs4(name[i], name[i + 1]);
				++i;
			}
			result += QChar::fromUcs4(QChar::toCaseFolded(character));
		}
		return result;
	}

	QString listingKey(const QDir& dir, QDir::Filter filter) {
		return dir.absolutePath() + QLatin1Char('\n') + QString::number(static_cast<int>(filter))
			+ QLatin1Char('\n') + QString::number(static_cast<int>(dir.sorting()))
			+ QLatin1Char('\n') + dir.nameFilters().join(QLatin1Char('\n'));
	}

	std::shared_ptr<const Listing> list(const QDir& dir, QDir::Filter filter, const QString& key) {
		auto listing = std::make_shared<Listing>();
		listing->modified = QFileInfo(dir.absolutePath()).lastModified();
		listing->taken = std::chrono::steady_clock::now();
		// the dates of some file systems count in seconds, two on FAT
		listing->unsettled = !listing->modified.isValid() || listing->modified.msecsTo(QDateTime::currentDateTime()) < 3000;
		listing->entries = dir.entryList(filter);
		for (qsizetype i = 0; i < listing->entries.size(); ++i) {
			const QString name = folded(listing->entries[i]);
			if (!listing->byName.contains(name)) {
				listing->byName.insert(name, i);
			}
		}
		QMutexLocker locker(&listingsMutex);
		if (listings.size() >= 512) {
			listings.clear();
		}
		listings.insert(key, listing);
		return listing;
	}

	/** The listing kept, when the folder has not changed since */
	std::shared_ptr<const Listing> kept(const QDir& dir, const QString& key) {
		std::shared_ptr<const Listing> listing;
		{
			QMutexLocker locker(&listingsMutex);
			listing = listings.value(key);
		}
		return listing && listing->modified == QFileInfo(dir.absolutePath()).lastModified() ? listing : nullptr;
	}

	QString entryIn(const Listing& listing, const QDir& dir, const QString& name, FileFinder::FileType type) {
		for (const QString& ext : FileFinder::GetFiltersForType(type)) {
			const auto found = listing.byName.constFind(folded(name + ext));
			if (found != listing.byName.cend()) {
				return FileFinder::CombinePath(dir.absolutePath(), listing.entries[*found]);
			}
		}
		return QString();
	}

	/** The entry of a folder of that name, any case, with the first extension that has one */
	QString findEntry(const QDir& dir, const QString& name, FileFinder::FileType type, QDir::Filter filter) {
		const QString key = listingKey(dir, filter);
		if (const std::shared_ptr<const Listing> listing = kept(dir, key)) {
			const QString found = entryIn(*listing, dir, name, type);
			// some file systems do not date their folders: an entry found is
			// checked, and one not found is looked for again after a second
			if (found.isEmpty() ? !listing->unsettled && std::chrono::steady_clock::now() - listing->taken < std::chrono::seconds(1)
					: QFileInfo::exists(found)) {
				return found;
			}
		}
		return entryIn(*list(dir, filter, key), dir, name, type);
	}

	/** The folder of that name in dir: as it is written (not listed: most often), else any case; empty when none */
	QString findFolder(const QString& dir, const QString& name) {
		const QString path = FileFinder::CombinePath(dir, name);
		return QFileInfo(path).isDir() ? path
			: findEntry(QDir(dir), name, FileFinder::FileType::Default, QDir::Dirs);
	}

	/** The entry of a path from dir, any case at each level */
	QString findPath(QString dir, QStringList parts, FileFinder::FileType type, QDir::Filter filter) {
		if (parts.isEmpty()) {
			return QString();
		}
		const QString name = parts.takeLast();
		for (const QString& part : parts) {
			dir = findFolder(dir, part);
			if (dir.isEmpty()) {
				return QString();
			}
		}
		return findEntry(QDir(dir), name, type, filter);
	}

	bool hasFolders(const QString& name) {
		return name.contains(QLatin1Char('/')) || name.contains(FileFinder::Separator);
	}

	/** A file whose own name has a \ (Linux and macOS allow it), else empty */
	QString findOwnName(const QDir& dir, const QString& name, FileFinder::FileType type, QDir::Filter filter) {
#ifdef Q_OS_WIN
		constexpr bool allowed = false;
#else
		constexpr bool allowed = true;
#endif
		return allowed && !name.contains(QLatin1Char('/')) ? findEntry(dir, name, type, filter) : QString();
	}
}

QString FileFinder::Find(const QDir& dir, const QString& filename, FileFinder::FileType type, QDir::Filter filter) {
	if (!hasFolders(filename)) {
		return findEntry(dir, filename, type, filter);
	}
	const QString found = findOwnName(dir, filename, type, filter);
	return found.isEmpty() ? findPath(dir.absolutePath(), SplitPath(filename), type, filter) : found;
}

QString FileFinder::Find(const QDir& baseDir, const QString& subDir, const QString& filename, FileType type, QDir::Filter filter) {
	const QString dir = findFolder(baseDir.absolutePath(), subDir);
	if (!hasFolders(filename)) {
		return dir.isEmpty() ? QString() : findEntry(QDir(dir), filename, type, filter);
	}
	const QString found = dir.isEmpty() ? QString() : findOwnName(QDir(dir), filename, type, filter);
	// from the base: ..\Picture\Sky leaves the folder, as in the Player
	return found.isEmpty() ? findPath(baseDir.absolutePath(), SplitPath(subDir + QLatin1Char('/') + filename), type, filter) : found;
}

void FileFinder::ForgetListings() {
	QMutexLocker locker(&listingsMutex);
	listings.clear();
}

QStringList FileFinder::SplitPath(const QString& path) {
	QStringList parts;
	for (const QString& part : QString(path).replace(Separator, QLatin1Char('/')).split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
		if (part == QLatin1String("..")) {
			if (!parts.isEmpty()) {
				parts.removeLast();
			}
		} else if (part != QLatin1String(".")) {
			parts << part;
		}
	}
	return parts;
}

QString FileFinder::ShownName(const QString& name) {
#ifdef Q_OS_WIN
	return name;
#else
	return QString(name).replace(Separator, QLatin1Char('/'));
#endif
}

QString FileFinder::StoredName(const QString& text) {
	return QString(text).replace(QLatin1Char('/'), Separator);
}

QString FileFinder::ResourceKey(const QString& name) {
	return name.toLower().replace(Separator, QLatin1Char('/'));
}

FileFinder::Resources FileFinder::ListResources(const QStringList& folders, const QStringList& extensions) {
	// a view lists its folders again after files came or went: the lookups
	// that follow read them again too
	ForgetListings();
	Resources found;
	QHash<QString, qsizetype> files;
	QSet<QString> subfolders;
	for (int source = 0; source < folders.size(); ++source) {
		if (folders[source].isEmpty()) {
			continue;
		}
		// the folder, then its subfolders as they are met: "", "heroes\", "heroes\old\"
		QStringList names{QString()};
		QStringList paths{folders[source]};
		while (!paths.isEmpty()) {
			const QString prefix = names.takeFirst();
			for (const QFileInfo& info : QDir(paths.takeFirst()).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
				if (info.isDir()) {
					// not the links: a loop would not end, and the export leaves them out
					if (info.isSymLink()) {
						continue;
					}
					const QString name = prefix + info.fileName();
					names << name + Separator;
					paths << info.absoluteFilePath();
					if (const QString key = ResourceKey(name); !subfolders.contains(key)) {
						subfolders.insert(key);
						found.folders.append({ name, info, source, 0 });
					}
					continue;
				}
				const int rank = info.suffix().isEmpty() ? -1 : static_cast<int>(extensions.indexOf(QLatin1Char('.') + info.suffix().toLower()));
				if (rank < 0) {
					continue;
				}
				const Resource file{ prefix + info.completeBaseName(), info, source, rank };
				const QString key = ResourceKey(file.name);
				const auto it = files.constFind(key);
				if (it == files.constEnd()) {
					files.insert(key, found.files.size());
					found.files.append(file);
				} else if (found.files[*it].source == source && rank < found.files[*it].rank) {
					found.files[*it] = file;
				}
			}
		}
	}
	return found;
}

FileFinder::ProjectType FileFinder::GetProjectType(const QDir& directory) {
	if (IsRPG2kProject(directory)) {
		return ProjectType::Legacy;
	} else if (IsEasyRpgProject(directory)) {
		return ProjectType::EasyRpg;
	}
	return ProjectType::None;
}

bool FileFinder::IsRPG2kProject(const QDir& directory) {
	return Find(directory, RM_DB).length() > 0 && Find(directory, RM_MT).length() > 0;
}

bool FileFinder::IsEasyRpgProject(const QDir& directory) {
	return Find(directory, EASY_DB).length() > 0 && Find(directory, EASY_MT).length() > 0;
}

QString FileFinder::CombinePath(const QString& path1, const QString& path2) {
	return path1 + QDir::separator() + path2;
}

bool FileFinder::ReplaceFile(const QString& from, const QString& to, QString* error) {
	// a file written by the Editor: looked up next
	ForgetListings();
	const std::filesystem::path source(from.toStdU16String());
	const std::filesystem::path target(to.toStdU16String());
	std::error_code ec;
	for (int attempt = 0;; ++attempt) {
		std::filesystem::rename(source, target, ec);
		if (!ec) {
			return true;
		}
#ifdef Q_OS_WIN
		// ERROR_ACCESS_DENIED, ERROR_SHARING_VIOLATION: often another program
		// reading one of the files for a moment
		if ((ec.value() == 5 || ec.value() == 32) && attempt < 20) {
			QThread::msleep(50);
			continue;
		}
#endif
		break;
	}
	if (error) {
		// in the system's language and code page
		*error = QString::fromLocal8Bit(ec.message()).trimmed();
	}
	return false;
}

QStringList FileFinder::GetFiltersForType(FileType type) {
	switch (type) {
		case FileType::Default:
			return {""};
		case FileType::Image:
			return {".bmp", ".png", ".xyz"};
		case FileType::Sound:
			return {".opus", ".oga", ".ogg", ".wav", ".mp3"};
		case FileType::Music:
			return {".opus", ".oga", ".ogg", ".wav", ".mid", ".midi", ".mp3"};
		case FileType::Video:
			return {".webm", ".mp4", ".avi"};
		case FileType::Font:
			return {".ttf", ".ttc", ".otf", ".fon"};
		default:
			assert(false);
			break;
	}

	return {};
}
