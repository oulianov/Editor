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

#include "chipset_canvas.h"
#include "common/dbstring.h"
#include "common/image_loader.h"
#include "core.h"
#include "defines.h"
#include "model/project.h"
#include "model/project_data.h"
#include "qmlbinding/database_entry.h"
#include "render/chipset_editor_painter.h"
#include <QPainter>
#include <QQuickWindow>
#include <algorithm>

ChipsetCanvas::ChipsetCanvas(QQuickItem* parent) : QQuickPaintedItem(parent)
{
	setAntialiasing(false);
	setSmooth(false);
	setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
	// the mark of the tile under the pointer is paler (in the Directions mode, its side yellow)
	setAcceptHoverEvents(true);
}

JsonView* ChipsetCanvas::entry() const
{
	return m_entry;
}

void ChipsetCanvas::setEntry(JsonView* entry)
{
	if (m_entry == entry) {
		return;
	}
	if (m_entry) {
		disconnect(m_entry, nullptr, this, nullptr);
	}
	m_entry = entry;
	if (entry) {
		connect(entry, &JsonView::valueChanged, this, &ChipsetCanvas::onDataChanged);
	}
	emit entryChanged();
	findChipset();
}

bool ChipsetCanvas::lowerLayer() const
{
	return m_editor.lowerLayer();
}

void ChipsetCanvas::setLowerLayer(bool lower)
{
	if (lower != m_editor.lowerLayer()) {
		m_editor.setLowerLayer(lower);
		emit lowerLayerChanged();
		render();
	}
}

int ChipsetCanvas::mode() const
{
	return static_cast<int>(m_editor.mode());
}

void ChipsetCanvas::setMode(int mode)
{
	if (mode != this->mode()) {
		m_editor.setMode(static_cast<ChipsetEditor::Mode>(mode));
		emit modeChanged();
		render();
	}
}

int ChipsetCanvas::terrainId() const
{
	return m_editor.terrainId();
}

void ChipsetCanvas::setTerrainId(int terrain_id)
{
	if (terrain_id != m_editor.terrainId()) {
		m_editor.setTerrainId(terrain_id);
		emit terrainIdChanged();
	}
}

QColor ChipsetCanvas::background() const
{
	return m_background;
}

void ChipsetCanvas::setBackground(const QColor& color)
{
	if (color != m_background) {
		m_background = color;
		emit backgroundChanged();
		render();
	}
}

qreal ChipsetCanvas::zoom() const
{
	return m_zoom;
}

void ChipsetCanvas::setZoom(qreal zoom)
{
	if (zoom > 0 && zoom != m_zoom) {
		m_zoom = zoom;
		emit zoomChanged();
		updateCell();
	}
}

qreal ChipsetCanvas::cellSize() const
{
	return m_cell / m_pixelRatio;
}

void ChipsetCanvas::updateCell()
{
	const qreal ratio = window() ? window()->effectiveDevicePixelRatio() : 1.0;
	const int cell = 16 * std::max(1, qRound(m_zoom * ratio));
	if (cell == m_cell && ratio == m_pixelRatio) {
		return;
	}
	m_cell = cell;
	m_pixelRatio = ratio;
	emit cellSizeChanged();
	render();
}

void ChipsetCanvas::itemChange(ItemChange change, const ItemChangeData& data)
{
	QQuickPaintedItem::itemChange(change, data);
	if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
		updateCell();
	}
}

void ChipsetCanvas::findChipset()
{
	const DatabaseEntry found = DatabaseEntry::of(m_entry);
	lcf::rpg::Chipset* chipset = nullptr;
	if (found.valid() && found.list == QLatin1String("chipsets")
			&& found.index < static_cast<int>(found.project->database().chipsets.size())) {
		chipset = &found.project->database().chipsets[static_cast<size_t>(found.index)];
	}
	m_editor.setChipset(chipset);
	loadGraphic();
	render();
}

void ChipsetCanvas::loadGraphic()
{
	const auto* chipset = m_editor.chipset();
	const QString name = chipset ? ToQString(chipset->chipset_name) : QString();
	const DatabaseEntry found = DatabaseEntry::of(m_entry);
	m_graphicName = name;
	m_graphic = QPixmap();
	if (name.isEmpty() || !found.project || !found.project->hasProject()) {
		return;
	}
	// the game's, else the RTP's
	m_graphic = ImageLoader::Load(found.project->project().findFile(CHIPSET, name, FileFinder::FileType::Image));
}

void ChipsetCanvas::render()
{
	if (!m_editor.chipset()) {
		m_rendered = QImage();
		setImplicitSize(ChipsetEditor::Columns * cellSize(), 0);
		update();
		return;
	}
	const QSize size = ChipsetEditorPainter::size(m_editor, m_cell);
	if (m_rendered.size() != size) {
		m_rendered = QImage(size, QImage::Format_ARGB32_Premultiplied);
	}
	m_rendered.fill(m_background);
	QPainter painter(&m_rendered);
	ChipsetEditorPainter::paint(painter, m_editor, m_graphic, m_cell);
	painter.end();
	setImplicitSize(size.width() / m_pixelRatio, size.height() / m_pixelRatio);
	update();
}

void ChipsetCanvas::renderTile(int tile)
{
	if (tile < 0 || m_rendered.isNull()) {
		return;
	}
	QPainter painter(&m_rendered);
	const QRect rect = ChipsetEditorPainter::tileRect(tile, m_cell);
	painter.fillRect(rect, m_background);
	ChipsetEditorPainter::paint(painter, m_editor, m_graphic, m_cell, tile);
	update();
}

void ChipsetCanvas::renderHover(int left)
{
	const int tile = m_editor.hover().tile;
	if (left != tile) {
		renderTile(left);
	}
	renderTile(tile);
}

void ChipsetCanvas::paint(QPainter* painter)
{
	if (!m_rendered.isNull()) {
		// pixel for pixel: the painter is in the pixels of the screen
		painter->drawImage(QRectF(0, 0, m_rendered.width() / m_pixelRatio, m_rendered.height() / m_pixelRatio), m_rendered);
	}
}

void ChipsetCanvas::onDataChanged(const QString& jsonPtr)
{
	if (m_editing) {
		return;
	}
	// the list moved (a paste, Array Size), the file chosen, a merge
	if (jsonPtr.isEmpty()) {
		findChipset();
	} else if (jsonPtr == QLatin1String("/chipset_name") && m_editor.chipset()
			&& ToQString(m_editor.chipset()->chipset_name) != m_graphicName) {
		loadGraphic();
		render();
	} else {
		render();
	}
}

void ChipsetCanvas::changed()
{
	// the views of the database hear it (the window's copy is modified)
	const DatabaseEntry found = DatabaseEntry::of(m_entry);
	m_editing = true;
	found.changed(m_editor.lowerLayer() ? QStringLiteral("passable_data_lower") : QStringLiteral("passable_data_upper"));
	if (m_editor.mode() == ChipsetEditor::Mode::Terrain) {
		found.changed(QStringLiteral("terrain_data"));
	}
	m_editing = false;
	render();
	emit edited();
}

void ChipsetCanvas::setUniformTerrain(int terrain_id)
{
	if (!m_editor.chipset()) {
		return;
	}
	m_editor.setUniformTerrain(terrain_id);
	const DatabaseEntry found = DatabaseEntry::of(m_entry);
	m_editing = true;
	found.changed(QStringLiteral("terrain_data"));
	m_editing = false;
	render();
	emit edited();
}

int ChipsetCanvas::flags(int index) const
{
	return m_editor.chipset() && index >= 0 && index < m_editor.tileCount() ? m_editor.flags(index) : 0;
}

int ChipsetCanvas::terrain(int index) const
{
	return m_editor.chipset() ? m_editor.terrain(index) : 0;
}

QPointF ChipsetCanvas::tilePoint(const QPointF& pos) const
{
	return pos / cellSize();
}

void ChipsetCanvas::mousePressEvent(QMouseEvent* event)
{
	forceActiveFocus(Qt::MouseFocusReason);
	const bool right_button = event->button() == Qt::RightButton;
	// the right button in the Terrain mode takes the terrain of the tile, as
	// RPG Maker does (the terrain list shows it), and changes nothing
	if (right_button && m_editor.mode() == ChipsetEditor::Mode::Terrain) {
		const int tile = m_editor.tileAt(tilePoint(event->position()));
		if (m_editor.editable(tile)) {
			emit terrainPicked(m_editor.terrain(tile));
		}
		event->accept();
		return;
	}
	// a drag paints: the scrolled view around does not take it to scroll
	setKeepMouseGrab(true);
	if (m_editor.press(tilePoint(event->position()), right_button)) {
		changed();
	}
	event->accept();
}

void ChipsetCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
	// a quick second click is a click too
	mousePressEvent(event);
}

void ChipsetCanvas::mouseMoveEvent(QMouseEvent* event)
{
	const QPointF pos = tilePoint(event->position());
	const int left = m_editor.hover().tile;
	const bool hover_changed = m_editor.hoverAt(pos);
	// dragging paints what the click did on the other tiles
	if (m_editor.dragging() && m_editor.drag(pos)) {
		changed();
	} else if (hover_changed) {
		renderHover(left);
	}
}

void ChipsetCanvas::mouseReleaseEvent(QMouseEvent* event)
{
	m_editor.release();
	setKeepMouseGrab(false);
	event->accept();
}

void ChipsetCanvas::mouseUngrabEvent()
{
	m_editor.release();
	setKeepMouseGrab(false);
}

void ChipsetCanvas::hoverMoveEvent(QHoverEvent* event)
{
	const int left = m_editor.hover().tile;
	if (m_editor.hoverAt(tilePoint(event->position()))) {
		renderHover(left);
	}
}

void ChipsetCanvas::hoverLeaveEvent(QHoverEvent*)
{
	const int left = m_editor.hover().tile;
	if (m_editor.clearHover()) {
		renderHover(left);
	}
}
