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

// XeenDS: separate stack for the ScummVM GUI.
//
// calico runs the main thread on a ~15.8 KB stack in DTCM. That is fast and
// enough for the game engines, but deep GUI dialogs (launcher -> Game Options
// -> file browser) overflow it. Moving the whole main stack to main RAM costs
// a lot of game speed, so instead GUI dialogs run on their own 64 KB stack in
// main RAM while the game keeps the fast DTCM stack.

#ifndef BACKENDS_DS_GUI_STACK_H
#define BACKENDS_DS_GUI_STACK_H

#include "common/scummsys.h"

namespace DS {

// Calls fn(arg) on the GUI stack (allocated on first use). Nested calls run
// directly on the stack already in use. Falls back to the current stack if
// the allocation fails.
int runOnGuiStack(int (*fn)(void *), void *arg);

// Lowest number of untouched bytes seen on the GUI stack (0 if never used).
uint32 guiStackMinFree();

} // End of namespace DS

#endif
