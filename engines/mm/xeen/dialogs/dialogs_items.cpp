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

#include "mm/xeen/dialogs/dialogs_items.h"
#include "mm/xeen/dialogs/dialogs_query.h"
#include "mm/xeen/dialogs/dialogs_quests.h"
#include "mm/xeen/dual_screen.h"
#include "mm/xeen/resources.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

/*
 * XeenDS: on two 256-pixel wide screens the dialog is laid out to fit one
 * screen. The four category buttons become tabs in the list's heading (L/R
 * also switch them) and only the five action buttons stay below the list.
 */
static const int kCompactWidth = 256;
static const int COMPACT_TAB_X[NUM_ITEM_CATEGORIES] = { 0, 40, 84, 128 };	// text tabs
static const int COMPACT_TAB_W[NUM_ITEM_CATEGORIES] = { 32, 36, 36, 30 };
static const char *const COMPACT_TAB_NAMES[NUM_ITEM_CATEGORIES][2] = {
	// hotkey letter shown highlighted, as in the original labels
	{ "\f37W\fdeap", "Weap" }, { "\f37A\fdrmor", "Armor" },
	{ "A\f37c\fdces", "Acces" }, { "\f37M\fdisc", "Misc" }
};
static const int COMPACT_BUTTON_X[5] = { 16, 64, 112, 160, 208 };
static const char *const COMPACT_ITEMS_TEXT1 =
	"\r\x2\x3""c\v021\t020%s\t068%s\t116%s\t164%s\t212Exit";
static const char *const COMPACT_ITEMS_TEXT2 =
	"\r\x2\x3""c\v021\t096\f37%s\t144Exit";
static const int kCompactActionX = 88, kCompactExitX = 136;

enum ItemsButtonEnchantTTSTextIndex {
	kItemsEnchantWeapons = 0,
	kItemsEnchantArmor = 1,
	kItemsEnchantAccessories = 2,
	kItemsEnchantMisc = 3,
	kItemsEnchantEnchant = 4,
	kItemsEnchantExit = 5,
	kItemsEnchantUse = 6,
	kItemsEnchantItem1 = 7,
	kItemsEnchantItem2 = 8,
	kItemsEnchantItem3 = 9,
	kItemsEnchantItem4 = 10,
	kItemsEnchantItem5 = 11,
	kItemsEnchantItem6 = 12,
	kItemsEnchantItem7 = 13,
	kItemsEnchantItem8 = 14,
	kItemsEnchantItem9 = 15
};

enum kItemsButtonTTSTextIndex {
	kItemsWeapons = 0,
	kItemsArmor = 1,
	kItemsAccessories = 2,
	kItemsMisc = 3,
	kItemsBuyOrEquip = 4,
	kItemsSellOrRemove = 5,
	kItemsIdentifyOrDiscard = 6,
	kItemsFixOrQuest = 7,
	kItemsExit = 8,
	kItemsItem1 = 9,
	kItemsItem2 = 10,
	kItemsItem3 = 11,
	kItemsItem4 = 12,
	kItemsItem5 = 13,
	kItemsItem6 = 14,
	kItemsItem7 = 15,
	kItemsItem8 = 16,
	kItemsItem9 = 17
};

enum ItemSelectionButtonTTSTextIndex {
	kItemSelectionItem1 = 0,
	kItemSelectionItem2 = 1,
	kItemSelectionItem3 = 2,
	kItemSelectionItem4 = 3,
	kItemSelectionItem5 = 4,
	kItemSelectionItem6 = 5,
	kItemSelectionItem7 = 6,
	kItemSelectionItem8 = 7,
	kItemSelectionItem9 = 8
};

Character *ItemsDialog::show(XeenEngine *vm, Character *c, ItemsMode mode) {
	ItemsDialog *dlg = new ItemsDialog(vm);
	Character *result = dlg->execute(c, mode);
	delete dlg;

	return result;
}

Character *ItemsDialog::execute(Character *c, ItemsMode mode) {
	Combat &combat = *_vm->_combat;
	EventsManager &events = *_vm->_events;
	Interface &intf = *_vm->_interface;
	Party &party = *_vm->_party;
	Windows &windows = *_vm->_windows;

	ItemsMode priorMode = ITEMMODE_INVALID;
	Character *startingChar = c;
	ItemCategory category = mode == ITEMMODE_RECHARGE || mode == ITEMMODE_COMBAT ?
		CATEGORY_MISC : CATEGORY_WEAPON;
	int varA = mode == ITEMMODE_COMBAT ? 1 : 0;
	if (varA != 0)
		mode = ITEMMODE_CHAR_INFO;
	bool updateStock = mode == ITEMMODE_BUY;
	int itemIndex = -1;
	Common::StringArray lines;
	uint arr[40];
	// XeenDS: inventory slot shown on each list row (Identify hides identified items)
	int rowSlot[INV_ITEMS_TOTAL];
	for (int idx = 0; idx < INV_ITEMS_TOTAL; ++idx)
		rowSlot[idx] = idx;
	int actionIndex = -1;

	if (mode == ITEMMODE_BUY) {
		_oldCharacter = c;
		c = &_itemsCharacter;
		party._blacksmithWares.blackData2CharData(_itemsCharacter);
		_itemsCharacter._class = _oldCharacter->_class;
		setEquipmentIcons();
	} else if (mode == ITEMMODE_ENCHANT) {
		_oldCharacter = c;
	}

	events.setCursor(0);
	_compact = _vm->_dualScreen && _vm->_dualScreen->isEnabled() &&
		_vm->getLanguage() == Common::EN_ANY && !windows[29]._enabled;
	const Common::Rect oldBounds29 = windows[29].getBounds(), oldBounds30 = windows[30].getBounds();
	if (_compact) {
		windows[29].setBounds(Common::Rect(0, oldBounds29.top, kCompactWidth, oldBounds29.bottom));
		windows[30].setBounds(Common::Rect(0, oldBounds30.top, kCompactWidth, oldBounds30.bottom));
	}
	windows[29].open();
	windows[30].open();

	Common::String buttonsText;
#ifdef USE_TTS
	uint buttonTextCount = 0;
#endif

	enum { REDRAW_NONE, REDRAW_TEXT, REDRAW_FULL } redrawFlag = REDRAW_FULL;
	for (;;) {
		if (redrawFlag == REDRAW_FULL) {
			// Write text for the dialog
			Common::String msg;
			const char *const text1 = _compact ? COMPACT_ITEMS_TEXT1 : Res.ITEMS_DIALOG_TEXT1;
			const char *const text2 = _compact ? COMPACT_ITEMS_TEXT2 : Res.ITEMS_DIALOG_TEXT2;
			if (mode != ITEMMODE_CHAR_INFO && mode != ITEMMODE_8 && mode != ITEMMODE_ENCHANT
					&& mode != ITEMMODE_RECHARGE && mode != ITEMMODE_TO_GOLD) {
				msg = Common::String::format(text1,
					Res.BTN_BUY, Res.BTN_SELL, Res.BTN_IDENTIFY, Res.BTN_FIX);
			} else if (mode != ITEMMODE_ENCHANT  && mode != ITEMMODE_RECHARGE && mode != ITEMMODE_TO_GOLD) {
				msg = Common::String::format(text1,
					category == 3 ? Res.BTN_USE : Res.BTN_EQUIP,
					Res.BTN_REMOVE, Res.BTN_DISCARD, Res.BTN_QUEST);
			} else if (mode == ITEMMODE_ENCHANT) {
				msg = Common::String::format(text2, Res.BTN_ENCHANT);
			} else if (mode == ITEMMODE_RECHARGE) {
				msg = Common::String::format(text2, Res.BTN_RECHARGE);
			} else {
				msg = Common::String::format(text2, Res.BTN_GOLD);
			}

			buttonsText.clear();
			windows[29].writeString(msg, false, &buttonsText);

			Common::fill(&arr[0], &arr[40], 0);
			itemIndex = -1;
			priorMode = ITEMMODE_INVALID;
		}

		if (mode != priorMode) {
			// Set up the buttons for the dialog
			loadButtons(mode, c, category);
#ifdef USE_TTS
			setButtonTexts(buttonsText);
			buttonTextCount = _buttonTexts.size();
#endif
			priorMode = mode;
			drawButtons(&windows[0]);
		}

		if (redrawFlag == REDRAW_TEXT || redrawFlag == REDRAW_FULL) {
			lines.clear();
			for (int idx = 0; idx < INV_ITEMS_TOTAL; ++idx) {
				_itemsDrawList[idx]._sprites = nullptr;
				rowSlot[idx] = -1;
			}

			int row = 0;
			for (int idx = 0; idx < INV_ITEMS_TOTAL; ++idx) {
				XeenItem &i = c->_items[category][idx];
				// XeenDS: the blacksmith only offers to identify unidentified items
				if (mode == ITEMMODE_IDENTIFY && i._identified)
					continue;

				DrawStruct &ds = _itemsDrawList[row];
				rowSlot[row] = idx;
				const int num = ++row;

				ds._x = 8;
				ds._y = 18 + (num - 1) * 9;

				switch (category) {
				case CATEGORY_WEAPON:
				case CATEGORY_ARMOR:
				case CATEGORY_ACCESSORY:
					if (i._id) {
						if ((mode == ITEMMODE_CHAR_INFO && !g_vm->_extOptions._showItemCosts)
								|| mode == ITEMMODE_8 || mode == ITEMMODE_ENCHANT || mode == ITEMMODE_RECHARGE) {
							lines.push_back(Common::String::format(Res.ITEMS_DIALOG_LINE1,
								arr[idx], num,
								c->_items[category].getFullDescription(idx, arr[idx]).c_str()));
						} else {
							lines.push_back(Common::String::format(Res.ITEMS_DIALOG_LINE2,
								arr[idx], num,
								c->_items[category].getFullDescription(idx, arr[idx]).c_str(),
								calcItemCost(c, idx,
									(mode == ITEMMODE_CHAR_INFO) ? ITEMMODE_BUY : mode,
									mode == ITEMMODE_TO_GOLD ? 1 : startingChar->_skills[MERCHANT],
									category)
							));
						}

						ds._sprites = &_equipSprites;
						if (c->_items[category].passRestrictions(i._id, true))
							ds._frame = i._frame;
						else
							ds._frame = 14;
					} else if (ds._sprites == nullptr && num == 1) {
						lines.push_back(Res.NO_ITEMS_AVAILABLE);
					}
					break;

				case CATEGORY_MISC:
					if (i._material == 0) {
						// No item
						if (num == 1) {
							lines.push_back(Res.NO_ITEMS_AVAILABLE);
						}
					} else {
						ItemsMode tempMode = mode;
						int skill = startingChar->_skills[MERCHANT];

						if (mode == ITEMMODE_CHAR_INFO || mode == ITEMMODE_8
								|| mode == ITEMMODE_ENCHANT || mode == ITEMMODE_RECHARGE) {
							tempMode = ITEMMODE_ENCHANT;
						} else if (mode == ITEMMODE_TO_GOLD) {
							skill = 1;
						}

						lines.push_back(Common::String::format(Res.ITEMS_DIALOG_LINE2,
							arr[idx], num,
							c->_items[category].getFullDescription(idx, arr[idx]).c_str(),
							calcItemCost(c, idx, tempMode, skill, category)
						));
					}
					break;

				default:
					break;
				}
			}
			if (row == 0)
				lines.push_back(Res.NO_ITEMS_AVAILABLE);
#ifdef USE_TTS
			uint8 lineCount = lines.size();
			// Make space for spells
			_buttonTexts.resize(lines.size() + buttonTextCount - 1);
#endif

			while (lines.size() < INV_ITEMS_TOTAL)
				lines.push_back("");

			Common::String ttsMessage;
#ifdef USE_TTS
			uint8 headerCount = 0;
#endif
			// Draw out overall text and the list of items
			switch (mode) {
			case ITEMMODE_CHAR_INFO:
			case ITEMMODE_8:
				windows[30].writeString(_compact ? Common::String::format(
					compactHeading(category, category == CATEGORY_MISC ? Res.CHARGES : "").c_str(),
					lines[0].c_str(), lines[1].c_str(), lines[2].c_str(), lines[3].c_str(),
					lines[4].c_str(), lines[5].c_str(), lines[6].c_str(), lines[7].c_str(),
					lines[8].c_str()) : Common::String::format(Res.X_FOR_THE_Y,
					category == CATEGORY_MISC ? "\x3l" : "\x3""c",
					Res.CATEGORY_NAMES[category], c->_name.c_str(), Res.CLASS_NAMES[c->_class],
					category == CATEGORY_MISC ? Res.FMT_CHARGES : " ",
					lines[0].c_str(), lines[1].c_str(), lines[2].c_str(), lines[3].c_str(),
					lines[4].c_str(), lines[5].c_str(), lines[6].c_str(), lines[7].c_str(),
					lines[8].c_str()
				), false, &ttsMessage);
#ifdef USE_TTS
				// Misc category lists charges as well
				headerCount = category == CATEGORY_MISC ? 2 : 1;
#endif
				break;

			case ITEMMODE_BUY:
				windows[30].writeString(_compact ? Common::String::format(
					compactHeading(category, Common::String::format("Gold %u", party._gold)).c_str(),
					lines[0].c_str(), lines[1].c_str(), lines[2].c_str(), lines[3].c_str(),
					lines[4].c_str(), lines[5].c_str(), lines[6].c_str(), lines[7].c_str(),
					lines[8].c_str()) : Common::String::format(Res.AVAILABLE_GOLD_COST,
					Res.CATEGORY_NAMES[category], party._gold,
					lines[0].c_str(), lines[1].c_str(), lines[2].c_str(), lines[3].c_str(),
					lines[4].c_str(), lines[5].c_str(), lines[6].c_str(), lines[7].c_str(),
					lines[8].c_str()
				), false, &ttsMessage);
#ifdef USE_TTS
				headerCount = 3;
#endif
				break;

			case ITEMMODE_SELL:
			case ITEMMODE_RECHARGE:
			case ITEMMODE_ENCHANT:
			case ITEMMODE_REPAIR:
			case ITEMMODE_IDENTIFY:
			case ITEMMODE_TO_GOLD:
				windows[30].writeString(_compact ? Common::String::format(
					compactHeading(category, (mode == ITEMMODE_RECHARGE || mode == ITEMMODE_ENCHANT) ? Res.CHARGES : Res.COST).c_str(),
					lines[0].c_str(), lines[1].c_str(), lines[2].c_str(), lines[3].c_str(),
					lines[4].c_str(), lines[5].c_str(), lines[6].c_str(), lines[7].c_str(),
					lines[8].c_str()) : Common::String::format(Res.X_FOR_Y,
					Res.CATEGORY_NAMES[category], startingChar->_name.c_str(),
					(mode == ITEMMODE_RECHARGE || mode == ITEMMODE_ENCHANT) ? Res.CHARGES : Res.COST,
					lines[0].c_str(), lines[1].c_str(), lines[2].c_str(), lines[3].c_str(),
					lines[4].c_str(), lines[5].c_str(), lines[6].c_str(), lines[7].c_str(),
					lines[8].c_str()
				), false, &ttsMessage);
#ifdef USE_TTS
				headerCount = 2;
#endif
				break;

			case ITEMMODE_3:
			case ITEMMODE_5:
				windows[30].writeString(_compact ? Common::String::format(
					compactHeading(category, Common::String::format("Gold %u", party._gold)).c_str(),
					lines[0].c_str(), lines[1].c_str(), lines[2].c_str(), lines[3].c_str(),
					lines[4].c_str(), lines[5].c_str(), lines[6].c_str(), lines[7].c_str(),
					lines[8].c_str()) : Common::String::format(Res.X_FOR_Y_GOLD,
					Res.CATEGORY_NAMES[category], c->_name.c_str(), party._gold, Res.CHARGES,
					lines[0].c_str(), lines[1].c_str(), lines[2].c_str(), lines[3].c_str(),
					lines[4].c_str(), lines[5].c_str(), lines[6].c_str(), lines[7].c_str(),
					lines[8].c_str()
					), false, &ttsMessage);
#ifdef USE_TTS
				headerCount = 2;
#endif
				break;

			default:
				break;
			}

#ifdef USE_TTS
			if (lines[0] == Res.NO_ITEMS_AVAILABLE) {
				// Speak headers and the "no items" message
				uint index = 0;
				_vm->sayText(getNextTextSection(ttsMessage, index, headerCount + 1));
			} else {
				speakText(ttsMessage, headerCount, lineCount);
			}
#endif

			// Draw the glyphs for the items
			windows[0].drawList(_itemsDrawList, INV_ITEMS_TOTAL);
			windows[0].update();
		}

		redrawFlag = REDRAW_NONE;

		if (itemIndex != -1) {
			switch (mode) {
			case ITEMMODE_BUY:
				actionIndex = 0;
				break;
			case ITEMMODE_SELL:
				actionIndex = 1;
				break;
			case ITEMMODE_REPAIR:
				actionIndex = 3;
				break;
			case ITEMMODE_IDENTIFY:
				actionIndex = 2;
				break;
			default:
				break;
			}
		}

		// If it's time to do an item action, take care of it
		if (actionIndex >= 0) {
			int result = doItemOptions(*c, actionIndex, itemIndex, category, mode);
			if (result == 1) {
				// Finish dialog with no selected character
				c = nullptr;
				break;
			} else if (result == 2) {
				// Close dialogs and finish dialog with original starting character
				windows[30].close();
				windows[29].close();
				c = startingChar;
				break;
			}

			// Otherwise, result and continue showing dialog
			actionIndex = -1;
			redrawFlag = REDRAW_FULL;
			continue;
		}

#ifdef USE_TTS
		_vm->sayText(buttonsText);
#endif

		// Wait for a selection
		_buttonValue = 0;
		while (!_vm->shouldExit() && !_buttonValue) {
			events.pollEventsAndWait();
			checkEvents(_vm);
		}
		if (_vm->shouldExit())
			return nullptr;

		// Handle escaping out of dialog
		if (_buttonValue == Common::KEYCODE_ESCAPE) {
			if (mode == ITEMMODE_8)
				continue;
			c = startingChar;
			break;
		}

		// Handle other selections
		if (Common::KEYCODE_F1 == _buttonValue ||
			Common::KEYCODE_F2 == _buttonValue ||
			Common::KEYCODE_F3 == _buttonValue ||
			Common::KEYCODE_F4 == _buttonValue ||
			Common::KEYCODE_F5 == _buttonValue ||
			Common::KEYCODE_F6 == _buttonValue) {
			if (!varA && mode != ITEMMODE_3 && mode != ITEMMODE_ENCHANT && mode != ITEMMODE_RECHARGE && mode != ITEMMODE_TO_GOLD && party._mazeId != 0) {
				_buttonValue -= Common::KEYCODE_F1;

				if (_buttonValue < (int)(_vm->_mode == MODE_COMBAT ? combat._combatParty.size() : party._activeParty.size())) {
					// Character number is valid
#ifdef USE_TTS
					_vm->stopTextToSpeech();
#endif
					redrawFlag = REDRAW_FULL;
					Character *newChar = _vm->_mode == MODE_COMBAT ? combat._combatParty[_buttonValue] : &party._activeParty[_buttonValue];

					if (mode == ITEMMODE_BUY) {
						_oldCharacter = newChar;
						startingChar = newChar;
						c = &_itemsCharacter;
						_itemsCharacter._class = _oldCharacter->_class;
					} else if (mode == ITEMMODE_SELL || mode == ITEMMODE_REPAIR || mode == ITEMMODE_IDENTIFY) {
						_oldCharacter = newChar;
						startingChar = newChar;
						c = newChar;
					} else if (itemIndex != -1) {
						// Switching item to another character
						InventoryItems &destItems = newChar->_items[category];
						InventoryItems &srcItems = c->_items[category];
						XeenItem &srcItem = srcItems[itemIndex];

						if (srcItem._state._cursed)
							ErrorScroll::show(_vm, Res.CANNOT_REMOVE_CURSED_ITEM);
						else if (destItems.isFull())
							ErrorScroll::show(_vm, Common::String::format(
													   Res.CATEGORY_BACKPACK_IS_FULL[category], newChar->_name.c_str()));
						else {
							XeenItem &destItem = destItems[INV_ITEMS_TOTAL - 1];
							destItem = srcItem;
							srcItem.clear();
							destItem._frame = 0;

							srcItems.sort();
							destItems.sort();
							continue;
						}
					} else {
						c = newChar;
						startingChar = newChar;
					}

					intf.highlightChar(_buttonValue);
					continue;
				}
			}

		} else if (Common::KEYCODE_1 == _buttonValue ||
				   Common::KEYCODE_2 == _buttonValue ||
				   Common::KEYCODE_3 == _buttonValue ||
				   Common::KEYCODE_4 == _buttonValue ||
				   Common::KEYCODE_5 == _buttonValue ||
				   Common::KEYCODE_6 == _buttonValue ||
				   Common::KEYCODE_7 == _buttonValue ||
				   Common::KEYCODE_8 == _buttonValue ||
				   Common::KEYCODE_9 == _buttonValue) {
			// Select an item
			if (mode != ITEMMODE_3) {
				_buttonValue = rowSlot[_buttonValue - Common::KEYCODE_1];
				if (_buttonValue == -1) {
					// XeenDS: an empty row of a filtered (Identify) list
				} else if (_buttonValue != itemIndex) {
					// Check whether the new selection has an associated item
					if (!c->_items[category][_buttonValue].empty()) {
						itemIndex = _buttonValue;
						Common::fill(&arr[0], &arr[40], 0);
						arr[itemIndex] = 15;
					}
				} else if (mode == ITEMMODE_CHAR_INFO && c->_items[category][itemIndex]._identified) {
					// XeenDS: selecting an identified item again shows its details
					showItemInfo(*c, category, itemIndex);
				} else {
					Common::fill(&arr[0], &arr[40], 0);
					itemIndex = -1;
				}

				redrawFlag = REDRAW_TEXT;
			}

		} else if (_compact && (_buttonValue == (Common::KEYCODE_LEFT | (Common::KBD_CTRL << 16)) ||
				_buttonValue == (Common::KEYCODE_RIGHT | (Common::KBD_CTRL << 16)))) {
			// XeenDS: L/R switch between the category tabs
			const int step = (_buttonValue & 0xffff) == Common::KEYCODE_LEFT ? NUM_ITEM_CATEGORIES - 1 : 1;
			category = (ItemCategory)((category + step) % NUM_ITEM_CATEGORIES);
			redrawFlag = REDRAW_FULL;

		} else if (Res.KeyConstants.DialogsItems.KEY_WEAPONS == _buttonValue) {
			// Weapons category
			category = CATEGORY_WEAPON;
			redrawFlag = REDRAW_FULL;

		} else if (Res.KeyConstants.DialogsItems.KEY_ARMOR == _buttonValue) {
			// Armor category
			category = CATEGORY_ARMOR;
			redrawFlag = REDRAW_FULL;

		} else if (Res.KeyConstants.DialogsItems.KEY_ACCESSORY == _buttonValue) {
			// Accessories category
			category = CATEGORY_ACCESSORY;
			redrawFlag = REDRAW_FULL;

		} else if (Res.KeyConstants.DialogsItems.KEY_MISC == _buttonValue) {
			// Misc
			category = CATEGORY_MISC;
			redrawFlag = REDRAW_FULL;

		} else if (mode == ITEMMODE_ENCHANT ||
				   mode == ITEMMODE_RECHARGE ||
				   mode == ITEMMODE_TO_GOLD) {
			if (Res.KeyConstants.DialogsItems.KEY_USE == _buttonValue) {

			} else if (mode == ITEMMODE_ENCHANT &&
				       Res.KeyConstants.DialogsItems.KEY_ENCHANT == _buttonValue) {
				actionIndex = 4;
			} else if (mode == ITEMMODE_RECHARGE &&
				       Res.KeyConstants.DialogsItems.KEY_RECHRG == _buttonValue) {
				actionIndex = 5;
			} else if (mode == ITEMMODE_TO_GOLD &&
				       Res.KeyConstants.DialogsItems.KEY_GOLD == _buttonValue) {
				actionIndex = 6;
			} else if (mode == ITEMMODE_TO_GOLD &&
					   Res.KeyConstants.DialogsItems.KEY_EQUIP == _buttonValue) {
				if (category != CATEGORY_MISC)
					actionIndex = 0;
			}

		} else if (ITEMMODE_BUY == mode ||
				   ITEMMODE_SELL == mode ||
				   ITEMMODE_IDENTIFY == mode ||
				   ITEMMODE_REPAIR == mode) {
			if (Res.KeyConstants.DialogsItems.KEY_BUY == _buttonValue) {
				mode = ITEMMODE_BUY;
				c = &_itemsCharacter;
				redrawFlag = REDRAW_FULL;
			} else if (Res.KeyConstants.DialogsItems.KEY_SELL == _buttonValue) {
				mode = ITEMMODE_SELL;
				c = startingChar;
				redrawFlag = REDRAW_TEXT;
			} else if (Res.KeyConstants.DialogsItems.KEY_IDENTIFY == _buttonValue) {
				mode = ITEMMODE_IDENTIFY;
				c = startingChar;
				redrawFlag = REDRAW_TEXT;
			} else if (Res.KeyConstants.DialogsItems.KEY_FIX == _buttonValue) {
				mode = ITEMMODE_REPAIR;
				c = startingChar;
				redrawFlag = REDRAW_TEXT;
			}
		} else if (ITEMMODE_CHAR_INFO == mode) {
			if (Res.KeyConstants.DialogsItems.KEY_EQUIP == _buttonValue) {
				if (category != CATEGORY_MISC) 
					actionIndex = 0;
			} else if (Res.KeyConstants.DialogsItems.KEY_USE == _buttonValue) {
				if (category == CATEGORY_MISC)
					actionIndex = 2;
			} else if (Res.KeyConstants.DialogsItems.KEY_REM == _buttonValue) {
				actionIndex = 1;
			} else if (Res.KeyConstants.DialogsItems.KEY_DISC == _buttonValue) {
				actionIndex = 3;
			} else if (Res.KeyConstants.DialogsItems.KEY_QUEST == _buttonValue) {
				// Quests
				Quests::show(_vm);
				redrawFlag = REDRAW_FULL;
			}

		}
	}

	windows[30].close();
	windows[29].close();
	if (_compact) {
		windows[29].setBounds(oldBounds29);
		windows[30].setBounds(oldBounds30);
	}

	intf.drawParty(true);
	if (updateStock)
		party._blacksmithWares.charData2BlackData(_itemsCharacter);

	return c;
}

Common::String ItemsDialog::compactHeading(ItemCategory category, const Common::String &right) const {
	Common::String text = "\x1\fd\r\x3l\v000";
	for (int cat = 0; cat < NUM_ITEM_CATEGORIES; ++cat) {
		text += Common::String::format("\t%03d", COMPACT_TAB_X[cat]);
		if (cat == category)
			text += Common::String::format("\f04%s\fd", COMPACT_TAB_NAMES[cat][1]);
		else
			text += COMPACT_TAB_NAMES[cat][0];
	}
	if (!right.empty())
		text += Common::String::format("\x3r\t000%s\x3l", right.c_str());
	return text + "\v011\x2%s%s%s%s%s%s%s%s%s\x1\fd";
}

void ItemsDialog::loadButtons(ItemsMode mode, Character *&c, ItemCategory category) {
	if (_iconSprites.empty())
		_iconSprites.load(Common::Path(Common::String::format("%s.icn", (mode == ITEMMODE_CHAR_INFO) ? "items" : "buy")));
	if (_equipSprites.empty())
		_equipSprites.load("equip.icn");

	clearButtons();
	if (_compact) {
		const bool enchant = mode == ITEMMODE_ENCHANT || mode == ITEMMODE_RECHARGE || mode == ITEMMODE_TO_GOLD;
		const int catKeys[NUM_ITEM_CATEGORIES] = { Res.KeyConstants.DialogsItems.KEY_WEAPONS,
			Res.KeyConstants.DialogsItems.KEY_ARMOR, Res.KeyConstants.DialogsItems.KEY_ACCESSORY,
			Res.KeyConstants.DialogsItems.KEY_MISC };
		const uint8 catTts[NUM_ITEM_CATEGORIES] = { kItemsWeapons, kItemsArmor, kItemsAccessories, kItemsMisc };
		for (int cat = 0; cat < NUM_ITEM_CATEGORIES; ++cat) {
			// Text tabs in the heading (x = 8 + text tab, less a margin)
			const int x = 6 + COMPACT_TAB_X[cat];
			addButton(Common::Rect(x, 6, x + COMPACT_TAB_W[cat], 18), catKeys[cat], nullptr, catTts[cat]);
		}

		if (enchant) {
			// Same frames as the original buttons
			addButton(Common::Rect(kCompactActionX, 109, kCompactActionX + 24, 129),
				Res.KeyConstants.DialogsItems.KEY_ENCHANT, 8, &_iconSprites, kItemsEnchantEnchant);
			addButton(Common::Rect(kCompactExitX, 109, kCompactExitX + 24, 129),
				Common::KEYCODE_ESCAPE, 10, &_iconSprites, kItemsEnchantExit);
			addButton(Common::Rect(kCompactActionX, 109, kCompactActionX + 24, 129),
				Res.KeyConstants.DialogsItems.KEY_USE, 12, &_iconSprites, kItemsEnchantUse);
		} else {
			const bool flag = mode == ITEMMODE_BUY || mode == ITEMMODE_SELL || mode == ITEMMODE_IDENTIFY
				|| mode == ITEMMODE_REPAIR;
			const int keys[5] = {
				flag ? Res.KeyConstants.DialogsItems.KEY_BUY : Res.KeyConstants.DialogsItems.KEY_EQUIP,
				flag ? Res.KeyConstants.DialogsItems.KEY_SELL : Res.KeyConstants.DialogsItems.KEY_REM,
				flag ? Res.KeyConstants.DialogsItems.KEY_IDENTIFY : Res.KeyConstants.DialogsItems.KEY_DISC,
				flag ? Res.KeyConstants.DialogsItems.KEY_FIX : Res.KeyConstants.DialogsItems.KEY_QUEST,
				Common::KEYCODE_ESCAPE };
			const uint8 tts[5] = { kItemsBuyOrEquip, kItemsSellOrRemove, kItemsIdentifyOrDiscard,
				kItemsFixOrQuest, kItemsExit };
			for (int idx = 0; idx < 5; ++idx) {
				const int x = COMPACT_BUTTON_X[idx];
				addButton(Common::Rect(x, 109, x + 24, 129), keys[idx], 8 + idx * 2, &_iconSprites, tts[idx]);
			}
		}

		for (int idx = 0; idx < INV_ITEMS_TOTAL; ++idx)
			addButton(Common::Rect(8, 20 + idx * 9, kCompactWidth - 8, 28 + idx * 9), Common::KEYCODE_1 + idx,
				nullptr, (enchant ? (int)kItemsEnchantItem1 : (int)kItemsItem1) + idx);
		if (!enchant)
			addPartyButtons(_vm);
		return;
	}

	if (mode == ITEMMODE_ENCHANT || mode == ITEMMODE_RECHARGE || mode == ITEMMODE_TO_GOLD) {
		// Enchant button list
		addButton(Common::Rect(12, 109, 36, 129),   Res.KeyConstants.DialogsItems.KEY_WEAPONS, &_iconSprites, kItemsEnchantWeapons);
		addButton(Common::Rect(46, 109, 70, 129), Res.KeyConstants.DialogsItems.KEY_ARMOR, &_iconSprites, kItemsEnchantArmor);
		addButton(Common::Rect(80, 109, 104, 129), Res.KeyConstants.DialogsItems.KEY_ACCESSORY, &_iconSprites, kItemsEnchantAccessories);
		addButton(Common::Rect(114, 109, 138, 129), Res.KeyConstants.DialogsItems.KEY_MISC, &_iconSprites, kItemsEnchantMisc);
		addButton(Common::Rect(148, 109, 172, 129), Res.KeyConstants.DialogsItems.KEY_ENCHANT, &_iconSprites, kItemsEnchantEnchant);
		addButton(Common::Rect(284, 109, 308, 129), Common::KEYCODE_ESCAPE, &_iconSprites, kItemsEnchantExit);
		addButton(Common::Rect(148, 109, 172, 129), Res.KeyConstants.DialogsItems.KEY_USE, &_iconSprites, kItemsEnchantUse);
		addButton(Common::Rect(8, 20, 263, 28), Common::KEYCODE_1, nullptr, kItemsEnchantItem1);
		addButton(Common::Rect(8, 29, 263, 37), Common::KEYCODE_2, nullptr, kItemsEnchantItem2);
		addButton(Common::Rect(8, 38, 263, 46), Common::KEYCODE_3, nullptr, kItemsEnchantItem3);
		addButton(Common::Rect(8, 47, 263, 55), Common::KEYCODE_4, nullptr, kItemsEnchantItem4);
		addButton(Common::Rect(8, 56, 263, 64), Common::KEYCODE_5, nullptr, kItemsEnchantItem5);
		addButton(Common::Rect(8, 65, 263, 73), Common::KEYCODE_6, nullptr, kItemsEnchantItem6);
		addButton(Common::Rect(8, 74, 263, 82), Common::KEYCODE_7, nullptr, kItemsEnchantItem7);
		addButton(Common::Rect(8, 83, 263, 91), Common::KEYCODE_8, nullptr, kItemsEnchantItem8);
		addButton(Common::Rect(8, 92, 263, 100), Common::KEYCODE_9, nullptr, kItemsEnchantItem9);
	} else {
		bool flag = mode == ITEMMODE_BUY || mode == ITEMMODE_SELL || mode == ITEMMODE_IDENTIFY
			|| mode == ITEMMODE_REPAIR;
		addButton(Common::Rect(12, 109, 36, 129), Res.KeyConstants.DialogsItems.KEY_WEAPONS, &_iconSprites, kItemsWeapons);
		addButton(Common::Rect(46, 109, 70, 129), Res.KeyConstants.DialogsItems.KEY_ARMOR, &_iconSprites, kItemsArmor);
		addButton(Common::Rect(80, 109, 104, 129), Res.KeyConstants.DialogsItems.KEY_ACCESSORY, &_iconSprites, kItemsAccessories);
		addButton(Common::Rect(114, 109, 138, 129), Res.KeyConstants.DialogsItems.KEY_MISC, &_iconSprites, kItemsMisc);
		addButton(Common::Rect(148, 109, 172, 129), flag ? Res.KeyConstants.DialogsItems.KEY_BUY : Res.KeyConstants.DialogsItems.KEY_EQUIP, &_iconSprites, kItemsBuyOrEquip);
		addButton(Common::Rect(182, 109, 206, 129), flag ? Res.KeyConstants.DialogsItems.KEY_SELL : Res.KeyConstants.DialogsItems.KEY_REM, &_iconSprites, kItemsSellOrRemove);
		addButton(Common::Rect(216, 109, 240, 129), flag ? Res.KeyConstants.DialogsItems.KEY_IDENTIFY : Res.KeyConstants.DialogsItems.KEY_DISC, &_iconSprites, kItemsIdentifyOrDiscard);
		addButton(Common::Rect(250, 109, 274, 129), flag ? Res.KeyConstants.DialogsItems.KEY_FIX : Res.KeyConstants.DialogsItems.KEY_QUEST, &_iconSprites, kItemsFixOrQuest);
		addButton(Common::Rect(284, 109, 308, 129), Common::KEYCODE_ESCAPE, &_iconSprites, kItemsExit);
		addButton(Common::Rect(8, 20, 263, 28), Common::KEYCODE_1, nullptr, kItemsItem1);
		addButton(Common::Rect(8, 29, 263, 37), Common::KEYCODE_2, nullptr, kItemsItem2);
		addButton(Common::Rect(8, 38, 263, 46), Common::KEYCODE_3, nullptr, kItemsItem3);
		addButton(Common::Rect(8, 47, 263, 55), Common::KEYCODE_4, nullptr, kItemsItem4);
		addButton(Common::Rect(8, 56, 263, 64), Common::KEYCODE_5, nullptr, kItemsItem5);
		addButton(Common::Rect(8, 65, 263, 73), Common::KEYCODE_6, nullptr, kItemsItem6);
		addButton(Common::Rect(8, 74, 263, 82), Common::KEYCODE_7, nullptr, kItemsItem7);
		addButton(Common::Rect(8, 83, 263, 91), Common::KEYCODE_8, nullptr, kItemsItem8);
		addButton(Common::Rect(8, 92, 263, 100), Common::KEYCODE_9, nullptr, kItemsItem9);
		addPartyButtons(_vm);
	}

	if (mode == ITEMMODE_CHAR_INFO && category == CATEGORY_MISC) {
		_buttons[4].setFrame(18);
		_buttons[4]._value = Res.KeyConstants.DialogsItems.KEY_USE;
	}
	if (mode != ITEMMODE_ENCHANT && mode != ITEMMODE_RECHARGE && mode != ITEMMODE_TO_GOLD) {
		_buttons[5].setFrame(10);
		_buttons[6].setFrame(12);
		_buttons[7].setFrame(14);
	}

	// Set button as depressed depending on which mode the dialog is currently in
	switch (mode) {
	case ITEMMODE_BUY:
		_buttons[4].setFrame(9);
		break;
	case ITEMMODE_SELL:
		_buttons[5].setFrame(11);
		break;
	case ITEMMODE_IDENTIFY:
		_buttons[6].setFrame(13);
		break;
	case ITEMMODE_REPAIR:
		_buttons[7].setFrame(15);
		break;
	default:
		break;
	}

	if ((mode != ITEMMODE_CHAR_INFO || category != CATEGORY_MISC) && mode != ITEMMODE_ENCHANT
			&& mode != ITEMMODE_RECHARGE && mode != ITEMMODE_TO_GOLD) {
		_buttons[4]._bounds.moveTo(148, _buttons[4]._bounds.top);
		_buttons[9]._draw = false;
	} else if (mode == ITEMMODE_RECHARGE) {
		_buttons[4]._value = Res.KeyConstants.DialogsItems.KEY_RECHRG;
	} else if (mode == ITEMMODE_ENCHANT) {
		_buttons[4]._value = Res.KeyConstants.DialogsItems.KEY_ENCHANT;
	} else if (mode == ITEMMODE_TO_GOLD) {
		_buttons[4]._value = Res.KeyConstants.DialogsItems.KEY_GOLD;
	}
}

void ItemsDialog::setEquipmentIcons() {
	for (int typeIndex = 0; typeIndex < 4; ++typeIndex) {
		for (int idx = 0; idx < INV_ITEMS_TOTAL; ++idx) {
			switch (typeIndex) {
			case CATEGORY_WEAPON: {
				XeenItem &i = _itemsCharacter._weapons[idx];
				if (i._id <= 17)
					i._frame = 1;
				else if (i._id <= 29 || i._id > 33)
					i._frame = 13;
				else
					i._frame = 4;
				break;
			}

			case CATEGORY_ARMOR: {
				XeenItem &i = _itemsCharacter._armor[idx];
				if (i._id <= 7)
					i._frame = 3;
				else if (i._id == 8)
					i._frame = 2;
				else if (i._id == 9)
					i._frame = 5;
				else if (i._id == 10)
					i._frame = 9;
				else if (i._id <= 12)
					i._frame = 10;
				else
					i._frame = 6;
				break;
			}

			case CATEGORY_ACCESSORY: {
				XeenItem &i = _itemsCharacter._accessories[idx];
				if (i._id == 1)
					i._id = 8;
				else if (i._id == 2)
					i._frame = 12;
				else if (i._id <= 7)
					i._frame = 7;
				else
					i._frame = 11;
				break;
			}

			default:
				break;
			}
		}
	}
}

int ItemsDialog::calcItemCost(Character *c, int itemIndex, ItemsMode mode,
		int skillLevel, ItemCategory category) {
	int amount1 = 0, amount2 = 0, amount3 = 0, amount4 = 0;
	int result = 0;
	int level = skillLevel & 0x7f;
	XeenItem &i = c->_items[category][itemIndex];

	const int *BASE_COSTS[4] = {
		Res.WEAPON_BASE_COSTS, Res.ARMOR_BASE_COSTS, Res.ACCESSORY_BASE_COSTS, Res.MISC_BASE_COSTS
	};

	switch (mode) {
	case ITEMMODE_BUY:
		level = 0;
		break;
	case ITEMMODE_SELL:
	case ITEMMODE_TO_GOLD:
		level = level == 0 ? 1 : 0;
		break;
	case ITEMMODE_IDENTIFY:
		level = 2;
		break;
	case ITEMMODE_REPAIR:
		level = 3;
		break;
	default:
		break;
	}

	switch (category) {
	case CATEGORY_WEAPON:
	case CATEGORY_ARMOR:
	case CATEGORY_ACCESSORY:
		amount1 = (BASE_COSTS[category])[i._id];

		if (i._material > 36 && i._material < 59) {
			switch (i._material) {
			case 37:
				amount1 /= 10;
				break;
			case 38:
				amount1 /= 4;
				break;
			case 39:
				amount1 /= 2;
				break;
			case 40:
				amount1 /= 4;
				break;
			default:
				amount1 *= Res.METAL_BASE_MULTIPLIERS[i._material - 37];
				break;
			}
		}

		if (i._material < 37)
			amount2 = Res.ELEMENTAL_DAMAGE[i._material] * 100;
		else if (i._material > 58)
			amount3 = Res.ELEMENTAL_DAMAGE[i._material - 59 + 7] * 100;

		switch (mode) {
		case ITEMMODE_BUY:
		case ITEMMODE_SELL:
		case ITEMMODE_REPAIR:
		case ITEMMODE_IDENTIFY:
		case ITEMMODE_TO_GOLD:
			result = (amount1 + amount2 + amount3 + amount4) / Res.ITEM_SKILL_DIVISORS[level];
			if (!result)
				result = 1;
			break;
		default:
			break;
		}
		break;

	case CATEGORY_MISC:
		// Misc
		amount1 = Res.MISC_MATERIAL_COSTS[i._material];
		amount4 = Res.MISC_BASE_COSTS[i._id];

		switch (mode) {
		case ITEMMODE_BUY:
		case ITEMMODE_SELL:
		case ITEMMODE_REPAIR:
		case ITEMMODE_IDENTIFY:
		case ITEMMODE_TO_GOLD:
			result = (amount1 + amount2 + amount3 + amount4) / Res.ITEM_SKILL_DIVISORS[level];
			if (!result)
				result = 1;
			break;

		case ITEMMODE_3:
		case ITEMMODE_RECHARGE:
		case ITEMMODE_5:
		case ITEMMODE_ENCHANT:
			// Show number of charges
			result = i._state._counter;
			break;

		default:
			break;
		}
		break;

	default:
		break;
	}

	return (mode == ITEMMODE_CHAR_INFO) ? 0 : result;
}

const char *ItemsDialog::getGoldPlurals(int cost) {
	if (Common::RU_RUS == g_vm->getLanguage())
		return Res.GOLDS[cost % 10 == 1 ? 0 : 1];
	return Res.GOLDS[0];
}

int ItemsDialog::doItemOptions(Character &c, int actionIndex, int itemIndex, ItemCategory category,
		ItemsMode mode) {
	Combat &combat = *_vm->_combat;
	EventsManager &events = *_vm->_events;
	Interface &intf = *_vm->_interface;
	Party &party = *_vm->_party;
	Sound &sound = *_vm->_sound;
	Spells &spells = *_vm->_spells;
	Windows &windows = *_vm->_windows;
	int ccNum = _vm->_files->_ccNum;

	InventoryItems &items = c._items[category];
	if (items[0].empty())
		// Inventory is empty
		return category == CATEGORY_MISC ? 0 : 2;

	if (itemIndex < 0 || itemIndex > 8) {
		// Populate item button texts. Text for items starts at keycode 1 and ends at keycode 9
		Common::StringArray ttsItemButtonTexts;
#ifdef USE_TTS
		for (uint i = 0; i < _buttons.size(); ++i) {
			if (_buttons[i]._value == Common::KeyCode::KEYCODE_1) {
				if (_buttons[i]._ttsIndex >= _buttonTexts.size()) {
					break;
				}

				ttsItemButtonTexts.assign(_buttonTexts.begin() + _buttons[i]._ttsIndex, _buttonTexts.end());
				break;
			}
		}
#endif
		itemIndex = ItemSelectionDialog::show(actionIndex, items, ttsItemButtonTexts);
	}

	if (itemIndex != -1) {
		XeenItem &item = items[itemIndex];

		switch (mode) {
		case ITEMMODE_CHAR_INFO:
		case ITEMMODE_8:
			switch (actionIndex) {
			case 0:
				equipItem(c, category, itemIndex);
				break;
			case 1:
				c._items[category].removeItem(itemIndex);
				break;
			case 2:
				if (!party._mazeId) {
					ErrorScroll::show(_vm, Res.WHATS_YOUR_HURRY);
				} else {
					XeenItem &i = c._misc[itemIndex];

					Condition condition = c.worstCondition();
					switch (condition) {
					case ASLEEP:
					case PARALYZED:
					case UNCONSCIOUS:
					case DEAD:
					case STONED:
					case ERADICATED:
						ErrorScroll::show(_vm, Common::String::format(Res.IN_NO_CONDITION, c._name.c_str()));
						break;
					default:
						if (combat._itemFlag) {
							ErrorScroll::show(_vm, Res.USE_ITEM_IN_COMBAT);
						} else if (i._id && !i.isBad() && i._state._counter > 0) {
							--i._state._counter;

							_oldCharacter = &c;
							combat._oldCharacter = _oldCharacter;

							windows[30].close();
							windows[29].close();
							windows[24].close();

							spells.castItemSpell(i._id);

							if (!i._state._counter) {
								// Ran out of charges, so make item disappear
								c._items[category][itemIndex].clear();
								c._items[category].sort();
							}

							intf._charsShooting = false;
							combat.moveMonsters();
							combat._whosTurn = -1;
							return 1;
						} else {
							ErrorScroll::show(_vm, Common::String::format(Res.NO_SPECIAL_ABILITIES,
								c._items[category].getFullDescription(itemIndex).c_str()
							));
						}
					}
				}
				break;
			case 3:
				if (c._items[category].discardItem(itemIndex) && mode == ITEMMODE_8)
					return 2;
				break;
			default:
				break;
			}
			break;

		case ITEMMODE_BUY: {
			InventoryItems &invItems = _oldCharacter->_items[category];
			if (invItems.isFull()) {
				// Character's inventory for that category is already full
				ErrorScroll::show(_vm, Common::String::format(Res.BACKPACK_IS_FULL,
					_oldCharacter->_name.c_str()));
			} else {
				int cost = calcItemCost(&c, itemIndex, mode, 0, category);
				Common::String desc = c._items[category].getFullDescription(itemIndex);
				if (Confirm::show(_vm, Common::String::format(Res.BUY_X_FOR_Y_GOLD,
						desc.c_str(), cost, getGoldPlurals(cost)))) {
					if (party.subtract(CONS_GOLD, cost, WHERE_PARTY, WT_FREEZE_WAIT)) {
						if (ccNum) {
							sound.stopSound();
							sound.playSound("choice2.voc");
						}

						// Add entry to the end of the list
						XeenItem &srcItem = c._items[category][itemIndex];
						XeenItem &destItem = _oldCharacter->_items[category][INV_ITEMS_TOTAL - 1];
						destItem = srcItem;
						destItem._frame = 0;

						srcItem.clear();
						c._items[category].sort();
						_oldCharacter->_items[category].sort();
					}
				}
			}
			break;
		}

		case ITEMMODE_SELL: {
			bool noNeed;
			switch (category) {
			case CATEGORY_WEAPON:
				noNeed = (item._state._cursed) || item._id >= XEEN_SLAYER_SWORD;
				break;
			default:
				noNeed = item._state._cursed;
				break;
			}

			if (noNeed) {
				ErrorScroll::show(_vm, Common::String::format(Res.NO_NEED_OF_THIS,
					c._items[category].getFullDescription(itemIndex).c_str()));
			} else {
				int cost = calcItemCost(&c, itemIndex, mode, c._skills[MERCHANT], category);
				Common::String desc = c._items[category].getFullDescription(itemIndex);
				Common::String msg = Common::String::format(Res.SELL_X_FOR_Y_GOLD,
					desc.c_str(), cost, getGoldPlurals(cost));

				if (Confirm::show(_vm, msg)) {
					// Remove the sold item and add gold to the party's total
					item.clear();
					c._items[category].sort();

					party._gold += cost;
				}
			}
			break;
		}

		case ITEMMODE_RECHARGE:
			if (category != CATEGORY_MISC || item.empty() || item._material > 9 || item._id == 53) {
				sound.playFX(21);
				ErrorScroll::show(_vm, Common::String::format(Res.NOT_RECHARGABLE, Res.SPELL_FAILED));
			} else {
				item._state._counter = MIN(63, _vm->getRandomNumber(1, 6) + item._state._counter);
				sound.playFX(20);
			}
			return 2;

		case ITEMMODE_ENCHANT: {
			int amount = _vm->getRandomNumber(1, _oldCharacter->getCurrentLevel() / 5 + 1);
			amount = MIN(amount, 5);
			_oldCharacter->_items[category].enchantItem(itemIndex, amount);
			return 2;
		}

		case ITEMMODE_REPAIR:
			if (!item._state._broken) {
				ErrorScroll::show(_vm, Res.ITEM_NOT_BROKEN);
			} else {
				int cost = calcItemCost(&c, itemIndex, mode, actionIndex, category);
				Common::String msg = Common::String::format(Res.FIX_IDENTIFY_GOLD,
					Res.FIX_IDENTIFY[0],
					c._items[category].getFullDescription(itemIndex).c_str(),
					cost, getGoldPlurals(cost));

				if (Confirm::show(_vm, msg) && party.subtract(CONS_GOLD, cost, WHERE_PARTY)) {
					item._state._broken = false;
				}
			}
			break;

		case ITEMMODE_IDENTIFY: {
			int cost = calcItemCost(&c, itemIndex, mode, actionIndex, category);
			Common::String msg = Common::String::format(Res.FIX_IDENTIFY_GOLD,
				Res.FIX_IDENTIFY[1],
				c._items[category].getFullDescription(itemIndex).c_str(),
				cost, getGoldPlurals(cost));

			if (Confirm::show(_vm, msg) && party.subtract(CONS_GOLD, cost, WHERE_PARTY)) {
				// XeenDS: remember it, so its details can be viewed again (Info)
				item._identified = true;

				Common::String details = c._items[category].getIdentifiedDetails(itemIndex);
				Common::String desc = c._items[category].getFullDescription(itemIndex);
				Common::String str = Common::String::format(Res.IDENTIFY_ITEM_MSG,
					desc.c_str(), details.c_str());

				Window &win = windows[14];
				win.open();
				win.writeString(str);
				win.update();

				saveButtons();
				clearButtons();

				while (!_vm->shouldExit() && !events.isKeyMousePressed())
					events.pollEventsAndWait();
				events.clearEvents();

				restoreButtons();
				win.close();
			}
			break;
		}

		case ITEMMODE_TO_GOLD:
			// Convert item in inventory to gold
			itemToGold(c, itemIndex, category, mode);
			return 2;

		default:
			break;
		}
	}

	return 0;
}

void ItemsDialog::itemToGold(Character &c, int itemIndex, ItemCategory category,
		ItemsMode mode) {
	XeenItem &item = c._items[category][itemIndex];
	Party &party = *_vm->_party;
	Sound &sound = *_vm->_sound;

	if (category == CATEGORY_WEAPON && item._id >= XEEN_SLAYER_SWORD) {
		sound.playFX(21);
		ErrorScroll::show(_vm, Common::String::format("\v012\t000\x03""c%s",
			Res.SPELL_FAILED));
	} else if (!item.empty()) {
		// There is a valid item present
		// Calculate cost of item and add it to the party's total
		int cost = calcItemCost(&c, itemIndex, mode, 1, category);
		party._gold += cost;

		// Remove the item from the inventory
		item.clear();
		c._items[category].sort();
	}
}

#ifdef USE_TTS

void ItemsDialog::speakText(const Common::String &text, uint8 headerCount, uint8 lineCount) {
	uint index = 0;
	_vm->sayText(getNextTextSection(text, index, headerCount));

	uint startingIndex = 0;

	for (uint i = 0; i < _buttonTexts.size(); ++i) {
		if (_buttonTexts[i].empty()) {
			startingIndex = i;
			break;
		}
	}

	// In some cases, each item has 3 fields: number, name, and cost. In others, it only has the number and name
	// This generally corresponds to the number of fields in the header (i.e. "Weapons for Character" and "Cost" is 2 headers
	// and 2 fields, versus just "Weapons for Character" that's 1 header with 1 field)
	uint fieldsPerSection = (headerCount >= 2 || g_vm->_extOptions._showItemCosts) ? 3 : 2;
	for (uint i = 0; i < lineCount; ++i) {
		Common::String itemInfo = getNextTextSection(text, index, fieldsPerSection, ", ");
		_vm->sayText(itemInfo);
		
		if (startingIndex != 0 && i + startingIndex < _buttonTexts.size()) {
			_buttonTexts[i + startingIndex] = itemInfo;
		}
	}
}

#endif

/*------------------------------------------------------------------------*/

/*------------------------------------------------------------------------*/

/** Equipped items that equipping an item would replace (mirrors equipItem) */
struct EquipConflict {
	ItemCategory _category;
	int _index;
};

static void findEquipConflicts(Character &c, ItemCategory category, int itemIndex,
		Common::Array<EquipConflict> &result, bool &freeSlot) {
	const XeenItem &item = c._items[category][itemIndex];
	const uint id = item._id;
	int frames[2] = { 0, 0 };		// conflicting frames in the item's category
	int otherFrame = 0;				// conflicting frame in otherCat
	ItemCategory otherCat = CATEGORY_WEAPON;
	int maxEquipped = 1;			// items allowed in the slot at once

	switch (category) {
	case CATEGORY_WEAPON:
		if (id >= 30 && id <= 33) {
			frames[0] = 4;			// missile weapon
		} else {
			frames[0] = 1;			// one or two handed: the other weapon goes
			frames[1] = 13;
			if (id > 17) {
				otherCat = CATEGORY_ARMOR;	// two handed: so does a shield
				otherFrame = 2;
			}
		}
		break;
	case CATEGORY_ARMOR:
		if (id <= 7) {
			frames[0] = 3;
		} else if (id == 8) {
			frames[0] = 2;			// shield: a two handed weapon goes
			otherCat = CATEGORY_WEAPON;
			otherFrame = 13;
		} else if (id == 9) {
			frames[0] = 5;
		} else if (id == 10) {
			frames[0] = 9;
		} else if (id <= 12) {
			frames[0] = 10;
		} else {
			frames[0] = 6;
		}
		break;
	case CATEGORY_ACCESSORY:
		if (id == 1) {
			frames[0] = 8;
			maxEquipped = 2;
		} else if (id == 2) {
			frames[0] = 12;
		} else if (id <= 7) {
			frames[0] = 7;
			maxEquipped = 2;
		} else {
			frames[0] = 11;
		}
		break;
	default:
		break;
	}

	result.clear();
	freeSlot = false;
	if (!frames[0] || item._frame)
		return;

	InventoryItems &items = c._items[category];
	for (uint idx = 0; idx < items.size(); ++idx) {
		if ((int)idx != itemIndex && !items[idx].empty() &&
				(items[idx]._frame == frames[0] || (frames[1] && items[idx]._frame == frames[1]))) {
			EquipConflict ec = { category, (int)idx };
			result.push_back(ec);
		}
	}
	if ((int)result.size() < maxEquipped && maxEquipped > 1) {
		// A free ring/bracelet slot: nothing has to come off
		freeSlot = !result.empty();
		result.clear();
	}

	if (otherFrame) {
		InventoryItems &others = c._items[otherCat];
		for (uint idx = 0; idx < others.size(); ++idx) {
			if (!others[idx].empty() && others[idx]._frame == otherFrame) {
				EquipConflict ec = { otherCat, (int)idx };
				result.push_back(ec);
			}
		}
	}
}

/** Adds a comparison line; numeric values also show the change */
static void addCompareLine(Common::String &text, const char *label,
		const Common::String &mine, const Common::String &theirs, bool numeric, int mineVal, int theirsVal) {
	text += Common::String::format("%s\t064%s", label, mine.c_str());
	if (numeric && mineVal != theirsVal)
		text += Common::String::format(" (%+d)", mineVal - theirsVal);
	text += Common::String::format("\t150%s\n", theirs.c_str());
}

/**
 * The comparison table of two items: a row for each property either has.
 * The details of an item that is not identified are shown as "?".
 */
static Common::String compareRows(InventoryItems &items, const XeenItem &item, bool knownMine,
		InventoryItems &otherItems, const XeenItem &other, bool knownTheirs) {
	ItemDetails mine, theirs;
	items.getDetails(item, mine);
	otherItems.getDetails(other, theirs);

	const Common::String unknown = "?";
	const Common::String none = Res.FIELD_NONE;
	const bool numeric = knownMine && knownTheirs;
	#define MINE(present, str) (!knownMine ? unknown : (present) ? Common::String(str) : none)
	#define THEIRS(present, str) (!knownTheirs ? unknown : (present) ? Common::String(str) : none)

	Common::String text = "\t064This\t150Equipped\n";
	if (mine._hasDamage || theirs._hasDamage) {
		addCompareLine(text, "Damage",
			MINE(mine._hasDamage, Common::String::format(Res.DAMAGE_X_TO_Y, mine._damageMin, mine._damageMax)),
			THEIRS(theirs._hasDamage, Common::String::format(Res.DAMAGE_X_TO_Y, theirs._damageMin, theirs._damageMax)),
			false, 0, 0);
	}
	if (mine._hasToHit || theirs._hasToHit || (mine._hasDamage && theirs._hasDamage)) {
		addCompareLine(text, "To Hit",
			MINE(true, Common::String::format("%+d", mine._toHit)),
			THEIRS(true, Common::String::format("%+d", theirs._toHit)),
			numeric, mine._toHit, theirs._toHit);
	}
	if (mine._elementalDamage || theirs._elementalDamage) {
		addCompareLine(text, "Element",
			MINE(mine._elementalDamage, mine._elementalDamage ? Common::String::format(Res.ATTR_XY_BONUS,
				mine._elementalDamage, Res.ELEMENTAL_NAMES[mine._damageElement]) : none),
			THEIRS(theirs._elementalDamage, theirs._elementalDamage ? Common::String::format(Res.ATTR_XY_BONUS,
				theirs._elementalDamage, Res.ELEMENTAL_NAMES[theirs._damageElement]) : none),
			false, 0, 0);
	}
	if (mine._hasArmorClass || theirs._hasArmorClass) {
		addCompareLine(text, "Armor",
			MINE(true, Common::String::format("%+d", mine._armorClass)),
			THEIRS(true, Common::String::format("%+d", theirs._armorClass)),
			numeric, mine._armorClass, theirs._armorClass);
	}
	if (mine._resistance || theirs._resistance) {
		addCompareLine(text, "Resist",
			MINE(mine._resistance, mine._resistance ? Common::String::format(Res.ATTR_XY_BONUS,
				mine._resistance, Res.ELEMENTAL_NAMES[mine._resistElement]) : none),
			THEIRS(theirs._resistance, theirs._resistance ? Common::String::format(Res.ATTR_XY_BONUS,
				theirs._resistance, Res.ELEMENTAL_NAMES[theirs._resistElement]) : none),
			false, 0, 0);
	}
	if (mine._attribute >= 0 || theirs._attribute >= 0) {
		addCompareLine(text, "Bonus",
			MINE(mine._attribute >= 0, mine._attribute >= 0 ? Common::String::format(Res.ATTR_XY_BONUS,
				mine._attrBonus, Res.ATTRIBUTE_NAMES[mine._attribute]) : none),
			THEIRS(theirs._attribute >= 0, theirs._attribute >= 0 ? Common::String::format(Res.ATTR_XY_BONUS,
				theirs._attrBonus, Res.ATTRIBUTE_NAMES[theirs._attribute]) : none),
			false, 0, 0);
	}
	if (mine._effectiveAgainst || theirs._effectiveAgainst) {
		addCompareLine(text, "Special",
			MINE(mine._effectiveAgainst, mine._effectiveAgainst ? Common::String::format(Res.EFFECTIVE_AGAINST,
				Res.EFFECTIVENESS_NAMES[mine._effectiveAgainst]) : none),
			THEIRS(theirs._effectiveAgainst, theirs._effectiveAgainst ? Common::String::format(Res.EFFECTIVE_AGAINST,
				Res.EFFECTIVENESS_NAMES[theirs._effectiveAgainst]) : none),
			false, 0, 0);
	}
	#undef MINE
	#undef THEIRS
	return text;
}

void ItemsDialog::showInfoPage(const Common::String &text) {
	EventsManager &events = *_vm->_events;
	Windows &windows = *_vm->_windows;

	Window &win = windows[14];
	win.open();
	win.writeString(text);
	win.update();

	saveButtons();
	clearButtons();

	events.clearEvents();
	while (!_vm->shouldExit() && !events.isKeyMousePressed())
		events.pollEventsAndWait();
	events.clearEvents();

	restoreButtons();
	win.close();
}

void ItemsDialog::showItemInfo(Character &c, ItemCategory category, int itemIndex) {
	InventoryItems &items = c._items[category];
	XeenItem &item = items[itemIndex];

	// The details, exactly as identifying shows them
	showInfoPage(Common::String::format("\fd\v000\t000\x3""cItem Info\x3l\n\n\v012%s\fd\n\n%s",
		items.getFullDescription(itemIndex).c_str(), items.getIdentifiedDetails(itemIndex).c_str()));

	Common::Array<EquipConflict> conflicts;
	bool freeSlot;
	findEquipConflicts(c, category, itemIndex, conflicts, freeSlot);

	for (uint page = 0; page < conflicts.size() && !_vm->shouldExit(); ++page) {
		InventoryItems &otherItems = c._items[conflicts[page]._category];
		XeenItem &other = otherItems[conflicts[page]._index];

		Common::String text = Common::String::format("\fd\v000\t000\x3""c%s\x3l\n",
			conflicts[page]._category == category ? "Compare with Equipped" : "Equipping It Also Removes");
		text += Common::String::format("This:\t064%s\fd\n", items.getFullDescription(itemIndex).c_str());
		text += Common::String::format("Equipped:\t064%s\fd\n",
			otherItems.getFullDescription(conflicts[page]._index).c_str());
		if (!items.classCanUse(c._class, item._id))
			text += Common::String::format("\f05%s cannot use this item\fd\n", Res.CLASS_NAMES[c._class]);
		if (!other._identified)
			text += "The equipped item is not identified\n";
		text += "\n";
		text += compareRows(items, item, true, otherItems, other, other._identified);

		showInfoPage(text);
	}
}

void ItemsDialog::equipItem(Character &c, ItemCategory category, int itemIndex) {
	InventoryItems &items = c._items[category];
	XeenItem &item = items[itemIndex];

	// Items equipItem checks against the character's class first
	const bool checksClass = category == CATEGORY_WEAPON || (category == CATEGORY_ARMOR && item._id <= 8);
	Common::Array<EquipConflict> conflicts;
	bool freeSlot;
	findEquipConflicts(c, category, itemIndex, conflicts, freeSlot);

	if (!_vm->_dualScreen || !_vm->_dualScreen->isEnabled() || _vm->getLanguage() != Common::EN_ANY ||
			conflicts.empty() || (checksClass && !items.classCanUse(c._class, item._id))) {
		// The original behaviour (and its messages)
		items.equipItem(itemIndex);
		return;
	}

	// XeenDS: instead of "You must remove X to equip Y", compare the items
	// and offer to swap them. Rings and medals (two may be worn) are offered
	// one at a time; otherwise everything in the way goes at once.
	const bool oneAtATime = category == CATEGORY_ACCESSORY;
	const uint pages = oneAtATime ? conflicts.size() : 1;
	for (uint page = 0; page < pages && !_vm->shouldExit(); ++page) {
		Common::Array<EquipConflict> removed;
		if (oneAtATime)
			removed.push_back(conflicts[page]);
		else
			removed = conflicts;

		const EquipConflict &main = removed[0];
		InventoryItems &otherItems = c._items[main._category];
		XeenItem &other = otherItems[main._index];

		Common::String text = "\fd\v000\t000\x3""cReplace Equipped Item?\x3l\n";
		text += Common::String::format("On:\t040%s\fd\n", items.getFullDescription(itemIndex).c_str());
		text += Common::String::format("Off:\t040%s\fd\n", otherItems.getFullDescription(main._index).c_str());
		for (uint idx = 1; idx < removed.size(); ++idx)
			text += Common::String::format("Off:\t040%s\fd\n",
				c._items[removed[idx]._category].getFullDescription(removed[idx]._index).c_str());
		text += "\n";
		text += compareRows(items, item, item._identified, otherItems, other, other._identified);

		if (!confirmPage(text))
			continue;

		for (uint idx = 0; idx < removed.size(); ++idx) {
			if (c._items[removed[idx]._category][removed[idx]._index]._state._cursed) {
				ErrorScroll::show(_vm, Res.CANNOT_REMOVE_CURSED_ITEM);
				return;
			}
		}
		for (uint idx = 0; idx < removed.size(); ++idx)
			c._items[removed[idx]._category][removed[idx]._index]._frame = 0;
		items.equipItem(itemIndex);
		return;
	}
}

bool ItemsDialog::confirmPage(const Common::String &text) {
	EventsManager &events = *_vm->_events;
	Windows &windows = *_vm->_windows;
	SpriteResource confirmSprites;
	confirmSprites.load("confirm.icn");

	// One screen high, with Yes/No below the text
	Window &win = windows[14];
	const Common::Rect oldBounds = win.getBounds();
	win.setBounds(Common::Rect(0, 0, 256, 148));
	win.open();
	win.writeString(text);
	const Common::Point yesPos(144, 121), noPos(200, 121);
	confirmSprites.draw(win, 0, yesPos);
	confirmSprites.draw(win, 2, noPos);
	win.update();

	saveButtons();
	clearButtons();
	addButton(Common::Rect(yesPos.x, yesPos.y, yesPos.x + 24, yesPos.y + 20), Common::KEYCODE_y, &confirmSprites);
	addButton(Common::Rect(noPos.x, noPos.y, noPos.x + 24, noPos.y + 20), Common::KEYCODE_n, &confirmSprites);
	_vm->_dualScreen->preferButton(Common::KEYCODE_y);

	events.clearEvents();
	bool result = false;
	while (!_vm->shouldExit()) {
		_buttonValue = 0;
		while (!_vm->shouldExit() && !_buttonValue) {
			events.pollEventsAndWait();
			checkEvents(_vm);
		}
		if (_buttonValue == Common::KEYCODE_y) {
			result = true;
			break;
		}
		if (_buttonValue == Common::KEYCODE_n || _buttonValue == Common::KEYCODE_ESCAPE)
			break;
	}
	events.clearEvents();

	_vm->_dualScreen->preferButton(0);
	restoreButtons();
	win.close();
	win.setBounds(oldBounds);
	return result;
}

int ItemSelectionDialog::show(int actionIndex, InventoryItems &items, const Common::StringArray &ttsItemButtonTexts) {
	ItemSelectionDialog *dlg = new ItemSelectionDialog(g_vm, actionIndex, items, ttsItemButtonTexts);
	int result = dlg->execute();
	delete dlg;

	return result;
}

void ItemSelectionDialog::loadButtons() {
	_icons.load("esc.icn");
	addButton(Common::Rect(235, 111, 259, 131), Common::KEYCODE_ESCAPE, &_icons);
	addButton(Common::Rect(8, 20, 263, 28), Common::KEYCODE_1, nullptr, kItemSelectionItem1);
	addButton(Common::Rect(8, 29, 263, 37), Common::KEYCODE_2, nullptr, kItemSelectionItem2);
	addButton(Common::Rect(8, 38, 263, 46), Common::KEYCODE_3, nullptr, kItemSelectionItem3);
	addButton(Common::Rect(8, 47, 263, 55), Common::KEYCODE_4, nullptr, kItemSelectionItem4);
	addButton(Common::Rect(8, 56, 263, 64), Common::KEYCODE_5, nullptr, kItemSelectionItem5);
	addButton(Common::Rect(8, 65, 263, 73), Common::KEYCODE_6, nullptr, kItemSelectionItem6);
	addButton(Common::Rect(8, 74, 263, 82), Common::KEYCODE_7, nullptr, kItemSelectionItem7);
	addButton(Common::Rect(8, 83, 263, 91), Common::KEYCODE_8, nullptr, kItemSelectionItem8);
	addButton(Common::Rect(8, 92, 263, 100), Common::KEYCODE_9, nullptr, kItemSelectionItem9);
}

int ItemSelectionDialog::execute() {
	EventsManager &events = *g_vm->_events;
	Windows &windows = *g_vm->_windows;
	Window &w = windows[13];

	w.open();
	w.writeString(Common::String::format(Res.WHICH_ITEM, Res.ITEM_ACTIONS[_actionIndex]));
	_icons.draw(0, 0, Common::Point(235, 111));
	w.update();

#ifdef USE_TTS
	for (uint i = 0; i < _buttonTexts.size(); ++i) {
		_vm->sayText(_buttonTexts[i]);
	}
#endif

	int itemIndex = -1;
	while (!_vm->shouldExit()) {
		_buttonValue = 0;
		while (!_buttonValue) {
			events.pollEventsAndWait();
			checkEvents(_vm);
			if (_vm->shouldExit())
				return false;
		}

		if (_buttonValue == Common::KEYCODE_ESCAPE) {
			itemIndex = -1;
			break;
		}
		else if (_buttonValue >= Common::KEYCODE_1 && _buttonValue <= Common::KEYCODE_9) {
			// Check whether there's an item at the selected index
			int selectedIndex = _buttonValue - Common::KEYCODE_1;
			if (!_items[selectedIndex]._id)
				continue;

			itemIndex = selectedIndex;
			break;
		}
	}

	w.close();
	return itemIndex;
}

} // End of namespace Xeen
} // End of namespace MM
