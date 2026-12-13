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

#include "common/config-manager.h"
#include "mm/xeen/dialogs/dialogs_xeends_options.h"
#include "mm/xeen/resources.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

namespace {

struct OptionInfo {
	const char *_label;
	const char *_configKey;
	bool XeenEngine::ExtendedOptions::*_value;
	bool _redrawParty;	// shown in the party strip
};

const OptionInfo OPTIONS[] = {
	{ "Numeric HP", "xeends_numeric_hp", &XeenEngine::ExtendedOptions::_numericHp, true },
	{ "City Map", "xeends_city_map", &XeenEngine::ExtendedOptions::_advancedCityMap, false },
	{ "Level Up", "xeends_level_up", &XeenEngine::ExtendedOptions::_levelUpIndicator, true },
	{ "Battle XP", "xeends_battle_xp", &XeenEngine::ExtendedOptions::_battleXp, false },
	{ "Item Costs", "ShowItemCosts", &XeenEngine::ExtendedOptions::_showItemCosts, false },
	{ "Durable Armor", "DurableArmor", &XeenEngine::ExtendedOptions::_durableArmor, false },
	{ "HP/SP Bars", "ShowHpSpBars", &XeenEngine::ExtendedOptions::_showHpSpBars, true }
};
const int OPTION_COUNT = ARRAYSIZE(OPTIONS);

// Rows, from the top of the window's inner area. A row is a list row for
// the D-pad highlight: wide and low, its text clear of the first 14 pixels
const int FIRST_ROW = 14;
const int ROW_STEP = 11;
const int BACK_ROW = FIRST_ROW + OPTION_COUNT * ROW_STEP + 2;
const int ROW_LEFT = 88, ROW_RIGHT = 248, INNER_TOP = 36;

} // End of anonymous namespace

void XeenDSOptions::show(XeenEngine *vm) {
	XeenDSOptions *dlg = new XeenDSOptions(vm);
	dlg->execute();
	delete dlg;
}

void XeenDSOptions::execute() {
	EventsManager &events = *_vm->_events;
	Windows &windows = *_vm->_windows;
	Window &w = windows[23];

	for (int idx = 0; idx < OPTION_COUNT; ++idx) {
		const int y = INNER_TOP + FIRST_ROW + idx * ROW_STEP;
		addButton(Common::Rect(ROW_LEFT, y - 1, ROW_RIGHT, y + 9), Common::KEYCODE_1 + idx);
	}
	addButton(Common::Rect(ROW_LEFT, INNER_TOP + BACK_ROW - 1, ROW_RIGHT, INNER_TOP + BACK_ROW + 9),
		Common::KEYCODE_ESCAPE);

	w.open();
	for (;;) {
		w.writeString("\r", false);
		w.writeString(getText(), false);
		w.frame();
		windows[3].update();
		w.update();

		events.pollEventsAndWait();
		checkEvents(_vm);
		if (_vm->shouldExit() || _buttonValue == Common::KEYCODE_ESCAPE)
			break;
		if (_buttonValue >= Common::KEYCODE_1 && _buttonValue < Common::KEYCODE_1 + OPTION_COUNT)
			toggle(_buttonValue - Common::KEYCODE_1);
	}
	w.close();
}

Common::String XeenDSOptions::getText() const {
	Common::String text = "\x1\f00\x3""c\v000\t000Options\x3l";
	for (int idx = 0; idx < OPTION_COUNT; ++idx) {
		const int y = FIRST_ROW + idx * ROW_STEP;
		text += Common::String::format("\v%03d\t016%s\t124%s\fd", y, OPTIONS[idx]._label,
			(_vm->_extOptions.*OPTIONS[idx]._value) ? Res.ON : Res.OFF);
	}
	text += Common::String::format("\x3""c\v%03d\t000Back\x3l", BACK_ROW);
	return text;
}

void XeenDSOptions::toggle(int index) {
	const OptionInfo &option = OPTIONS[index];
	bool &value = _vm->_extOptions.*option._value;
	value = !value;
	ConfMan.setBool(option._configKey, value);
	ConfMan.flushToDisk();

	if (option._redrawParty)
		_vm->_interface->drawParty(true);
}

} // End of namespace Xeen
} // End of namespace MM
