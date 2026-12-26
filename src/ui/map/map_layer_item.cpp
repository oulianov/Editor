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

#include "map_layer_item.h"
#include <QMatrix4x4>
#include <QPainter>
#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGImageNode>
#include <QSGOpacityNode>
#include <QSGRendererInterface>
#include <QSGTexture>
#include <QSGTextureMaterial>
#include <QSGTransformNode>
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <utility>
#include "core.h"
#include "map_item_support.h"
#include "map_texture_cache.h"
#include "model/project.h"

namespace {

// Past this many moving cells in sight, too small to see them move, the
// software scene graph, which paints its chunks again for each frame, stops
// animating them
constexpr size_t MaxMovingCells = 40000;

constexpr int CellsPerChunk = MapLayerView::ChunkSize * MapLayerView::ChunkSize;

// The nodes of a chunk of a layer, and what they show
struct Chunk
{
	QSGNode* node = nullptr;
	// the tiles drawn, row by row, -1 past the edge of the map
	std::vector<short> ids;
	// the scene graph: the quads of each sheet of the atlas
	std::array<QSGGeometryNode*, TileAtlas::SheetCount> sheets{};
	// the software one: the chunk painted, and the cells that move in it
	QSGImageNode* image = nullptr;
	QImage pixels;
	std::vector<int> moving;
	bool water = false;
	bool animated = false;
	int waterFrame = 0;
	int tileFrame = 0;
};

// The node of the view: the zoom, and a node for each layer holding the
// chunks in sight. It holds the textures of the atlas, shared with the
// other views of the window (MapTextureCache), released with it on the
// thread of the scene graph.
class MapLayerNode : public QSGTransformNode
{
public:
	explicit MapLayerNode(QQuickWindow* window) :
		// no custom geometry there: an image per chunk
		software(!QSGRendererInterface::isApiRhiBased(window->rendererInterface()->graphicsApi())),
		m_window(window)
	{
		for (QSGOpacityNode*& layer : layers) {
			layer = new QSGOpacityNode();
			appendChildNode(layer);
		}
	}

	/** The tiles drawn, darkened or not: false when they are those already,
	 *  else the chunks are to be made again */
	bool setTiles(const std::shared_ptr<const TileAtlas>& atlas, bool darkened);
	/** Software: the chunks painted at the pixels shown for a tile, a power
	 *  of two below the tile's (a map seen whole needs no more); false as
	 *  setTiles */
	bool setShownPixels(qreal pixels);
	/** Drops every chunk */
	void resetChunks(const QSize& map_cells);
	/** The tiles of a chunk put in its nodes, made when it has none */
	void build(Chunk& chunk, int layer, int cx, int cy);
	/** The frame shown put in a chunk made for another one; the software
	 *  scene graph paints it again, unless too many cells move */
	void showFrame(Chunk& chunk, bool repaint);

	const bool software;
	std::array<QSGOpacityNode*, 2> layers{};
	std::array<std::vector<Chunk>, 2> chunks;
	QSize cells;
	int columns = 0;
	int rows = 0;
	// the frames shown
	int waterFrame = 0;
	int tileFrame = 0;

private:
	void paintTile(QPainter& painter, short id, int index) const;
	void paintImage(Chunk& chunk, int cx, int cy);
	void makeQuads(Chunk& chunk, int cx, int cy);
	QSGTexture* texture(TileAtlas::Sheet sheet) const;

	QQuickWindow* m_window;
	std::shared_ptr<const TileAtlas> m_atlas;
	// the textures are those of the darkened images
	bool m_darkened = false;
	std::array<std::vector<std::shared_ptr<QSGTexture>>, TileAtlas::SheetCount> m_textures;
	// software: the pixels of a cell in the images of the chunks
	int m_paintCell = 0;
};

bool MapLayerNode::setTiles(const std::shared_ptr<const TileAtlas>& atlas, bool darkened)
{
	if (atlas == m_atlas && darkened == m_darkened)
		return false;
	m_atlas = atlas;
	m_darkened = darkened;
	if (software)
		return true;
	// one per sheet and frame
	for (int s = 0; s < TileAtlas::SheetCount; s++) {
		const auto sheet = static_cast<TileAtlas::Sheet>(s);
		auto& frames = m_textures[static_cast<size_t>(s)];
		frames.clear();
		for (int frame = 0; frame < TileAtlas::frameCount(sheet); frame++)
			frames.push_back(MapTextureCache::texture(m_window, darkened ? atlas->darkImage(sheet, frame) : atlas->image(sheet, frame)));
	}
	return true;
}

bool MapLayerNode::setShownPixels(qreal pixels)
{
	if (!software)
		return false;
	int cell = m_atlas->tileSize();
	while (cell % 2 == 0 && cell / 2 >= pixels)
		cell /= 2;
	return std::exchange(m_paintCell, cell) != cell;
}

void MapLayerNode::resetChunks(const QSize& map_cells)
{
	cells = map_cells;
	columns = (cells.width() + MapLayerView::ChunkSize - 1) / MapLayerView::ChunkSize;
	rows = (cells.height() + MapLayerView::ChunkSize - 1) / MapLayerView::ChunkSize;
	for (auto& layer : chunks) {
		for (Chunk& chunk : layer)
			delete chunk.node;
		layer.assign(static_cast<size_t>(columns * rows), Chunk());
	}
}

void MapLayerNode::build(Chunk& chunk, int layer, int cx, int cy)
{
	// a chunk joins the tree complete: the software renderer places the
	// nodes as they are added, from the state of their parent
	const bool added = !chunk.node;
	if (added)
		chunk.node = new QSGNode();
	chunk.water = false;
	chunk.animated = false;
	chunk.moving.clear();
	chunk.waterFrame = waterFrame;
	chunk.tileFrame = tileFrame;
	for (int i = 0; i < CellsPerChunk; i++) {
		const short id = chunk.ids[static_cast<size_t>(i)];
		if (m_atlas->isEmpty(id))
			continue;
		const TileAtlas::Sheet sheet = TileAtlas::sheet(id);
		chunk.water = chunk.water || sheet == TileAtlas::Water;
		chunk.animated = chunk.animated || sheet == TileAtlas::Animated;
		if (sheet != TileAtlas::Still)
			chunk.moving.push_back(i);
	}
	if (software)
		paintImage(chunk, cx, cy);
	else
		makeQuads(chunk, cx, cy);
	if (added)
		layers[static_cast<size_t>(layer)]->appendChildNode(chunk.node);
}

void MapLayerNode::paintTile(QPainter& painter, short id, int index) const
{
	const TileAtlas::Sheet sheet = TileAtlas::sheet(id);
	const int frame = TileAtlas::frame(sheet, waterFrame, tileFrame);
	const QRect dest((index % MapLayerView::ChunkSize) * m_paintCell, (index / MapLayerView::ChunkSize) * m_paintCell,
		m_paintCell, m_paintCell);
	painter.drawImage(dest, m_darkened ? m_atlas->darkImage(sheet, frame) : m_atlas->image(sheet, frame), m_atlas->rect(id));
}

// software: the chunk as an image
void MapLayerNode::paintImage(Chunk& chunk, int cx, int cy)
{
	const int tile_size = m_atlas->tileSize();
	const int w = std::min(MapLayerView::ChunkSize, cells.width() - cx * MapLayerView::ChunkSize);
	const int h = std::min(MapLayerView::ChunkSize, cells.height() - cy * MapLayerView::ChunkSize);
	chunk.pixels = QImage(w * m_paintCell, h * m_paintCell, QImage::Format_ARGB32_Premultiplied);
	chunk.pixels.fill(Qt::transparent);
	QPainter painter(&chunk.pixels);
	for (int i = 0; i < CellsPerChunk; i++) {
		const short id = chunk.ids[static_cast<size_t>(i)];
		if (!m_atlas->isEmpty(id))
			paintTile(painter, id, i);
	}
	painter.end();
	const bool added = !chunk.image;
	if (added) {
		chunk.image = m_window->createImageNode();
		chunk.image->setFiltering(QSGTexture::Nearest);
		chunk.image->setOwnsTexture(true);
	}
	chunk.image->setTexture(m_window->createTextureFromImage(chunk.pixels));
	chunk.image->setRect(QRectF(cx * MapLayerView::ChunkSize * tile_size, cy * MapLayerView::ChunkSize * tile_size,
		w * tile_size, h * tile_size));
	chunk.image->setSourceRect(QRectF(chunk.pixels.rect()));
	if (added)
		chunk.node->appendChildNode(chunk.image);
}

// a quad per tile, in the sheet of its tile
void MapLayerNode::makeQuads(Chunk& chunk, int cx, int cy)
{
	const int tile_size = m_atlas->tileSize();
	std::array<int, TileAtlas::SheetCount> quads{};
	for (short id : chunk.ids)
		if (!m_atlas->isEmpty(id))
			quads[TileAtlas::sheet(id)]++;
	for (int s = 0; s < TileAtlas::SheetCount; s++) {
		const auto sheet = static_cast<TileAtlas::Sheet>(s);
		QSGGeometryNode*& node = chunk.sheets[static_cast<size_t>(s)];
		const int count = quads[static_cast<size_t>(s)];
		if (count == 0) {
			delete node;
			node = nullptr;
			continue;
		}
		const bool added = !node;
		if (added) {
			node = new QSGGeometryNode();
			auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 0, 0, QSGGeometry::UnsignedShortType);
			geometry->setDrawingMode(QSGGeometry::DrawTriangles);
			node->setGeometry(geometry);
			node->setFlag(QSGNode::OwnsGeometry);
			auto* material = new QSGTextureMaterial();
			// pixel art: no smoothing, no mipmaps
			material->setFiltering(QSGTexture::Nearest);
			material->setMipmapFiltering(QSGTexture::None);
			node->setMaterial(material);
			node->setFlag(QSGNode::OwnsMaterial);
		}
		QSGGeometry* geometry = node->geometry();
		geometry->allocate(count * 4, count * 6);
		QSGGeometry::TexturedPoint2D* vertices = geometry->vertexDataAsTexturedPoint2D();
		quint16* indices = geometry->indexDataAsUShort();
		int quad = 0;
		for (int i = 0; i < CellsPerChunk; i++) {
			const short id = chunk.ids[static_cast<size_t>(i)];
			if (m_atlas->isEmpty(id) || TileAtlas::sheet(id) != sheet)
				continue;
			const float x = static_cast<float>((cx * MapLayerView::ChunkSize + i % MapLayerView::ChunkSize) * tile_size);
			const float y = static_cast<float>((cy * MapLayerView::ChunkSize + i / MapLayerView::ChunkSize) * tile_size);
			const float size = static_cast<float>(tile_size);
			const QRectF t = m_atlas->textureRect(id);
			QSGGeometry::TexturedPoint2D* v = vertices + quad * 4;
			v[0].set(x, y, static_cast<float>(t.left()), static_cast<float>(t.top()));
			v[1].set(x + size, y, static_cast<float>(t.right()), static_cast<float>(t.top()));
			v[2].set(x, y + size, static_cast<float>(t.left()), static_cast<float>(t.bottom()));
			v[3].set(x + size, y + size, static_cast<float>(t.right()), static_cast<float>(t.bottom()));
			quint16* index = indices + quad * 6;
			const auto base = static_cast<quint16>(quad * 4);
			index[0] = base;
			index[1] = static_cast<quint16>(base + 1);
			index[2] = static_cast<quint16>(base + 2);
			index[3] = static_cast<quint16>(base + 2);
			index[4] = static_cast<quint16>(base + 1);
			index[5] = static_cast<quint16>(base + 3);
			quad++;
		}
		static_cast<QSGTextureMaterial*>(node->material())->setTexture(texture(sheet));
		if (added)
			chunk.node->appendChildNode(node);
		else
			node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
	}
}

// the texture of a sheet in the frame shown
QSGTexture* MapLayerNode::texture(TileAtlas::Sheet sheet) const
{
	return m_textures[static_cast<size_t>(sheet)][static_cast<size_t>(TileAtlas::frame(sheet, waterFrame, tileFrame))].get();
}

void MapLayerNode::showFrame(Chunk& chunk, bool repaint)
{
	const bool water = chunk.water && chunk.waterFrame != waterFrame;
	const bool tiles = chunk.animated && chunk.tileFrame != tileFrame;
	if (!water && !tiles)
		return;
	if (software) {
		if (!repaint)
			return;
		// only the cells that move, each painted whole again
		QPainter painter(&chunk.pixels);
		painter.setCompositionMode(QPainter::CompositionMode_Source);
		for (int i : chunk.moving)
			paintTile(painter, chunk.ids[static_cast<size_t>(i)], i);
		painter.end();
		chunk.image->setTexture(m_window->createTextureFromImage(chunk.pixels));
	} else {
		// the same quads on the image of another frame
		for (const TileAtlas::Sheet sheet : {TileAtlas::Water, TileAtlas::Animated}) {
			QSGGeometryNode* node = chunk.sheets[static_cast<size_t>(sheet)];
			if (!node)
				continue;
			static_cast<QSGTextureMaterial*>(node->material())->setTexture(texture(sheet));
			node->markDirty(QSGNode::DirtyMaterial);
		}
	}
	chunk.waterFrame = waterFrame;
	chunk.tileFrame = tileFrame;
}

}

MapLayerView::MapLayerView(QQuickItem* parent) :
	QQuickItem(parent)
{
	setFlag(ItemHasContents);
	// clipRect() is then the part of the item in its Flickable (or window)
	setFlag(ItemObservesViewport);
	loadTiles();
	// the game's RTP in another folder: its tiles read again
	connect(&core(), &Core::rtpChanged, this, &MapLayerView::reloadTiles);
}

MapLayerView::~MapLayerView() = default;

MapDocument* MapLayerView::document() const
{
	return m_doc;
}

void MapLayerView::setDocument(MapDocument* document)
{
	if (m_doc == document && m_docConnections.size() == (document ? 3 : 0))
		return;
	for (const auto& connection : m_docConnections)
		disconnect(connection);
	m_docConnections.clear();
	m_doc = document;
	if (m_doc) {
		m_docConnections << connect(m_doc, &MapDocument::cellsChanged, this, &MapLayerView::markChanged);
		m_docConnections << connect(m_doc, &MapDocument::mapReplaced, this, [this]() {
			// Map Properties can change the chipset and the size
			loadTiles();
			updateSize();
			markAllChanged(false);
		});
		m_docConnections << connect(m_doc, &QObject::destroyed, this, [this]() {
			setDocument(nullptr);
		});
	}
	loadTiles();
	updateSize();
	markAllChanged(true);
	emit documentChanged();
}

MapLayerView::LayerSet MapLayerView::layers() const
{
	return m_layers;
}

void MapLayerView::setLayers(LayerSet layers)
{
	if (layers == m_layers)
		return;
	m_layers = layers;
	markAllChanged(true);
	emit layersChanged();
}

qreal MapLayerView::zoom() const
{
	return m_zoom;
}

void MapLayerView::setZoom(qreal zoom)
{
	if (zoom <= 0 || qFuzzyCompare(zoom, m_zoom))
		return;
	m_zoom = zoom;
	updateSize();
	update();
	emit zoomChanged();
	emit cellSizeChanged();
}

bool MapLayerView::dimmed() const
{
	return m_dimmed;
}

void MapLayerView::setDimmed(bool dimmed)
{
	if (dimmed == m_dimmed)
		return;
	m_dimmed = dimmed;
	update();
	emit dimmedChanged();
}

bool MapLayerView::darkened() const
{
	return m_darkened;
}

void MapLayerView::setDarkened(bool darkened)
{
	if (darkened == m_darkened)
		return;
	m_darkened = darkened;
	update();
	emit darkenedChanged();
}

int MapLayerView::chipsetId() const
{
	return m_chipsetId;
}

void MapLayerView::setChipsetId(int id)
{
	if (id == m_chipsetId)
		return;
	m_chipsetId = id;
	loadTiles();
	emit chipsetIdChanged();
}

QList<int> MapLayerView::gridTiles() const
{
	return m_gridTiles;
}

void MapLayerView::setGridTiles(const QList<int>& tiles)
{
	if (tiles == m_gridTiles)
		return;
	m_gridTiles = tiles;
	updateSize();
	markAllChanged(true);
	emit gridTilesChanged();
}

int MapLayerView::gridColumns() const
{
	return m_gridColumns;
}

void MapLayerView::setGridColumns(int columns)
{
	columns = std::max(columns, 1);
	if (columns == m_gridColumns)
		return;
	m_gridColumns = columns;
	updateSize();
	markAllChanged(true);
	emit gridColumnsChanged();
}

void MapLayerView::setChipsetTiles(std::shared_ptr<const ChipsetTiles> tiles)
{
	m_explicitTiles = tiles != nullptr;
	m_tiles = std::move(tiles);
	loadTiles();
}

const std::shared_ptr<const ChipsetTiles>& MapLayerView::chipsetTiles() const
{
	return m_tiles;
}

void MapLayerView::reloadTiles()
{
	loadTiles(true);
}

std::shared_ptr<const ChipsetTiles> MapLayerView::sharedChipsetTiles(int chipset_id, bool reload)
{
	if (chipset_id < 0)
		return nullptr;
	const std::shared_ptr<Project>& project = core().project();
	if (!project)
		return nullptr;
	struct Loaded
	{
		std::weak_ptr<Project> project;
		std::weak_ptr<const ChipsetTiles> tiles;
	};
	// on the GUI thread, as the pixmaps of the tiles
	static std::vector<Loaded> loaded;
	std::erase_if(loaded, [](const Loaded& entry) { return entry.tiles.expired() || entry.project.expired(); });
	lcf::rpg::Chipset chipset;
	for (const auto& c : project->database().chipsets)
		if (c.ID == chipset_id)
			chipset = c;
	for (auto it = loaded.begin(); it != loaded.end(); ++it) {
		const auto tiles = it->tiles.lock();
		if (it->project.lock() != project || tiles->id() != chipset_id)
			continue;
		// the database can have changed its image
		if (!reload && tiles->chipset() == chipset && tiles->tileSize() == core().tileSize())
			return tiles;
		loaded.erase(it);
		break;
	}
	// Core's when it has them loaded
	auto tiles = core().loadChipsetTiles(chipset_id);
	loaded.push_back({project, tiles});
	return tiles;
}

void MapLayerView::setClock(AnimationClock* clock)
{
	m_clock = clock;
	connectClock();
}

int MapLayerView::tileSize() const
{
	return m_atlas && m_atlas->tileSize() > 0 ? m_atlas->tileSize() : MapItemSupport::DefaultTileSize;
}

qreal MapLayerView::cellSize() const
{
	return tileSize() * m_zoom;
}

QSize MapLayerView::cells() const
{
	return m_cells;
}

qreal MapLayerView::snapScale(qreal zoom, qreal device_pixel_ratio)
{
	// the zoom in pixels of the screen (Retina,
	// Windows scaling...) rounded to a power of two
	const qreal dpr = device_pixel_ratio > 0 ? device_pixel_ratio : 1.0;
	const qreal device = std::clamp(zoom * dpr, 1.0 / 8, 16.0);
	return std::exp2(std::round(std::log2(device))) / dpr;
}

qreal MapLayerView::snapZoom(qreal zoom, qreal device_pixel_ratio) const
{
	if (device_pixel_ratio <= 0)
		device_pixel_ratio = window() ? window()->effectiveDevicePixelRatio() : 1.0;
	return snapScale(zoom, device_pixel_ratio);
}

QPoint MapLayerView::cellAt(const QPointF& pos) const
{
	return QPoint(static_cast<int>(std::floor(pos.x() / cellSize())), static_cast<int>(std::floor(pos.y() / cellSize())));
}

QRectF MapLayerView::cellRect(const QPoint& cell) const
{
	return QRectF(cell.x() * cellSize(), cell.y() * cellSize(), cellSize(), cellSize());
}

bool MapLayerView::gridMode() const
{
	return !m_gridTiles.isEmpty();
}

short MapLayerView::tileAt(int layer, int x, int y) const
{
	if (gridMode()) {
		const qsizetype i = static_cast<qsizetype>(y) * m_gridColumns + x;
		const int id = i < m_gridTiles.size() ? m_gridTiles[i] : -1;
		return id < 0 || id > SHRT_MAX ? short(-1) : static_cast<short>(id);
	}
	if (!m_doc || !m_doc->hasMap())
		return -1;
	const auto& tiles = m_doc->workingLayer(layer == 0 ? EditorState::LOWER : EditorState::UPPER);
	const size_t i = static_cast<size_t>(y) * static_cast<size_t>(m_cells.width()) + static_cast<size_t>(x);
	return i < tiles.size() ? tiles[i] : short(-1);
}

void MapLayerView::markChanged(const QRect& cells, int layer)
{
	if (gridMode() || layer < 0 || layer > 1)
		return;
	const QRect in_map = cells & QRect(QPoint(0, 0), m_cells);
	if (in_map.isEmpty())
		return;
	const int columns = (m_cells.width() + ChunkSize - 1) / ChunkSize;
	for (int cy = in_map.top() / ChunkSize; cy <= in_map.bottom() / ChunkSize; cy++)
		for (int cx = in_map.left() / ChunkSize; cx <= in_map.right() / ChunkSize; cx++)
			m_changed[layer].insert(cx + cy * columns);
	update();
}

void MapLayerView::markAllChanged(bool reset)
{
	m_compareAll = true;
	m_reset = m_reset || reset;
	update();
}

void MapLayerView::loadTiles(bool reload)
{
	// no chipset: no tiles, never a null pointer
	static const auto none = std::make_shared<const ChipsetTiles>();
	if (!m_explicitTiles) {
		const int id = m_chipsetId >= 0 ? m_chipsetId : m_doc && m_doc->hasMap() ? m_doc->map().chipset_id : -1;
		m_tiles = sharedChipsetTiles(id, reload);
	}
	if (!m_tiles)
		m_tiles = none;
	if (m_atlas && m_atlas->tiles() == m_tiles)
		return;
	const int old_size = tileSize();
	m_atlas = TileAtlas::forTiles(m_tiles);
	markAllChanged(true);
	// the water of another chipset can move at another speed
	onTick();
	emit tilesChanged();
	if (tileSize() != old_size) {
		updateSize();
		emit cellSizeChanged();
	}
}

void MapLayerView::updateSize()
{
	QSize cells;
	if (gridMode())
		cells = QSize(m_gridColumns, static_cast<int>((m_gridTiles.size() + m_gridColumns - 1) / m_gridColumns));
	else if (m_doc && m_doc->hasMap())
		cells = QSize(m_doc->map().width, m_doc->map().height);
	if (cells != m_cells) {
		m_cells = cells;
		markAllChanged(true);
		emit cellsChanged();
	}
	setImplicitSize(m_cells.width() * cellSize(), m_cells.height() * cellSize());
}

void MapLayerView::connectClock()
{
	disconnect(m_clockConnection);
	// the shared clock once shown: a test sets its own before
	if (!m_clock && window())
		m_clock = &AnimationClock::shared();
	if (!m_clock)
		return;
	m_clockConnection = connect(m_clock, &AnimationClock::ticked, this, &MapLayerView::onTick);
	onTick();
}

void MapLayerView::onTick()
{
	if (!m_clock || !m_tiles)
		return;
	const int water = m_clock->waterFrame(m_tiles->chipset());
	const int tiles = m_clock->animatedTileFrame();
	if (water == m_waterFrame && tiles == m_tileFrame)
		return;
	const bool shown = (water != m_waterFrame && m_showsWater) || (tiles != m_tileFrame && m_showsAnimated);
	m_waterFrame = water;
	m_tileFrame = tiles;
	// a map in a tab behind asks for no frame: it has this one once shown
	if (shown && isVisible())
		update();
}

void MapLayerView::watchViewport()
{
	MapItemSupport::watchViewport(this, m_viewportConnections, [this] { update(); });
}

void MapLayerView::itemChange(ItemChange change, const ItemChangeData& value)
{
	if (change == ItemSceneChange && value.window) {
		connectClock();
		watchViewport();
	} else if (change == ItemParentHasChanged) {
		watchViewport();
	} else if (change == ItemVisibleHasChanged && value.boolValue) {
		update();
	}
	QQuickItem::itemChange(change, value);
}

void MapLayerView::geometryChange(const QRectF& new_geometry, const QRectF& old_geometry)
{
	QQuickItem::geometryChange(new_geometry, old_geometry);
	update();
}

std::vector<short> MapLayerView::chunkTiles(int layer, int cx, int cy) const
{
	std::vector<short> ids(CellsPerChunk, short(-1));
	const int w = std::min(ChunkSize, m_cells.width() - cx * ChunkSize);
	const int h = std::min(ChunkSize, m_cells.height() - cy * ChunkSize);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			ids[static_cast<size_t>(y * ChunkSize + x)] = tileAt(layer, cx * ChunkSize + x, cy * ChunkSize + y);
	return ids;
}

QSGNode* MapLayerView::updatePaintNode(QSGNode* old_node, UpdatePaintNodeData*)
{
	auto* root = static_cast<MapLayerNode*>(old_node);
	if (!m_atlas || m_atlas->tileSize() <= 0 || m_cells.isEmpty()) {
		delete root;
		m_showsWater = false;
		m_showsAnimated = false;
		m_changed[0].clear();
		m_changed[1].clear();
		m_compareAll = true;
		return nullptr;
	}
	if (!root) {
		root = new MapLayerNode(window());
		m_reset = true;
	}
	const qreal dpr = window()->effectiveDevicePixelRatio();
	root->waterFrame = m_waterFrame;
	root->tileFrame = m_tileFrame;
	// other tiles, or other pixels of them: the chunks are made again
	const bool other_tiles = root->setTiles(m_atlas, m_darkened);
	const bool other_pixels = root->setShownPixels(m_atlas->tileSize() * m_zoom * dpr);
	if (m_reset || other_tiles || other_pixels || root->cells != m_cells) {
		root->resetChunks(m_cells);
		m_reset = false;
		m_compareAll = true;
	}

	// the zoom, the top-left corner of the map on a pixel of the screen
	const QMatrix4x4 matrix = MapItemSupport::snappedOrigin(this, dpr, m_zoom);
	if (matrix != root->matrix())
		root->setMatrix(matrix);
	for (QSGOpacityNode* layer : root->layers)
		layer->setOpacity(m_dimmed ? DimmedOpacity : 1.0);

	// the chunks in sight; those next to them are kept for a scroll back
	const QRectF visible = clipRect();
	const qreal chunk_pixels = ChunkSize * cellSize();
	QRect in_sight;
	if (visible.width() > 0 && visible.height() > 0)
		in_sight = QRect(QPoint(static_cast<int>(std::floor(visible.left() / chunk_pixels)), static_cast<int>(std::floor(visible.top() / chunk_pixels))),
			QPoint(static_cast<int>(std::ceil(visible.right() / chunk_pixels)) - 1, static_cast<int>(std::ceil(visible.bottom() / chunk_pixels)) - 1))
			& QRect(0, 0, root->columns, root->rows);
	const QRect near = in_sight.isEmpty() ? QRect() : in_sight.adjusted(-1, -1, 1, 1);

	// the layers drawn: the grid has one
	const std::array<bool, 2> drawn = {gridMode() || (m_layers & Lower), !gridMode() && (m_layers & Upper)};
	size_t moving_cells = 0;
	m_showsWater = false;
	m_showsAnimated = false;
	for (int layer = 0; layer < 2; layer++) {
		auto& chunks = root->chunks[static_cast<size_t>(layer)];
		for (int i = 0; i < static_cast<int>(chunks.size()); i++) {
			Chunk& chunk = chunks[static_cast<size_t>(i)];
			const QPoint at(i % root->columns, i / root->columns);
			if (!drawn[static_cast<size_t>(layer)] || !near.contains(at)) {
				if (chunk.node) {
					delete chunk.node;
					chunk = Chunk();
				}
				continue;
			}
			if (!chunk.node) {
				if (!in_sight.contains(at))
					continue;
				chunk.ids = chunkTiles(layer, at.x(), at.y());
				root->build(chunk, layer, at.x(), at.y());
			} else if (m_compareAll || m_changed[layer].contains(i)) {
				// a change can leave the tiles of a chunk as they were (a
				// stroke committed, cells next to it)
				std::vector<short> ids = chunkTiles(layer, at.x(), at.y());
				if (ids != chunk.ids) {
					chunk.ids = std::move(ids);
					root->build(chunk, layer, at.x(), at.y());
				}
			}
			moving_cells += chunk.moving.size();
			m_showsWater = m_showsWater || chunk.water;
			m_showsAnimated = m_showsAnimated || chunk.animated;
		}
		m_changed[layer].clear();
	}
	m_compareAll = false;

	for (auto& chunks : root->chunks)
		for (Chunk& chunk : chunks)
			if (chunk.node)
				root->showFrame(chunk, moving_cells <= MaxMovingCells);
	return root;
}
