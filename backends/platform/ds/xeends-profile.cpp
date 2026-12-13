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

#define FORBIDDEN_SYMBOL_EXCEPTION_printf

#include <portdefs.h> // Protect uintXX typedefs
#include <malloc.h>
#include <nds.h>

#include "backends/platform/ds/xeends-profile.h"
#include "backends/platform/ds/gui-stack.h"

#ifdef XEENDS_PROFILE

namespace XeenDSProfile {

static u64 g_accum[kSlotCount];
static u32 g_updates;
static u32 g_skipped;

uint64 now() { return tickGetCount(); }
void add(Slot slot, uint64 start) { g_accum[slot] += tickGetCount() - start; }
void countSkippedPresent() { ++g_skipped; }

// Main thread stack watermark. calico places the main stack in DTCM above
// .dtcm.bss unless __stacksize__ requests a larger one in main RAM.
extern "C" u8 __dtcm_bss_end[];
extern "C" u32 __stacksize__;
static const u8 kStackMarker = 0xA5;
static u8 *s_stackLow;
static u8 *s_stackPaintTop;

static u8 *currentSp() {
	u8 *sp;
	__asm__ volatile("mov %0, sp" : "=r"(sp));
	return sp;
}

void initStackWatermark() {
	u8 *sp = currentSp();
	const u8 *dtcmTop = (const u8 *)0x02FF4000;
	if (sp > __dtcm_bss_end && sp <= dtcmTop)
		s_stackLow = __dtcm_bss_end + 64;
	else if (__stacksize__ > 8192)
		s_stackLow = sp - (__stacksize__ - 4096);
	else
		return;
	// Leave a margin below the current frame for this function's own use.
	s_stackPaintTop = sp - 256;
	for (u8 *p = s_stackLow; p < s_stackPaintTop; ++p)
		*p = kStackMarker;
}

static u32 stackFreeBytes() {
	if (!s_stackLow)
		return 0;
	const u8 *p = s_stackLow;
	while (p < s_stackPaintTop && *p == kStackMarker)
		++p;
	return (u32)(p - s_stackLow);
}

static u64 s_lastAudioPoll;
static u64 s_maxAudioGap;

void audioPolled() {
	const u64 t = tickGetCount();
	if (s_lastAudioPoll && t - s_lastAudioPoll > s_maxAudioGap)
		s_maxAudioGap = t - s_lastAudioPoll;
	s_lastAudioPoll = t;
}

static u64 s_windowStart;

static const u32 kReportSeconds = 2;

static u32 percent(u64 part, u64 total) {
	return total ? (u32)((part * 100) / total) : 0;
}

void tick() {
	++g_updates;

	const u64 t = now();
	if (!s_windowStart) {
		s_windowStart = t;
		return;
	}

	const u64 window = t - s_windowStart;
	if (window < (u64)TICK_FREQ * kReportSeconds)
		return;

	const u64 busy = window - g_accum[kVBlankWait] - g_accum[kIdle];
	const struct mallinfo mi = mallinfo();

	// The text console is 32 columns wide: keep each line short.
	printf("upd %2lu skip %3lu busy %2lu idle %2lu\n",
		(unsigned long)((u64)g_updates * TICK_FREQ / window),
		(unsigned long)((u64)g_skipped * TICK_FREQ / window),
		(unsigned long)percent(busy, window),
		(unsigned long)percent(g_accum[kIdle], window));
	printf(" vbl %2lu scr %2lu mix %2lu heap %luK\n",
		(unsigned long)percent(g_accum[kVBlankWait], window),
		(unsigned long)percent(g_accum[kScreenUpload], window),
		(unsigned long)percent(g_accum[kAudioMix], window),
		(unsigned long)(mi.uordblks / 1024));
	printf(" 3d %2lu scn %2lu xs %2lu gap %lums\n",
		(unsigned long)percent(g_accum[kDraw3d], window),
		(unsigned long)percent(g_accum[kDrawScene], window),
		(unsigned long)percent(g_accum[kXeenScreen], window),
		(unsigned long)(s_maxAudioGap * 1000 / TICK_FREQ));
	s_maxAudioGap = 0;
	printf(" stk free main %lu gui %lu\n",
		(unsigned long)stackFreeBytes(), (unsigned long)DS::guiStackMinFree());

	for (int i = 0; i < kSlotCount; ++i)
		g_accum[i] = 0;
	g_updates = 0;
	g_skipped = 0;
	s_windowStart = now();
}

} // End of namespace XeenDSProfile

#endif
