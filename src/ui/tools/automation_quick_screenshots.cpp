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

#include "automation_quick_commands.h"
#include "automation_quick_items.h"
#include "common/logging.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPainter>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QtMath>
#include <qpa/qwindowsysteminterface.h>

using namespace QuickItems;

namespace {

/** What a window shows, with its pop-up windows over it (past its edges: the picture is larger) */
QImage grabWithPopups(QQuickWindow* window) {
	QImage image = window->grabWindow();
	const QList<QQuickWindow*> popups = popupWindows(window);
	if (popups.isEmpty() || window->width() <= 0) {
		return image;
	}
	// in pixels of the picture, from the top left corner of the window
	const qreal ratio = qreal(image.width()) / window->width();
	const QPoint origin = window->mapToGlobal(QPoint(0, 0));
	QRect bounds(QPoint(0, 0), image.size());
	QList<std::pair<QImage, QPoint>> grabs;
	// the first opened under the others
	for (auto it = popups.crbegin(); it != popups.crend(); ++it) {
		QQuickWindow* popup = *it;
		const QPoint at = (popup->mapToGlobal(QPoint(0, 0)) - origin) * ratio;
		const QImage grab = popup->grabWindow();
		grabs.append({grab, at});
		bounds = bounds.united(QRect(at, grab.size()));
	}
	QImage all(bounds.size(), QImage::Format_ARGB32_Premultiplied);
	all.fill(Qt::transparent);
	QPainter painter(&all);
	painter.drawImage(-bounds.topLeft(), image);
	for (const auto& [grab, at] : grabs) {
		painter.drawImage(at - bounds.topLeft(), grab);
	}
	painter.end();
	all.setDevicePixelRatio(image.devicePixelRatio());
	return all;
}

/** Writes a picture, its folder made */
bool save(AutomationQuick& quick, const QImage& image, const QString& file) {
	QDir().mkpath(QFileInfo(file).absolutePath());
	return image.save(file) || quick.fail("cannot write " + file);
}

bool screenshot(AutomationQuick& quick, const QStringList& args) {
	QString file = args.value(1);
	if (file.isEmpty()) {
		const QDir pictures(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
		file = pictures.filePath(QStringLiteral("EasyRPG Editor/editor-%1.png").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))));
	}
	// at the size it has (its resize may still be queued)
	QWindowSystemInterface::flushWindowSystemEvents();
	if (!save(quick, grabWithPopups(quick.window()), file)) {
		return false;
	}
	qCInfo(lcAutomation) << "screenshot saved:" << file;
	return true;
}

// a menu or pop-up shown: drawn in the window, or a window of its own
bool screenshotMenu(AutomationQuick& quick, const QStringList& args) {
	if (const QQuickItem* popup = shownPopup(quick.window())) {
		QQuickWindow* in = popup->window();
		const QImage image = in->grabWindow();
		// the pixels of the picture for a point of the window
		const qreal ratio = in->width() > 0 ? qreal(image.width()) / in->width() : 1;
		const QRectF rect = sceneRect(popup);
		const QRect pixels(qFloor(rect.x() * ratio), qFloor(rect.y() * ratio), qCeil(rect.width() * ratio), qCeil(rect.height() * ratio));
		return save(quick, image.copy(pixels), args[1]);
	}
	for (QWindow* top : QGuiApplication::topLevelWindows()) {
		auto* popup = qobject_cast<QQuickWindow*>(top);
		if (popup && popup != quick.window() && popup->isVisible() && popup->type() == Qt::Popup) {
			return save(quick, popup->grabWindow(), args[1]);
		}
	}
	return quick.fail("no menu shown");
}

}

std::span<const AutomationQuickCommand> AutomationQuickCommands::screenshots() {
	static const AutomationQuickCommand commands[] = {
		{"screenshot", "[FILE]", 0, 1, screenshot},
		{"screenshot-menu", "FILE", 1, 1, screenshotMenu},
	};
	return commands;
}
