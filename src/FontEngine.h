/*
Copyright © 2011-2012 Clint Bellanger and Thane Brimhall
Copyright © 2014 Henrik Andersson
Copyright © 2015 Igor Paliychuk
Copyright © 2012-2016 Justin Jacobs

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

#ifndef FONT_ENGINE_H
#define FONT_ENGINE_H

#include "CommonIncludes.h"
#include "Utils.h"

class FontStyle {
public:
	std::string name;
	std::string path;
	int ptsize;
	bool blend;
	int line_height;
	int font_height;
	bool bold;
	bool italic;
	bool underline;
	Point shadow_offset;

	FontStyle();
	virtual ~FontStyle() {};
};

/**
 *
 * class FontEngine
 * Provide abstract interface for FLARE engine text rendering.
 *
 */
class FontEngine {
public:
	enum {
		JUSTIFY_LEFT = 0,
		JUSTIFY_RIGHT = 1,
		JUSTIFY_CENTER = 2
	};

	enum {
		COLOR_WHITE = 0,
		COLOR_BLACK = 1,
		COLOR_MENU_NORMAL = 2,
		COLOR_MENU_BONUS = 3,
		COLOR_MENU_PENALTY = 4,
		COLOR_WIDGET_NORMAL = 5,
		COLOR_WIDGET_DISABLED = 6,
		COLOR_COMBAT_GIVEDMG = 7,
		COLOR_COMBAT_TAKEDMG = 8,
		COLOR_COMBAT_CRIT = 9,
		COLOR_COMBAT_BUFF = 10,
		COLOR_COMBAT_MISS = 11,
		COLOR_REQUIREMENTS_NOT_MET = 12,
		COLOR_ITEM_BONUS = 13,
		COLOR_ITEM_PENALTY = 14,
		COLOR_ITEM_FLAVOR = 15,
		COLOR_HARDCORE_NAME = 16
	};
	static const size_t COLOR_COUNT = 17;

	static const bool USE_ELLIPSIS = true;
	static const bool SHADOW_OFFSET = true;

	FontEngine();
	virtual ~FontEngine();

	Color getColor(size_t _color);

	Point calcSizeWrapped(const std::string& text_with_newlines, int width);

	void render(const std::string& text, int x, int y, int justify, Image *target, int width, const Color& color, bool shadow);
	void renderShadowed(const std::string& text, int x, int y, int justify, Image *target, int width, const Color& color);

	virtual int getLineHeight() = 0;
	virtual int getFontHeight() = 0;

	virtual void setFont(const std::string& _font) = 0;
	virtual Point calcSize(const std::string& text) = 0;
	virtual std::string trimTextToWidth(const std::string& text, const int width, const bool use_ellipsis, size_t left_pos) = 0;

	virtual int32_t getGlyphCodepoint(const std::string& font_name, const std::string& glyph_name) const = 0;
	virtual bool hasGlyphMap(const std::string& font_name) const = 0;

	// Returns the font style name to use for gamepad prompt glyphs
	// based on the current joystick_prompts setting.
	std::string getJoystickPromptsFontStyle() const;

	int cursor_y;

protected:
	size_t stringToFontColor(const std::string& val);
	Rect position(const std::string& text, int x, int y, int justify);
	virtual void renderInternal(const std::string& text, int x, int y, int justify, Image *target, const Color& color, bool shadow) = 0;
	std::string popTokenByWidth(std::string& text, int width);
	std::string getNextToken(const std::string& s, size_t& cursor, char separator);

	std::vector<Color> font_colors;

private:
	static const size_t BUILDER_RESERVE = 128;
};

#endif
