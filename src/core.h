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

#include "defines.h"

#ifdef Q_OS_WIN
#define PLAYER "Player.exe"
#else
#define PLAYER "easyrpg-player"
#endif

#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <memory>
#include <utility>
#include <vector>
#include <lcf/rpg/event.h>
#include "model/autotile.h"
#include "model/editor_state.h"
#include "model/project.h"
#include "model/project_watcher.h"
#include "render/chipset_tiles.h"

/**
 * The project open and what the whole Editor shares: its paths, the QML
 * engine, the editing state (EditorState) and the tiles of the chipset of
 * the map edited (ChipsetTiles).
 */
class Core : public QObject
{
	Q_OBJECT

public:
	// the layers and tools of the editing state, in EditorState
	using Layer = EditorState::Layer;
	using enum EditorState::Layer;
	using Tool = EditorState::Tool;
	using enum EditorState::Tool;

	Core();

	static Core* getCore();

	void LoadChipset(int n_chipsetid);
	/** The tiles of a chipset of the project: those loaded when it is the
	 *  same chipset, else new ones that Core does not keep (map previews) */
	std::shared_ptr<const ChipsetTiles> loadChipsetTiles(int chipset_id);

	int tileSize();
	void setTileSize(int tileSize);

	/**
	 * The RTP folders of the project open, in the order its files are
	 * looked for in them (EditorSettings::rtpSearchPath): the one it uses,
	 * then the others of the Settings; without a project, those of the Settings
	 */
	const QStringList& rtpDirs() const;
	/** A file of the RTP (dir: CharSet...), from the first RTP folder that has it; empty if none */
	QString findRtpFile(const QString& dir, const QString& filename, FileFinder::FileType type = FileFinder::FileType::Default) const;
	/**
	 * A file of the RTP in the folders rtps, in their order; else under the
	 * name another RTP gives it (RtpNames: Actor1 of the English RPG Maker
	 * 2000 RTP is hero1 of an English 2003 one), as EasyRPG Player finds it
	 */
	static QString findInRtp(const QStringList& rtps, const QString& dir, const QString& filename,
		FileFinder::FileType type = FileFinder::FileType::Default);

	QString defDir() const;
	void setDefDir(const QString &defDir);

	/** The layer, tool, tiles picked, clipboards and events of the map edited, shared by all maps */
	EditorState& editorState();

	std::shared_ptr<Project>& project();
	const std::shared_ptr<Project>& project() const;

	/** Reports project files changed by other programs */
	ProjectWatcher& watcher();


	/*
	 * Forwarders to the new homes of what Core did, for the callers that
	 * still go through core()
	 */

	// moved to Autotile (model/autotile.h)
	short translate(int terrain_id, int _code = 0, int _scode = 0) { return Autotile::translate(terrain_id, _code, _scode); }
	int translate(short tile_id) { return Autotile::translate(tile_id); }

	// moved to EditorState (model/editor_state.h)
	Layer layer() { return m_editorState.layer(); }
	void setLayer(const Layer &layer) { m_editorState.setLayer(layer); }
	Tool tool() { return m_editorState.tool(); }
	void setTool(const Tool &tool) { m_editorState.setTool(tool); }
	void setSelection(std::vector<short> n_sel, int n_w, int n_h) { m_editorState.setSelection(std::move(n_sel), n_w, n_h); }
	/** All drawing controls, including the inactive layers' brushes. */
	QVariantMap editingState() const { return m_editorState.editingState(); }
	void restoreEditingState(const QVariantMap& state) { m_editorState.restoreEditingState(state); }
	lcf::rpg::Event *currentMapEvent(int eventID) { return m_editorState.currentMapEvent(eventID); }
	void setCurrentMapEvents(QMap<int, lcf::rpg::Event *> *events) { m_editorState.setCurrentMapEvents(events); }
	/** The events of the map being edited, by id (nullptr without a map) */
	const QMap<int, lcf::rpg::Event *>* currentMapEvents() const { return m_editorState.currentMapEvents(); }

signals:
	void toolChanged();

	void layerChanged();

	/** The game open finds its RTP files in other folders: what shows
	 *  them reads them again */
	void rtpChanged();

private:
	const Project* m_chipsetProject = nullptr;
	int m_tileSize;
	QString m_defDir;
	// rtpDirs, read again when the settings, the project or its engine change
	mutable QStringList m_rtpDirs;
	mutable QString m_rtpProject;
	mutable bool m_rtpStale = true;
	EditorState m_editorState;
	std::shared_ptr<const ChipsetTiles> m_chipsetTiles;
	static Core *core_instance;
	std::shared_ptr<Project> m_project;
	ProjectWatcher m_watcher;
};

Core& core();
