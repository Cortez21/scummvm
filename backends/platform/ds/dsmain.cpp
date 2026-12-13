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


// - Remove scummconsole.c
// - Delete files

// - libcartreset
// - Alternative controls - tap for left click, double for right
// - Inherit the Earth?
// - Stereo audio?
// - Software scaler?
// - 100% scale

// - Arrow keys cause key events when keyboard enabled - Done
// - Mouse cursor display - Done
// - Disable scaler on options menu - Done
// - Fix scale icons on top screen - Done
// - Fseek optimisation? - No need
// - Fix agi hack to be cleaner - done
// - Fix not typing looong words - Done
// - Show keyboard by default in AGI games
// - Fix mouse moving when cursor on keyboard screen - Done
// - Fix 'fit' thingy always appearing - Done
// - check cine backbuffer code - Done
// - Add long filename support - Done
// - New icons
// - Add key config for gob engine: Start:F1, Shift-numbers: F keys - Done
// - Fix [ds] appearing in game menu

// - Find out what's going wrong when you turn the console off
// - enable console when asserting

// - Alternative controls?


// - Fix 512x256 backbuffer to 320x240 - Done
// - Fix keyboard appearing on wrong screen - Done
// - Volume amplify option
// - Make save/restore game screen use scaler buffer


// 1.0.0!
// - Fix text on tabs on config screen
// - Remove ini file debug msg
// - Memory size for ite
// - Try discworld?

// Allow use of printf for early startup diagnostics on the text console
#define FORBIDDEN_SYMBOL_EXCEPTION_printf

#include <portdefs.h> // Protect uintXX typedefs
#include <nds.h>

#include "backends/platform/ds/osystem_ds.h"
#include "backends/platform/ds/xeends-profile.h"
#include "backends/plugins/ds/ds-provider.h"
#include "base/main.h"

namespace DS {

///////////////////
// Fast Ram
///////////////////

#define FAST_RAM_SIZE (22500)
#define ITCM_DATA	__attribute__((section(".itcm")))

u8 *fastRamPointer;
u8 fastRamData[FAST_RAM_SIZE] ITCM_DATA;

void *fastRamAlloc(int size) {
	void *result = (void *) fastRamPointer;
	fastRamPointer += size;
	if(fastRamPointer > fastRamData + FAST_RAM_SIZE) {
		warning("FastRam (ITCM) allocation failed");
		return malloc(size);
	}
	return result;
}

void fastRamReset() {
	fastRamPointer = &fastRamData[0];
}

} // End of namespace DS

/////////////////
// Main
/////////////////

// XeenDS: calico keeps the main thread stack in DTCM (~15.8 KB) unless
// __stacksize__ asks for more, in which case it is allocated in main RAM.
#ifdef XEENDS_MAIN_STACK_SIZE
extern "C" { u32 __stacksize__ = XEENDS_MAIN_STACK_SIZE; }
#endif

int main(int argc, char **argv) {
#ifdef XEENDS_PROFILE
	XeenDSProfile::initStackWatermark();
#endif
#ifndef DISABLE_TEXT_CONSOLE
	videoSetModeSub(MODE_0_2D);
	vramSetBankC(VRAM_C_SUB_BG_0x06200000);
	// XeenDS: map at 30 KB (not 60 KB) so the top screen bitmap can use VRAM C from 32 KB
	consoleInit(NULL, 1, BgType_Text4bpp, BgSize_T_256x256, 15, 0, false, true);
#endif

	// XeenDS: the ARM9 may start at the DS-compatible 67 MHz even in DSi mode.
	// Request the DSi 134 MHz clock explicitly and report what we started with.
	if (isDSiMode()) {
		bool wasFast = setCpuClock(true);
		(void)wasFast;
#ifndef DISABLE_TEXT_CONSOLE
		printf("XeenDS: DSi mode, ARM9 was %s MHz, now %s MHz\n",
			wasFast ? "134" : "67", (REG_SCFG_CLK & SCFG_CLK_CPU_134MHz) ? "134" : "67");
#endif
	}

	g_system = new OSystem_DS();
	assert(g_system);

#ifdef DYNAMIC_MODULES
	PluginManager::instance().addPluginProvider(new DSPluginProvider());
#endif

	// Invoke the actual ScummVM main entry point:
	int res = scummvm_main(argc, argv);

	// Free OSystem
	g_system->destroy();

	return res;
}
