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

// XeenDS: lets an engine draw its own image on the top screen.
//
// The image is 256x192 CLUT8 and uses the game palette; it is converted to a
// direct-colour bitmap on the next updateScreen(). While active, the backend's
// own top screen use (zoomed game view or banner) is disabled. In debug builds
// the text console is drawn over it and can be toggled with L+R.

#ifndef BACKENDS_DS_DUAL_TOP_H
#define BACKENDS_DS_DUAL_TOP_H

#include "common/scummsys.h"

namespace DS {

void setTopScreenImage(const byte *pixels, int pitch);
void releaseTopScreen();

} // End of namespace DS

#endif
