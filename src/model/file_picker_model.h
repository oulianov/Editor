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

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QSize>
#include <QString>
#include "common/filefinder.h"

class AudioPlayer;

/**
 * The folder a picker lists and its subfolders (of the game and of the
 * RTP), as the lines of a list indented by their depth, each with the
 * number of its files (those of its subfolders too: what the list of the
 * picker shows for it). The current one is the folder shown.
 */
class FilePickerFolders : public QAbstractListModel
{
	Q_OBJECT
	/** The line of the folder shown */
	Q_PROPERTY(int currentRow READ currentRow WRITE setCurrentRow NOTIFY currentRowChanged)

public:
	enum Role {
		/** 0: the folder of the game (DisplayRole: "heroes [12]") */
		DepthRole = Qt::UserRole + 1,
		HasChildrenRole,
		ExpandedRole,
		/** Only the RTP has it */
		RtpRole,
	};

	// QAbstractItemModel
	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
	QHash<int, QByteArray> roleNames() const override;

	int currentRow() const;
	void setCurrentRow(int row);
	/** Expands or collapses the folder of a line; one collapsed on the folder shown is shown instead */
	Q_INVOKABLE void setExpanded(int row, bool expanded);

signals:
	void currentRowChanged();

private:
	friend class FilePickerModel;
	explicit FilePickerFolders(QObject* parent);

	struct Folder {
		/** From the first one, as the names of the data ("heroes\old"); the first one: its own name */
		QString path;
		int parent = -1;
		int depth = 0;
		int files = 0;
		bool rtp = false;
		bool expanded = false;
		bool children = false;
	};

	/** The folder and its subfolders (FileFinder::ListResources), collapsed, the first one shown */
	void setFolders(const QString& name, QList<FileFinder::Resource> subfolders);
	/** One file more in a folder ("" the first one, "heroes\old"): the folder */
	int addFile(const QString& folder);
	/** Shows a folder, with the ones it is in expanded */
	void show(int folder);
	/** The folder is the one shown or in it */
	bool shows(int folder) const;
	bool isIn(int folder, int parent) const;
	void updateRows();

	/** A folder comes after the one it is in */
	QList<Folder> m_folders;
	/** By FileFinder::ResourceKey */
	QHash<QString, int> m_index;
	QList<int> m_rows;
	int m_current = 0;
	/** The lines are changing: the view's current line is not a choice */
	bool m_updating = false;
};

/**
 * A resource picker without its window (the "..." of a graphic, a music, a
 * movie): the files of a folder of the game and of the RTP, one per name
 * (the game's hide the RTP's, the extension the Player tries first wins),
 * the game's first, then the RTP's, as RPG Maker lists them, each sorted
 * as the file windows of the systems (natural, any case).
 *
 * The files of the subfolders too, named as the data does ("heroes\Alex",
 * FileFinder::Separator): the list shows those of the folder chosen in
 * folders, its own then its subfolders' by their path from it. It opens on
 * the folder of the current file.
 *
 * A file of the list is always selected: the current one, else the first
 * of the list (no file yet, or a missing one).
 *
 * It keeps what is chosen with the file (the part of the image, the
 * settings of a sound) and plays the music and sounds with those settings.
 */
class FilePickerModel : public QAbstractListModel
{
	Q_OBJECT
	/** The folder of the game listed (CharSet...) */
	Q_PROPERTY(QString folder READ folder NOTIFY filesChanged)
	/** The folder and its subfolders; the picker shows them when it has some */
	Q_PROPERTY(FilePickerFolders* folders READ folders CONSTANT)
	Q_PROPERTY(bool hasSubfolders READ hasSubfolders NOTIFY filesChanged)
	Q_PROPERTY(Preview preview READ preview CONSTANT)
	Q_PROPERTY(int currentRow READ currentRow WRITE setCurrentRow NOTIFY currentChanged)
	/** The file selected as the data names it: without its extension, after its subfolders; empty when none */
	Q_PROPERTY(QString currentName READ currentName NOTIFY currentChanged)
	Q_PROPERTY(QString currentPath READ currentPath NOTIFY currentChanged)
	Q_PROPERTY(bool currentIsRtp READ currentIsRtp NOTIFY currentChanged)
	/** What the file selected is, line by line (ResourceLibraryModel::fileInfo) */
	Q_PROPERTY(QString info READ info NOTIFY currentChanged)
	/** The size of the image selected (empty: none, or not an image) */
	Q_PROPERTY(QSize imageSize READ imageSize NOTIFY currentChanged)

	// what is chosen with the file
	/** The character of a CharSet (0 to 7), the face of a FaceSet (0 to 15) */
	Q_PROPERTY(int spriteIndex READ spriteIndex WRITE setSpriteIndex NOTIFY choiceChanged)
	/** 0 up, 1 right, 2 down, 3 left */
	Q_PROPERTY(int direction READ direction WRITE setDirection NOTIFY choiceChanged)
	/** 0 left, 1 middle, 2 right */
	Q_PROPERTY(int pattern READ pattern WRITE setPattern NOTIFY choiceChanged)
	/** The color alteration of a monster, 0 to 359 degrees */
	Q_PROPERTY(int hue READ hue WRITE setHue NOTIFY choiceChanged)
	/** Of a music, in milliseconds */
	Q_PROPERTY(int fadeIn READ fadeIn WRITE setFadeIn NOTIFY choiceChanged)
	Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY choiceChanged)
	Q_PROPERTY(int tempo READ tempo WRITE setTempo NOTIFY choiceChanged)
	Q_PROPERTY(int balance READ balance WRITE setBalance NOTIFY choiceChanged)

	/** The music or sound selected is being played */
	Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
	/** What the player says: the file played, or why it cannot */
	Q_PROPERTY(QString playStatus READ playStatus NOTIFY playingChanged)

public:
	/** What the picker shows of the file selected, besides its name */
	enum class Preview {
		/** The whole image (backdrops, chipsets, animations...) */
		Image,
		/** A character of a CharSet: index */
		CharSet,
		/** A pose of a character of a CharSet: index, direction and pattern */
		CharSetPose,
		/** A face of a FaceSet: index */
		FaceSet,
		/** A monster, with its hue */
		Monster,
		/** Played: fade-in, volume, tempo, balance */
		Music,
		/** Played: volume, tempo, balance */
		Sound,
		/** Nothing (movies) */
		None,
	};
	Q_ENUM(Preview)

	enum Role {
		/** As the data names it ("Actor1", "heroes\Alex") */
		NameRole = Qt::UserRole + 1,
		/** From the folder shown, with its extension ("Actor1.png"; DisplayRole: "Actor1.png (RTP)" for the RTP's) */
		FileNameRole,
		PathRole,
		/** A file of the RTP, not of the game */
		RtpRole,
	};

	explicit FilePickerModel(Preview preview = Preview::Image, QObject* parent = nullptr);
	~FilePickerModel() override;

	// QAbstractItemModel
	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
	QHash<int, QByteArray> roleNames() const override;

	/**
	 * Lists a folder and selects a file (by its name, any case), else the
	 * first file of the list
	 *
	 * @param folder The folder of the game (CharSet...), which says the kind of files
	 * @param gamePath The folder of the game (empty: none)
	 * @param rtpPaths The RTP folders, in order: the first one having a file gives it
	 * @param current The file of the data
	 */
	void open(const QString& folder, const QString& gamePath, const QStringList& rtpPaths, const QString& current);

	QString folder() const { return m_folder; }
	FilePickerFolders* folders() const { return m_folders; }
	bool hasSubfolders() const { return m_folders->m_folders.size() > 1; }
	Preview preview() const { return m_preview; }
	/** The kind of files listed (from the folder) */
	FileFinder::FileType fileType() const { return m_type; }

	int currentRow() const;
	void setCurrentRow(int row);
	/** The row of a file (any case), -1 when it is not listed */
	Q_INVOKABLE int rowOf(const QString& name) const;
	/** The first row from the row from on (wrapping) whose file starts with text (any case), its path
	 *  from the folder shown or its own name; -1 when none */
	Q_INVOKABLE int rowStartingWith(const QString& text, int from) const;
	QString currentName() const;
	QString currentPath() const;
	bool currentIsRtp() const;
	QString info() const { return m_info; }
	QSize imageSize() const { return m_imageSize; }

	int spriteIndex() const { return m_index; }
	void setSpriteIndex(int index);
	int direction() const { return m_direction; }
	void setDirection(int direction);
	int pattern() const { return m_pattern; }
	void setPattern(int pattern);
	int hue() const { return m_hue; }
	void setHue(int hue);
	int fadeIn() const { return m_fadeIn; }
	void setFadeIn(int ms);
	int volume() const { return m_volume; }
	void setVolume(int volume);
	int tempo() const { return m_tempo; }
	void setTempo(int tempo);
	int balance() const { return m_balance; }
	void setBalance(int balance);

	/** Plays the music or sound selected with the settings chosen */
	Q_INVOKABLE void play();
	Q_INVOKABLE void stop();
	bool playing() const;
	QString playStatus() const { return m_playStatus; }

	/** Apply: the choice is given to the data, the picker stays (applied) */
	Q_INVOKABLE void apply();

signals:
	void filesChanged();
	void currentChanged();
	void choiceChanged();
	void playingChanged();
	/** Apply was pressed */
	void applied();

private:
	struct Entry {
		QString name;
		QString path;
		bool rtp = false;
		/** In m_folders */
		int folder = 0;
	};

	/** With its extension, from the folder shown, as it is shown (FileFinder::ShownName) */
	QString fileName(const Entry& entry) const;
	/** The files of the folder shown: the same one selected, else the first */
	void listFolder();
	void updateCurrent();
	AudioPlayer* player();

	Preview m_preview;
	FileFinder::FileType m_type = FileFinder::FileType::Image;
	QString m_folder;
	FilePickerFolders* m_folders;
	/** Every file; the rows: those of the folder shown */
	QList<Entry> m_entries;
	QList<int> m_rows;
	/** In m_entries */
	int m_current = -1;
	/** The folder the rows are of, in m_folders */
	int m_listed = -1;
	/** The rows are changing: the view's current line is not a choice */
	bool m_listing = false;
	QString m_info;
	QSize m_imageSize;

	int m_index = 0;
	int m_direction = 2;
	int m_pattern = 1;
	int m_hue = 0;
	int m_fadeIn = 0;
	int m_volume = 100;
	int m_tempo = 100;
	int m_balance = 50;

	/** Made when something is played first */
	AudioPlayer* m_player = nullptr;
	QString m_playStatus;
};
