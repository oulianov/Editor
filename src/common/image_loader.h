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

#include <QImage>
#include <QPixmap>
#include <QString>

namespace ImageLoader {
	/** A PNG, BMP or XYZ file; palette images (and XYZ) as Format_Indexed8.
	 *  Null when there is no file or it cannot be read. */
	QImage loadImage(const QString& path);

	/** As the Player draws it: palette index 0 transparent. An image without
	 *  a palette stays as it is. */
	QImage transparentIndex0(QImage image);

	/** The picture of a PNG, BMP or XYZ file, opaque palette index 0 included */
	QPixmap Load(const QString& path);
}
