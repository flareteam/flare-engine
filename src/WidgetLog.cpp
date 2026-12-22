/*
Copyright © 2014-2016 Justin Jacobs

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
 * class WidgetLog
 */

#include "CommonIncludes.h"
#include "EngineSettings.h"
#include "FontEngine.h"
#include "InputState.h"
#include "MessageEngine.h"
#include "RenderDevice.h"
#include "SharedResources.h"
#include "Widget.h"
#include "WidgetButton.h"
#include "WidgetLog.h"
#include "WidgetScrollBox.h"

WidgetLog::WidgetLog (int width, int height)
	: scroll_box(new WidgetScrollBox(width, height))
	, padding(eset->widgets.log_padding)
	, max_messages(MAX_MESSAGES)
	, updated(false)
	, next_color(font->getColor(FontEngine::COLOR_MENU_NORMAL))
	, next_style(FONT_REGULAR)
	, font_name("font_regular")
	, font_bold_name("font_bold")
	, button_prev(new WidgetButton(WidgetButton::DIR_LEFT_FILE))
	, button_next(new WidgetButton(WidgetButton::DIR_RIGHT_FILE))
	, page_cursor(0)
	, pagination(false)
{
	setFont(FONT_REGULAR);
}

WidgetLog::~WidgetLog () {
	delete scroll_box;
	delete button_prev;
	delete button_next;
	clear();
}

void WidgetLog::setBasePos(int x, int y, int a) {
	Widget::setBasePos(x, y, a);
	scroll_box->setBasePos(x, y, a);
}

void WidgetLog::setPos(int offset_x, int offset_y) {
	Widget::setPos(offset_x, offset_y);
	scroll_box->setPos(offset_x, offset_y);
}

void WidgetLog::setFont(int style) {
	if (style == FONT_BOLD) {
		font->setFont(font_bold_name);
	}
	else {
		font->setFont(font_name);
	}
	line_height = font->getLineHeight();
	paragraph_spacing = line_height/2;
}

void WidgetLog::logic() {
	scroll_box->logic();

	Point mouse = scroll_box->input_assist(inpt->mouse);

	if (button_prev->checkClickAt(mouse.x, mouse.y)) {
		if (messages.size() >= MAX_MESSAGES && page_cursor <= messages.size() - MAX_MESSAGES)
			page_cursor += MAX_MESSAGES;
		else
			page_cursor = messages.size();

		refresh();
	}
	else if (button_next->checkClickAt(mouse.x, mouse.y)) {
		if (page_cursor >= MAX_MESSAGES)
			page_cursor -= MAX_MESSAGES;
		else
			page_cursor = 0;

		refresh();
	}
}

void WidgetLog::render() {
	if (updated) {
		refresh();
		updated = false;
	}
	scroll_box->render();
}

void WidgetLog::refresh() {
	int y,y2;
	y = y2 = padding;

	int content_width = scroll_box->pos.w-(padding*2);

	// Resize the scrollbox content area first
	for (size_t i=0; i<messages.size(); i++) {
		setFont(styles[i]);
		Point size = font->calcSizeWrapped(messages[i], content_width);
		y += size.y+paragraph_spacing;

		if (separators[i])
			y += paragraph_spacing+1;
	}
	y+=(padding*2);

	scroll_box->clearChildWidgets();
	scroll_box->resize(scroll_box->pos.w, y);

	if (scroll_box->contents && scroll_box->contents->getGraphics()) {
		pagination = false;
	}

	size_t first = 0;
	size_t last = messages.size();
	if (pagination) {
		last = page_cursor;
		first = (page_cursor >= MAX_MESSAGES ? page_cursor - MAX_MESSAGES : 0);
	}

	// HACK: Sometimes the text buffer is too big to fit in a GPU texture for SDLHardwareRenderDevice
	// To work around this, we paginate the messages, limited to MAX_MESSAGES per page
	// This works under the assumption that we can fit MAX_MESSAGES on a GPU texture, which shouldn't be an issue for most typical font heights (i.e. < 80px)
	if (!scroll_box->contents || !scroll_box->contents->getGraphics() || pagination) {
		if (!pagination) {
			page_cursor = last;
			first = (page_cursor >= MAX_MESSAGES ? page_cursor - MAX_MESSAGES : 0);
		}
		pagination = true;

		setNextColor(font->getColor(FontEngine::COLOR_MENU_PENALTY));

		last = std::min(last, page_cursor + MAX_MESSAGES);

		y = y2 = padding;

		// Resize the scrollbox content area first
		for (size_t i=first; i<last; i++) {
			setFont(styles[i]);
			Point size = font->calcSizeWrapped(messages[i], content_width);
			y += size.y+paragraph_spacing;

			if (separators[i])
				y += paragraph_spacing+1;
		}

		scroll_box->addChildWidget(button_prev);
		button_prev->setPos(padding * 2, y);
		button_prev->enabled = false;

		scroll_box->addChildWidget(button_next);
		button_next->setPos(button_prev->pos.w + padding * 4, y);
		button_next->enabled = false;

		y+=button_next->pos.h;

		if (messages.size() >= MAX_MESSAGES && page_cursor <= messages.size() - MAX_MESSAGES) {
			button_prev->enabled = true;
		}
		if (page_cursor > MAX_MESSAGES) {
			button_next->enabled = true;
		}

		y+=(padding*2);

		scroll_box->resize(scroll_box->pos.w, y);
	}

	// Render messages into the scrollbox area
	if (scroll_box->contents) {
		for (size_t i = last; i > first; i--) {
			setFont(styles[i-1]);
			Point size = font->calcSizeWrapped(messages[i-1], content_width);
			Image* render_target = scroll_box->contents->getGraphics();

			if (!separators.empty() && separators[i-1]) {
				render_target->drawLine(padding, y2, padding + content_width - 1, y2, font->getColor(FontEngine::COLOR_WIDGET_DISABLED));
				y2 += paragraph_spacing;
			}
			font->renderShadowed(messages[i-1], padding, y2, FontEngine::JUSTIFY_LEFT, render_target, content_width, colors[i-1]);
			y2 += size.y+paragraph_spacing;

		}
	}
}

void WidgetLog::add(const std::string &s, int type) {
	// First, make sure we're not repeating the last log message, to avoid spam
	if (messages.empty() || messages.back() != s || type == MSG_UNIQUE) {
		// If we have too many messages, remove the oldest ones
		while (messages.size() >= max_messages) {
			this->remove(0);
		}

		// Add the new message.
		messages.push_back(s);
		colors.push_back(next_color);
		styles.push_back(next_style);
		separators.resize(messages.size(), false);
		updated = true;

		next_color = font->getColor(FontEngine::COLOR_MENU_NORMAL);
		next_style = FONT_REGULAR;
	}
}

void WidgetLog::setNextColor(const Color& color) {
	next_color = color;
}

void WidgetLog::setNextStyle(int style) {
	next_style = style;
}

void WidgetLog::remove(unsigned msg_index) {
	if (msg_index < messages.size()) {
		messages.erase(messages.begin()+msg_index);
		colors.erase(colors.begin()+msg_index);
		styles.erase(styles.begin()+msg_index);
		separators.erase(separators.begin()+msg_index);
		updated = true;
	}
}

void WidgetLog::clear() {
	messages.clear();
	colors.clear();
	styles.clear();
	separators.clear();
	updated = true;

	next_color = font->getColor(FontEngine::COLOR_MENU_NORMAL);
	next_style = FONT_REGULAR;
}

void WidgetLog::setMaxMessages(unsigned count) {
	if (count > MAX_MESSAGES)
		max_messages = count;
	else
		max_messages = MAX_MESSAGES;
}

void WidgetLog::addSeparator() {
	if (messages.empty()) return;

	separators.back() = true;
	updated = true;
}

bool WidgetLog::isEmpty() {
	return messages.empty();
}

void WidgetLog::resize(int w, int h) {
	bool do_refresh = false;

	if (h > scroll_box->contents->getGraphicsHeight())
		do_refresh = true;
	if (w != scroll_box->pos.w)
		do_refresh = true;

	scroll_box->pos.w = w;
	scroll_box->pos.h = h;

	if (do_refresh)
		refresh();

	scroll_box->update = false;
	scroll_box->scrollToTop();
}

void WidgetLog::setFontNames(const std::string& _font_name, const std::string& _font_bold_name) {
	font_name = _font_name;
	font_bold_name = _font_bold_name;
}

Image* WidgetLog::setupDrawBuffer(int buf_h) {
	clear();
	resize(scroll_box->pos.w, std::max(scroll_box->pos.h, buf_h));
	refresh();
	updated = false;

	if (scroll_box->contents)
		return scroll_box->contents->getGraphics();
	else
		return NULL;
}
