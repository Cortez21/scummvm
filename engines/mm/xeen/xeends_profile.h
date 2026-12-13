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

// XeenDS: scoped timing hooks into the Nintendo DS backend profiler.
// Expands to nothing on other platforms and in DS release builds.

#ifndef XEEN_XEENDS_PROFILE_H
#define XEEN_XEENDS_PROFILE_H

#if defined(__DS__)
#include "backends/platform/ds/xeends-profile.h"
#endif

#ifdef XEENDS_PROFILE

namespace MM {
namespace Xeen {

class XeenDSProfScope {
	XeenDSProfile::Slot _slot;
	uint64 _start;
public:
	explicit XeenDSProfScope(XeenDSProfile::Slot slot) : _slot(slot), _start(XeenDSProfile::now()) {}
	~XeenDSProfScope() { XeenDSProfile::add(_slot, _start); }
};

} // End of namespace Xeen
} // End of namespace MM

#define XEENDS_PROF_SCOPE(slot) MM::Xeen::XeenDSProfScope xeendsProfScope_(XeenDSProfile::slot)

#else

#define XEENDS_PROF_SCOPE(slot) do {} while (0)

#endif

#endif
