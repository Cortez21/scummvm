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

#ifndef XEEN_DIALOGS_MAP_H
#define XEEN_DIALOGS_MAP_H

#include "common/keyboard.h"
#include "mm/xeen/dialogs/dialogs.h"

namespace MM {
namespace Xeen {

class XeenEngine;

class MapDialog: public ButtonContainer {
private:
	/**
	 * XeenDS: a landmark shown on the advanced city map
	 */
	struct CityIcon {
		int8 _x, _y;
		byte _kind;
	};
private:
	int _animFrame;
	SpriteResource _globalSprites;
	Common::Point _pt, _arrowPt;
	bool _frameEndFlag;
	bool _cityMap;			// XeenDS: advanced city map in use
	Common::Rect _cityBounds;	// XeenDS: maze cells the town covers
	Common::Array<CityIcon> _cityIcons;
private:
	MapDialog(XeenEngine *vm) : ButtonContainer(vm),
		_animFrame(0), _frameEndFlag(false), _cityMap(false) {}

	/**
	 * XeenDS: whether the current map is a town the advanced map applies to
	 */
	bool isTownMap() const;

	/**
	 * XeenDS: sets up the town bounds and the landmarks already explored
	 */
	void setupCityMap();

	/**
	 * XeenDS: keeps the view centre inside the town
	 */
	void clampCityView();

	/**
	 * XeenDS: draws the landmarks and the party arrow over the town map
	 */
	void drawCityOverlay();

	/**
	 * XeenDS: handles a key on the advanced city map. Returns true to close it
	 */
	bool handleCityKey(const Common::KeyState &keyState);

	/**
	 * Draws the map contents when outdoors
	 */
	void drawOutdoors();

	/**
	 * Draws the map contents when indoors
	 */
	void drawIndoors();

	/**
	 * Handles the display of the dialog
	 */
	void execute();
public:
	static void show(XeenEngine *vm);
};

} // End of namespace Xeen
} // End of namespace MM

#endif
