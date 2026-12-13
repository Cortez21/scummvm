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

#include "mm/xeen/dialogs/dialogs_map.h"
#include "mm/xeen/resources.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

#define MAP_SIZE 16
#define MAP_DIFF (MAP_SIZE / 2)
#define MAP_XSTART 80
#define MAP_YSTART 38
#define TILE_WIDTH 10
#define TILE_HEIGHT 8

// XeenDS: Advanced City Map landmarks. Kinds 0-5 are the town services
// (BANK to TRAINING, the DoTownEvent actions); the rest come from what the
// game asks "Who will ..." about at a place.
enum CityIconKind {
	ICON_WELL = 6, ICON_TEACHER = 7, ICON_MEMBERSHIP = 8, ICON_COUNT = 9
};

// "Who will ..." verbs (Res.WHO_ACTIONS) that mark a landmark
enum {
	WHO_DRINK = 2, WHO_LEARN = 6, WHO_JOIN = 21
};

// 3x5 glyph rows (bit 2 is the left column) and plate/glyph colours
static const struct {
	byte _rows[5];
	byte _plate, _ink;
} CITY_ICONS[ICON_COUNT] = {
	{ { 6, 5, 6, 5, 6 }, 230, 0 },	// B: bank (yellow)
	{ { 3, 4, 2, 1, 6 }, 186, 1 },	// S: smithy (red)
	{ { 3, 4, 5, 5, 3 }, 118, 1 },	// G: guild (purple)
	{ { 7, 2, 2, 2, 7 }, 200, 0 },	// I: inn/tavern (orange)
	{ { 0, 2, 7, 2, 0 }, 40, 1 },	// +: temple (blue)
	{ { 7, 2, 2, 2, 2 }, 89, 0 },	// T: training grounds (green)
	{ { 5, 5, 7, 7, 5 }, 71, 1 },	// W: well (light blue)
	{ { 4, 4, 4, 4, 7 }, 3, 0 },	// L: skill teacher (white)
	{ { 5, 7, 7, 5, 5 }, 117, 1 }	// M: guild membership (purple)
};

// Map view size around its centre cell _pt
#define VIEW_LEFT (MAP_DIFF - 1)
#define VIEW_TOP (MAP_DIFF - 1)

void MapDialog::show(XeenEngine *vm) {
	MapDialog *dlg = new MapDialog(vm);
	dlg->execute();
	delete dlg;
}

void MapDialog::execute() {
	EventsManager &events = *_vm->_events;
	Interface &intf = *_vm->_interface;
	Map &map = *_vm->_map;
	Party &party = *_vm->_party;
	Windows &windows = *_vm->_windows;

	_pt = party._mazePosition;
	_globalSprites.load("global.icn");

	// XeenDS: the advanced map applies only to towns; elsewhere, and with the
	// option off, the map is the original one
	_cityMap = _vm->_extOptions._advancedCityMap && !map._isOutdoors && isTownMap();

	if (_pt.x < 8 && map.mazeData()._surroundingMazes._west == 0) {
		_arrowPt.x = _pt.x * 10 + 4;
		_pt.x = 7;
	} else if (_pt.x > 23) {
		_arrowPt.x = (byte)(_pt.x * 10 + 100);
		_pt.x = 23;
	} else if (_pt.x > 8 && map.mazeData()._surroundingMazes._east == 0) {
		_arrowPt.x = (byte)(_pt.x * 10 + 4);
		_pt.x = 7;
	} else {
		_arrowPt.x = 74;
	}

	if (_pt.y < 8 && map.mazeData()._surroundingMazes._south == 0) {
		_arrowPt.y = ((15 - _pt.y) << 3) + 13;
		_pt.y = 8;
	} else if (_pt.y > 24) {
		_arrowPt.y = ((15 - (_pt.y - 16)) << 3) + 13;
		_pt.y = 24;
	} else if (_pt.y >= 8 && map.mazeData()._surroundingMazes._north == 0) {
		_arrowPt.y = ((15 - _pt.y) << 3) + 13;
		_pt.y = 8;
	} else {
		_arrowPt.y = 69;
	}

	if (_cityMap)
		setupCityMap();

	windows[5].open();
	bool drawFlag = true;

#ifdef USE_TTS
	_vm->stopTextToSpeech();
#endif
	bool ttsVoiceText = true;

	events.updateGameCounter();
	do {
		if (drawFlag)
			intf.draw3d(false, false);
		windows[5].writeString("\r");

		if (map._isOutdoors)
			drawOutdoors();
		else
			drawIndoors();

		windows[5].frame();
		if (!map._isOutdoors) {
			map._tileSprites.draw(0, 52, Common::Point(76, 30));
			if (_cityMap)
				drawCityOverlay();
		} else if (_frameEndFlag) {
			_globalSprites.draw(0, party._mazeDirection + 1,
				Common::Point(_arrowPt.x + 76, _arrowPt.y + 25));
		}

		if (events.timeElapsed() > 5) {
			// Set the flag to make the basic arrow blinking effect
			_frameEndFlag = !_frameEndFlag;
			events.updateGameCounter();
		}

		windows[5].writeString(Common::String::format(Res.MAP_TEXT,
			map._mazeName.c_str(), party._mazePosition.x,
			party._mazePosition.y, Res.DIRECTION_TEXT[party._mazeDirection]), ttsVoiceText);
		ttsVoiceText = false;
		windows[5].update();
		windows[3].update();

		events.ipause5(2);
		drawFlag = false;

		if (_cityMap) {
			// XeenDS: the D-pad scrolls (held, it repeats) and A centres;
			// any other key or a tap closes the map, like the original
			events.repeatHeldMoveKey();
			bool done = false;
			PendingEvent pe;
			while (!done && events.getEvent(pe)) {
				if (pe.isKeyboard()) {
					done = handleCityKey(pe._keyState);
				} else {
					events.debounceMouse();
					done = true;
				}
			}
			if (done)
				break;
		} else if (events.isKeyMousePressed()) {
			break;
		}
	} while (!_vm->shouldExit());

#ifdef USE_TTS
	_vm->stopTextToSpeech();
#endif
	events.clearEvents();
	windows[5].close();
}

bool MapDialog::isTownMap() const {
	const int side = _vm->getGameID() == GType_Swords ? 2 : _vm->_files->_ccNum;
	const int mazeId = _vm->_party->_mazeId;
	for (int idx = 0; idx < 5; ++idx) {
		if (mazeId && Res.TOWN_MAP_NUMBERS[side][idx] == mazeId)
			return true;
	}

	return false;
}

void MapDialog::setupCityMap() {
	Map &map = *_vm->_map;
	Party &party = *_vm->_party;

	// A town may span the mazes to its sides (Rivercity is 2x2); maze
	// lookups reach one maze each way, as the original map does
	const SurroundingMazes &sides = map.mazeData()._surroundingMazes;
	_cityBounds = Common::Rect(sides._west ? -MAP_WIDTH : 0, sides._south ? -MAP_HEIGHT : 0,
		sides._east ? MAP_WIDTH * 2 : MAP_WIDTH, sides._north ? MAP_HEIGHT * 2 : MAP_HEIGHT);

	// The landmarks are in the town's event script, already loaded. Only
	// those on cells the party has explored are shown: the same cells the
	// map itself reveals (the original stepped-on flags, no new state)
	_cityIcons.clear();
	for (uint idx = 0; idx < map._events.size(); ++idx) {
		const MazeEvent &evt = map._events[idx];
		int kind = -1;
		if (evt._opcode == OP_DoTownEvent && evt._parameters.size() >= 1) {
			if (evt._parameters[0] <= TRAINING)
				kind = evt._parameters[0];
		} else if (evt._opcode == OP_WhoWill && evt._parameters.size() >= 2) {
			if (evt._parameters[0] == WHO_DRINK && evt._direction == DIR_ALL)
				kind = ICON_WELL;	// wells and the like, not potions on shelves
			else if (evt._parameters[0] == WHO_LEARN)
				kind = ICON_TEACHER;
			else if (evt._parameters[0] == WHO_JOIN)
				kind = ICON_MEMBERSHIP;
		}
		if (kind < 0 || !_cityBounds.contains(evt._position))
			continue;

		bool known = false;
		for (uint i = 0; i < _cityIcons.size() && !known; ++i)
			known = _cityIcons[i]._x == evt._position.x && _cityIcons[i]._y == evt._position.y;
		if (known)
			continue;

		if (map.mazeLookup(evt._position, 0, 0xffff) == INVALID_CELL ||
				!map.mazeDataCurrent()._steppedOnTiles[evt._position.y & 15][evt._position.x & 15])
			continue;

		CityIcon icon;
		icon._x = evt._position.x;
		icon._y = evt._position.y;
		icon._kind = kind;
		_cityIcons.push_back(icon);
	}

	// Start centred on the party; drawIndoors() never draws its own arrow
	_pt = party._mazePosition;
	clampCityView();
	_arrowPt = Common::Point(-100, -100);
}

void MapDialog::clampCityView() {
	_pt.x = CLIP<int16>(_pt.x, _cityBounds.left + VIEW_LEFT, _cityBounds.right - 1 - MAP_DIFF);
	_pt.y = CLIP<int16>(_pt.y, _cityBounds.top + MAP_DIFF, _cityBounds.bottom - 1 - VIEW_TOP);
}

void MapDialog::drawCityOverlay() {
	Party &party = *_vm->_party;
	Window &win = (*_vm->_windows)[0];
	const int left = _pt.x - VIEW_LEFT, top = _pt.y + VIEW_TOP;

	for (uint idx = 0; idx < _cityIcons.size(); ++idx) {
		const CityIcon &icon = _cityIcons[idx];
		const int xCtr = icon._x - left, yCtr = top - icon._y;
		if (xCtr < 0 || xCtr >= MAP_SIZE || yCtr < 0 || yCtr >= MAP_SIZE)
			continue;

		// A 9x8 plate with a black edge on the cell, which shows at the
		// tile position offset by (5, 4), where the party arrow goes
		const int x = MAP_XSTART + xCtr * TILE_WIDTH + 5;
		const int y = MAP_YSTART + yCtr * TILE_HEIGHT + 4;
		win.fillRect(Common::Rect(x, y, x + 9, y + 8), 0);
		win.fillRect(Common::Rect(x + 1, y + 1, x + 8, y + 7), CITY_ICONS[icon._kind]._plate);
		for (int row = 0; row < 5; ++row) {
			for (int col = 0; col < 3; ++col) {
				if (CITY_ICONS[icon._kind]._rows[row] & (4 >> col))
					win.fillRect(Common::Rect(x + 3 + col, y + 1 + row, x + 4 + col, y + 2 + row),
						CITY_ICONS[icon._kind]._ink);
			}
		}
	}

	// The party arrow, blinking, over the landmarks; none when scrolled away
	const int xCtr = party._mazePosition.x - left, yCtr = top - party._mazePosition.y;
	if (_frameEndFlag && xCtr >= 0 && xCtr < MAP_SIZE && yCtr >= 0 && yCtr < MAP_SIZE)
		_globalSprites.draw(0, party._mazeDirection + 1,
			Common::Point(MAP_XSTART + xCtr * TILE_WIDTH + 5, MAP_YSTART + yCtr * TILE_HEIGHT + 4));
}

bool MapDialog::handleCityKey(const Common::KeyState &keyState) {
	switch (keyState.keycode) {
	case Common::KEYCODE_UP:
	case Common::KEYCODE_KP8:
		++_pt.y;
		break;
	case Common::KEYCODE_DOWN:
	case Common::KEYCODE_KP2:
		--_pt.y;
		break;
	case Common::KEYCODE_LEFT:
	case Common::KEYCODE_KP4:
		--_pt.x;
		break;
	case Common::KEYCODE_RIGHT:
	case Common::KEYCODE_KP6:
		++_pt.x;
		break;
	case Common::KEYCODE_SPACE:	// A on the DS
	case Common::KEYCODE_RETURN:
	case Common::KEYCODE_KP_ENTER:
	case Common::KEYCODE_KP5:
		_pt = _vm->_party->_mazePosition;
		break;
	default:
		return true;
	}

	clampCityView();
	return false;
}

void MapDialog::drawOutdoors() {
	Map &map = *g_vm->_map;
	int v, frame;

	// Draw outdoors map
	for (int yp = MAP_YSTART, mazeY = _pt.y + MAP_DIFF - 1; mazeY >= (_pt.y - MAP_DIFF);
			--mazeY, yp += TILE_HEIGHT) {
		for (int xp = MAP_XSTART, mazeX = _pt.x - (MAP_DIFF - 1); mazeX <= (_pt.x + MAP_DIFF);
				xp += TILE_WIDTH, ++mazeX) {
			v = map.mazeLookup(Common::Point(mazeX, mazeY), 0);
			assert(v != INVALID_CELL);
			frame = map.mazeDataCurrent()._surfaceTypes[v];

			if (map._currentSteppedOn) {
				map._tileSprites.draw(0, frame, Common::Point(xp, yp));
			}
		}
	}

	for (int yp = MAP_YSTART, mazeY = _pt.y + MAP_DIFF - 1; mazeY >= (_pt.y - MAP_DIFF);
			--mazeY, yp += TILE_HEIGHT) {
		for (int xp = MAP_XSTART, mazeX = _pt.x - (MAP_DIFF - 1); mazeX <= (_pt.x + MAP_DIFF);
				xp += TILE_WIDTH, ++mazeX) {
			v = map.mazeLookup(Common::Point(mazeX, mazeY), 4);
			assert(v != INVALID_CELL);
			frame = map.mazeDataCurrent()._wallTypes[v];

			if (frame && map._currentSteppedOn)
				map._tileSprites.draw(0, frame + 16, Common::Point(xp, yp));
		}
	}

	for (int yp = MAP_YSTART, mazeY = _pt.y + MAP_DIFF - 1; mazeY >= (_pt.y - MAP_DIFF);
			--mazeY, yp += TILE_HEIGHT) {
		for (int xp = MAP_XSTART, mazeX = _pt.x - (MAP_DIFF - 1); mazeX <= (_pt.x + MAP_DIFF);
				xp += TILE_WIDTH, ++mazeX) {
			frame = map.mazeLookup(Common::Point(mazeX, mazeY), 8, 0xff);

			if (frame && map._currentSteppedOn)
				map._tileSprites.draw(0, frame + 32, Common::Point(xp, yp));
		}
	}
}

void MapDialog::drawIndoors() {
	Map &map = *g_vm->_map;
	Party &party = *g_vm->_party;
	int v, frame;
	int frame2 = _animFrame;
	_animFrame = (_animFrame + 2) % 8;

	// Draw indoors map
	frame2 = (frame2 + 2) % 8;

	// Draw default ground for all the valid explored areas
	for (int yp = MAP_YSTART, mazeY = _pt.y + MAP_DIFF - 1; mazeY >= (_pt.y - MAP_DIFF);
			yp += TILE_HEIGHT, --mazeY) {
		for (int xp = MAP_XSTART, mazeX = _pt.x - (MAP_DIFF - 1); mazeX <= (_pt.x + MAP_DIFF);
				xp += TILE_WIDTH, ++mazeX) {
			v = map.mazeLookup(Common::Point(mazeX, mazeY), 0, 0xffff);

			if (v != INVALID_CELL && map._currentSteppedOn)
				map._tileSprites.draw(0, 0, Common::Point(xp, yp));
		}
	}

	// Draw thinner ground tiles on the left edge of the map
	for (int yp = MAP_YSTART + 5, mazeY = _pt.y + MAP_DIFF - 1; mazeY >= (_pt.y - MAP_DIFF);
			yp += TILE_HEIGHT, --mazeY) {
		v = map.mazeLookup(Common::Point(_pt.x - 8, mazeY), 0, 0xffff);

		if (v != INVALID_CELL && map._currentSurfaceId != 0 && map._currentSteppedOn)
			map._tileSprites.draw(0, 36 + map.mazeData()._surfaceTypes[
				map._currentSurfaceId], Common::Point(75, yp));
	}

	// Draw thin tile portion on top-left corner of map
	v = map.mazeLookup(Common::Point(_pt.x - 8, _pt.y + 8), 0, 0xffff);
	if (v != INVALID_CELL && map._currentSurfaceId != 0 && map._currentSteppedOn)
		map._tileSprites.draw(0, 36 + map.mazeData()._surfaceTypes[
			map._currentSurfaceId], Common::Point(75, 35));

	// Draw any thin tiles at the very top of the map
	for (int xp = MAP_XSTART + 5, mazeX = _pt.x - (MAP_DIFF - 1); mazeX <= (_pt.x + MAP_DIFF);
			xp += TILE_WIDTH, ++mazeX) {
		v = map.mazeLookup(Common::Point(mazeX, _pt.y + 8), 0, 0xffff);

		if (v != INVALID_CELL && map._currentSurfaceId != 0 && map._currentSteppedOn)
			map._tileSprites.draw(0, 36 + map.mazeData()._surfaceTypes[
				map._currentSurfaceId], Common::Point(xp, 35));
	}

	// Draw the default ground tiles
	for (int yp = MAP_YSTART + 5, mazeY = _pt.y + MAP_DIFF - 1; mazeY >= (_pt.y - MAP_DIFF);
			yp += TILE_HEIGHT, --mazeY) {
		for (int xp = MAP_XSTART + 5, mazeX = _pt.x - (MAP_DIFF - 1); mazeX <= (_pt.x + MAP_DIFF);
				xp += TILE_WIDTH, ++mazeX) {
			v = map.mazeLookup(Common::Point(mazeX, mazeY), 0, 0xffff);

			if (v != INVALID_CELL && map._currentSurfaceId && map._currentSteppedOn)
				map._tileSprites.draw(0, 36 + map.mazeData()._surfaceTypes[
					map._currentSurfaceId], Common::Point(xp, yp));
		}
	}

	// Draw walls on left and top edges of map
	for (int xp = MAP_XSTART, yp = MAP_YSTART + (MAP_SIZE - 1) * TILE_HEIGHT,
			mazeX = _pt.x - (MAP_DIFF - 1), mazeY = _pt.y - MAP_DIFF;
			mazeX < (_pt.x + MAP_DIFF); xp += TILE_WIDTH, yp -= TILE_HEIGHT, ++mazeX, ++mazeY) {
		// Draw walls on left edge of map
		v = map.mazeLookup(Common::Point(_pt.x - 8, mazeY), 12);

		switch (v) {
		case SURFTYPE_DIRT:
			frame = 18;
			break;
		case SURFTYPE_SNOW:
			frame = 22;
			break;
		case SURFTYPE_SWAMP:
		case SURFTYPE_CLOUD:
			frame = 16;
			break;
		case SURFTYPE_LAVA:
		case SURFTYPE_DWATER:
			frame = 2;
			break;
		case SURFTYPE_DESERT:
			frame = 30;
			break;
		case SURFTYPE_ROAD:
			frame = 32;
			break;
		case SURFTYPE_TFLR:
			frame = 20;
			break;
		case SURFTYPE_SKY:
			frame = 28;
			break;
		case SURFTYPE_CROAD:
			frame = 14;
			break;
		case SURFTYPE_SEWER:
			frame = frame2 + 4;
			break;
		case SURFTYPE_SCORCH:
			frame = 24;
			break;
		case SURFTYPE_SPACE:
			frame = 26;
			break;
		default:
			frame = -1;
			break;
		}

		if (frame != -1 && map._currentSteppedOn)
			map._tileSprites.draw(0, frame, Common::Point(70, yp));

		// Draw walls on top edge of map
		v = map.mazeLookup(Common::Point(mazeX, _pt.y + 8), 0);

		switch (v) {
		case SURFTYPE_DIRT:
			frame = 19;
			break;
		case SURFTYPE_GRASS:
			frame = 35;
			break;
		case SURFTYPE_SNOW:
			frame = 23;
			break;
		case SURFTYPE_SWAMP:
		case SURFTYPE_CLOUD:
			frame = 17;
			break;
		case SURFTYPE_LAVA:
		case SURFTYPE_DWATER:
			frame = 3;
			break;
		case SURFTYPE_DESERT:
			frame = 31;
			break;
		case SURFTYPE_ROAD:
			frame = 33;
			break;
		case SURFTYPE_TFLR:
			frame = 21;
			break;
		case SURFTYPE_SKY:
			frame = 29;
			break;
		case SURFTYPE_CROAD:
			frame = 15;
			break;
		case SURFTYPE_SEWER:
			frame = frame2 + 5;
			break;
		case SURFTYPE_SCORCH:
			frame = 25;
			break;
		case SURFTYPE_SPACE:
			frame = 27;
			break;
		default:
			frame = -1;
			break;
		}

		if (frame != -1 && map._currentSteppedOn)
			map._tileSprites.draw(0, frame, Common::Point(xp, 30));
	}

	// Draw the walls for the remaining cells of the minimap
	for (int yp = MAP_YSTART, mazeY = _pt.y + MAP_DIFF - 1, yCtr = 0; yCtr < MAP_SIZE;
			yp += TILE_HEIGHT, --mazeY, ++yCtr) {
		for (int xp = MAP_XSTART, mazeX = _pt.x - (MAP_DIFF - 1), xCtr = 0; xCtr < MAP_SIZE;
				xp += TILE_WIDTH, ++mazeX, ++xCtr) {
			// Draw the arrow if at the correct position
			if ((_arrowPt.x / 10) == xCtr && (14 - (_arrowPt.y / 10)) == yCtr && _frameEndFlag) {
				_globalSprites.draw(0, party._mazeDirection + 1,
					Common::Point(_arrowPt.x + 81, _arrowPt.y + 29));
			}

			v = map.mazeLookup(Common::Point(mazeX, mazeY), 12);
			switch (v) {
			case 1:
				frame = 18;
				break;
			case 2:
				frame = 34;
				break;
			case 3:
				frame = 22;
				break;
			case 4:
			case 13:
				frame = 16;
				break;
			case 5:
			case 8:
				frame = 2;
				break;
			case 6:
				frame = 30;
				break;
			case 7:
				frame = 32;
				break;
			case 9:
				frame = 20;
				break;
			case 10:
				frame = 28;
				break;
			case 11:
				frame = 14;
				break;
			case 12:
				frame = frame2 + 4;
				break;
			case 14:
				frame = 24;
				break;
			case 15:
				frame = 26;
				break;
			default:
				frame = -1;
				break;
			}

			if (frame != -1 && map._currentSteppedOn)
				map._tileSprites.draw(0, frame, Common::Point(xp, yp));

			v = map.mazeLookup(Common::Point(mazeX, mazeY), 0);
			switch (v) {
			case 1:
				frame = 19;
				break;
			case 2:
				frame = 35;
				break;
			case 3:
				frame = 23;
				break;
			case 4:
			case 13:
				frame = 17;
				break;
			case 5:
			case 8:
				frame = 3;
				break;
			case 6:
				frame = 31;
				break;
			case 7:
				frame = 33;
				break;
			case 9:
				frame = 21;
				break;
			case 10:
				frame = 29;
				break;
			case 11:
				frame = 15;
				break;
			case 12:
				frame = frame2 + 5;
				break;
			case 14:
				frame = 25;
				break;
			case 15:
				frame = 27;
				break;
			default:
				frame = -1;
				break;
			}

			if (frame != -1 && map._currentSteppedOn)
				map._tileSprites.draw(0, frame, Common::Point(xp, yp));
		}
	}

	// Draw overlay on cells that haven't been stepped on yet
	for (int yp = MAP_YSTART, mazeY = _pt.y + MAP_DIFF - 1; mazeY >= (_pt.y - MAP_DIFF);
			yp += TILE_HEIGHT, --mazeY) {
		for (int xp = MAP_XSTART, mazeX = _pt.x - (MAP_DIFF - 1); mazeX <= (_pt.x + MAP_DIFF);
				xp += TILE_WIDTH, ++mazeX) {
			v = map.mazeLookup(Common::Point(mazeX, mazeY), 0, 0xffff);

			if (v == INVALID_CELL || !map._currentSteppedOn)
				map._tileSprites.draw(0, 1, Common::Point(xp, yp));
		}
	}
}

} // End of namespace Xeen
} // End of namespace MM
