/*
Copyright © 2012 Stefan Beller
Copyright © 2013 Joseph Bleau
Copyright © 2013-2016 Justin Jacobs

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

#include "InputState.h"
#include "MessageEngine.h"
#include "SharedResources.h"
#include "Settings.h"
#include "TooltipManager.h"
#include "Utils.h"
#include "Widget.h"

Widget::Widget()
	: in_focus(false)
	, enable_tablist_nav(true)
	, tablist_nav_align(TabList::NAV_ALIGN_CENTER)
	, scroll_type(SCROLL_TWO_DIRECTIONS)
	, alignment(Utils::ALIGN_TOPLEFT) {
}

Widget::~Widget() {
}

void Widget::activate() {
}

void Widget::deactivate() {
}

void Widget::defocus() {
	in_focus = false;
}

bool Widget::getNext() {
	return false;
}

bool Widget::getPrev() {
	return false;
}

void Widget::setBasePos(int x, int y, int a) {
	pos_base.x = x;
	pos_base.y = y;
	alignment = a;
}

void Widget::setPos(int offset_x, int offset_y) {
	pos.x = pos_base.x + offset_x;
	pos.y = pos_base.y + offset_y;
	Utils::alignToScreenEdge(alignment, &pos);
}

TabList::TabList()
	: widgets()
	, current(-1)
	, previous(-1)
	, locked(false)
	, scrolltype(Widget::SCROLL_TWO_DIRECTIONS)
	, MV_LEFT(Input::LEFT)
	, MV_RIGHT(Input::RIGHT)
	, ACTIVATE(Input::ACCEPT)
	, prev_tablist(NULL)
	, next_tablist(NULL)
	, parent_tablist(NULL)
	, cancel_prompt_text(msg->get("Back"))
	, enable_activate(true)
	, is_inner_tablist(false)
	, show_prompts(true)
{
	scroll_timer.setDuration(settings->max_frames_per_sec / 4);
}

TabList* TabList::active_tablist = NULL;

TabList::~TabList() {
	if (active_tablist == this)
		active_tablist = NULL;
}


void TabList::lock() {
	locked = true;
	if (active_tablist == this)
		active_tablist = NULL;
	if (current_is_valid())
		widgets.at(current)->defocus();
}

TabList* TabList::getOwner() {
	if (is_inner_tablist && parent_tablist)
		return parent_tablist;
	return this;
}

void TabList::unlock() {
	locked = false;
	if (current_is_valid())
		widgets.at(current)->in_focus = true;
}

void TabList::add(Widget* widget) {
	if (widget == NULL)
		return;

	std::vector<Widget*>::iterator find = std::find(
			widgets.begin(),
			widgets.end(),
			widget
										  );
	if (find == widgets.end()) {
		TabList* inner = widget->getTabList();
		if (inner && inner->getParentTabList() == NULL)
			inner->parent_tablist = this;

		widgets.push_back(widget);
	}
}

void TabList::remove(Widget* widget) {
	std::vector<Widget*>::iterator find = std::find(
			widgets.begin(),
			widgets.end(),
			widget
										  );

	if (find != widgets.end()) {
		TabList* inner = (*find)->getTabList();
		if (inner && inner->parent_tablist == this)
			inner->parent_tablist = NULL;

		widgets.erase(find);
	}
}

void TabList::clear() {
	widgets.clear();
	current = -1;
}

void TabList::setCurrent(Widget* widget) {
	active_tablist = getOwner();

	if (!widget) {
		current = -1;
		return;
	}

	for (unsigned i=0; i<widgets.size(); ++i) {
		if (widgets[i] == widget) {
			current = i;
			widgets[i]->in_focus = true;
		}
		else {
			widgets[i]->defocus();
		}
	}
}

int TabList::getCurrent() {
	return current;
}

Widget* TabList::getWidgetByIndex(int index) {
	if (static_cast<size_t>(index) < widgets.size()) {
		return widgets[index];
	}
	else {
		return NULL;
	}
}

unsigned TabList::size() {
	return static_cast<unsigned>(widgets.size());
}

bool TabList::current_is_valid() {
	return current >= 0 && current < static_cast<int>(widgets.size());
}

bool TabList::previous_is_valid() {
	return previous >= 0 && previous < static_cast<int>(widgets.size());
}

Widget* TabList::getNext(bool inner, uint8_t dir) {
	active_tablist = getOwner();

	if (widgets.empty()) {
		if (next_tablist && next_tablist->size() > 0) {
			defocus();
			locked = true;
			next_tablist->unlock();
			return next_tablist->getNext(!GET_INNER, WIDGET_SELECT_AUTO);
		}
		else if (prev_tablist && prev_tablist->size() > 0) {
			defocus();
			locked = true;
			prev_tablist->unlock();
			return prev_tablist->getPrev(!GET_INNER, WIDGET_SELECT_AUTO);
		}
		return NULL;
	}

	if (current_is_valid()) {
		if (inner && widgets.at(current)->getNext())
			return NULL;

		widgets.at(current)->defocus();
	}

	int next = -1;
	if (dir == WIDGET_SELECT_AUTO) {
		next = getNextIndex();
		if (next != -1)
			current = next;
	}
	else {
		next = getNextRelativeIndex(dir);
		if (next != -1)
			current = next;
		else {
			if (!next_tablist) {
				next = getNextIndex();
				if (next != -1)
					current = next;
			}
			else {
				defocus();
				locked = true;
				next_tablist->unlock();
				return next_tablist->getNext(!GET_INNER, WIDGET_SELECT_AUTO);
			}
		}
	}

	if (current == -1)
		return NULL;

	widgets.at(current)->in_focus = true;
	return widgets.at(current);
}

Widget* TabList::getPrev(bool inner, uint8_t dir) {
	active_tablist = getOwner();

	if (widgets.empty()) {
		if (prev_tablist && prev_tablist->size() > 0) {
			defocus();
			locked = true;
			prev_tablist->unlock();
			return prev_tablist->getPrev(!GET_INNER, WIDGET_SELECT_AUTO);
		}
		else if (next_tablist && next_tablist->size() > 0) {
			defocus();
			locked = true;
			next_tablist->unlock();
			return next_tablist->getNext(!GET_INNER, WIDGET_SELECT_AUTO);
		}
		return NULL;
	}

	if (current_is_valid()) {
		if (inner && widgets.at(current)->getPrev())
			return NULL;

		widgets.at(current)->defocus();
	}

	int next = -1;
	if (current == -1) {
		next = getNextIndex();
		if (next != -1)
			current = next;
	}
	else if (dir == WIDGET_SELECT_AUTO) {
		next = getPrevIndex();
		if (next != -1)
			current = next;
	}
	else {
		next = getNextRelativeIndex(dir);
		if (next != -1)
			current = next;
		else {
			if (!prev_tablist) {
				next = getPrevIndex();
				if (next != -1)
					current = next;
			}
			else {
				defocus();
				locked = true;
				prev_tablist->unlock();
				return prev_tablist->getPrev(!GET_INNER, WIDGET_SELECT_AUTO);
			}
		}
	}

	if (current == -1)
		return NULL;

	widgets.at(current)->in_focus = true;
	return widgets.at(current);
}

int TabList::getNextIndex() {
	int next_widget = -1;

	for (size_t i = current + 1; i < widgets.size(); ++i) {
		if (widgets.at(i)->enable_tablist_nav) {
			next_widget = static_cast<int>(i);
			break;
		}
	}

	if (next_widget == -1 && current >= 0) {
		for (size_t i = 0; i < static_cast<size_t>(current); ++i) {
			if (widgets.at(i)->enable_tablist_nav) {
				next_widget = static_cast<int>(i);
				break;
			}
		}
	}

	return next_widget;
}

int TabList::getPrevIndex() {
	if (current == -1)
		return getNextIndex();

	int prev_widget = -1;

	for (size_t i = current; i > 0 ; --i) {
		if (widgets.at(i-1)->enable_tablist_nav) {
			prev_widget = static_cast<int>(i-1);
			break;
		}
	}

	if (prev_widget == -1) {
		for (size_t i = widgets.size() - 1; i > static_cast<size_t>(current); --i) {
			if (widgets.at(i)->enable_tablist_nav) {
				prev_widget = static_cast<int>(i);
				break;
			}
		}
	}

	return prev_widget;
}

int TabList::getNextRelativeIndex(uint8_t dir) {
	if (current == -1 || static_cast<size_t>(current) >= widgets.size())
		return -1;

	int next = current;
	float min_distance = -1;

	for (size_t i=0; i<widgets.size(); ++i) {
		if (current == static_cast<int>(i))
			continue;

		if (!widgets.at(i)->enable_tablist_nav)
			continue;

		Rect& c_pos = widgets.at(current)->pos;
		Rect& i_pos = widgets.at(i)->pos;

		FPoint p1(static_cast<float>(c_pos.x), static_cast<float>(c_pos.y + c_pos.h / 2));
		FPoint p2(static_cast<float>(i_pos.x), static_cast<float>(i_pos.y + i_pos.h / 2));
		if (widgets.at(i)->tablist_nav_align == TabList::NAV_ALIGN_CENTER) {
			p1.x += static_cast<float>(c_pos.w / 2);
			p2.x += static_cast<float>(i_pos.w / 2);
		}
		else if (widgets.at(i)->tablist_nav_align == TabList::NAV_ALIGN_RIGHT) {
			p1.x += static_cast<float>(c_pos.w);
			p2.x += static_cast<float>(i_pos.w);
		}

		if (dir == WIDGET_SELECT_LEFT && p1.x <= p2.x)
			continue;
		else if (dir == WIDGET_SELECT_RIGHT && p1.x >= p2.x)
			continue;
		else if (dir == WIDGET_SELECT_UP && p1.y <= p2.y)
			continue;
		else if (dir == WIDGET_SELECT_DOWN && p1.y >= p2.y)
			continue;

		float dist = 0;
		float base_dist = Utils::calcDist(p1, p2);
		float weight = 1.5;
		if (dir == WIDGET_SELECT_RIGHT || dir == WIDGET_SELECT_LEFT)
			dist = base_dist + (fabs(fabs(p1.y) - fabs(p2.y)) * weight);
		else if (dir == WIDGET_SELECT_UP || dir == WIDGET_SELECT_DOWN)
			dist = base_dist + (fabs(fabs(p1.x) - fabs(p2.x)) * weight);

		if (min_distance == -1 || dist < min_distance) {
			min_distance = dist;
			next = static_cast<int>(i);
		}
	}

	if (next == current) {
		// if we're not linked to any other tablists, try wrapping from the screen edges
		if (!is_inner_tablist && !next_tablist && !prev_tablist) {
			next = current;
			min_distance = -1;

			for (size_t i=0; i<widgets.size(); ++i) {
				if (current == static_cast<int>(i))
					continue;

				if (!widgets.at(i)->enable_tablist_nav)
					continue;

				Rect c_pos = widgets.at(current)->pos;
				Rect& i_pos = widgets.at(i)->pos;

				if (dir == WIDGET_SELECT_LEFT)
					c_pos.x = settings->view_w;
				else if (dir == WIDGET_SELECT_RIGHT)
					c_pos.x = 0;
				else if (dir == WIDGET_SELECT_UP)
					c_pos.y = settings->view_h;
				else if (dir == WIDGET_SELECT_DOWN)
					c_pos.y = 0;

				FPoint p1(static_cast<float>(c_pos.x), static_cast<float>(c_pos.y + c_pos.h / 2));
				FPoint p2(static_cast<float>(i_pos.x), static_cast<float>(i_pos.y + i_pos.h / 2));
				if (widgets.at(i)->tablist_nav_align == TabList::NAV_ALIGN_CENTER) {
					p1.x += static_cast<float>(c_pos.w / 2);
					p2.x += static_cast<float>(i_pos.w / 2);
				}
				else if (widgets.at(i)->tablist_nav_align == TabList::NAV_ALIGN_RIGHT) {
					p1.x += static_cast<float>(c_pos.w);
					p2.x += static_cast<float>(i_pos.w);
				}

				float dist = Utils::calcDist(p1, p2);

				if (min_distance == -1 || dist < min_distance) {
					min_distance = dist;
					next = static_cast<int>(i);
				}
			}
		}

		if (next == current)
			return -1;
	}

	return next;
}

void TabList::deactivatePrevious() {
	if (previous_is_valid() && previous != current) {
		widgets.at(previous)->deactivate();
	}
}

void TabList::activate() {
	if (current_is_valid()) {
		widgets.at(current)->activate();
		previous = current;
	}
}

void TabList::defocus() {
	for (unsigned i=0; i < widgets.size(); ++i) {
		widgets.at(i)->defocus();
	}

	current = -1;

	if (active_tablist == this)
		active_tablist = NULL;
}

bool TabList::hasFocus() {
	for (unsigned i = 0; i < widgets.size(); ++i) {
		if (widgets.at(i)->in_focus)
			return true;
	}
	return false;
}

void TabList::setPrevTabList(TabList *tl) {
	prev_tablist = tl;
}

void TabList::setNextTabList(TabList *tl) {
	next_tablist = tl;
}

void TabList::setScrollType(uint8_t _scrolltype) {
	scrolltype = _scrolltype;
}

bool TabList::isLocked() {
	return locked;
}

void TabList::logic() {
	if (locked) return;
	if (!inpt->usingMouse()) {
		uint8_t inner_scrolltype = Widget::SCROLL_VERTICAL;

		if (current_is_valid() && widgets.at(current)->scroll_type != Widget::SCROLL_TWO_DIRECTIONS) {
			inner_scrolltype = widgets.at(current)->scroll_type;
		}

		if (scrolltype == Widget::SCROLL_VERTICAL || scrolltype == Widget::SCROLL_TWO_DIRECTIONS) {
			if (inpt->pressing[Input::DOWN] && (!inpt->lock[Input::DOWN] || scroll_timer.isEnd())) {
				inpt->lock[Input::DOWN] = true;
				scroll_timer.reset(Timer::BEGIN);

				if (inner_scrolltype == Widget::SCROLL_VERTICAL)
					getNext(GET_INNER, WIDGET_SELECT_DOWN);
				else if (inner_scrolltype == Widget::SCROLL_HORIZONTAL)
					getNext(!GET_INNER, WIDGET_SELECT_DOWN);
			}
			else if (inpt->pressing[Input::UP] && (!inpt->lock[Input::UP] || scroll_timer.isEnd())) {
				inpt->lock[Input::UP] = true;
				scroll_timer.reset(Timer::BEGIN);

				if (inner_scrolltype == Widget::SCROLL_VERTICAL)
					getPrev(GET_INNER, WIDGET_SELECT_UP);
				else if (inner_scrolltype == Widget::SCROLL_HORIZONTAL)
					getPrev(!GET_INNER, WIDGET_SELECT_UP);
			}
		}

		if (scrolltype == Widget::SCROLL_HORIZONTAL || scrolltype == Widget::SCROLL_TWO_DIRECTIONS) {
			if (inpt->pressing[MV_LEFT] && (!inpt->lock[MV_LEFT] || scroll_timer.isEnd())) {
				inpt->lock[MV_LEFT] = true;
				scroll_timer.reset(Timer::BEGIN);

				if (inner_scrolltype == Widget::SCROLL_VERTICAL)
					getPrev(!GET_INNER, WIDGET_SELECT_LEFT);
				else if (inner_scrolltype == Widget::SCROLL_HORIZONTAL)
					getPrev(GET_INNER, WIDGET_SELECT_LEFT);
			}
			else if (inpt->pressing[MV_RIGHT] && (!inpt->lock[MV_RIGHT] || scroll_timer.isEnd())) {
				inpt->lock[MV_RIGHT] = true;
				scroll_timer.reset(Timer::BEGIN);

				if (inner_scrolltype == Widget::SCROLL_VERTICAL)
					getNext(!GET_INNER, WIDGET_SELECT_RIGHT);
				else if (inner_scrolltype == Widget::SCROLL_HORIZONTAL)
					getNext(GET_INNER, WIDGET_SELECT_RIGHT);
			}
		}

		if (inpt->pressing[ACTIVATE] && !inpt->lock[ACTIVATE] && enable_activate) {
			inpt->lock[ACTIVATE] = true;
			deactivatePrevious(); //Deactivate previously activated item
			activate();	// Activate the currently infocus item
		}
	}

	// Show a button prompt for the focused widget when not using a mouse.
	// Only the active (focused) tablist shows the prompt; inner tablists
	// delegate ownership to their parent list, so only one list prompts.
	// If no list owns the prompt slot (active_tablist == NULL), the first
	// focused list claims it so that others (e.g. an inner scrollbox list)
	// can't also push prompts in the same frame.
	if (show_prompts && !inpt->usingMouse() && !inpt->usingTouchscreen() && current_is_valid()) {
		if (active_tablist == NULL && hasFocus()) {
			active_tablist = getOwner();
		}
		if (active_tablist == this || active_tablist->hasFocus() == false) {
			Widget* w = widgets[getCurrent()];
			if (w->hasPrompt()) {
				tooltipm->promptPush(Input::ACCEPT, w->getPromptText());
				if (w->getExtraPromptInputKey() != -1) {
					tooltipm->promptPush(w->getExtraPromptInputKey(), w->getExtraPromptText());
				}
			}
			tooltipm->promptPush(Input::CANCEL, cancel_prompt_text);
		}
	}

	// If mouse is clicked, defocus current tabindex item
	if (inpt->usingMouse() && inpt->pressing[Input::MAIN1] && !inpt->lock[Input::MAIN1] && current_is_valid() && !Utils::isWithinRect(widgets[getCurrent()]->pos, inpt->mouse)) {
		defocus();
	}

	// Also defocus if we start using the mouse
	// we need to disable this for touchscreen devices so that item tooltips will work
	if (!inpt->usingTouchscreen() && current != -1 && inpt->usingMouse()) {
		defocus();
	}

	if (is_inner_tablist)
		scroll_timer.reset(Timer::BEGIN);
	else
		scroll_timer.tick();

	if (!inpt->pressing[MV_LEFT] && !inpt->pressing[MV_RIGHT] && !inpt->pressing[Input::UP] && !inpt->pressing[Input::DOWN])
		scroll_timer.reset(Timer::BEGIN);
}

void TabList::setHorizontalKeys(int left_key, int right_key) {
	MV_LEFT = left_key;
	MV_RIGHT = right_key;
}

void TabList::setActivateKey(int activate_key) {
	ACTIVATE = activate_key;
}

void TabList::setCancelPromptText(const std::string& text) {
	cancel_prompt_text = text;
}

