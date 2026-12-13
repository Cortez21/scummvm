/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef XEEN_DIALOGS_XEENDS_OPTIONS_H
#define XEEN_DIALOGS_XEENDS_OPTIONS_H

#include "mm/xeen/dialogs/dialogs.h"

namespace MM {
namespace Xeen {

/**
 * XeenDS: the port's own options, opened from the control panel. Each row
 * toggles one option; the change applies at once and is kept between runs.
 */
class XeenDSOptions : public ButtonContainer {
private:
	XeenDSOptions(XeenEngine *vm) : ButtonContainer(vm) {}

	/**
	 * Inner handler for showing the dialog
	 */
	void execute();

	/**
	 * Gets the dialog text, with the current state of every option
	 */
	Common::String getText() const;

	/**
	 * Flips an option, saves it and shows its effect
	 */
	void toggle(int index);
public:
	/**
	 * Shows the options, in the control panel's window
	 */
	static void show(XeenEngine *vm);
};

} // End of namespace Xeen
} // End of namespace MM

#endif
