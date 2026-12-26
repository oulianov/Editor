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

#include "image_loader.h"
#include <QThread>
#include <QPixmapCache>
#include <QFileInfo>
#include <QCoreApplication>
#include <QFile>
#include <QtEndian>
#include <cstring>
#include <vector>
#include <zlib.h>

namespace {
	/** XYZ: "XYZ1", width and height (16 bits, little endian), then zlib
	 *  compressed 256 RGB palette entries and one byte per pixel */
	QImage decodeXyz(const QByteArray& data) {
		if (data.size() <= 8) {
			return QImage();
		}
		const int w = qFromLittleEndian<quint16>(data.constData() + 4);
		const int h = qFromLittleEndian<quint16>(data.constData() + 6);
		if (w == 0 || h == 0) {
			return QImage();
		}
		uLongf size = 768 + static_cast<uLongf>(w) * h;
		std::vector<Bytef> raw(size);
		const int status = uncompress(raw.data(), &size, reinterpret_cast<const Bytef*>(data.constData() + 8),
			static_cast<uLong>(data.size() - 8));
		// Z_BUF_ERROR with all the pixels read: more data follows them, ignored
		if ((status != Z_OK && status != Z_BUF_ERROR) || size != raw.size()) {
			return QImage();
		}
		QImage image(w, h, QImage::Format_Indexed8);
		QVector<QRgb> table(256);
		for (int i = 0; i < 256; ++i) {
			table[i] = qRgb(raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]);
		}
		image.setColorTable(table);
		for (int y = 0; y < h; ++y) {
			memcpy(image.scanLine(y), raw.data() + 768 + static_cast<size_t>(y) * w, w);
		}
		return image;
	}

	/** The first bytes of a file, which tell its format; empty without a file */
	QByteArray headerOf(const QString& path) {
		// a graphic not set or not found has no path
		if (path.isEmpty()) {
			return QByteArray();
		}
		QFile file(path);
		return file.open(QFile::ReadOnly) ? file.read(4) : QByteArray();
	}

	QImage decode(const QString& path, const QByteArray& header) {
		if (header.isEmpty()) {
			return QImage();
		}
		if (header == "XYZ1") {
			QFile file(path);
			return file.open(QFile::ReadOnly) ? decodeXyz(file.readAll()) : QImage();
		}
		// from the file: Qt reads some malformed BMP files differently from memory
		QImage image(path);
		if (image.format() == QImage::Format_Mono || image.format() == QImage::Format_MonoLSB) {
			image = image.convertToFormat(QImage::Format_Indexed8);
		}
		return image;
	}
}

QImage ImageLoader::loadImage(const QString& path) {
	return decode(path, headerOf(path));
}

QImage ImageLoader::transparentIndex0(QImage image) {
	if (image.colorCount() > 0) {
		image.setColor(0, image.color(0) & 0x00FFFFFF);
	}
	return image;
}

QPixmap ImageLoader::Load(const QString& path) {
	const QByteArray header = headerOf(path);
	// the formats supported by Player
	if (header != "XYZ1" && !header.startsWith("BM") && header != "\x89PNG") {
		return QPixmap();
	}
	// decoded once for the uses that follow each other (a chipset shown
	// again, the same charset on many events), as Qt does for a picture it
	// reads itself: until the file changes
	const QFileInfo file(path);
	const QString key = QStringLiteral("ImageLoader:%1:%2:%3")
		.arg(file.lastModified().toMSecsSinceEpoch()).arg(file.size()).arg(path);
	const bool cached = QThread::currentThread() == QCoreApplication::instance()->thread();
	QPixmap pixmap;
	if (!cached || !QPixmapCache::find(key, &pixmap)) {
		pixmap = QPixmap::fromImage(decode(path, header));
		if (cached && !pixmap.isNull()) {
			QPixmapCache::insert(key, pixmap);
		}
	}
	return pixmap;
}
