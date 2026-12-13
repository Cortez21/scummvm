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

#include "backends/keymapper/action.h"
#include "backends/keymapper/keymap.h"
#include "backends/keymapper/standard-actions.h"
#include "base/plugins.h"
#include "engines/advancedDetector.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/translation.h"

#include "mm/detection.h"
#ifdef ENABLE_MM1
#include "mm/mm1/mm1.h"
#endif
#ifdef ENABLE_XEEN
#include "mm/xeen/xeen.h"
#include "mm/xeen/metaengine.h"
#include "mm/xeen/worldofxeen/worldofxeen.h"
#include "mm/xeen/swordsofxeen/swordsofxeen.h"
#endif

static const ADExtraGuiOptionsMap optionsList[] = {
	{
		GAMEOPTION_COPY_PROTECTION,
		{
			_s("Enable copy protection"),
			_s("Enable any copy protection that would otherwise be bypassed by default."),
			"copy_protection",
			false,
			0,
			0
		},
	},
	{
		GAMEOPTION_SHOW_ITEM_COSTS,
		{
			_s("Show item costs in standard inventory mode"),
			_s("Shows item costs in standard inventory mode, allowing the value of items to be compared"),
			"ShowItemCosts",
			false,
			0,
			0
		}
	},
	{
		GAMEOPTION_DURABLE_ARMOR,
		{
			_s("More durable armor"),
			_s("Armor won't break until character is at -80HP, rather than merely -10HP"),
			"DurableArmor",
			false,
			0,
			0
		}
	},
	{
		GAMEOPTION_SHOW_HP_SP_BARS,
		{
			_s("Hitpoint bars"),
			_s("Replace a colored gem with bars for hit points and spell points."),
			"ShowHpSpBars",
			false,
			0,
			0
		}
	},
#ifdef USE_TTS
	{
		GAMEOPTION_TTS,
		{
			_s("Enable Text to Speech"),
			_s("Use TTS to read text in the game (if TTS is available)"),
			"tts_enabled",
			false,
			0,
			0
		}
	},
#endif
	AD_EXTRA_GUI_OPTIONS_TERMINATOR
};

class MMMetaEngine : public AdvancedMetaEngine<MM::MightAndMagicGameDescription> {
private:
	/**
	 * Gets the game Id given a target string
	 */
	static Common::String getGameId(const Common::String &target);

	/**
	 * Returns true if the game is a Xeen game
	 */
	static bool isXeenGame(const Common::String &target);
public:
	const char *getName() const override {
		return "mm";
	}

	bool hasFeature(MetaEngineFeature f) const override;
	Common::Error createInstance(OSystem *syst, Engine **engine, const MM::MightAndMagicGameDescription *desc) const override;
	SaveStateList listSaves(const char *target) const override;
	SaveStateDescriptor querySaveMetaInfos(const char *target, int slot) const override;
	Common::KeymapArray initKeymaps(const char *target) const override;

	const ADExtraGuiOptionsMap *getAdvancedExtraGuiOptions() const override {
		return optionsList;
	}
};

bool MMMetaEngine::hasFeature(MetaEngineFeature f) const {
	return checkExtendedSaves(f) ||
		(f == kSupportsLoadingDuringStartup);
}

Common::Error MMMetaEngine::createInstance(OSystem *syst, Engine **engine, const MM::MightAndMagicGameDescription *gd) const {
	switch (gd->gameID) {
#ifdef ENABLE_MM1
	case MM::GType_MightAndMagic1:
		*engine = new MM::MM1::MM1Engine(syst, gd);
		break;
#endif
#ifdef ENABLE_XEEN
	case MM::GType_Clouds:
	case MM::GType_DarkSide:
	case MM::GType_WorldOfXeen:
		*engine = new MM::Xeen::WorldOfXeen::WorldOfXeenEngine(syst, gd);
		break;
	case MM::GType_Swords:
		*engine = new MM::Xeen::SwordsOfXeen::SwordsOfXeenEngine(syst, gd);
		break;
#endif
	default:
		return Common::kUnsupportedGameidError;
	}

	return Common::kNoError;
}

SaveStateList MMMetaEngine::listSaves(const char *target) const {
#ifdef ENABLE_XEEN
	if (isXeenGame(target))
		// Fallback original code for Xeen
		return MM::Xeen::XeenMetaEngine::listSaves(this, target);
#endif
	return AdvancedMetaEngine::listSaves(target);
}

SaveStateDescriptor MMMetaEngine::querySaveMetaInfos(const char *target, int slot) const {
#ifdef ENABLE_XEEN
	if (isXeenGame(target))
		// Fallback original code for Xeen
		return MM::Xeen::XeenMetaEngine::querySaveMetaInfos(this, target, slot);
#endif

	return AdvancedMetaEngine::querySaveMetaInfos(target, slot);
}

Common::KeymapArray MMMetaEngine::initKeymaps(const char *target) const {
	using namespace Common;

	KeymapArray keymaps;

	Keymap *mainKeymap = new Keymap(Keymap::kKeymapTypeGame, "mm-main", _("Might and Magic"));
	Action *act;

	const bool xeen = isXeenGame(target);
#ifdef ENABLE_XEEN
	// XeenDS: with two screens there is no pointer, so A/B drive the menus
	const bool xeenDual = xeen && MM::Xeen::DualScreen::isRequested(target);
#else
	const bool xeenDual = false;
#endif

	act = new Action(kStandardActionLeftClick, _("Left click"));
	act->setLeftClickEvent();
	act->addDefaultInputMapping("MOUSE_LEFT");
	if (!xeenDual)
		act->addDefaultInputMapping("JOY_A");
	mainKeymap->addAction(act);

	act = new Action(kStandardActionRightClick, _("Right click"));
	act->setRightClickEvent();
	act->addDefaultInputMapping("MOUSE_RIGHT");
	if (!xeen)
		act->addDefaultInputMapping("JOY_B"); // Xeen uses B as Escape, see below
	mainKeymap->addAction(act);

	keymaps.push_back(mainKeymap);

#ifdef ENABLE_XEEN
	if (xeen) {
		// Gamepad bindings for Xeen. The engine itself only handles keyboard
		// and mouse input, so map pad buttons to the original DOS hotkeys.
		Keymap *xeenKeymap = new Keymap(Keymap::kKeymapTypeGame, "xeen-pad", _("Might and Magic Xeen - Gamepad"));

		struct PadBinding {
			const char *id;
			const char *desc;
			KeyCode keycode;
			byte flags;
			const char *input;
		};
		static const PadBinding bindings[] = {
			{ "FORWARD",     _s("Move forward"),     KEYCODE_UP,     0,        "JOY_UP" },
			{ "BACKWARD",    _s("Move backward"),    KEYCODE_DOWN,   0,        "JOY_DOWN" },
			{ "TURNLEFT",    _s("Turn left"),        KEYCODE_LEFT,   0,        "JOY_LEFT" },
			{ "TURNRIGHT",   _s("Turn right"),       KEYCODE_RIGHT,  0,        "JOY_RIGHT" },
			{ "STRAFELEFT",  _s("Strafe left"),      KEYCODE_LEFT,   KBD_CTRL, "JOY_LEFT_SHOULDER" },
			{ "STRAFERIGHT", _s("Strafe right"),     KEYCODE_RIGHT,  KBD_CTRL, "JOY_RIGHT_SHOULDER" },
			{ "ESCAPE",      _s("Cancel / exit"),    KEYCODE_ESCAPE, 0,        "JOY_B" },
			{ "QUICKREF",    _s("Quick reference"),  KEYCODE_q,      0,        "JOY_X" },
			{ "MAP",         _s("Map"),              KEYCODE_m,      0,        "JOY_Y" },
		};

		for (const PadBinding &b : bindings) {
			if (xeenDual && b.keycode == KEYCODE_ESCAPE)
				continue; // B is the pad "back" action below
			act = new Action(b.id, _(b.desc));
			const uint16 ascii = (b.keycode >= KEYCODE_a && b.keycode <= KEYCODE_z) ? (uint16)b.keycode :
				(b.keycode == KEYCODE_ESCAPE ? (uint16)ASCII_ESCAPE : 0);
			act->setKeyEvent(KeyState(b.keycode, ascii, b.flags));
			act->addDefaultInputMapping(b.input);
			xeenKeymap->addAction(act);
		}

		if (xeenDual) {
			// Keyboard bindings only matter for testing on a desktop build
			act = new Action("PADCONFIRM", _("Select / activate"));
			act->setCustomEngineActionEvent(MM::Xeen::DualScreen::kActionPadConfirm);
			act->addDefaultInputMapping("JOY_A");
			act->addDefaultInputMapping("INSERT");
			xeenKeymap->addAction(act);

			act = new Action("PADBACK", _("Back / cancel"));
			act->setCustomEngineActionEvent(MM::Xeen::DualScreen::kActionPadBack);
			act->addDefaultInputMapping("JOY_B");
			act->addDefaultInputMapping("DELETE");
			xeenKeymap->addAction(act);
		}

		keymaps.push_back(xeenKeymap);
	}
#endif

#ifdef ENABLE_MM1
	const Common::String gameId = getGameId(target);
	if (gameId == "mm1" || gameId == "mm1_enh") {
		KeymapArray mm1Keymaps = MM::MM1::MetaEngine::initKeymaps();

		for (KeymapArray::iterator it = mm1Keymaps.begin(); it != mm1Keymaps.end(); ++it)
			keymaps.push_back(*it);
	}
#endif

	return keymaps;
}

Common::String MMMetaEngine::getGameId(const Common::String &target) {
	// Store a copy of the active domain
	Common::String currDomain = ConfMan.getActiveDomainName();

	// Switch to the given target domain and get it's game Id
	ConfMan.setActiveDomain(target);
	Common::String gameId = ConfMan.get("gameid");

	// Switch back to the original domain and return the game Id
	ConfMan.setActiveDomain(currDomain);
	return gameId;
}

bool MMMetaEngine::isXeenGame(const Common::String &target) {
	Common::String gameId = getGameId(target);
	if (gameId == "mm1" || gameId == "mm1_enh")
		return false;

	return true;
}

#if PLUGIN_ENABLED_DYNAMIC(MM)
	REGISTER_PLUGIN_DYNAMIC(MM, PLUGIN_TYPE_ENGINE, MMMetaEngine);
#else
	REGISTER_PLUGIN_STATIC(MM, PLUGIN_TYPE_ENGINE, MMMetaEngine);
#endif
