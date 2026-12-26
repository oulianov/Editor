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

#include "file_picker_model.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <algorithm>
#include "common/audio_player.h"
#include "common/image_import.h"
#include "model/file_sort.h"
#include "model/resource_library.h"

FilePickerFolders::FilePickerFolders(QObject* parent) : QAbstractListModel(parent)
{
}

int FilePickerFolders::rowCount(const QModelIndex& parent) const
{
	return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant FilePickerFolders::data(const QModelIndex& index, int role) const
{
	if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
		return QVariant();
	}
	const Folder& folder = m_folders[m_rows[index.row()]];
	switch (role) {
	case Qt::DisplayRole:
		return QStringLiteral("%1 [%2]").arg(folder.path.section(FileFinder::Separator, -1)).arg(folder.files);
	case DepthRole:
		return folder.depth;
	case HasChildrenRole:
		return folder.children;
	case ExpandedRole:
		return folder.expanded;
	case RtpRole:
		return folder.rtp;
	default:
		return QVariant();
	}
}

QHash<int, QByteArray> FilePickerFolders::roleNames() const
{
	QHash<int, QByteArray> names = QAbstractListModel::roleNames();
	names.insert(DepthRole, "depth");
	names.insert(HasChildrenRole, "hasChildren");
	names.insert(ExpandedRole, "expanded");
	names.insert(RtpRole, "rtp");
	return names;
}

void FilePickerFolders::setFolders(const QString& name, QList<FileFinder::Resource> subfolders)
{
	// each after the one it is in, before the next one beside it
	FileSort().sort(subfolders.begin(), subfolders.end(),
		[](const FileFinder::Resource& folder) { return folder.name + FileFinder::Separator; },
		[](const FileFinder::Resource&) { return QString(); },
		[](const FileFinder::Resource&) { return 0; });
	m_folders = { Folder{ name, -1, 0, 0, false, true, !subfolders.isEmpty() } };
	m_index = { { QString(), 0 } };
	for (const FileFinder::Resource& folder : std::as_const(subfolders)) {
		const qsizetype in = folder.name.lastIndexOf(FileFinder::Separator);
		const int parent = m_index.value(FileFinder::ResourceKey(folder.name.left(std::max<qsizetype>(in, 0))));
		m_folders[parent].children = true;
		m_index.insert(FileFinder::ResourceKey(folder.name), static_cast<int>(m_folders.size()));
		m_folders.append({ folder.name, parent, m_folders[parent].depth + 1, 0, folder.source > 0 });
	}
	m_current = 0;
}

int FilePickerFolders::addFile(const QString& folder)
{
	const int found = m_index.value(FileFinder::ResourceKey(folder));
	for (int i = found; i >= 0; i = m_folders[i].parent) {
		++m_folders[i].files;
	}
	return found;
}

bool FilePickerFolders::isIn(int folder, int parent) const
{
	while (folder >= 0 && folder != parent) {
		folder = m_folders[folder].parent;
	}
	return folder >= 0;
}

bool FilePickerFolders::shows(int folder) const
{
	return isIn(folder, m_current);
}

void FilePickerFolders::show(int folder)
{
	m_current = folder;
	for (int i = m_folders[folder].parent; i >= 0; i = m_folders[i].parent) {
		m_folders[i].expanded = true;
	}
	updateRows();
}

void FilePickerFolders::updateRows()
{
	m_updating = true;
	beginResetModel();
	m_rows.clear();
	for (int i = 0; i < m_folders.size(); ++i) {
		const int parent = m_folders[i].parent;
		// in a folder expanded that is shown itself
		if (parent < 0 || (m_folders[parent].expanded && m_rows.contains(parent))) {
			m_rows.append(i);
		}
	}
	endResetModel();
	m_updating = false;
	emit currentRowChanged();
}

int FilePickerFolders::currentRow() const
{
	return static_cast<int>(m_rows.indexOf(m_current));
}

void FilePickerFolders::setCurrentRow(int row)
{
	if (m_updating || row < 0 || row >= m_rows.size() || m_rows[row] == m_current) {
		return;
	}
	m_current = m_rows[row];
	emit currentRowChanged();
}

void FilePickerFolders::setExpanded(int row, bool expanded)
{
	if (row < 0 || row >= m_rows.size()) {
		return;
	}
	const int folder = m_rows[row];
	if (!m_folders[folder].children || m_folders[folder].expanded == expanded) {
		return;
	}
	m_folders[folder].expanded = expanded;
	if (!expanded && isIn(m_current, folder)) {
		m_current = folder;
	}
	updateRows();
}

FilePickerModel::FilePickerModel(Preview preview, QObject* parent) :
	QAbstractListModel(parent), m_preview(preview), m_folders(new FilePickerFolders(this))
{
	connect(m_folders, &FilePickerFolders::currentRowChanged, this, &FilePickerModel::listFolder);
}

FilePickerModel::~FilePickerModel() = default;

int FilePickerModel::rowCount(const QModelIndex& parent) const
{
	return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QString FilePickerModel::fileName(const Entry& entry) const
{
	const QString name = entry.name.section(FileFinder::Separator, m_folders->m_folders[m_folders->m_current].depth);
	return FileFinder::ShownName(name) + QLatin1Char('.') + QFileInfo(entry.path).suffix();
}

QVariant FilePickerModel::data(const QModelIndex& index, int role) const
{
	if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
		return QVariant();
	}
	const Entry& entry = m_entries[m_rows[index.row()]];
	switch (role) {
	case Qt::DisplayRole:
		return entry.rtp ? QCoreApplication::translate("ResourceManagerDialog", "%1 (RTP)").arg(fileName(entry)) : fileName(entry);
	case Qt::ToolTipRole:
		return QDir::toNativeSeparators(entry.path);
	case NameRole:
		return entry.name;
	case FileNameRole:
		return fileName(entry);
	case PathRole:
		return entry.path;
	case RtpRole:
		return entry.rtp;
	default:
		return QVariant();
	}
}

QHash<int, QByteArray> FilePickerModel::roleNames() const
{
	QHash<int, QByteArray> names = QAbstractListModel::roleNames();
	names.insert(NameRole, "name");
	names.insert(FileNameRole, "fileName");
	names.insert(PathRole, "path");
	names.insert(RtpRole, "rtp");
	return names;
}

void FilePickerModel::open(const QString& folder, const QString& gamePath, const QStringList& rtpPaths, const QString& current)
{
	stop();
	m_folder = folder;
	const int known = ResourceLibraryModel::folderOf(folder);
	m_type = known >= 0 ? ResourceLibraryModel::folderType(known) : FileFinder::FileType::Image;

	// as ResourceLibraryModel lists them: the game's files hide the RTP's of
	// the same name; the folder whatever its case (Charset, CHARSET...)
	QStringList dirs;
	for (const QString& base : QStringList{ gamePath } + rtpPaths) {
		dirs << (base.isEmpty() ? QString() : FileFinder::Find(QDir(base), folder, FileFinder::FileType::Default, QDir::Dirs));
	}
	const FileFinder::Resources found = FileFinder::ListResources(dirs, ResourceLibraryModel::extensions(m_type));
	m_folders->setFolders(folder, found.folders);
	m_entries.clear();
	for (const FileFinder::Resource& file : found.files) {
		// the folder it is in, not its name: a file can have a \ of its own
		const QString in = QDir(dirs[file.source]).relativeFilePath(file.file.absolutePath());
		m_entries.append({ file.name, file.file.absoluteFilePath(), file.source > 0,
			m_folders->addFile(in == QLatin1String(".") ? QString() : in) });
	}

	// as RPG Maker lists them: the game's files, then the RTP's
	FileSort().sort(m_entries.begin(), m_entries.end(),
		[](const Entry& entry) { return entry.name; },
		[](const Entry& entry) { return QFileInfo(entry.path).suffix(); },
		[](const Entry& entry) { return entry.rtp ? 1 : 0; });
	// a file is always selected: the current one, else the first
	m_current = -1;
	const QString key = FileFinder::ResourceKey(current);
	for (int i = 0; i < m_entries.size() && m_current < 0 && !key.isEmpty(); ++i) {
		if (FileFinder::ResourceKey(m_entries[i].name) == key) {
			m_current = i;
		}
	}
	const int given = m_current;
	m_listed = -1;
	// listFolder: the files of its folder, the first one selected without it
	m_folders->show(given >= 0 ? m_entries[given].folder : 0);
	if (m_current == given) {
		updateCurrent();
	}
}

void FilePickerModel::listFolder()
{
	if (m_listed == m_folders->m_current) {
		// a folder was expanded or collapsed
		return;
	}
	m_listed = m_folders->m_current;
	const int before = m_current;
	m_listing = true;
	beginResetModel();
	m_rows.clear();
	for (int i = 0; i < m_entries.size(); ++i) {
		if (m_folders->shows(m_entries[i].folder)) {
			m_rows.append(i);
		}
	}
	if (!m_rows.contains(m_current)) {
		m_current = m_rows.isEmpty() ? -1 : m_rows.first();
	}
	endResetModel();
	m_listing = false;
	emit filesChanged();
	if (m_current != before) {
		// not chosen by its name: not played
		stop();
		updateCurrent();
	} else {
		// the same file, on another line
		emit currentChanged();
	}
}

void FilePickerModel::setCurrentRow(int row)
{
	if (m_listing || row < 0 || row >= m_rows.size() || m_rows[row] == m_current) {
		return;
	}
	m_current = m_rows[row];
	updateCurrent();
	// like RPG Maker: while listening, the file chosen is played
	if (playing()) {
		play();
	}
}

int FilePickerModel::currentRow() const
{
	return m_current < 0 ? -1 : static_cast<int>(m_rows.indexOf(m_current));
}

int FilePickerModel::rowOf(const QString& name) const
{
	const QString key = FileFinder::ResourceKey(name);
	for (int i = 0; i < m_rows.size() && !key.isEmpty(); ++i) {
		if (FileFinder::ResourceKey(m_entries[m_rows[i]].name) == key) {
			return i;
		}
	}
	return -1;
}

int FilePickerModel::rowStartingWith(const QString& text, int from) const
{
	const int count = m_rows.size();
	const QString key = FileFinder::ResourceKey(text);
	if (key.isEmpty() || count == 0) {
		return -1;
	}
	for (int i = 0; i < count; ++i) {
		const int row = (std::max(0, from) + i) % count;
		const Entry& entry = m_entries[m_rows[row]];
		if (FileFinder::ResourceKey(fileName(entry)).startsWith(key)
				|| QFileInfo(entry.path).fileName().startsWith(text, Qt::CaseInsensitive)) {
			return row;
		}
	}
	return -1;
}

QString FilePickerModel::currentName() const
{
	return m_current >= 0 ? m_entries[m_current].name : QString();
}

QString FilePickerModel::currentPath() const
{
	return m_current >= 0 ? m_entries[m_current].path : QString();
}

bool FilePickerModel::currentIsRtp() const
{
	return m_current >= 0 && m_entries[m_current].rtp;
}

void FilePickerModel::updateCurrent()
{
	m_info.clear();
	m_imageSize = QSize();
	const QString path = currentPath();
	if (!path.isEmpty()) {
		const QImage image = m_type == FileFinder::FileType::Image ? ImageImport::loadImage(path) : QImage();
		m_imageSize = image.size();
		m_info = ResourceLibraryModel::fileInfo(path, currentName(), currentIsRtp(), image).join(QLatin1Char('\n'));
	}
	emit currentChanged();
}

void FilePickerModel::setSpriteIndex(int index)
{
	if (index != m_index) {
		m_index = index;
		emit choiceChanged();
	}
}

void FilePickerModel::setDirection(int direction)
{
	direction = std::clamp(direction, 0, 3);
	if (direction != m_direction) {
		m_direction = direction;
		emit choiceChanged();
	}
}

void FilePickerModel::setPattern(int pattern)
{
	pattern = std::clamp(pattern, 0, 2);
	if (pattern != m_pattern) {
		m_pattern = pattern;
		emit choiceChanged();
	}
}

void FilePickerModel::setHue(int hue)
{
	hue = std::clamp(hue, 0, 359);
	if (hue != m_hue) {
		m_hue = hue;
		emit choiceChanged();
	}
}

void FilePickerModel::setFadeIn(int ms)
{
	ms = std::clamp(ms, 0, 10000);
	if (ms != m_fadeIn) {
		m_fadeIn = ms;
		emit choiceChanged();
	}
}

// the settings are heard at once
void FilePickerModel::setVolume(int volume)
{
	volume = std::clamp(volume, 0, 100);
	if (volume != m_volume) {
		m_volume = volume;
		if (m_player) {
			m_player->setVolume(volume);
		}
		emit choiceChanged();
	}
}

void FilePickerModel::setTempo(int tempo)
{
	tempo = std::clamp(tempo, 50, 150);
	if (tempo != m_tempo) {
		m_tempo = tempo;
		if (m_player) {
			m_player->setTempo(tempo);
		}
		emit choiceChanged();
	}
}

void FilePickerModel::setBalance(int balance)
{
	balance = std::clamp(balance, 0, 100);
	if (balance != m_balance) {
		m_balance = balance;
		if (m_player) {
			m_player->setBalance(balance);
		}
		emit choiceChanged();
	}
}

AudioPlayer* FilePickerModel::player()
{
	if (!m_player) {
		m_player = new AudioPlayer(this);
		connect(m_player, &AudioPlayer::stateChanged, this, [this](AudioPlayer::State state) {
			if (state == AudioPlayer::State::Stopped && m_player->errorString().isEmpty()) {
				m_playStatus.clear();
			}
			emit playingChanged();
		});
		connect(m_player, &AudioPlayer::errorOccurred, this, [this](const QString& message) {
			m_playStatus = message;
			emit playingChanged();
		});
	}
	return m_player;
}

void FilePickerModel::play()
{
	const QString path = currentPath();
	if (path.isEmpty() || !QFileInfo(path).isFile()) {
		m_playStatus = QCoreApplication::translate("PickerAudioWidget", "Choose a file to play.");
		emit playingChanged();
		return;
	}
	AudioPlayer* audio = player();
	audio->setVolume(m_volume);
	audio->setTempo(m_tempo);
	audio->setBalance(m_balance);
	const bool music = m_type == FileFinder::FileType::Music;
	audio->setFadeIn(music ? m_fadeIn : 0);
	audio->setLooping(music);
	if (audio->play(path)) {
		m_playStatus = QCoreApplication::translate("PickerAudioWidget", "Playing %1").arg(QFileInfo(path).fileName());
	}
	emit playingChanged();
}

void FilePickerModel::stop()
{
	if (m_player) {
		m_player->stop();
	}
}

bool FilePickerModel::playing() const
{
	return m_player && m_player->state() != AudioPlayer::State::Stopped;
}

void FilePickerModel::apply()
{
	emit applied();
}
