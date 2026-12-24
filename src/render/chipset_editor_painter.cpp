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

#include "chipset_editor_painter.h"
#include "model/chipset_editor.h"
#include <QPainterPath>
#include <QPolygonF>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace {

/** The marks are drawn in tiles of 32 pixels (RPG Maker's twice), scaled to the others */
constexpr int unitCell = 32;

/** A five-pointed star around a point */
QPolygonF star(QPointF center, double radius) {
	QPolygonF points;
	for (int i = 0; i < 10; ++i) {
		const double angle = std::numbers::pi * (i / 5.0 - 0.5);
		const double r = i % 2 ? radius * 0.45 : radius;
		points << center + QPointF(std::cos(angle) * r, std::sin(angle) * r);
	}
	return points;
}

/** The outline of a mark, in a tile of 32 pixels */
QPainterPath markPath(QChar mark) {
	const QPointF center(16, 16);
	QPainterPath path;
	switch (mark.unicode()) {
		case u'○':
			path.addEllipse(center, 6, 6);
			break;
		case u'×':
			path.moveTo(11, 11);
			path.lineTo(21, 21);
			path.moveTo(21, 11);
			path.lineTo(11, 21);
			break;
		case u'☆':
			path.addPolygon(star(center + QPointF(0, 0.6), 8));
			path.closeSubpath();
			break;
		case u'□':
			path.addRect(QRectF(10.5, 10.5, 11, 11));
			break;
		case u'◇':
			path.addPolygon(QPolygonF({{16, 8.5}, {23.5, 16}, {16, 23.5}, {8.5, 16}}));
			path.closeSubpath();
			break;
		default:
			break;
	}
	return path;
}

}

QSize ChipsetEditorPainter::size(const ChipsetEditor& editor, int cell) {
	const int rows = (editor.tileCount() + ChipsetEditor::Columns - 1) / ChipsetEditor::Columns;
	return {ChipsetEditor::Columns * cell, rows * cell};
}

QRect ChipsetEditorPainter::tileRect(int tile, int cell) {
	return {(tile % ChipsetEditor::Columns) * cell, (tile / ChipsetEditor::Columns) * cell, cell, cell};
}

void ChipsetEditorPainter::paint(QPainter& painter, const ChipsetEditor& editor, const QPixmap& graphic, int cell, int only) {
	using Mode = ChipsetEditor::Mode;
	if (!editor.chipset() || cell < 1) {
		return;
	}
	painter.save();
	const bool lower = editor.lowerLayer();
	const int count = editor.tileCount();
	const int size = graphic.isNull() ? 16 : graphic.width() / 30;
	const Mode mode = editor.mode();
	const auto& hover = editor.hover();

	for (int i = only < 0 ? 0 : only; i < (only < 0 ? count : std::min(count, only + 1)); ++i) {
		const QRect target = tileRect(i, cell);
		const bool lit = i == hover.tile;
		// the pixels of the tile, and its outline: whole pixels
		painter.setRenderHint(QPainter::Antialiasing, false);
		if (!graphic.isNull()) {
			const QPoint pos = ChipsetEditor::tilePosition(lower, i);
			painter.drawPixmap(target, graphic, QRect(pos.x() * size, pos.y() * size, size, size));
		}
		painter.setPen(QColor(0, 0, 0, 60));
		painter.setBrush(Qt::NoBrush);
		painter.drawRect(target.adjusted(0, 0, -1, -1));

		painter.save();
		painter.setRenderHint(QPainter::Antialiasing);
		painter.translate(target.topLeft());
		painter.scale(double(cell) / unitCell, double(cell) / unitCell);
		// marks with a dark outline, readable on any tile; under the
		// pointer, paler (halfway to white), the same size
		auto shade = [lit](QColor color) {
			return lit ? QColor((color.red() + 255) / 2, (color.green() + 255) / 2, (color.blue() + 255) / 2) : color;
		};
		auto mark = [&](QChar shape, QColor color) {
			const QPainterPath path = markPath(shape);
			painter.strokePath(path, QPen(QColor(0, 0, 0, 200), 4.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
			painter.strokePath(path, QPen(shade(color), 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		};
		const int flags = editor.flags(i);
		switch (mode) {
			case Mode::Terrain:
				if (lower && i < static_cast<int>(editor.chipset()->terrain_data.size())) {
					QFont font = painter.font();
					font.setBold(true);
					font.setPixelSize(13);
					QPainterPath path;
					path.addText(0, 0, font, QString::number(editor.terrain(i)));
					path.translate(QPointF(16, 16) - path.boundingRect().center());
					painter.strokePath(path, QPen(QColor(0, 0, 0, 200), 3));
					painter.fillPath(path, shade(Qt::white));
				}
				break;
			case Mode::Passability:
				switch (ChipsetEditor::passability(static_cast<uint8_t>(flags))) {
					case 3: mark(u'□', QColor(255, 160, 80)); break;
					case 2: mark(u'☆', QColor(255, 220, 90)); break;
					case 1: mark(u'×', QColor(255, 110, 110)); break;
					default: mark(u'○', QColor(120, 200, 255)); break;
				}
				break;
			case Mode::Directions: {
				// where RPG Maker 2003 puts them in its tiles of 32 pixels
				static const std::pair<int, QPoint> sides[] = {
					{ChipsetEditor::Down, {8, 16}}, {ChipsetEditor::Left, {0, 8}},
					{ChipsetEditor::Right, {16, 8}}, {ChipsetEditor::Up, {8, 0}}};
				for (const auto& [side, at] : sides) {
					drawDirection(painter, at, side, flags & side, lit && side == hover.side);
				}
				break;
			}
			case Mode::Counter:
				// RPG Maker's diamond
				if (flags & ChipsetEditor::Counter) {
					mark(u'◇', QColor(255, 220, 90));
				}
				break;
		}
		painter.restore();
	}
	painter.restore();
}

void ChipsetEditorPainter::drawDirection(QPainter& painter, QPoint at, int side, bool open, bool hovered) {
	// pointing up; on pixel centers, for a crisp outline
	static const QPolygonF arrow({{8, 0.5}, {14.5, 7.5}, {10.5, 7.5}, {10.5, 12.5},
		{5.5, 12.5}, {5.5, 7.5}, {1.5, 7.5}});
	static const QRectF dot(5.5, 5.5, 5, 5);
	painter.save();
	painter.translate(at);
	if (open) {
		const int angle = side == ChipsetEditor::Right ? 90 : side == ChipsetEditor::Down ? 180
			: side == ChipsetEditor::Left ? 270 : 0;
		painter.translate(8, 8);
		painter.rotate(angle);
		painter.translate(-8, -8);
	}
	painter.setPen(QPen(hovered ? QColor(128, 0, 0) : QColor(Qt::black), 1));
	painter.setBrush(hovered ? QColor(255, 255, 0) : QColor(Qt::white));
	if (open) {
		painter.drawPolygon(arrow);
	} else {
		painter.drawRect(dot);
	}
	painter.restore();
}
