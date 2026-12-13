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
#include <nds.h>

#include "backends/events/ds/ds-events.h"
#include "backends/platform/ds/osystem_ds.h"

// XeenDS: buttons are sampled from the VBlank IRQ (60 Hz) and their edges are
// latched until the next poll, so short presses are not lost while the engine
// is busy and polls infrequently.
static const u32 kLatchedKeys = KEY_A | KEY_B | KEY_X | KEY_Y | KEY_L | KEY_R |
	KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_START | KEY_SELECT;
static volatile u32 s_latchPressed = 0, s_latchReleased = 0, s_latchPrev = 0, s_latchHeld = 0;

namespace DS {
void sampleKeysFromVBlank() {
	const u32 cur = keysCurrent() & kLatchedKeys;
	s_latchPressed |= cur & ~s_latchPrev;
	s_latchReleased |= ~cur & s_latchPrev;
	s_latchPrev = cur;
	s_latchHeld = cur;
}
} // End of namespace DS

bool DSEventManager::pollEvent(Common::Event &event) {
	// Power events
	if (!pmMainLoop() && !_dsReset) {
		_dsReset = true;

		event = Common::Event();
		event.type = Common::EVENT_QUIT;

		return true;
	}

	return DefaultEventManager::pollEvent(event);
}

bool DSEventSource::pollEvent(Common::Event &event) {
	// Ensure the mixer and timers are updated frequently
	g_system->delayMillis(0);

	if (_eventQueue.empty()) {
		if (!_firstPoll) {
			_firstPoll = true;
			return false;
		}


		addEventsToQueue();
		if (_eventQueue.empty())
			return false;

		_firstPoll = false;
	}

	event = _eventQueue.pop();

	if (Common::isMouseEvent(event)) {
		g_system->warpMouse(event.mouse.x, event.mouse.y);
	}

	return true;
}

void DSEventSource::addJoyButtonEvent(u32 keysPressed, u32 keysReleased, u32 ndsKey, uint8 svmButton) {
	if (keysPressed & ndsKey || keysReleased & ndsKey) {
		Common::Event event;
		event.type = (keysPressed & ndsKey) ? Common::EVENT_JOYBUTTON_DOWN : Common::EVENT_JOYBUTTON_UP;
		event.joystick.button = svmButton;

		_eventQueue.push(event);
	}
}

void DSEventSource::addEventsToQueue() {
	Common::Event event;

	scanKeys();
	uint32 held = keysHeld(), keysPressed = keysDown(), keysReleased = keysUp();

	// Touch screen events
	if (_handleTouch) {
		if (held & KEY_TOUCH) {
			touchPosition touchPos;
			touchRead(&touchPos);
			event.mouse = dynamic_cast<OSystem_DS *>(g_system)->transformPoint(touchPos.px, touchPos.py);

			if (event.mouse.x != _lastTouch.x || event.mouse.y != _lastTouch.y) {
				event.type = Common::EVENT_MOUSEMOVE;
				_eventQueue.push(event);
			}
			if (keysPressed & KEY_TOUCH) {
				event.type = Common::EVENT_LBUTTONDOWN;
				_eventQueue.push(event);
			}

			_lastTouch = event.mouse;
		} else if (keysReleased & KEY_TOUCH) {
			event.mouse = _lastTouch;
			event.type = Common::EVENT_LBUTTONUP;
			_eventQueue.push(event);
		}
	}

	// Button events (latched in the VBlank IRQ, see sampleKeysFromVBlank)
	ArmIrqState irqState = armIrqLockByPsr();
	const u32 pressed = s_latchPressed, released = s_latchReleased, heldNow = s_latchHeld;
	s_latchPressed = s_latchReleased = 0;
	armIrqUnlockByPsr(irqState);

	// XeenDS: L+R together toggles the debug console over an engine top screen
	if ((pressed & (KEY_L | KEY_R)) && (heldNow & KEY_L) && (heldNow & KEY_R))
		OSystem_DS::instance()->toggleTopConsole();

	// XeenDS: L+SELECT sends F12 (the engine's top screen scale toggle) instead
	// of SELECT, which would open the virtual keyboard
	static bool selectCombo = false;
	u32 buttonsHeld = heldNow, buttonsPressed = pressed;
	if ((pressed & KEY_SELECT) && (heldNow & KEY_L) && !(_buttonsDown & KEY_SELECT)) {
		selectCombo = true;
		Common::Event keyEvent;
		keyEvent.type = Common::EVENT_KEYDOWN;
		keyEvent.kbd = Common::KeyState(Common::KEYCODE_F12);
		_eventQueue.push(keyEvent);
		keyEvent.type = Common::EVENT_KEYUP;
		_eventQueue.push(keyEvent);
	}
	if (selectCombo) {
		if (heldNow & KEY_SELECT) {
			buttonsHeld &= ~KEY_SELECT;
			buttonsPressed &= ~KEY_SELECT;
		} else {
			selectCombo = false;
			buttonsPressed &= ~KEY_SELECT;
		}
	}

	static const struct { u32 ndsKey; uint8 button; } kButtons[] = {
		{ KEY_L,      Common::JOYSTICK_BUTTON_LEFT_SHOULDER },
		{ KEY_R,      Common::JOYSTICK_BUTTON_RIGHT_SHOULDER },
		{ KEY_A,      Common::JOYSTICK_BUTTON_A },
		{ KEY_B,      Common::JOYSTICK_BUTTON_B },
		{ KEY_X,      Common::JOYSTICK_BUTTON_X },
		{ KEY_Y,      Common::JOYSTICK_BUTTON_Y },
		{ KEY_UP,     Common::JOYSTICK_BUTTON_DPAD_UP },
		{ KEY_DOWN,   Common::JOYSTICK_BUTTON_DPAD_DOWN },
		{ KEY_LEFT,   Common::JOYSTICK_BUTTON_DPAD_LEFT },
		{ KEY_RIGHT,  Common::JOYSTICK_BUTTON_DPAD_RIGHT },
		{ KEY_START,  Common::JOYSTICK_BUTTON_START },
		{ KEY_SELECT, Common::JOYSTICK_BUTTON_BACK },
	};

	for (const auto &b : kButtons) {
		const u32 k = b.ndsKey;
		const bool wasDown = (_buttonsDown & k) != 0;

		if (buttonsHeld & k) {
			// Released and pressed again between polls: emit the missed release first.
			if (wasDown && (released & k))
				addJoyButtonEvent(0, k, k, b.button);
			if (!wasDown || (released & k)) {
				addJoyButtonEvent(k, 0, k, b.button);
				_buttonsDown |= k;
			}
		} else {
			// Pressed and released between polls: still deliver the press.
			if (!wasDown && (buttonsPressed & k))
				addJoyButtonEvent(k, 0, k, b.button);
			if (wasDown || (buttonsPressed & k))
				addJoyButtonEvent(0, k, k, b.button);
			_buttonsDown &= ~k;
		}
	}
}
