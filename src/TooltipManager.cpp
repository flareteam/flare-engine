/*
Copyright © 2018 Justin Jacobs

This file is part of FLARE.

FLARE is free software: you can redistribute it and/or modify it under the terms
of the GNU General Public License as published by the Free Software Foundation,
either version 3 of the License, or (at your option) any later version.

FLARE is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.  See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
FLARE.  If not, see http://www.gnu.org/licenses/
*/

/**
 * class TooltipManager
 */

#include "EngineSettings.h"
#include "FontEngine.h"
#include "InputState.h"
#include "MessageEngine.h"
#include "Settings.h"
#include "SharedResources.h"
#include "TooltipManager.h"
#include "WidgetTooltip.h"

TooltipManager::TooltipManager()
	: context(CONTEXT_NONE)
	, is_ingame(false)
	, prompt_tip(new WidgetTooltip())
{
	tip.resize(eset->tooltips.visible_max);
	tip_data.resize(eset->tooltips.visible_max);
	pos.resize(eset->tooltips.visible_max);
	style.resize(eset->tooltips.visible_max);

	for (size_t i = 0; i < eset->tooltips.visible_max; ++i) {
		tip[i] = new WidgetTooltip();
		if (i > 0) {
			tip[i]->parent = tip[i-1];
		}

		tip_data[i] = TooltipData();
		pos[i] = Point();
		style[i] = 0;
	}
}

TooltipManager::~TooltipManager() {
	Utils::logInfo("Cleaning up: TooltipManager");

	for (size_t i = 0; i < tip.size(); ++i) {
		delete tip[i];
	}

	delete prompt_tip;
}

void TooltipManager::clear() {
	for (size_t i = 0; i < eset->tooltips.visible_max; ++i) {
		tip_data[i].clear();
	}

	prompt_buf.clear();
}

bool TooltipManager::isEmpty() {
	for (size_t i = 0; i < eset->tooltips.visible_max; ++i) {
		if (!tip_data[i].isEmpty())
			return false;
	}
	return true;
}

void TooltipManager::push(const TooltipData& _tip_data, const Point& _pos, uint8_t _style, size_t tip_index) {
	if (_tip_data.isEmpty() || tip_index >= eset->tooltips.visible_max)
		return;

	tip_data[tip_index] = _tip_data;
	pos[tip_index] = _pos;
	style[tip_index] = _style;
}

void TooltipManager::clearPrompt() {
	prompt_buf.clear();
}

void TooltipManager::promptPush(const std::string& text) {
	prompt_buf.addText(text);
}

void TooltipManager::promptPush(int input_key, const std::string& text) {
	std::string glyph;
	if (inpt->mode == InputState::MODE_JOYSTICK) {
		std::string prompt_font = font->getJoystickPromptsFontStyle();
		if (!font->hasGlyphMap(prompt_font))
			prompt_font = "_input_xbox";
		if (font->hasGlyphMap(prompt_font))
			glyph = inpt->getBindingGlyphName(input_key);
	}
	else {
		if (font->hasGlyphMap("_input_keyboard_mouse"))
			glyph = inpt->getBindingGlyphName(input_key);
	}

	if (glyph.empty()) {
		// no glyph available; fall back to displaying the binding string
		prompt_buf.addText(msg->getv("[%s] %s", inpt->getBindingStringForInput(input_key).c_str(), text.c_str()));
	}
	else {
		prompt_buf.addTextWithGlyph(text, glyph);
	}
}

void TooltipManager::render() {
	if (!isEmpty()) {
		context = CONTEXT_MENU;
	}
	else if (context != CONTEXT_MAP) {
		context = CONTEXT_NONE;
	}

	// position the input prompt tooltip based on the configured position/alignment
	if (is_ingame) {
		prompt_tip->setAlignment(eset->tooltips.prompt_ingame_align, Point(eset->tooltips.prompt_ingame_pos.x, eset->tooltips.prompt_ingame_pos.y));
	}
	else {
		prompt_tip->setAlignment(eset->tooltips.prompt_menus_align, Point(eset->tooltips.prompt_menus_pos.x, eset->tooltips.prompt_menus_pos.y));
	}

	prompt_tip->render(prompt_buf, Point(0, 0), TooltipData::STYLE_ALIGN);

	for (size_t i = 0; i < eset->tooltips.visible_max; ++i) {
		tip[i]->render(tip_data[i], pos[i], style[i]);
	}

}
