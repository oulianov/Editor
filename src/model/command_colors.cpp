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

#include "command_colors.h"
#include "model/command_registry.h"
#include <QPalette>

namespace CommandColors {

namespace {

bool isDark(const QPalette& palette) {
	return palette.color(QPalette::Base).lightnessF() < 0.5f;
}

}

Kind kind(int code) {
	if (const auto* row = CommandRegistry::find(code)) {
		return row->color;
	}
	// EasyRPG and Maniac Patch commands the Editor does not know
	if ((code >= 2000 && code < 2100) || (code >= 3000 && code < 3100)) {
		return Kind::Extension;
	}
	return Kind::Text;
}

QColor color(Kind kind, const QPalette& palette) {
	// Two palettes, GitHub Primer's syntax colors for light and dark themes:
	// every color has a contrast of at least 4.5:1 (WCAG AA) on the list and
	// on its stripes. The kinds keep RPG Maker 2003's hues.
	auto pick = [&palette](QRgb light, QRgb dark) { return QColor(isDark(palette) ? dark : light); };
	switch (kind) {
		case Kind::Progress: return pick(0xcf222e, 0xff7b72);   // red
		case Kind::Flow: return pick(0x0550ae, 0x79c0ff);       // blue
		case Kind::Block: return pick(0x0a3069, 0xa5d6ff);      // dark blue
		case Kind::Party: return pick(0x953800, 0xffa657);      // orange
		case Kind::Movement: return pick(0x6639ba, 0xd2a8ff);   // purple
		case Kind::Screen: return pick(0x99286e, 0xff9bce);     // pink
		case Kind::Audio: return pick(0x0f6e74, 0x56d4dd);      // teal
		case Kind::Scene: return pick(0x7d4e00, 0xe3b341);      // olive
		// RPG2003.EXE colors its comments green
		case Kind::Comment: return pick(0x116329, 0x7ee787);
		case Kind::Extension: return pick(0x57606a, 0x8b949e);  // gray
		case Kind::Text:
		case Kind::End:
		case Kind::Count:
			break;
	}
	return palette.color(QPalette::Text);
}

QColor stripeColor(const QPalette& palette) {
	// RPG Maker 2003's light blue-gray: the base mixed with a steel blue,
	// a little more on a dark base where the difference shows less
	const QColor base = palette.color(QPalette::Base);
	const QColor tint(70, 110, 170);
	const float amount = isDark(palette) ? 0.10f : 0.08f;
	auto mix = [amount](int from, int to) {
		return static_cast<int>(from + (to - from) * amount + 0.5f);
	};
	return QColor(mix(base.red(), tint.red()), mix(base.green(), tint.green()), mix(base.blue(), tint.blue()));
}

}
