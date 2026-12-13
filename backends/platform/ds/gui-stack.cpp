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

#include <portdefs.h> // Protect uintXX typedefs
#include <malloc.h>
#include <nds.h>

#include "backends/platform/ds/gui-stack.h"

// int xeendsCallOnStack(void *arg, int (*fn)(void *), void *stackTop)
// Switches sp to stackTop (8-byte aligned), calls fn(arg), restores sp.
__asm__(
	"	.text\n"
	"	.arm\n"
	"	.align 2\n"
	"	.global xeendsCallOnStack\n"
	"	.type xeendsCallOnStack, %function\n"
	"xeendsCallOnStack:\n"
	"	push {r4, lr}\n"
	"	mov r4, sp\n"
	"	mov sp, r2\n"
	"	blx r1\n"
	"	mov sp, r4\n"
	"	pop {r4, pc}\n"
	"	.size xeendsCallOnStack, . - xeendsCallOnStack\n"
);

extern "C" int xeendsCallOnStack(void *arg, int (*fn)(void *), void *stackTop);

namespace DS {

static const uint32 kGuiStackSize = 64 * 1024;
static const u8 kStackMarker = 0xA5;

static u8 *s_guiStack;
static bool s_onGuiStack;

int runOnGuiStack(int (*fn)(void *), void *arg) {
	if (s_onGuiStack)
		return fn(arg);

	if (!s_guiStack) {
		s_guiStack = (u8 *)memalign(8, kGuiStackSize);
		if (!s_guiStack)
			return fn(arg);
		memset(s_guiStack, kStackMarker, kGuiStackSize);
	}

	s_onGuiStack = true;
	const int result = xeendsCallOnStack(arg, fn, s_guiStack + kGuiStackSize);
	s_onGuiStack = false;
	return result;
}

uint32 guiStackMinFree() {
	if (!s_guiStack)
		return 0;
	uint32 n = 0;
	while (n < kGuiStackSize && s_guiStack[n] == kStackMarker)
		++n;
	return n;
}

} // End of namespace DS
