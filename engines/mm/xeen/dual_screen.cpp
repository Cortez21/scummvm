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
#include "common/system.h"
#include "engines/util.h"
#include "graphics/paletteman.h"
#include "mm/xeen/dual_screen.h"
#include "mm/xeen/dialogs/dialogs.h"
#include "mm/xeen/font.h"
#include "mm/xeen/interface.h"
#include "mm/xeen/party.h"
#include "mm/xeen/window.h"
#include "mm/xeen/xeen.h"

#ifdef __DS__
#include "backends/platform/ds/dual-top.h"
#endif

namespace MM {
namespace Xeen {

ButtonContainer *DualScreen::_activeContainer = nullptr;
uint32 DualScreen::_pollSerial = 0;
bool DualScreen::_waitingForKey = false;
bool DualScreen::_cutscene = false;
Common::Array<DualScreen::SeenContainer> DualScreen::_seenContainers;

// Window 2 is the combat monster list: it stays open during combat and is
// part of the explore panel rather than a dialog.
static const int kAmbientWindow = 2;
static const Common::Rect kFrameEdgeSrc(225, 0, 232, 74);	// 3D frame under the monster list
static const int kMessageWindow = 12;	// wide text window of locations and scripts

// Source rectangles (game coordinates)
static const Common::Rect kExploreTopSrc(0, 0, 232, 148);	// 3D view and gem bar
static const Common::Rect kPanelStatusSrc(226, 0, 320, 74);	// logo/minimap or combat list
static const Common::Rect kPanelIconsSrc(234, 74, 311, 138);	// 3x3 action icons
static const Common::Rect kPanelTabSrc(104, 135, 127, 149);	// gem: control panel button
static const Common::Rect kPanelPartySrc(4, 148, 228, 192);	// party portraits
static const Common::Rect kPortraitsArea(10, 150, 222, 182);	// the portrait buttons
static const Common::Rect kStoneSrc(234, 138, 310, 148);	// plain wall between icons and arrows

// Bottom screen, explore layout
static const Common::Rect kStatusDst(3, 3, 97, 77);
static const Common::Rect kMenuDst(3, 81, 97, 111);
static const Common::Rect kQuickSaveDst(3, 114, 49, 145);
static const Common::Rect kQuickLoadDst(51, 114, 97, 145);
const Common::Rect DualScreen::kQuickSaveSrc(330, 0, 350, 20);
const Common::Rect DualScreen::kQuickLoadSrc(360, 0, 380, 20);
static const Common::Rect kIconsDst(100, 3, 254, 131);
static const Common::Rect kPartyDst(16, 148, 240, 192);

// Top screen positions
static const Common::Rect kExploreTopDst(12, 22, 244, 170);			// 1:1
static const Common::Rect kExploreTopScaledDst(0, 14, 256, 177);	// x1.10
static const Common::Rect kFullTopDst(0, 16, 256, 176);

static const int kPanStep = 48;

DualScreen::DualScreen(XeenEngine *vm) : _vm(vm), _enabled(false), _stacked(false),
		_mode(kModeFull), _layoutValid(false), _topChanged(true), _forceCompose(true),
		_menuOpen(false), _partyStrip(false), _topShowsWorld(false), _topFrozen(false), _topScaled(false), _panelFocus(false),
		_navVisible(false), _selected(-1), _preferredValue(0), _stoneValid(false), _frameEdgeValid(false), _quickShown(false), _paletteHash(0), _lastContainer(nullptr), _pollAtNewest(0), _bottomChanged(true) {
}

DualScreen::~DualScreen() {
#ifdef __DS__
	if (_enabled)
		DS::releaseTopScreen();
#endif
	_top.free();
	_bottom.free();
	_stone.free();
	_frameEdge.free();
}

bool DualScreen::isRequested(const Common::String &target) {
	// On by default on the Nintendo DS, off elsewhere
	const Common::String &domain = target.empty() ? ConfMan.getActiveDomainName() : target;
	if (ConfMan.hasKey("xeends_dual", domain))
		return ConfMan.getBool("xeends_dual", domain);
#ifdef __DS__
	return true;
#else
	return false;
#endif
}

void DualScreen::initGraphics() {
	_enabled = isRequested();
	if (!_enabled) {
		::initGraphics(SCREEN_WIDTH, SCREEN_HEIGHT);
		return;
	}

#ifdef __DS__
	_stacked = false;
	::initGraphics(kWidth, kHeight);
#else
	_stacked = true;
	::initGraphics(kWidth, kHeight * 2);
#endif
	const Graphics::PixelFormat clut8 = Graphics::PixelFormat::createFormatCLUT8();
	_top.create(kWidth, kHeight, clut8);
	_bottom.create(kWidth, kHeight, clut8);
	_top.fillRect(Common::Rect(kWidth, kHeight), 0);
	_bottom.fillRect(Common::Rect(kWidth, kHeight), 0);

	// The message window (shop and tavern offers, script messages) spans
	// the whole 320 pixel width. Make it as wide as a DS screen and taller,
	// so its wrapped text fits without panning.
	if (_vm->_windows)
		(*_vm->_windows)[kMessageWindow].setBounds(Common::Rect(32, 143, 32 + kWidth, 199));
}

void DualScreen::noteActiveContainer(ButtonContainer *container) {
	++_pollSerial;
	if (container != _activeContainer && firstPoll(container) == 0) {
		SeenContainer seen;
		seen._container = container;
		seen._firstPoll = _pollSerial;
		_seenContainers.push_back(seen);
	}
	_activeContainer = container;
}

uint32 DualScreen::firstPoll(ButtonContainer *container) {
	for (uint idx = 0; idx < _seenContainers.size(); ++idx) {
		if (_seenContainers[idx]._container == container)
			return _seenContainers[idx]._firstPoll;
	}
	return 0;
}

void DualScreen::forgetContainer(ButtonContainer *container) {
	for (uint idx = 0; idx < _seenContainers.size(); ++idx) {
		if (_seenContainers[idx]._container == container) {
			_seenContainers.remove_at(idx);
			break;
		}
	}
	if (_activeContainer == container)
		_activeContainer = nullptr;
}

ButtonContainer *DualScreen::activeContainer() const {
	// The container that polled for input last is the one on screen. Some
	// menus only poll when an event arrives, so no timeout is applied.
	// Outside play the interface's buttons are not on screen.
	if (_activeContainer == (ButtonContainer *)_vm->_interface && _vm->_mode == MODE_STARTUP)
		return nullptr;
	return _activeContainer;
}

bool DualScreen::isPartyButton(const Common::Rect &bounds, int value) {
	return value >= Common::KEYCODE_F1 && value <= Common::KEYCODE_F6 &&
		kPanelPartySrc.contains(bounds);
}

static void extendRect(Common::Rect &r, const Common::Rect &add) {
	if (r.isEmpty())
		r = add;
	else
		r.extend(add);
}

DualScreen::Mode DualScreen::determineMode(Common::Rect &dialogRect, Common::Array<Common::Rect> &parts,
		Common::Rect &newest, uint &numWindows, bool &partyStrip, bool &hasButtons) const {
	dialogRect = Common::Rect();
	newest = Common::Rect();
	numWindows = 0;
	parts.clear();
	partyStrip = false;
	hasButtons = false;
	ButtonContainer *container = activeContainer();

	// While playing, _gameMode is GMODE_NONE and _mode tells the game state
	// The death animation covers the whole screen: show it like a cutscene
	// (_dead stays set when the game returns to the main menu afterwards)
	const bool partyDead = _vm->_party && _vm->_party->_dead && _vm->_mode != MODE_STARTUP;
	if (!_vm->_interface || _vm->_mode == MODE_STARTUP || partyDead || _cutscene) {
		if (partyDead || _cutscene)
			return kModeFull;	// no menu: the animation stays on the top screen
		if (container) {
			const Common::Array<UIButton> &buttons = container->getButtons();
			for (uint idx = 0; idx < buttons.size(); ++idx) {
				if (!buttons[idx]._bounds.isEmpty() && buttons[idx]._value)
					extendRect(dialogRect, buttons[idx]._bounds);
			}
			hasButtons = !dialogRect.isEmpty();
		}
		// A menu scroll is a window: it is open (and being drawn) before its
		// buttons are polled
		if (_vm->_windows && !_vm->_windows->getWindowStack().empty())
			hasButtons = true;
		return kModeFull;
	}

	Windows &windows = *_vm->_windows;
	const Common::Array<Window *> &stack = windows.getWindowStack();
	for (uint idx = 0; idx < stack.size(); ++idx) {
		if (stack[idx] != &windows[kAmbientWindow]) {
			extendRect(dialogRect, stack[idx]->getBounds());
			parts.push_back(stack[idx]->getBounds());
			newest = stack[idx]->getBounds();
		}
	}
	numWindows = parts.size();

	// Buttons count only if their container polled them since the newest
	// window opened; otherwise they are hidden under a window that just
	// waits for a key (message scrolls, map, quick reference)
	const bool containerLive = newest == _newestPart && _pollSerial != _pollAtNewest && !_waitingForKey;
	// Buttons outside every window (e.g. Yes/No icons) belong to a dialog
	// only if its container appeared after the newest window opened. An
	// older container (a location waiting under a message) has its menu
	// window closed: what lies under its buttons now is something else.
	const uint numWindowParts = parts.size();
	const bool freeAllowed = container && firstPoll(container) > _pollAtNewest;
	if (container && container != (ButtonContainer *)_vm->_interface && containerLive) {
		const Common::Array<UIButton> &buttons = container->getButtons();
		for (uint idx = 0; idx < buttons.size(); ++idx) {
			const UIButton &btn = buttons[idx];
			if (btn._bounds.isEmpty() || !btn._value)
				continue;
			bool inWindow = false;
			const Common::Point c((btn._bounds.left + btn._bounds.right) / 2, (btn._bounds.top + btn._bounds.bottom) / 2);
			for (uint w = 0; !inWindow && w < numWindowParts; ++w)
				inWindow = parts[w].contains(c);
			if (!inWindow && !freeAllowed)
				continue;
			// Party portraits are shown in their own strip
			if (!isPartyButton(btn._bounds, btn._value)) {
				extendRect(dialogRect, btn._bounds);
				parts.push_back(btn._bounds);
			}
		}
	}

	if (dialogRect.isEmpty())
		return kModeExplore;

	dialogRect.clip(Common::Rect(SCREEN_WIDTH, SCREEN_HEIGHT));
	// The portraits stay in their strip unless a window covers them. Check
	// each part: windows side by side can have a union that reaches them.
	partyStrip = true;
	for (uint idx = 0; idx < parts.size(); ++idx)
		partyStrip &= !parts[idx].intersects(kPortraitsArea);
	return kModeDialog;
}

void DualScreen::splitDialog(Common::Array<Common::Rect> &parts, uint &numWindows, Common::Rect &dialogRect,
		bool &partyStrip, Common::Array<Common::Rect> &topParts) const {
	topParts.clear();
	const int viewHeight = partyStrip ? kPartyDst.top : kHeight;
	if (numWindows < 2 || (dialogRect.width() <= kWidth && dialogRect.height() <= viewHeight))
		return;

	// A popup without buttons opened over an older window (e.g. the
	// resistances box over the character sheet) belongs to it: show them
	// together and pan, rather than moving the window to the top screen
	if (parts.size() == numWindows) {
		const Common::Rect &newestWin = parts[numWindows - 1];
		const Common::Point c((newestWin.left + newestWin.right) / 2, (newestWin.top + newestWin.bottom) / 2);
		for (uint idx = 0; idx + 1 < numWindows; ++idx) {
			if (parts[idx].contains(c))
				return;
		}
	}

	// The newest window and any window holding the active buttons stay on
	// the bottom screen; the rest is context that can be read on the top one
	Common::Array<Common::Rect> bottom, top;
	for (uint idx = 0; idx < numWindows; ++idx) {
		bool keep = idx == numWindows - 1;
		for (uint btn = numWindows; !keep && btn < parts.size(); ++btn)
			keep = parts[idx].contains((parts[btn].left + parts[btn].right) / 2,
				(parts[btn].top + parts[btn].bottom) / 2);
		if (keep)
			bottom.push_back(parts[idx]);
		else
			top.push_back(parts[idx]);
	}
	if (top.empty())
		return;
	for (uint btn = numWindows; btn < parts.size(); ++btn)
		bottom.push_back(parts[btn]);

	// A location waiting for any key under a message (e.g. tavern rumors):
	// its menu window offers nothing then, so only the message is shown and
	// the top screen keeps the location's picture
	if (_waitingForKey)
		top.clear();
	// Likewise a message without buttons (e.g. "use the Use command on your
	// turn" over the items list) is read on its own; the windows under it
	// come back once it is answered
	if (parts.size() == numWindows)
		top.clear();

	// A window the bottom ones were opened over (e.g. a location's side
	// menu under the "who will" question) is left out of the top screen:
	// the game screen holds the bottom window's pixels over it, so it would
	// show a copy of them (e.g. a guild's spell list under a purchase offer)
	for (uint idx = 0; idx < top.size(); ) {
		bool covered = false;
		for (uint b = 0; !covered && b < bottom.size(); ++b)
			covered = top[idx].intersects(bottom[b]);
		if (covered)
			top.remove_at(idx);
		else
			++idx;
	}

	Common::Rect rect;
	bool strip = true;
	for (uint idx = 0; idx < bottom.size(); ++idx) {
		extendRect(rect, bottom[idx]);
		strip &= !bottom[idx].intersects(kPortraitsArea);
	}
	if (rect.width() > kWidth)
		return;		// still too wide: pan over everything instead

	numWindows = bottom.size() - (parts.size() - numWindows);	// buttons are kept
	parts = bottom;
	dialogRect = rect;
	partyStrip = strip;
	topParts = top;
}

void DualScreen::gatherFreeButtons(Common::Array<Common::Rect> &parts, uint numWindows, Common::Rect &dialogRect,
		bool &partyStrip, Common::Array<Common::Rect> &freeParts) const {
	// Buttons that float outside the dialog's windows (e.g. the Yes/No
	// icons, drawn on the side panel) are shown centred above the windows,
	// next to the question they answer.
	freeParts.clear();
	if (numWindows == 0)
		return;

	Common::Array<Common::Rect> kept, freeButtons;
	for (uint idx = 0; idx < parts.size(); ++idx) {
		bool inWindow = idx < numWindows;
		const Common::Point c((parts[idx].left + parts[idx].right) / 2, (parts[idx].top + parts[idx].bottom) / 2);
		for (uint w = 0; !inWindow && w < numWindows; ++w)
			inWindow = parts[w].contains(c);
		if (inWindow)
			kept.push_back(parts[idx]);
		else
			freeButtons.push_back(parts[idx]);
	}
	if (freeButtons.empty())
		return;

	Common::Rect rect, group;
	bool strip = true;
	for (uint idx = 0; idx < kept.size(); ++idx) {
		extendRect(rect, kept[idx]);
		strip &= !kept[idx].intersects(kPortraitsArea);
	}
	for (uint idx = 0; idx < freeButtons.size(); ++idx)
		extendRect(group, freeButtons[idx]);
	if (rect.width() > kWidth || group.width() > kWidth)
		return;
	if (strip && rect.height() + group.height() + 8 > kPartyDst.top) {
		// No room above the portraits (e.g. Yes/No beside a tall NPC
		// window): a question that is not about a character can do
		// without them
		for (uint idx = 0; idx < freeButtons.size(); ++idx) {
			if (isPartyButton(freeButtons[idx], Common::KEYCODE_F1))
				return;
		}
		strip = false;
	}
	if (rect.height() + group.height() + 8 > (strip ? kPartyDst.top : kHeight))
		return;

	parts = kept;
	dialogRect = rect;
	partyStrip = strip;
	freeParts = freeButtons;
}

void DualScreen::buildTopDialog() {
	// Centre the windows moved to the top screen, at 1:1
	_topDialogPanes.clear();
	if (_topParts.empty())
		return;
	Common::Rect u;
	for (uint idx = 0; idx < _topParts.size(); ++idx)
		extendRect(u, _topParts[idx]);
	const int dx = (kWidth - u.width()) / 2 - u.left;
	const int dy = (kHeight - u.height()) / 2 - u.top;
	const Common::Rect screenRect(kWidth, kHeight);
	for (uint idx = 0; idx < _topParts.size(); ++idx) {
		Common::Rect d = _topParts[idx];
		d.translate(dx, dy);
		d.clip(screenRect);
		if (d.isEmpty())
			continue;
		Common::Rect s = d;
		s.translate(-dx, -dy);
		_topDialogPanes.push_back(Pane(s, d));
	}
}

void DualScreen::buildLayout(Mode mode, const Common::Rect &dialogRect) {
	_bottomPanes.clear();
	_content = Common::Rect();

	switch (mode) {
	case kModeExplore:
		_topPane = Pane(kExploreTopSrc, _topScaled ? kExploreTopScaledDst : kExploreTopDst);
		_bottomPanes.push_back(Pane(kPanelStatusSrc, kStatusDst));
		_bottomPanes.push_back(Pane(kPanelTabSrc, kMenuDst, kPaneMenuButton));
		_bottomPanes.push_back(Pane(kQuickSaveSrc, kQuickSaveDst, kPaneMenuButton));
		_bottomPanes.push_back(Pane(kQuickLoadSrc, kQuickLoadDst, kPaneMenuButton));
		_bottomPanes.push_back(Pane(kPanelIconsSrc, kIconsDst));
		_bottomPanes.push_back(Pane(kPanelPartySrc, kPartyDst));
		break;

	case kModeDialog:
		_content = dialogRect;
		_viewArea = Common::Rect(0, 0, kWidth, _partyStrip ? kPartyDst.top : kHeight);
		resetPan();
		break;

	case kModeFull:
	default:
		_topPane = Pane(Common::Rect(SCREEN_WIDTH, SCREEN_HEIGHT), kFullTopDst);
		_focusRect = dialogRect;
		// Cutscenes play on the top screen only; the bottom stays black
		// until there is a menu to use
		if (_menuOpen) {
			_content = Common::Rect(SCREEN_WIDTH, SCREEN_HEIGHT);
			_viewArea = Common::Rect(kWidth, kHeight);
			resetPan();
		}
		break;
	}
}

void DualScreen::updateViewPane() {
	if (_content.isEmpty())
		return;
	const int vw = MIN<int>(_content.width(), _viewArea.width());
	const int vh = MIN<int>(_content.height(), _viewArea.height());
	_pan.x = CLIP<int>(_pan.x, 0, _content.width() - vw);
	_pan.y = CLIP<int>(_pan.y, 0, _content.height() - vh);

	_viewSrc = Common::Rect(_content.left + _pan.x, _content.top + _pan.y,
		_content.left + _pan.x + vw, _content.top + _pan.y + vh);
	const int x = _viewArea.left + (_viewArea.width() - vw) / 2;
	const int y = _viewArea.top + (_viewArea.height() - vh) / 2;
	_viewDst = Common::Rect(x, y, x + vw, y + vh);

	// Only the dialog's own windows and buttons are shown, not what lies
	// between them
	_bottomPanes.clear();
	if (_mode == kModeDialog && !_freeParts.empty()) {
		// Floating buttons go centred above the windows (below if no room)
		Common::Rect group;
		for (uint idx = 0; idx < _freeParts.size(); ++idx)
			extendRect(group, _freeParts[idx]);
		const int gx = (kWidth - group.width()) / 2;
		int gy = _viewDst.top - group.height() - 6;
		if (gy < _viewArea.top)
			gy = MIN<int>(_viewDst.bottom + 6, _viewArea.bottom - group.height());
		for (uint idx = 0; idx < _freeParts.size(); ++idx) {
			Common::Rect d = _freeParts[idx];
			d.translate(gx - group.left, gy - group.top);
			_bottomPanes.push_back(Pane(_freeParts[idx], d));
		}
	}
	const int dx = _viewDst.left - _viewSrc.left, dy = _viewDst.top - _viewSrc.top;
	Common::Array<Common::Rect> parts;
	if (_mode == kModeDialog)
		parts = _contentParts;
	else
		parts.push_back(_content);
	for (uint idx = 0; idx < parts.size(); ++idx) {
		Common::Rect r = parts[idx];
		r.clip(_viewSrc);
		if (r.isEmpty())
			continue;
		Common::Rect d = r;
		d.translate(dx, dy);
		_bottomPanes.push_back(Pane(r, d));
	}
	if (_mode == kModeDialog && _partyStrip)
		_bottomPanes.push_back(Pane(kPanelPartySrc, kPartyDst));
}

void DualScreen::resetPan() {
	_pan = Common::Point(0, 0);
	if (_mode == kModeFull || _content.width() > _viewArea.width() || _content.height() > _viewArea.height()) {
		// Center on the buttons, if any, else on the whole content
		const Common::Rect &focus = _focusRect.isEmpty() || _mode != kModeFull ? _content : _focusRect;
		const int vw = MIN<int>(_content.width(), _viewArea.width());
		const int vh = MIN<int>(_content.height(), _viewArea.height());
		if (_mode == kModeFull) {
			_pan.x = (focus.left + focus.right) / 2 - _content.left - vw / 2;
			_pan.y = (focus.top + focus.bottom) / 2 - _content.top - vh / 2;
		}
	}
	updateViewPane();
}

void DualScreen::showNewest() {
	// A window opened over a wide dialog (e.g. "who will" beside a location)
	// is what needs an answer: bring all of it into view
	if (_mode != kModeDialog || _newestPart.isEmpty() || _content.isEmpty())
		return;
	const int vw = MIN<int>(_content.width(), _viewArea.width());
	const int vh = MIN<int>(_content.height(), _viewArea.height());
	const Common::Point old = _pan;
	if (_newestPart.right > _content.left + _pan.x + vw)
		_pan.x = _newestPart.right - _content.left - vw;
	if (_newestPart.left < _content.left + _pan.x)
		_pan.x = _newestPart.left - _content.left;
	if (_newestPart.bottom > _content.top + _pan.y + vh)
		_pan.y = _newestPart.bottom - _content.top - vh;
	if (_newestPart.top < _content.top + _pan.y)
		_pan.y = _newestPart.top - _content.top;
	if (_pan != old) {
		updateViewPane();
		_forceCompose = true;
	}
}

void DualScreen::ensureVisible(const Common::Rect &gameRect) {
	if (_content.isEmpty() || !_content.contains(gameRect.left, gameRect.top))
		return;
	// Portraits in their own strip are always visible
	if (_mode == kModeDialog && _partyStrip && kPanelPartySrc.contains(gameRect))
		return;
	const Common::Rect view = _viewSrc;
	const Common::Point old = _pan;
	Common::Rect target = gameRect;
	if (target.width() > view.width() - 8) {
		// Wider than the screen (a list row): keep its start in view, so
		// moving between it and narrower buttons does not pan back and forth
		target.right = target.left + MIN<int>(target.width(), 64);
	}
	if (target.left < view.left)
		_pan.x -= view.left - target.left + 4;
	else if (target.right > view.right)
		_pan.x += target.right - view.right + 4;
	if (target.top < view.top)
		_pan.y -= view.top - target.top + 4;
	else if (target.bottom > view.bottom)
		_pan.y += target.bottom - view.bottom + 4;
	if (_pan != old) {
		updateViewPane();
		_forceCompose = true;
	}
}

bool DualScreen::mapGameToDst(const Common::Rect &gameRect, Common::Rect &dstRect) const {
	const Common::Point center((gameRect.left + gameRect.right) / 2, (gameRect.top + gameRect.bottom) / 2);
	for (uint idx = 0; idx < _bottomPanes.size(); ++idx) {
		const Pane &p = _bottomPanes[idx];
		if (!p._src.contains(center))
			continue;
		if (p._kind == kPaneMenuButton) {
			dstRect = p._dst;
			return true;
		}

		Common::Rect r = gameRect;
		r.clip(p._src);
		const int sw = p._src.width(), sh = p._src.height();
		const int dw = p._dst.width(), dh = p._dst.height();
		dstRect = Common::Rect(
			p._dst.left + (r.left - p._src.left) * dw / sw,
			p._dst.top + (r.top - p._src.top) * dh / sh,
			p._dst.left + (r.right - p._src.left) * dw / sw,
			p._dst.top + (r.bottom - p._src.top) * dh / sh);
		return !dstRect.isEmpty();
	}
	return false;
}

bool DualScreen::mapDstToGame(const Common::Point &pt, Common::Point &gamePt) const {
	for (uint idx = 0; idx < _bottomPanes.size(); ++idx) {
		const Pane &p = _bottomPanes[idx];
		if (!p._dst.contains(pt) || p._src.isEmpty())
			continue;
		if (p._kind == kPaneMenuButton) {
			gamePt = Common::Point((p._src.left + p._src.right) / 2, (p._src.top + p._src.bottom) / 2);
			return true;
		}
		gamePt.x = p._src.left + (pt.x - p._dst.left) * p._src.width() / p._dst.width();
		gamePt.y = p._src.top + (pt.y - p._dst.top) * p._src.height() / p._dst.height();
		return true;
	}
	return false;
}

bool DualScreen::mapToGame(const Common::Point &sysPt, Common::Point &gamePt) const {
	if (_stacked) {
		if (sysPt.y < kHeight) {
			// Top half (desktop testing only): the 3D view is shown 1:1
			if (_mode == kModeExplore && _topPane._dst.contains(sysPt)) {
				const Pane &p = _topPane;
				gamePt = Common::Point(p._src.left + (sysPt.x - p._dst.left) * p._src.width() / p._dst.width(),
					p._src.top + (sysPt.y - p._dst.top) * p._src.height() / p._dst.height());
				return true;
			}
			return false;
		}
		return mapDstToGame(Common::Point(sysPt.x, sysPt.y - kHeight), gamePt);
	}

	if (_mode == kModeFull && !_menuOpen) {
		// Black bottom screen during a cutscene: a tap anywhere skips it
		gamePt = Common::Point(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2);
		return true;
	}

	return mapDstToGame(sysPt, gamePt);
}

Common::Point DualScreen::navPosition(const Common::Rect &gameRect) const {
	if (_mode == kModeExplore) {
		Common::Rect r;
		if (mapGameToDst(gameRect, r))
			return Common::Point((r.left + r.right) / 2, (r.top + r.bottom) / 2);
	} else if (_partyStrip && kPanelPartySrc.contains(gameRect)) {
		// The strip is below the dialog, whatever the dialog's position
		return Common::Point((gameRect.left + gameRect.right) / 2, 1000);
	}
	return Common::Point((gameRect.left + gameRect.right) / 2, (gameRect.top + gameRect.bottom) / 2);
}

void DualScreen::buildTargets() {
	const int oldCount = _targets.size();
	Common::Point oldCenter(-1, -1);
	if (_selected >= 0 && _selected < oldCount) {
		const Common::Rect &r = _targets[_selected];
		oldCenter = Common::Point((r.left + r.right) / 2, (r.top + r.bottom) / 2);
	}
	_targets.clear();
	_targetValues.clear();

	ButtonContainer *container = nullptr;
	if (_mode == kModeExplore) {
		container = _panelFocus ? (ButtonContainer *)_vm->_interface : nullptr;
	} else {
		container = activeContainer();
		// A dialog that waits for any key (map, quick reference, messages)
		// polls no buttons: the last polled container's buttons are hidden
		// under it. Only use buttons polled since the newest window opened.
		if (_mode == kModeDialog && (container == (ButtonContainer *)_vm->_interface ||
				_pollSerial == _pollAtNewest || _waitingForKey))
			container = nullptr;
	}

	// The combat monster list replaces the minimap while fighting
	bool combatList = false;
	if (_mode == kModeExplore) {
		Windows &windows = *_vm->_windows;
		const Common::Array<Window *> &stack = windows.getWindowStack();
		for (uint idx = 0; idx < stack.size(); ++idx)
			combatList |= stack[idx] == &windows[kAmbientWindow];
	}

	if (container) {
		const Common::Array<UIButton> &buttons = container->getButtons();
		for (uint idx = 0; idx < buttons.size(); ++idx) {
			const UIButton &btn = buttons[idx];
			if (btn._bounds.isEmpty() || !btn._value)
				continue;
			const Common::Point c((btn._bounds.left + btn._bounds.right) / 2,
				(btn._bounds.top + btn._bounds.bottom) / 2);
			bool shown;
			if (_mode == kModeExplore) {
				Common::Rect r;
				const bool monsterRow = btn._value >= Common::KEYCODE_1 && btn._value <= Common::KEYCODE_3;
				if ((monsterRow && !combatList) || (btn._value == Common::KEYCODE_EQUALS && combatList))
					continue;
				shown = mapGameToDst(btn._bounds, r);
			} else {
				shown = _content.contains(c) || (_partyStrip && isPartyButton(btn._bounds, btn._value));
				for (uint f = 0; !shown && f < _freeParts.size(); ++f)
					shown = _freeParts[f].contains(c);
			}
			if (shown) {
				_targets.push_back(btn._bounds);
				_targetValues.push_back(btn._value);
			}
		}

		// A location takes clicks on the portraits without party buttons:
		// let the D-pad reach them too
		bool hasParty = false;
		for (uint idx = 0; idx < buttons.size(); ++idx)
			hasParty |= isPartyButton(buttons[idx]._bounds, buttons[idx]._value);
		if (_mode == kModeDialog && _partyStrip && container->selectsParty() && !hasParty) {
			for (uint idx = 0; idx < _vm->_party->_activeParty.size(); ++idx) {
				_targets.push_back(Common::Rect(Res.CHAR_FACES_X[idx], 150, Res.CHAR_FACES_X[idx] + 32, 182));
				_targetValues.push_back(Common::KEYCODE_F1 + idx);
			}
		}
	}

	if (_targets.empty()) {
		_selected = -1;
	} else if ((int)_targets.size() != oldCount || _selected < 0 || _selected >= (int)_targets.size()) {
		// Keep near the old selection, or start at the top left
		int best = 0, bestDist = 0x7fffffff;
		for (uint idx = 0; idx < _targets.size(); ++idx) {
			const Common::Rect &r = _targets[idx];
			int dist;
			if (oldCenter.x >= 0) {
				const int dx = (r.left + r.right) / 2 - oldCenter.x;
				const int dy = (r.top + r.bottom) / 2 - oldCenter.y;
				dist = dx * dx + dy * dy;
			} else {
				dist = r.left + r.top * 2;
			}
			if (dist < bestDist) {
				bestDist = dist;
				best = idx;
			}
		}
		_selected = best;
	}

	if (_preferredValue && _mode == kModeDialog) {
		for (uint idx = 0; idx < _targetValues.size(); ++idx) {
			if (_targetValues[idx] == _preferredValue) {
				_selected = idx;
				_preferredValue = 0;
				break;
			}
		}
	}
}

/** True for a button that is a line of a text list (e.g. an inventory item) */
static bool isListRow(const Common::Rect &bounds) {
	return bounds.width() >= 120 && bounds.height() <= 12;
}

/** True if a list line shows nothing (an empty inventory slot): not worth a stop */
static bool isEmptyRow(const Graphics::ManagedSurface &screen, const Common::Rect &bounds) {
	Common::Rect r(bounds.left + 14, bounds.top, bounds.right, bounds.bottom);
	r.clip(Common::Rect(screen.w, screen.h));
	if (r.isEmpty())
		return true;
	const byte background = *(const byte *)screen.getBasePtr(r.right - 1, r.top);
	int marks = 0;
	for (int y = r.top; y < r.bottom; ++y) {
		const byte *line = (const byte *)screen.getBasePtr(0, y);
		for (int x = r.left; x < r.right; ++x)
			marks += line[x] != background;
	}
	return marks < 8;
}

bool DualScreen::handleArrow(const Common::KeyState &kbd) {
	if (!_enabled)
		return false;

	if (kbd.flags & Common::KBD_CTRL) {
		// L/R: pan a dialog or menu that does not fit
		if (_mode == kModeExplore || _content.isEmpty() || _content.width() <= _viewArea.width())
			return false;
		if (kbd.keycode != Common::KEYCODE_LEFT && kbd.keycode != Common::KEYCODE_RIGHT)
			return false;
		_pan.x += kbd.keycode == Common::KEYCODE_LEFT ? -kPanStep : kPanStep;
		updateViewPane();
		_forceCompose = true;
		return true;
	}

	if (kbd.flags || (_mode == kModeExplore && !_panelFocus) || _targets.empty())
		return false;

	_forceCompose = true;
	if (!_navVisible || _selected < 0 || _selected >= (int)_targets.size()) {
		// First press only shows where the highlight is
		_navVisible = true;
		if (_selected < 0 || _selected >= (int)_targets.size())
			_selected = 0;
		if (_mode != kModeExplore)
			ensureVisible(_targets[_selected]);
		return true;
	}

	// Pick the nearest target in the pressed direction, preferring ones that
	// are aligned with the current one
	const Common::Point cur = navPosition(_targets[_selected]);
	int best = -1;
	int bestScore = 0x7fffffff;
	for (uint idx = 0; idx < _targets.size(); ++idx) {
		if ((int)idx == _selected)
			continue;
		if (isListRow(_targets[idx]) && isEmptyRow(*_vm->_screen, _targets[idx]))
			continue;
		const Common::Point pos = navPosition(_targets[idx]);
		int along, across;
		switch (kbd.keycode) {
		case Common::KEYCODE_UP:    along = cur.y - pos.y; across = pos.x - cur.x; break;
		case Common::KEYCODE_DOWN:  along = pos.y - cur.y; across = pos.x - cur.x; break;
		case Common::KEYCODE_LEFT:  along = cur.x - pos.x; across = pos.y - cur.y; break;
		case Common::KEYCODE_RIGHT: along = pos.x - cur.x; across = pos.y - cur.y; break;
		default: return false;
		}
		if (along <= 0)
			continue;
		if (isListRow(_targets[idx]) && (kbd.keycode == Common::KEYCODE_UP || kbd.keycode == Common::KEYCODE_DOWN)) {
			// A list line spans the dialog: anything above or below it is in line with it
			const Common::Rect &row = _targets[idx];
			across = cur.x < row.left ? row.left - cur.x : cur.x >= row.right ? cur.x - row.right + 1 : 0;
		}
		const int score = along + ABS(across) * 3;
		if (score < bestScore) {
			bestScore = score;
			best = idx;
		}
	}

	if (best >= 0)
		_selected = best;
	if (_mode != kModeExplore)
		ensureVisible(_targets[_selected]);
	return true;
}

DualScreen::ConfirmResult DualScreen::handleConfirm(Common::Point &clickPt) {
	if (!_enabled)
		return kConfirmNone;

	if (_mode == kModeFull && !_menuOpen) {
		// Cutscene: A skips it, like a click
		clickPt = Common::Point(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2);
		return kConfirmClick;
	}

	if (_mode == kModeExplore && !_panelFocus) {
		// Use what is in front of the party, like clicking the 3D view. In
		// combat that does nothing, so go to the panel's actions instead.
		if (_vm->_mode != MODE_COMBAT)
			return kConfirmAction;
		setPanelFocus(true);
		return kConfirmNone;
	}

	if (_selected < 0 || _selected >= (int)_targets.size()) {
		// A dialog without buttons waits for any key: A answers it
		return _mode == kModeDialog ? kConfirmAction : kConfirmNone;
	}

	if (!_navVisible) {
		_navVisible = true;
		_forceCompose = true;
		if (_mode != kModeExplore)
			ensureVisible(_targets[_selected]);
		return kConfirmNone;
	}

	const Common::Rect &r = _targets[_selected];
	clickPt = Common::Point((r.left + r.right) / 2, (r.top + r.bottom) / 2);
	return kConfirmClick;
}

void DualScreen::setPanelFocus(bool focus) {
	_panelFocus = focus;
	_navVisible = focus;
	_forceCompose = true;
	buildTargets();
}

bool DualScreen::handleBack() {
	if (!_enabled)
		return false;
	if (_mode == kModeExplore) {
		// Escape does nothing while exploring: B switches the D-pad between
		// walking and the panel
		setPanelFocus(!_panelFocus);
		return true;
	}
	return false;
}

void DualScreen::cycleTopScale() {
	_topScaled = !_topScaled;
	_layoutValid = false;
	_topShowsWorld = false;
}

void DualScreen::noteTouch() {
	if (_navVisible) {
		_navVisible = false;
		_forceCompose = true;
	}
}

void DualScreen::drawPane(const Graphics::Surface &screen, Graphics::Surface &dest, const Pane &pane) const {
	const int sw = pane._src.width(), sh = pane._src.height();
	const int dw = pane._dst.width(), dh = pane._dst.height();
	if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0)
		return;

	if (sw == dw && sh == dh) {
		for (int y = 0; y < dh; ++y)
			memcpy(dest.getBasePtr(pane._dst.left, pane._dst.top + y),
				screen.getBasePtr(pane._src.left, pane._src.top + y), dw);
		return;
	}

	// Nearest-neighbour scaling
	int xMap[kWidth];
	for (int x = 0; x < dw && x < kWidth; ++x)
		xMap[x] = pane._src.left + x * sw / dw;

	for (int y = 0; y < dh; ++y) {
		const byte *srcRow = (const byte *)screen.getBasePtr(0, pane._src.top + y * sh / dh);
		byte *dstRow = (byte *)dest.getBasePtr(pane._dst.left, pane._dst.top + y);
		for (int x = 0; x < dw; ++x)
			dstRow[x] = srcRow[xMap[x]];
	}
}

bool DualScreen::combatListOpen() const {
	return _vm->_windows && (*_vm->_windows)[kAmbientWindow]._enabled;
}

void DualScreen::drawFrameEdge(Graphics::Surface &dest, const Pane &world) const {
	// Put the saved frame edge back where the monster list's scroll covers
	// the 3D view's frame (same nearest-neighbour mapping as drawPane)
	if (!_frameEdgeValid)
		return;
	const Common::Rect &s = world._src, &d = world._dst;
	const int sw = s.width(), sh = s.height(), dw = d.width(), dh = d.height();
	for (int y = 0; y < dh; ++y) {
		const int sy = s.top + y * sh / dh;
		if (sy < kFrameEdgeSrc.top || sy >= kFrameEdgeSrc.bottom)
			continue;
		byte *dstRow = (byte *)dest.getBasePtr(d.left, d.top + y);
		const byte *edgeRow = (const byte *)_frameEdge.getBasePtr(0, sy - kFrameEdgeSrc.top);
		for (int x = dw - 1; x >= 0; --x) {
			const int sx = s.left + x * sw / dw;
			if (sx < kFrameEdgeSrc.left)
				break;
			if (sx < kFrameEdgeSrc.right)
				dstRow[x] = edgeRow[sx - kFrameEdgeSrc.left];
		}
	}
}

void DualScreen::captureStone(const Graphics::Surface &screen) {
	_stone.create(kStoneSrc.width(), kStoneSrc.height(), Graphics::PixelFormat::createFormatCLUT8());
	for (int y = 0; y < kStoneSrc.height(); ++y)
		memcpy(_stone.getBasePtr(0, y), screen.getBasePtr(kStoneSrc.left, kStoneSrc.top + y), kStoneSrc.width());
	_stoneValid = true;
}

void DualScreen::fillStone(Graphics::Surface &dest, const Common::Rect &r) const {
	if (!_stoneValid) {
		dest.fillRect(r, 0);
		return;
	}

	// Brick courses, every other one shifted by half a texture
	const int sw = _stone.w, sh = _stone.h;
	for (int y = r.top; y < r.bottom; ++y) {
		const byte *src = (const byte *)_stone.getBasePtr(0, y % sh);
		const int shift = ((y / sh) & 1) ? sw / 2 : 0;
		byte *dst = (byte *)dest.getBasePtr(0, y);
		for (int x = r.left; x < r.right; ++x)
			dst[x] = src[(x + shift) % sw];
	}
}

byte DualScreen::nearestColor(const byte *pal, int r, int g, int b) {
	int best = 0, bestDist = 0x7fffffff;
	for (int idx = 0; idx < 256; ++idx) {
		const int dr = pal[idx * 3] - r, dg = pal[idx * 3 + 1] - g, db = pal[idx * 3 + 2] - b;
		const int dist = dr * dr * 3 + dg * dg * 4 + db * db * 2;
		if (dist < bestDist) {
			bestDist = dist;
			best = idx;
		}
	}
	return (byte)best;
}

void DualScreen::drawLabel(Graphics::Surface &dest, const Common::String &text, const Common::Rect &r,
		int scale, byte light, byte dark) const {
	const byte *font = FontData::_fontData;
	if (!font)
		return;
	const int widthOffset = _vm->getLanguage() == Common::RU_RUS ? 0x2000 : 0x1000;

	int textWidth = 0;
	for (uint idx = 0; idx < text.size(); ++idx)
		textWidth += font[widthOffset + (byte)text[idx]] * scale;
	const int x0 = (r.left + r.right - textWidth) / 2;
	const int y0 = (r.top + r.bottom - FONT_HEIGHT * scale) / 2;

	// A light copy one pixel down-right makes the text look engraved
	for (int pass = 0; pass < 2; ++pass) {
		const byte color = pass ? dark : light;
		int x = x0 + (pass ? 0 : scale / 2 + 1);
		const int yStart = y0 + (pass ? 0 : scale / 2 + 1);
		for (uint idx = 0; idx < text.size(); ++idx) {
			const byte c = (byte)text[idx];
			const byte *glyph = &font[c * 16];
			for (int gy = 0; gy < FONT_HEIGHT && c != ' '; ++gy) {
				uint16 line = READ_LE_UINT16(glyph + gy * 2);
				for (int gx = 0; gx < FONT_WIDTH; ++gx, line >>= 2) {
					if (!(line & 3))
						continue;
					Common::Rect px(x + gx * scale, yStart + gy * scale,
						x + (gx + 1) * scale, yStart + (gy + 1) * scale);
					px.clip(r);
					if (!px.isEmpty())
						dest.fillRect(px, color);
				}
			}
			x += font[widthOffset + c] * scale;
		}
	}
}

void DualScreen::drawMenuButton(Graphics::Surface &dest, const Pane &pane) {
	const Common::Rect &r = pane._dst;
	byte pal[256 * 3];
	g_system->getPaletteManager()->grabPalette(pal, 0, 256);
	const byte light = nearestColor(pal, 210, 210, 200);
	const byte dark = nearestColor(pal, 30, 30, 30);
	const byte face = nearestColor(pal, 130, 130, 125);

	// A raised stone tile like the action icons
	dest.fillRect(r, face);
	for (int i = 0; i < 2; ++i) {
		dest.hLine(r.left + i, r.top + i, r.right - 1 - i, light);
		dest.vLine(r.left + i, r.top + i, r.bottom - 1 - i, light);
		dest.hLine(r.left + i, r.bottom - 1 - i, r.right - 1 - i, dark);
		dest.vLine(r.right - 1 - i, r.top + i, r.bottom - 1 - i, dark);
	}
	const Common::Rect inner(r.left + 2, r.top + 2, r.right - 2, r.bottom - 2);
	if (pane._src == kQuickSaveSrc)
		drawLabel(dest, "Save", inner, 1, light, dark);
	else if (pane._src == kQuickLoadSrc)
		drawLabel(dest, "Load", inner, 1, light, dark);
	else
		drawLabel(dest, "Menu", inner, 2, light, dark);
}

byte DualScreen::highlightColor() const {
	byte pal[256 * 3];
	g_system->getPaletteManager()->grabPalette(pal, 0, 256);

	// Pick the most saturated bright yellow available
	int best = 255, bestScore = -100000;
	for (int idx = 1; idx < 256; ++idx) {
		const int r = pal[idx * 3], g = pal[idx * 3 + 1], b = pal[idx * 3 + 2];
		const int score = r + g - 2 * b - ABS(r - g);
		if (score > bestScore) {
			bestScore = score;
			best = idx;
		}
	}
	return (byte)best;
}

void DualScreen::drawPanIndicators() {
	if (_content.isEmpty())
		return;
	const Common::Rect &view = _viewSrc;
	const Common::Rect &dst = _viewDst;
	const byte color = highlightColor();
	const int cx = (dst.left + dst.right) / 2, cy = (dst.top + dst.bottom) / 2;

	for (int i = 0; i < 5; ++i) {
		if (view.left > _content.left)
			_bottom.vLine(dst.left + i, cy - i, cy + i, color);
		if (view.right < _content.right)
			_bottom.vLine(dst.right - 1 - i, cy - i, cy + i, color);
		if (view.top > _content.top)
			_bottom.hLine(cx - i, dst.top + i, cx + i, color);
		if (view.bottom < _content.bottom)
			_bottom.hLine(cx - i, dst.bottom - 1 - i, cx + i, color);
	}
}

byte DualScreen::listHighlightColor() const {
	byte pal[256 * 3];
	g_system->getPaletteManager()->grabPalette(pal, 0, 256);

	// A strong blue: readable on parchment and unlike the green of a chosen
	// item, the yellow of hotkeys and the red of broken items
	int best = 1, bestScore = -100000;
	for (int idx = 1; idx < 256; ++idx) {
		const int r = pal[idx * 3], g = pal[idx * 3 + 1], b = pal[idx * 3 + 2];
		const int score = 2 * b - r - g - ABS(b - 200) / 2;
		if (score > bestScore) {
			bestScore = score;
			best = idx;
		}
	}
	return (byte)best;
}

void DualScreen::drawHighlight() {
	if (!_navVisible || _selected < 0 || _selected >= (int)_targets.size())
		return;

	Common::Rect r;
	if (!mapGameToDst(_targets[_selected], r))
		return;

	if (isListRow(_targets[_selected])) {
		// Recolour the line's dark text instead of framing it: a frame would
		// cover parts of the small font. The item's icon at the left is skipped.
		byte pal[256 * 3];
		g_system->getPaletteManager()->grabPalette(pal, 0, 256);
		const byte color = listHighlightColor();
		Common::Rect text(r.left + 14, r.top, r.right, r.bottom);
		text.clip(Common::Rect(kWidth, kHeight));
		int recoloured = 0;
		for (int y = text.top; y < text.bottom; ++y) {
			byte *line = (byte *)_bottom.getBasePtr(0, y);
			for (int x = text.left; x < text.right; ++x) {
				const byte *c = &pal[line[x] * 3];
				if (c[0] + c[1] + c[2] < 3 * 80) {
					line[x] = color;
					++recoloured;
				}
			}
		}
		if (recoloured < 8 && !text.isEmpty()) {
			// Coloured text (e.g. a spell list) has no dark pixels: recolour
			// everything that is not the line's background
			// (such lists have no icon, so the whole line is text)
			Common::Rect all(r);
			all.clip(Common::Rect(kWidth, kHeight));
			const byte background = *(const byte *)_bottom.getBasePtr(text.right - 1, text.top);
			for (int y = all.top; y < all.bottom; ++y) {
				byte *line = (byte *)_bottom.getBasePtr(0, y);
				for (int x = all.left; x < all.right; ++x) {
					if (line[x] != background)
						line[x] = color;
				}
			}
		}
		return;
	}
	drawCursorFrame(r);
}

byte DualScreen::closestColor(int r, int g, int b) {
	byte pal[256 * 3];
	g_system->getPaletteManager()->grabPalette(pal, 0, 256);
	int best = 0, bestDist = 0x7fffffff;
	for (int idx = 0; idx < 256; ++idx) {
		const int dr = pal[idx * 3] - r, dg = pal[idx * 3 + 1] - g, db = pal[idx * 3 + 2] - b;
		const int dist = 2 * dr * dr + 4 * dg * dg + db * db;
		if (dist < bestDist) {
			bestDist = dist;
			best = idx;
		}
	}
	return (byte)best;
}

void DualScreen::drawCursorFrame(const Common::Rect &rect) {
	// Corner brackets in muted gold, like the trim of the game's panels,
	// with a dark outline so they read on stone and parchment alike
	const byte gold = closestColor(216, 168, 72);
	const byte light = closestColor(248, 224, 144);
	const byte dark = closestColor(24, 16, 8);

	Common::Rect r(rect);
	r.grow(1);
	const int arm = MAX<int>(4, MIN<int>(9, MIN<int>(r.width(), r.height()) / 3));
	const Common::Rect screenRect(kWidth, kHeight);

	// Each bracket is drawn in a corner-local frame: (dx, dy) grows inwards
	for (int corner = 0; corner < 4; ++corner) {
		const int sx = (corner & 1) ? -1 : 1, sy = (corner & 2) ? -1 : 1;
		const int ox = (corner & 1) ? r.right - 1 : r.left;
		const int oy = (corner & 2) ? r.bottom - 1 : r.top;
		for (int dy = -1; dy <= arm; ++dy) {
			for (int dx = -1; dx <= arm; ++dx) {
				// Bracket: two pixels thick, arm pixels long
				const bool inX = dy >= 0 && dy < 2 && dx >= 0 && dx < arm;
				const bool inY = dx >= 0 && dx < 2 && dy >= 0 && dy < arm;
				byte c;
				if (inX || inY) {
					c = (dx == 0 || dy == 0) ? light : gold;
				} else {
					// Outline: next to a bracket pixel
					bool near = false;
					for (int ny = dy - 1; ny <= dy + 1 && !near; ++ny)
						for (int nx = dx - 1; nx <= dx + 1 && !near; ++nx)
							near = (ny >= 0 && ny < 2 && nx >= 0 && nx < arm) ||
								(nx >= 0 && nx < 2 && ny >= 0 && ny < arm);
					if (!near)
						continue;
					c = dark;
				}
				const int x = ox + sx * dx, y = oy + sy * dy;
				if (screenRect.contains(x, y))
					*(byte *)_bottom.getBasePtr(x, y) = c;
			}
		}
	}
}

void DualScreen::compose(const Graphics::Surface &screen, const Common::Rect &dirty, bool full) {
	if (_mode == kModeExplore && !_stoneValid) {
		captureStone(screen);
		full = true;
	}
	if (_mode == kModeExplore && !_frameEdgeValid && !combatListOpen()) {
		_frameEdge.create(kFrameEdgeSrc.width(), kFrameEdgeSrc.height(), Graphics::PixelFormat::createFormatCLUT8());
		for (int y = 0; y < kFrameEdgeSrc.height(); ++y)
			memcpy(_frameEdge.getBasePtr(0, y), screen.getBasePtr(kFrameEdgeSrc.left, kFrameEdgeSrc.top + y),
				kFrameEdgeSrc.width());
		_frameEdgeValid = true;
	}

	// Top screen
	if (_mode == kModeDialog && _topFrozen) {
		// Left as it was (dialog over the 3D view)
	} else if (_mode == kModeDialog && !_topDialogPanes.empty()) {
		// Older dialog windows (layout changes always repaint fully)
		if (full || _topShowsWorld) {
			fillStone(_top, Common::Rect(kWidth, kHeight));
			_topShowsWorld = false;
		}
		for (uint idx = 0; idx < _topDialogPanes.size(); ++idx) {
			const Pane &p = _topDialogPanes[idx];
			if (full || dirty.intersects(p._src)) {
				drawPane(screen, _top, p);
				_topChanged = true;
			}
		}
	} else if (_mode == kModeExplore || (_mode == kModeDialog && !_topShowsWorld)) {
		Pane world(kExploreTopSrc, _topScaled ? kExploreTopScaledDst : kExploreTopDst);
		if (full || !_topShowsWorld) {
			fillStone(_top, Common::Rect(kWidth, kHeight));
			_topChanged = true;
		}
		if (full || !_topShowsWorld || (_mode == kModeExplore && dirty.intersects(world._src))) {
			drawPane(screen, _top, world);
			if (combatListOpen())
				drawFrameEdge(_top, world);
			_topChanged = true;
		}
		_topShowsWorld = true;
	} else if (_mode == kModeFull) {
		if (_topShowsWorld) {
			_top.fillRect(Common::Rect(kWidth, kHeight), 0);
			_topShowsWorld = false;
			_topChanged = true;
		}
		// While a menu is open the top keeps the picture from before it opened,
		// so the menu is only shown once, on the bottom screen
		if (!_menuOpen && (full || !dirty.isEmpty())) {
			drawPane(screen, _top, _topPane);
			_topChanged = true;
		}
	}
	// Dialog mode: the top keeps showing the 3D view

	// Bottom screen
	if (full) {
		if (_mode == kModeFull) {
			_bottom.fillRect(Common::Rect(kWidth, kHeight), 0);
			if (!_menuOpen) {
				// Cutscene on the top screen: tell how to skip it
				byte pal[256 * 3];
				g_system->getPaletteManager()->grabPalette(pal, 0, 256);
				drawLabel(_bottom, "Press A or tap to skip", Common::Rect(0, 84, kWidth, 108), 1,
					nearestColor(pal, 0, 0, 0), nearestColor(pal, 170, 170, 170));
			}
		} else
			fillStone(_bottom, Common::Rect(kWidth, kHeight));
	}
	bool bottomDrawn = full;
	for (uint idx = 0; idx < _bottomPanes.size(); ++idx) {
		const Pane &p = _bottomPanes[idx];
		if (p._kind == kPaneMenuButton) {
			if (full && isQuickPane(p) && !_quickShown)
				fillStone(_bottom, p._dst);
			else if (full)
				drawMenuButton(_bottom, p);
		} else if (full || dirty.intersects(p._src)) {
			drawPane(screen, _bottom, p);
			bottomDrawn = true;
		}
	}
	if (bottomDrawn) {
		// Drawn over the panes, so redrawn with them
		drawPanIndicators();
		drawHighlight();
		_bottomChanged = true;
	}
}

void DualScreen::present() {
	if (_stacked) {
		g_system->copyRectToScreen(_top.getPixels(), _top.pitch, 0, 0, kWidth, kHeight);
		g_system->copyRectToScreen(_bottom.getPixels(), _bottom.pitch, 0, kHeight, kWidth, kHeight);
	} else {
		if (_bottomChanged)
			g_system->copyRectToScreen(_bottom.getPixels(), _bottom.pitch, 0, 0, kWidth, kHeight);
#ifdef __DS__
		if (_topChanged)
			DS::setTopScreenImage((const byte *)_top.getPixels(), _top.pitch);
#endif
	}
	_topChanged = false;
	_bottomChanged = false;
}

bool DualScreen::quickAvailable() const {
	// The game does not save during combat
	return _vm->_mode != MODE_COMBAT;
}

bool DualScreen::isQuickPane(const Pane &pane) {
	return pane._kind == kPaneMenuButton && (pane._src == kQuickSaveSrc || pane._src == kQuickLoadSrc);
}

void DualScreen::update(const Graphics::Surface &screen, const Common::Rect &dirty) {
	if (quickAvailable() != _quickShown) {
		_quickShown = quickAvailable();
		_forceCompose = true;
	}
	Common::Rect dialogRect, newest;
	Common::Array<Common::Rect> parts, topParts;
	bool partyStrip, hasButtons;
	uint numWindows;
	const Mode mode = determineMode(dialogRect, parts, newest, numWindows, partyStrip, hasButtons);
	Common::Array<Common::Rect> freeParts;
	if (mode == kModeDialog) {
		splitDialog(parts, numWindows, dialogRect, partyStrip, topParts);
		gatherFreeButtons(parts, numWindows, dialogRect, partyStrip, freeParts);
	}
	bool freePartsChanged = freeParts.size() != _freeParts.size();
	for (uint idx = 0; !freePartsChanged && idx < freeParts.size(); ++idx)
		freePartsChanged = freeParts[idx] != _freeParts[idx];
	if (freePartsChanged)
		_freeParts = freeParts;
	bool topPartsChanged = topParts.size() != _topParts.size();
	for (uint idx = 0; !topPartsChanged && idx < topParts.size(); ++idx)
		topPartsChanged = topParts[idx] != _topParts[idx];
	// Dialog windows lying over the 3D view (e.g. a guild's spell list under
	// a purchase offer) would be copied to the top screen with it: it keeps
	// the picture it had instead. A location's side menu only touches it.
	bool topFrozen = false;
	if (mode == kModeDialog && topParts.empty()) {
		for (uint idx = 0; !topFrozen && idx < parts.size(); ++idx) {
			Common::Rect r = parts[idx];
			r.clip(kExploreTopSrc);
			topFrozen = r.width() > 16 && r.height() > 16;
		}
	}
	_topFrozen = topFrozen;
	if (topPartsChanged) {
		_topParts = topParts;
		buildTopDialog();
	}
	const bool newestChanged = newest != _newestPart;
	_newestPart = newest;
	if (newestChanged)
		_pollAtNewest = _pollSerial;
	bool partsChanged = parts.size() != _contentParts.size();
	for (uint idx = 0; !partsChanged && idx < parts.size(); ++idx)
		partsChanged = parts[idx] != _contentParts[idx];
	if (partsChanged)
		_contentParts = parts;
	const bool layoutChanged = !_layoutValid || mode != _mode ||
		(mode == kModeDialog && (dialogRect != _content || partyStrip != _partyStrip || topPartsChanged || freePartsChanged)) ||
		(mode == kModeFull && (hasButtons != _menuOpen || (hasButtons && dialogRect != _focusRect)));

	if (layoutChanged) {
		if (mode != kModeExplore)
			_panelFocus = false;
		_mode = mode;
		_partyStrip = partyStrip;
		_menuOpen = hasButtons;
		_layoutValid = true;
		buildLayout(mode, dialogRect);
		showNewest();
	} else if (partsChanged && mode == kModeDialog) {
		updateViewPane();
		if (newestChanged)
			showNewest();
		_forceCompose = true;
	}

	// A new screen or dialog starts at its first button
	ButtonContainer *container = activeContainer();
	if (layoutChanged || container != _lastContainer) {
		_lastContainer = container;
		_targets.clear();
		_selected = -1;
		if (!layoutChanged && mode != kModeExplore)
			resetPan();
		_forceCompose = true;
	}

	// Navigation targets follow the active buttons, which can change at any time
	const uint oldTargets = _targets.size();
	const int oldSelected = _selected;
	buildTargets();
	if (_targets.size() != oldTargets || _selected != oldSelected) {
		_forceCompose = true;
		if (_navVisible && _selected >= 0 && _mode != kModeExplore)
			ensureVisible(_targets[_selected]);
	}

	// Colours picked from the palette (Menu button, highlight) need a repaint
	// after a palette change, e.g. a fade
	byte pal[256 * 3];
	g_system->getPaletteManager()->grabPalette(pal, 0, 256);
	uint32 paletteHash = 0;
	for (int idx = 0; idx < 256 * 3; ++idx)
		paletteHash = paletteHash * 31 + pal[idx];
	const bool paletteChanged = paletteHash != _paletteHash;
	_paletteHash = paletteHash;

	const bool full = layoutChanged || _forceCompose || paletteChanged;
	if (!dirty.isEmpty() || full) {
		_forceCompose = false;
		compose(screen, dirty, full);
		present();
	}

	g_system->updateScreen();
}

} // End of namespace Xeen
} // End of namespace MM
