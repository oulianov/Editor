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

#include "core.h"
#include "common/rtp_names.h"
#include "common/editor_settings.h"
#include "common/soundfont.h"
#include "model/game_setup.h"
#include <QDir>

//define static member
Core *Core::core_instance = nullptr;

Core& core() {
	return *Core::getCore();
}

namespace {

// The chipset of this id in the database, an empty one (ID 0) when there is none
lcf::rpg::Chipset findChipset(const Project& project, int chipset_id)
{
	for (auto & chipset : project.database().chipsets)
		if (chipset.ID == chipset_id)
			return chipset;
	return lcf::rpg::Chipset();
}

}

Core::Core() :
	m_chipsetTiles(std::make_shared<const ChipsetTiles>())
{
	m_tileSize = 16;
	Soundfonts::setProjectFolderSource([this] {
		return m_project ? m_project->projectDir().absolutePath() : QString();
	});
	// the callers connect to Core
	connect(&m_editorState, &EditorState::toolChanged, this, &Core::toolChanged);
	connect(&m_editorState, &EditorState::layerChanged, this, &Core::layerChanged);
	// the RTP folders chosen again (rtpDirs); another folder for the game
	// open (Project Settings, On This Computer): the images found there are
	// read again, the chipset at once, then the maps shown (rtpChanged)
	connect(&EditorSettings::instance(), &EditorSettings::changed, this, [this] {
		const QStringList before = m_rtpDirs;
		m_rtpStale = true;
		if (!m_project || rtpDirs() == before)
			return;
		if (m_chipsetProject == m_project.get())
			m_chipsetTiles = ChipsetTiles::load(*m_project, m_chipsetTiles->chipset(), tileSize());
		emit rtpChanged();
	});
}

Core *Core::getCore()
{
	if (!core_instance) {
		core_instance = new Core();
	}
	return core_instance;
}

void Core::LoadChipset(int n_chipsetid)
{
	const lcf::rpg::Chipset n_chipset = findChipset(*project(), n_chipsetid);
	// Compare the whole chipset, not its id: a database reloaded from disk
	// can have changed its image or terrain
	if (n_chipset == m_chipsetTiles->chipset() && m_chipsetProject == project().get())
		return;
	m_chipsetProject = project().get();
	// unknown chipset: no tiles, not those of the previous one
	m_chipsetTiles = ChipsetTiles::load(*project(), n_chipset, tileSize());
}

std::shared_ptr<const ChipsetTiles> Core::loadChipsetTiles(int chipset_id)
{
	// without a project, the tiles there are
	if (!project())
		return m_chipsetTiles;
	const lcf::rpg::Chipset chipset = findChipset(*project(), chipset_id);
	if (chipset == m_chipsetTiles->chipset() && m_chipsetProject == project().get())
		return m_chipsetTiles;
	return ChipsetTiles::load(*project(), chipset, tileSize());
}

int Core::tileSize()
{
	return m_tileSize;
}

void Core::setTileSize(int tile_size)
{
	m_tileSize = tile_size;
}

const QStringList& Core::rtpDirs() const
{
	// the game's folder and engine (2003 in a database of RPG Maker 2003)
	const Project* project = m_project.get();
	const int engine = project ? GameSetup::instance().engine() : 2000;
	const QString key = project ? project->projectDir().absolutePath() + QLatin1Char('|') + QString::number(engine) : QString();
	if (m_rtpStale || key != m_rtpProject) {
		m_rtpDirs = EditorSettings::instance().rtpSearchPath(project ? project->projectDir().absolutePath() : QString(), engine);
		m_rtpProject = key;
		m_rtpStale = false;
	}
	return m_rtpDirs;
}

QString Core::findRtpFile(const QString& dir, const QString& filename, FileFinder::FileType type) const
{
	return findInRtp(rtpDirs(), dir, filename, type);
}

QString Core::findInRtp(const QStringList& rtps, const QString& dir, const QString& filename, FileFinder::FileType type)
{
	for (const QString& rtp : rtps) {
		const QString found = FileFinder::Find(QDir(rtp), dir, filename, type);
		if (!found.isEmpty())
			return found;
	}
	// named as in another RTP (the new projects: as in the English RPG Maker
	// 2000 one and the EasyRPG RTP): as these folders name it, as the Player finds it
	if (rtps.isEmpty())
		return QString();
	for (const QString& other : RtpNames::alternatives(dir, filename)) {
		for (const QString& rtp : rtps) {
			const QString found = FileFinder::Find(QDir(rtp), dir, other, type);
			if (!found.isEmpty())
				return found;
		}
	}
	return QString();
}

QString Core::defDir() const
{
	return m_defDir;
}

void Core::setDefDir(const QString &defDir)
{
	m_defDir = defDir + (defDir.endsWith('/') ? "" : "/");
}

std::shared_ptr<Project>& Core::project() {
	return m_project;
}

const std::shared_ptr<Project>& Core::project() const {
	return m_project;
}

ProjectWatcher& Core::watcher() {
	return m_watcher;
}

EditorState& Core::editorState()
{
	return m_editorState;
}
