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

#include "sprite_painted_item.h"
#include "project_image_provider.h"
#include <QDateTime>
#include <QFileInfo>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmapCache>

SpritePaintedItem::SpritePaintedItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
	setAcceptedMouseButtons(Qt::LeftButton);
	// pixel art: zoomed without blur
	setSmooth(false);
}

QString SpritePaintedItem::filename() const {
	return m_filename;
}

void SpritePaintedItem::setFilename(const QString& filename) {
	if (m_filename == filename) {
		return;
	}
	m_filename = filename;
	m_image = {};
	emit filenameChanged();
	reload();
}

QString SpritePaintedItem::directory() const {
	return m_directory;
}

void SpritePaintedItem::setDirectory(const QString& directory) {
	if (m_directory == directory) {
		return;
	}
	m_directory = directory;
	m_image = {};
	emit directoryChanged();
	reload();
}

QString SpritePaintedItem::path() const {
	return m_path;
}

void SpritePaintedItem::setPath(const QString& path) {
	if (m_path == path) {
		return;
	}
	m_path = path;
	m_image = {};
	emit pathChanged();
	reload();
}

ProjectDataGadget* SpritePaintedItem::projectData() const { return m_projectData; }

void SpritePaintedItem::setProjectData(ProjectDataGadget* projectData) {
	if (m_projectData == projectData) {
		return;
	}
	m_projectData = projectData;
	m_image = {};
	emit projectDataChanged();
	reload();
}

bool SpritePaintedItem::pickerMode() const {
	return m_pickerMode;
}

void SpritePaintedItem::setPickerMode(bool pickerMode) {
	if (m_pickerMode == pickerMode) {
		return;
	}
	m_pickerMode = pickerMode;
	// the sheet as in its file in a picker, as in the game elsewhere
	m_image = {};
	emit pickerModeChanged();
	reload();
}

bool SpritePaintedItem::opaque() const {
	return m_opaque;
}

void SpritePaintedItem::setOpaque(bool opaque) {
	if (m_opaque == opaque) {
		return;
	}
	m_opaque = opaque;
	m_image = {};
	emit opaqueChanged();
	reload();
}

int SpritePaintedItem::cellIndex() const {
	return m_cellIndex;
}

void SpritePaintedItem::setCellIndex(int cellIndex) {
	if (m_cellIndex == cellIndex) {
		return;
	}
	m_cellIndex = cellIndex;
	emit cellIndexChanged();
	update();
}

int SpritePaintedItem::cellWidth() const {
	return m_cellWidth;
}

void SpritePaintedItem::setCellWidth(int cellWidth) {
	if (m_cellWidth == cellWidth) {
		return;
	}
	m_cellWidth = cellWidth;
	emit cellWidthChanged();
	update();
}

int SpritePaintedItem::cellHeight() const {
	return m_cellHeight;
}

void SpritePaintedItem::setCellHeight(int cellHeight) {
	if (m_cellHeight == cellHeight) {
		return;
	}
	m_cellHeight = cellHeight;
	emit cellHeightChanged();
	update();
}

bool SpritePaintedItem::transparent() const {
	return m_transparent;
}

void SpritePaintedItem::setTransparent(bool transparent) {
	if (m_transparent == transparent) {
		return;
	}
	m_transparent = transparent;
	emit transparentChanged();
	update();
}

int SpritePaintedItem::cellOffsetX() const {
	return m_cellOffsetX;
}

void SpritePaintedItem::setCellOffsetX(int cellOffsetX) {
	if (m_cellOffsetX == cellOffsetX) {
		return;
	}
	m_cellOffsetX = cellOffsetX;
	emit cellOffsetXChanged();
	update();
}

int SpritePaintedItem::cellOffsetY() const {
	return m_cellOffsetY;
}

void SpritePaintedItem::setCellOffsetY(int cellOffsetY) {
	if (m_cellOffsetY == cellOffsetY) {
		return;
	}
	m_cellOffsetY = cellOffsetY;
	emit cellOffsetYChanged();
	update();
}

int SpritePaintedItem::skipCellsX() const {
	return m_skipCellsX;
}

void SpritePaintedItem::setSkipCellsX(int skipCellsX) {
	if (m_skipCellsX == skipCellsX) {
		return;
	}
	m_skipCellsX = skipCellsX;
	emit skipCellsXChanged();
	update();
}

int SpritePaintedItem::skipCellsY() const {
	return m_skipCellsY;
}

void SpritePaintedItem::setSkipCellsY(int skipCellsY) {
	if (m_skipCellsY == skipCellsY) {
		return;
	}
	m_skipCellsY = skipCellsY;
	emit skipCellsYChanged();
	update();
}

int SpritePaintedItem::gridColumns() const {
	return m_gridColumns;
}

void SpritePaintedItem::setGridColumns(int gridColumns) {
	if (m_gridColumns == gridColumns) {
		return;
	}
	m_gridColumns = gridColumns;
	emit gridColumnsChanged();
	update();
}

void SpritePaintedItem::drawSelection(QPainter* painter, const QRectF& rect) {
	// white inside a dark line: seen on any picture and background
	painter->save();
	painter->setOpacity(1.0);
	painter->setBrush(Qt::NoBrush);
	QPen dark(QColor(0, 0, 0, 160));
	dark.setWidth(1);
	dark.setCosmetic(true);
	painter->setPen(dark);
	painter->drawRect(rect.adjusted(-1, -1, 1, 1));
	QPen light(Qt::white);
	light.setWidth(2);
	light.setCosmetic(true);
	painter->setPen(light);
	painter->drawRect(rect.adjusted(1, 1, -1, -1));
	painter->restore();
}

QRectF SpritePaintedItem::sourceRect() const {
	if (m_cellWidth <= 0 || m_cellHeight <= 0) {
		return m_image.rect();
	}
	const int pitchX = m_cellWidth * (m_skipCellsX + 1);
	const int pitchY = m_cellHeight * (m_skipCellsY + 1);
	const int col = m_cellIndex % m_gridColumns;
	const int row = m_cellIndex / m_gridColumns;
	return QRectF(col * pitchX + m_cellOffsetX, row * pitchY + m_cellOffsetY, m_cellWidth, m_cellHeight);
}

SpritePaintedItem::PackedCells SpritePaintedItem::packedCells() const {
	const int pitchX = m_cellWidth * (m_skipCellsX + 1);
	const int pitchY = m_cellHeight * (m_skipCellsY + 1);
	return {pitchX, pitchY, qMax(1, m_image.width() / pitchX), qMax(1, m_image.height() / pitchY)};
}

QSizeF SpritePaintedItem::packedCellSize() const {
	const PackedCells cells = packedCells();
	const QSize packed(cells.cols * m_cellWidth, cells.rows * m_cellHeight);
	const QSize target(qMax(1, int(width())), qMax(1, int(height())));
	const QSize scaled = packed.scaled(target, Qt::KeepAspectRatio);
	return QSizeF(m_cellWidth * (static_cast<qreal>(scaled.width()) / packed.width()),
		m_cellHeight * (static_cast<qreal>(scaled.height()) / packed.height()));
}

void SpritePaintedItem::paint(QPainter* painter) {
	if (m_image.isNull()) {
		return;
	}

	if (m_transparent) {
		painter->setOpacity(0.5);
	}

	if (m_pickerMode) {
		if (m_cellWidth <= 0 || m_cellHeight <= 0) {
			const QSize targetSize(qMax(1, int(width())), qMax(1, int(height())));
			const QPixmap scaled = m_image.scaled(targetSize, Qt::KeepAspectRatio, Qt::FastTransformation);
			painter->drawPixmap(QRectF(0, 0, scaled.width(), scaled.height()), scaled, scaled.rect());
		} else {
			// Picker mode: draw only the non-skipped cells sequentially
			const auto [pitchX, pitchY, cols, rows] = packedCells();
			const QSizeF cell = packedCellSize();

			for (int row = 0; row < rows; ++row) {
				for (int col = 0; col < cols; ++col) {
					const QRectF srcRect(col * pitchX + m_cellOffsetX, row * pitchY + m_cellOffsetY, m_cellWidth, m_cellHeight);
					const QRectF destRect(col * cell.width(), row * cell.height(), cell.width(), cell.height());
					painter->drawPixmap(destRect, m_image, srcRect);
				}
			}

			// Draw selection rectangle
			const int selCol = m_cellIndex % m_gridColumns;
			const int selRow = m_cellIndex / m_gridColumns;
			const QRectF selRect(selCol * cell.width(), selRow * cell.height(), cell.width(), cell.height());

			if (m_transparent) {
				painter->setOpacity(1.0);
			}

			drawSelection(painter, selRect);
		}
	} else {
		// Viewer mode: Draw the selected cell from the original image
		// Scaled to fill the item
		const QRectF src = sourceRect();
		painter->drawPixmap(QRectF(0, 0, width(), height()), m_image, src);
	}

	if (m_transparent && !m_pickerMode) {
		painter->setOpacity(1.0);
	}
}

void SpritePaintedItem::mousePressEvent(QMouseEvent* event) {
	// only a picker chooses a cell: elsewhere the click is the field's
	if (m_image.isNull() || !m_pickerMode || m_cellWidth <= 0 || m_cellHeight <= 0) {
		event->ignore();
		return;
	}

	const auto [pitchX, pitchY, cols, rows] = packedCells();
	const QSizeF cell = packedCellSize();
	const int col = static_cast<int>(event->pos().x() / cell.width());
	const int row = static_cast<int>(event->pos().y() / cell.height());

	if (col >= 0 && col < cols && row >= 0 && row < rows) {
		const int index = row * m_gridColumns + col;
		setCellIndex(index);
	}
}

QString SpritePaintedItem::imagePath() const {
	if (!m_path.isEmpty()) {
		return m_path;
	}
	if (!m_projectData || !m_projectData->projectData() || m_filename.isEmpty()) {
		return {};
	}
	return m_projectData->findFile(m_directory, m_filename, FileFinder::FileType::Image);
}

bool SpritePaintedItem::loaded() const {
	return m_loaded;
}

QPixmap SpritePaintedItem::loadImage() const {
	const bool transparent = !m_pickerMode && !m_opaque && ProjectImageProvider::isTransparentFolder(m_directory);
	const QString path = imagePath();
	if (path.isEmpty()) {
		return {};
	}
	// decoded once for all the items showing it (the rows of a list); a
	// file replaced on disk has another date or size: read again
	const QFileInfo file(path);
	const QString key = QStringLiteral("sprite/%1/%2/%3/%4").arg(transparent ? 1 : 0)
		.arg(file.lastModified().toMSecsSinceEpoch()).arg(file.size()).arg(path);
	QPixmap pixmap;
	if (!QPixmapCache::find(key, &pixmap)) {
		pixmap = QPixmap::fromImage(ProjectImageProvider::load(path, transparent));
		if (!pixmap.isNull()) {
			QPixmapCache::insert(key, pixmap);
		}
	}
	return pixmap;
}

void SpritePaintedItem::componentComplete() {
	QQuickPaintedItem::componentComplete();
	reload();
}

void SpritePaintedItem::reload() {
	// once its properties are set, not at each of them
	if (!isComponentComplete()) {
		return;
	}
	if (!projectData() && m_path.isEmpty()) {
		return;
	}

	if (m_image.isNull()) {
		m_image = loadImage();
	}

	if (!m_image.isNull()) {
		if (pickerMode()) {
			if (m_cellWidth > 0 && m_cellHeight > 0) {
				const auto [pitchX, pitchY, cols, rows] = packedCells();
				setImplicitSize(cols * m_cellWidth, rows * m_cellHeight);
			} else {
				setImplicitSize(m_image.width(), m_image.height());
			}
		} else {
			if (m_cellWidth > 0 && m_cellHeight > 0) {
				setImplicitSize(m_cellWidth, m_cellHeight);
			} else {
				setImplicitSize(m_image.width(), m_image.height());
			}
		}
	} else {
		setImplicitSize(m_cellWidth, m_cellHeight);
	}

	if (m_loaded != !m_image.isNull()) {
		m_loaded = !m_image.isNull();
		emit loadedChanged();
	}
	update();
}
