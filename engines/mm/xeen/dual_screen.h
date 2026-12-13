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

#ifndef XEEN_DUAL_SCREEN_H
#define XEEN_DUAL_SCREEN_H

#include "common/array.h"
#include "common/events.h"
#include "common/rect.h"
#include "common/str.h"
#include "graphics/surface.h"

namespace MM {
namespace Xeen {

class XeenEngine;
class ButtonContainer;

/**
 * XeenDS: presents the 320x200 Xeen screen on two 256x192 screens.
 *
 * The game keeps rendering into its normal 320x200 surface. On every update
 * this class composes two 256x192 images out of rectangles ("panes") of that
 * surface: on the Nintendo DS the bottom image is the system screen and the
 * top image goes to the second screen; elsewhere (for testing) both are
 * stacked in a 256x384 window.
 *
 * Layouts:
 * - Explore: top = 3D view at 1:1; bottom = touch panel (status/minimap,
 *   Menu button, action icons at 2x, party portraits).
 * - Dialog: the top keeps the 3D view; the dialog is shown 1:1 on the bottom
 *   screen above the party portraits. If it is too wide, older windows
 *   without the active buttons (e.g. an NPC's text beside a "who will"
 *   question) move to the top screen; failing that the view is panned.
 * - Full (title, menus, cutscenes): top = whole screen scaled down, frozen
 *   while a menu is open; bottom = 1:1 view of the menu.
 *
 * Touches on the bottom screen are mapped back to game coordinates. The
 * same buttons can be navigated with the D-pad: A presses, B goes back,
 * L/R pan wide dialogs.
 */
class DualScreen {
public:
	static const int kWidth = 256;
	static const int kHeight = 192;

	enum Mode { kModeFull, kModeExplore, kModeDialog };

	/**
	 * Button values of the quick save/load buttons under Menu. They are
	 * game buttons placed outside the 320x200 screen, so only the panel's
	 * own panes can press them.
	 */
	static const int kQuickSaveKey = Common::KEYCODE_F14;
	static const int kQuickLoadKey = Common::KEYCODE_F15;
	static const Common::Rect kQuickSaveSrc;
	static const Common::Rect kQuickLoadSrc;

	/** Custom engine actions sent by the keymapper in dual-screen mode */
	enum PadAction { kActionPadConfirm = 1, kActionPadBack = 2 };

	DualScreen(XeenEngine *vm);
	~DualScreen();

	/**
	 * True when dual-screen presentation is used: set by xeends_dual in the
	 * target's config; on by default on the Nintendo DS only.
	 */
	static bool isRequested(const Common::String &target = Common::String());

	bool isEnabled() const { return _enabled; }

	/** Sets the system graphics mode (replaces initGraphics(320, 200)) */
	void initGraphics();

	/**
	 * Composes and presents both screens from the 320x200 game surface.
	 * @param screen	The game screen surface
	 * @param dirty		Area of the game surface changed since the last call
	 */
	void update(const Graphics::Surface &screen, const Common::Rect &dirty);

	/**
	 * Maps a system mouse position to game coordinates.
	 * @returns false if the point is outside every interactive pane
	 */
	bool mapToGame(const Common::Point &sysPt, Common::Point &gamePt) const;

	/**
	 * Handles a D-pad arrow (or L/R, sent as Ctrl+Left/Right) press.
	 * @returns true if consumed (the key must not reach the game)
	 */
	bool handleArrow(const Common::KeyState &kbd);

	enum ConfirmResult { kConfirmNone, kConfirmClick, kConfirmAction };

	/**
	 * Handles the confirm (A) button.
	 * @param clickPt	Set to the game position to click, for kConfirmClick
	 * @returns what the caller should send: nothing, a click at clickPt, or
	 * the action key (Space: use whatever is in front of the party)
	 */
	ConfirmResult handleConfirm(Common::Point &clickPt);

	/**
	 * Handles the back (B) button: toggles the panel while exploring.
	 * @returns true if consumed; otherwise the caller sends Escape
	 */
	bool handleBack();

	/** Switches the 3D view on the top screen between 1:1 and scaled to fit */
	void cycleTopScale();

	/** Called on touch/mouse input: hides the D-pad highlight */
	void noteTouch();

	/** Called whenever a button container polls for input */
	static void noteActiveContainer(ButtonContainer *container);

	/** Called when a button container is destroyed */
	static void forgetContainer(ButtonContainer *container);

	/**
	 * Set while a location waits for any key ("Hit a key!"): it still polls
	 * its menu buttons, but they are not choices then, so none are offered
	 */
	static void setWaitingForKey(bool waiting) { _waitingForKey = waiting; }

	/**
	 * Set while an in-game cutscene (e.g. the Reaper's tower) draws over the
	 * whole screen: it is shown like the intro, scaled on the top screen,
	 * instead of being cut into the explore panes
	 */
	static void setCutscene(bool active) { _cutscene = active; }

	/**
	 * Puts the D-pad selection on the button with this value as soon as it
	 * is offered (e.g. the character who acted last); 0 cancels
	 */
	void preferButton(int value) { _preferredValue = value; }

private:
	enum PaneKind { kPaneCopy, kPaneMenuButton };

	struct Pane {
		Common::Rect _src;		// source rectangle in the game screen
		Common::Rect _dst;		// destination rectangle on the target screen
		PaneKind _kind;
		Pane() : _kind(kPaneCopy) {}
		Pane(const Common::Rect &src, const Common::Rect &dst, PaneKind kind = kPaneCopy) :
			_src(src), _dst(dst), _kind(kind) {}
	};

	XeenEngine *_vm;
	bool _enabled;
	bool _stacked;			// both screens in one 256x384 system screen
	Graphics::Surface _top, _bottom;
	Common::Array<Pane> _bottomPanes;
	Pane _topPane;
	Mode _mode;
	bool _layoutValid;
	bool _topChanged;		// _top needs presenting
	bool _forceCompose;		// repaint everything on the next update
	bool _menuOpen;			// full mode: a menu is open

	// Bottom view of a dialog or menu that may be larger than the screen
	Common::Rect _content;	// game rectangle to show
	Common::Rect _viewArea;	// where it goes on the bottom screen
	Common::Point _pan;		// offset of the visible part within _content
	Common::Rect _viewSrc, _viewDst;	// visible part of _content and where it is shown
	Common::Array<Common::Rect> _contentParts;	// dialog windows and buttons within _content
	Common::Rect _newestPart;	// most recently opened dialog window
	Common::Array<Common::Rect> _topParts;	// dialog windows moved to the top screen
	bool _topFrozen;	// the top screen keeps its picture (dialog over the 3D view)
	Common::Array<Pane> _topDialogPanes;
	Common::Array<Common::Rect> _freeParts;	// buttons outside the dialog windows, shown centred above them
	bool _bottomChanged;	// _bottom needs presenting
	bool _partyStrip;		// dialog mode: party portraits below the dialog
	Common::Rect _focusRect;	// full mode: area of the open menu's buttons
	bool _topShowsWorld;	// _top holds the 3D view
	bool _topScaled;		// 3D view scaled to the screen width

	// D-pad navigation
	bool _panelFocus;		// explore mode: D-pad drives the panel, not the party
	bool _navVisible;		// highlight shown (D-pad in use)
	int _selected;			// index into _targets, or -1
	Common::Array<Common::Rect> _targets;	// button bounds, game coordinates
	Common::Array<int> _targetValues;	// their button values
	int _preferredValue;	// button to select once offered, or 0

	// Stone wall texture taken from the interface frame, for backgrounds
	Graphics::Surface _stone;
	bool _stoneValid;

	// Right edge of the 3D view frame, which the combat monster list (shown on
	// the bottom screen) overlaps in the game screen
	Graphics::Surface _frameEdge;
	bool _frameEdgeValid;

	bool _quickShown;		// quick save/load buttons drawn (not in combat)
	bool quickAvailable() const;
	static bool isQuickPane(const Pane &pane);

	uint32 _paletteHash;
	ButtonContainer *_lastContainer;

	static ButtonContainer *_activeContainer;
	static uint32 _pollSerial;	// counts button polls
	static bool _waitingForKey;
	static bool _cutscene;
	struct SeenContainer {
		ButtonContainer *_container;
		uint32 _firstPoll;
	};
	static Common::Array<SeenContainer> _seenContainers;	// when each live container first polled
	static uint32 firstPoll(ButtonContainer *container);
	uint32 _pollAtNewest;		// _pollSerial when the newest window opened

	Mode determineMode(Common::Rect &dialogRect, Common::Array<Common::Rect> &parts,
		Common::Rect &newest, uint &numWindows, bool &partyStrip, bool &hasButtons) const;
	void splitDialog(Common::Array<Common::Rect> &parts, uint &numWindows, Common::Rect &dialogRect,
		bool &partyStrip, Common::Array<Common::Rect> &topParts) const;
	void gatherFreeButtons(Common::Array<Common::Rect> &parts, uint numWindows, Common::Rect &dialogRect,
		bool &partyStrip, Common::Array<Common::Rect> &freeParts) const;
	void buildTopDialog();
	void showNewest();
	ButtonContainer *activeContainer() const;
	static bool isPartyButton(const Common::Rect &bounds, int value);
	void buildLayout(Mode mode, const Common::Rect &dialogRect);
	void updateViewPane();
	void resetPan();
	void ensureVisible(const Common::Rect &gameRect);
	void buildTargets();
	void setPanelFocus(bool focus);
	Common::Point navPosition(const Common::Rect &gameRect) const;
	void compose(const Graphics::Surface &screen, const Common::Rect &dirty, bool full);
	void present();
	void drawPane(const Graphics::Surface &screen, Graphics::Surface &dest, const Pane &pane) const;
	void drawMenuButton(Graphics::Surface &dest, const Pane &pane);
	void drawLabel(Graphics::Surface &dest, const Common::String &text, const Common::Rect &r,
		int scale, byte light, byte dark) const;
	void drawPanIndicators();
	void drawHighlight();
	void fillStone(Graphics::Surface &dest, const Common::Rect &r) const;
	void captureStone(const Graphics::Surface &screen);
	bool combatListOpen() const;
	void drawFrameEdge(Graphics::Surface &dest, const Pane &world) const;
	static byte nearestColor(const byte *pal, int r, int g, int b);
	byte highlightColor() const;
	/** Palette entry closest to the given colour */
	static byte closestColor(int r, int g, int b);
	/** Draws the D-pad cursor: gold corner brackets with a dark outline */
	void drawCursorFrame(const Common::Rect &r);
	byte listHighlightColor() const;
	bool mapDstToGame(const Common::Point &pt, Common::Point &gamePt) const;
	bool mapGameToDst(const Common::Rect &gameRect, Common::Rect &dstRect) const;
};

} // End of namespace Xeen
} // End of namespace MM

#endif
