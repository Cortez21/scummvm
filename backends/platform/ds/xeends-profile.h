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

// XeenDS: lightweight sampling profiler for the DS backend.
// Only active in builds with the text console (debug builds); compiles to
// nothing otherwise. Reports to the text console every couple of seconds.

#ifndef BACKENDS_DS_XEENDS_PROFILE_H
#define BACKENDS_DS_XEENDS_PROFILE_H

#ifndef DISABLE_TEXT_CONSOLE
#define XEENDS_PROFILE 1
#endif

#ifdef XEENDS_PROFILE

#include "common/scummsys.h"

namespace XeenDSProfile {

enum Slot {
	kVBlankWait,   // time blocked in swiWaitForVBlank() inside updateScreen()
	kScreenUpload, // rest of updateScreen(): palette, cursor, VRAM copies
	kAudioMix,     // mixer callback (includes OPL emulation)
	kIdle,         // busy-wait in delayMillis()
	kDraw3d,       // Xeen: Interface::draw3d() total
	kDrawScene,    // Xeen: InterfaceScene::drawScene()
	kXeenScreen,   // Xeen: Screen::update() (dirty rect copy + present)
	kSlotCount
};

uint64 now();
void add(Slot slot, uint64 start);
void countSkippedPresent();

// Called whenever the audio stream is refilled; tracks the longest gap, which
// must stay below the stream buffer length (~740 ms) to avoid audible looping.
void audioPolled();

// Called once per presented frame; prints and resets every report interval.
void tick();

// Fills the unused part of the main thread stack with a marker so tick() can
// report how deep the stack has ever grown. Call early in main().
void initStackWatermark();

} // End of namespace XeenDSProfile

#define XEENDS_PROF_BEGIN(var) const uint64 var = XeenDSProfile::now()
#define XEENDS_PROF_END(slot, var) XeenDSProfile::add(XeenDSProfile::slot, var)

#else

#define XEENDS_PROF_BEGIN(var) do {} while (0)
#define XEENDS_PROF_END(slot, var) do {} while (0)

#endif

#endif
