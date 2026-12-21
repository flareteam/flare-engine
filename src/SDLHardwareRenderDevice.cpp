/*
Copyright © 2013 Igor Paliychuk
Copyright © 2013-2014 Justin Jacobs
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

#include <SDL_image.h>

#include <iostream>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CursorManager.h"
#include "EngineSettings.h"
#include "IconManager.h"
#include "InputState.h"
#include "MessageEngine.h"
#include "ModManager.h"
#include "Platform.h"
#include "SharedResources.h"
#include "Settings.h"

#include "SDLHardwareRenderDevice.h"
#include "SDLFontEngine.h"

SDLHardwareImage::SDLHardwareImage(RenderDevice *_device, SDL_Renderer *_renderer, int width, int height)
	: Image(_device)
	, renderer(_renderer)
	, tile_cols(0)
	, tile_rows(0)
	, tile_w(0)
	, tile_h(0)
	, logical_width(width)
	, logical_height(height)
	, pixel_batch_surface(NULL)
	, pixel_batch_type(PIXEL_BATCH_NONE)
{
}

SDLHardwareImage::~SDLHardwareImage() {
	for (size_t i = 0; i < tiles.size(); i++) {
		if (tiles[i])
			SDL_DestroyTexture(tiles[i]);
	}
	if (pixel_batch_surface)
		SDL_FreeSurface(pixel_batch_surface);
}

int SDLHardwareImage::getWidth() const {
	return logical_width;
}

int SDLHardwareImage::getHeight() const {
	return logical_height;
}

int SDLHardwareImage::getTileIndex(int tile_col, int tile_row) const {
	return tile_row * tile_cols + tile_col;
}

void SDLHardwareImage::fillWithColor(const Color& color) {
	SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

	if (tiles.size() == 1) {
		SDL_SetRenderTarget(renderer, tiles[0]);
		SDL_RenderClear(renderer);
		SDL_SetRenderTarget(renderer, NULL);
		return;
	}

	for (size_t i = 0; i < tiles.size(); i++) {
		if (tiles[i]) {
			SDL_SetRenderTarget(renderer, tiles[i]);
			SDL_RenderClear(renderer);
		}
	}

	SDL_SetRenderTarget(renderer, NULL);
}

/*
 * Set the pixel at (x, y) to the given value
 */
void SDLHardwareImage::drawPixel(int x, int y, const Color& color) {
	if (x < 0 || y < 0 || x >= logical_width || y >= logical_height)
		return;

	switch (pixel_batch_type) {
		case PIXEL_BATCH_NONE:
			drawPixelSingle(x, y, color);
			break;
		case PIXEL_BATCH_AREA:
			if (x < pixel_batch_area.x) return;
			if (y < pixel_batch_area.y) return;
			if (x > pixel_batch_area.x + pixel_batch_area.w - 1) return;
			if (y > pixel_batch_area.y + pixel_batch_area.h - 1) return;
			drawPixelBatch(x - pixel_batch_area.x, y - pixel_batch_area.y, color);
			break;
		case PIXEL_BATCH_ALL:
			drawPixelBatch(x, y, color);
			break;
	}
}

void SDLHardwareImage::drawPixelSingle(int x, int y, const Color& color) {
	if (tiles.size() == 1) {
		SDL_SetRenderTarget(renderer, tiles[0]);
		SDL_SetTextureBlendMode(tiles[0], SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
		SDL_RenderDrawPoint(renderer, x, y);
		SDL_SetRenderTarget(renderer, NULL);
		return;
	}

	int tile_col = x / tile_w;
	int tile_row = y / tile_h;
	int idx = getTileIndex(tile_col, tile_row);

	if (idx < 0 || idx >= static_cast<int>(tiles.size()) || !tiles[idx])
		return;

	int local_x = x - tile_col * tile_w;
	int local_y = y - tile_row * tile_h;

	SDL_SetRenderTarget(renderer, tiles[idx]);
	SDL_SetTextureBlendMode(tiles[idx], SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
	SDL_RenderDrawPoint(renderer, local_x, local_y);
	SDL_SetRenderTarget(renderer, NULL);
}

void SDLHardwareImage::drawPixelBatch(int x, int y, const Color& color) {
	// Taken from SDLSoftwareImage::drawPixel()

	if (!pixel_batch_surface) return;

	Uint32 pixel = SDL_MapRGBA(pixel_batch_surface->format, color.r, color.g, color.b, color.a);

	int bpp = pixel_batch_surface->format->BytesPerPixel;
	/* Here p is the address to the pixel we want to set */
	Uint8 *p = static_cast<Uint8*>(pixel_batch_surface->pixels) + y * pixel_batch_surface->pitch + x * bpp;

	if (SDL_MUSTLOCK(pixel_batch_surface)) {
		SDL_LockSurface(pixel_batch_surface);
	}
	switch(bpp) {
		case 1:
			*p = static_cast<Uint8>(pixel);
			break;

		case 2:
			*(reinterpret_cast<Uint16*>(p)) = static_cast<Uint16>(pixel);
			break;

		case 3:
#if (SDL_BYTEORDER == SDL_BIG_ENDIAN)
			p[0] = (pixel >> 16) & 0xff;
			p[1] = (pixel >> 8) & 0xff;
			p[2] = pixel & 0xff;
#else
			p[0] = pixel & 0xff;
			p[1] = (pixel >> 8) & 0xff;
			p[2] = (pixel >> 16) & 0xff;
#endif
			break;

		case 4:
			*(reinterpret_cast<Uint32*>(p)) = pixel;
			break;
	}
	if (SDL_MUSTLOCK(pixel_batch_surface)) {
		SDL_UnlockSurface(pixel_batch_surface);
	}
}

void SDLHardwareImage::drawLine(int x0, int y0, int x1, int y1, const Color& color) {
	if (tiles.size() == 1) {
		SDL_SetRenderTarget(renderer, tiles[0]);
		SDL_SetTextureBlendMode(tiles[0], SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
		SDL_RenderDrawLine(renderer, x0, y0, x1, y1);
		SDL_SetRenderTarget(renderer, NULL);
		return;
	}

	int dx = abs(x1 - x0);
	int dy = abs(y1 - y0);
	int sx = (x0 < x1) ? 1 : -1;
	int sy = (y0 < y1) ? 1 : -1;
	int err = dx - dy;

	int x = x0;
	int y = y0;

	while (true) {
		drawPixelSingle(x, y, color);
		if (x == x1 && y == y1) break;
		int e2 = 2 * err;
		if (e2 > -dy) { err -= dy; x += sx; }
		if (e2 <  dx) { err += dx; y += sy; }
	}
}

void SDLHardwareImage::drawFilledRect(int x, int y, int w, int h, const Color& color) {
	if (w <= 0 || h <= 0)
		return;

	if (tiles.size() == 1) {
		SDL_Rect rect = {x, y, w, h};
		SDL_SetRenderTarget(renderer, tiles[0]);
		SDL_SetTextureBlendMode(tiles[0], SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
		SDL_RenderFillRect(renderer, &rect);
		SDL_SetRenderTarget(renderer, NULL);
		return;
	}

	int x_end = x + w;
	int y_end = y + h;

	int tile_col_start = x / tile_w;
	int tile_row_start = y / tile_h;
	int tile_col_end = (x_end - 1) / tile_w;
	int tile_row_end = (y_end - 1) / tile_h;

	for (int row = tile_row_start; row <= tile_row_end; row++) {
		for (int col = tile_col_start; col <= tile_col_end; col++) {
			int idx = getTileIndex(col, row);
			if (idx < 0 || idx >= static_cast<int>(tiles.size()) || !tiles[idx])
				continue;

			int tile_x_start = col * tile_w;
			int tile_y_start = row * tile_h;
			int tile_x_end = tile_x_start + tile_w;
			int tile_y_end = tile_y_start + tile_h;

			int clip_x0 = (x > tile_x_start) ? x : tile_x_start;
			int clip_y0 = (y > tile_y_start) ? y : tile_y_start;
			int clip_x1 = (x_end < tile_x_end) ? x_end : tile_x_end;
			int clip_y1 = (y_end < tile_y_end) ? y_end : tile_y_end;

			if (clip_x0 >= clip_x1 || clip_y0 >= clip_y1)
				continue;

			int local_x = clip_x0 - tile_x_start;
			int local_y = clip_y0 - tile_y_start;
			int local_w = clip_x1 - clip_x0;
			int local_h = clip_y1 - clip_y0;

			SDL_Rect rect = {local_x, local_y, local_w, local_h};

			SDL_SetRenderTarget(renderer, tiles[idx]);
			SDL_SetTextureBlendMode(tiles[idx], SDL_BLENDMODE_BLEND);
			SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
			SDL_RenderFillRect(renderer, &rect);
		}
	}

	SDL_SetRenderTarget(renderer, NULL);
}


/**
 * Creates a non-accelerated SDL_Surface as a pixel buffer
 * The buffer is drawn when SDLHardwareImag::endPixelBatch() is called
 * This way, the number of video card draw calls is vastly reduced, especially when we're drawing lots of pixels (aka the minimap)
 *
 * SDL_RenderDrawPoints() is supposed to be the "right" way to do this, but SDL_Surface provides a nice structure so we don't have to create the points array ourselves
 * Performance-wise, it's probably the same, since it's a bunch of system-memory ops followed by one draw call
 */
void SDLHardwareImage::beginPixelBatch() {
	if (tiles.empty())
		return;

	pixel_batch_type = PIXEL_BATCH_ALL;

	Uint32 rmask, gmask, bmask, amask;
	Utils::setSDL_RGBA(&rmask, &gmask, &bmask, &amask);

	if (pixel_batch_surface)
		SDL_FreeSurface(pixel_batch_surface);

	pixel_batch_surface = SDL_CreateRGBSurface(0, logical_width, logical_height, device->BITS_PER_PIXEL, rmask, gmask, bmask, amask);
}

void SDLHardwareImage::beginPixelBatch(Rect& bounds) {
	if (tiles.empty())
		return;
	if (bounds.w <= 0 || bounds.h <= 0)
		return;

	pixel_batch_type = PIXEL_BATCH_AREA;
	pixel_batch_area = bounds;

	Uint32 rmask, gmask, bmask, amask;
	Utils::setSDL_RGBA(&rmask, &gmask, &bmask, &amask);

	if (pixel_batch_surface)
		SDL_FreeSurface(pixel_batch_surface);

	pixel_batch_surface = SDL_CreateRGBSurface(0, bounds.w, bounds.h, device->BITS_PER_PIXEL, rmask, gmask, bmask, amask);
}

void SDLHardwareImage::endPixelBatch() {
	if (tiles.empty() || !pixel_batch_surface)
		return;

	SDL_Texture *batch_tex = SDL_CreateTextureFromSurface(renderer, pixel_batch_surface);
	if (!batch_tex) {
		Utils::logError("SDLHardwareImage: SDL_CreateTextureFromSurface failed: %s", SDL_GetError());
		SDL_FreeSurface(pixel_batch_surface);
		pixel_batch_surface = NULL;
		pixel_batch_type = PIXEL_BATCH_NONE;
		return;
	}

	if (pixel_batch_type == PIXEL_BATCH_ALL) {
		if (tiles.size() == 1) {
			SDL_SetRenderTarget(renderer, tiles[0]);
			SDL_SetTextureBlendMode(tiles[0], SDL_BLENDMODE_BLEND);
			SDL_RenderCopy(renderer, batch_tex, NULL, NULL);
			SDL_SetRenderTarget(renderer, NULL);
		}
		else {
			for (int row = 0; row < tile_rows; row++) {
				for (int col = 0; col < tile_cols; col++) {
					int idx = getTileIndex(col, row);
					if (idx < 0 || idx >= static_cast<int>(tiles.size()) || !tiles[idx])
						continue;

					int tile_x = col * tile_w;
					int tile_y = row * tile_h;
					int actual_w = (tile_x + tile_w > logical_width) ? (logical_width - tile_x) : tile_w;
					int actual_h = (tile_y + tile_h > logical_height) ? (logical_height - tile_y) : tile_h;

					if (actual_w <= 0 || actual_h <= 0)
						continue;

					SDL_Rect src = {tile_x, tile_y, actual_w, actual_h};
					SDL_Rect dst = {0, 0, actual_w, actual_h};

					SDL_SetRenderTarget(renderer, tiles[idx]);
					SDL_SetTextureBlendMode(tiles[idx], SDL_BLENDMODE_BLEND);
					SDL_RenderCopy(renderer, batch_tex, &src, &dst);
					SDL_SetRenderTarget(renderer, NULL);
				}
			}
		}
	}
	else if (pixel_batch_type == PIXEL_BATCH_AREA) {
		int area_x = pixel_batch_area.x;
		int area_y = pixel_batch_area.y;
		int area_w = pixel_batch_area.w;
		int area_h = pixel_batch_area.h;

		if (tiles.size() == 1) {
			SDL_Rect dst = {area_x, area_y, area_w, area_h};
			SDL_SetRenderTarget(renderer, tiles[0]);
			SDL_SetTextureBlendMode(tiles[0], SDL_BLENDMODE_BLEND);
			SDL_RenderCopy(renderer, batch_tex, NULL, &dst);
			SDL_SetRenderTarget(renderer, NULL);
		}
		else {
			int tile_col_start = area_x / tile_w;
			int tile_row_start = area_y / tile_h;
			int tile_col_end = (area_x + area_w - 1) / tile_w;
			int tile_row_end = (area_y + area_h - 1) / tile_h;

			for (int row = tile_row_start; row <= tile_row_end; row++) {
				for (int col = tile_col_start; col <= tile_col_end; col++) {
					int idx = getTileIndex(col, row);
					if (idx < 0 || idx >= static_cast<int>(tiles.size()) || !tiles[idx])
						continue;

					int tile_x_start = col * tile_w;
					int tile_y_start = row * tile_h;
					int tile_x_end = tile_x_start + tile_w;
					int tile_y_end = tile_y_start + tile_h;

					int clip_x0 = (area_x > tile_x_start) ? area_x : tile_x_start;
					int clip_y0 = (area_y > tile_y_start) ? area_y : tile_y_start;
					int clip_x1 = (area_x + area_w < tile_x_end) ? (area_x + area_w) : tile_x_end;
					int clip_y1 = (area_y + area_h < tile_y_end) ? (area_y + area_h) : tile_y_end;

					if (clip_x0 >= clip_x1 || clip_y0 >= clip_y1)
						continue;

					SDL_Rect src = {clip_x0 - area_x, clip_y0 - area_y, clip_x1 - clip_x0, clip_y1 - clip_y0};
					SDL_Rect dst = {clip_x0 - tile_x_start, clip_y0 - tile_y_start, clip_x1 - clip_x0, clip_y1 - clip_y0};

					SDL_SetRenderTarget(renderer, tiles[idx]);
					SDL_SetTextureBlendMode(tiles[idx], SDL_BLENDMODE_BLEND);
					SDL_RenderCopy(renderer, batch_tex, &src, &dst);
					SDL_SetRenderTarget(renderer, NULL);
				}
			}
		}
	}

	SDL_DestroyTexture(batch_tex);
	SDL_FreeSurface(pixel_batch_surface);
	pixel_batch_surface = NULL;
	pixel_batch_type = PIXEL_BATCH_NONE;
}

Image* SDLHardwareImage::resize(int width, int height) {
	if (width <= 0 || height <= 0)
		return NULL;

	SDLHardwareImage *scaled = new SDLHardwareImage(device, renderer, width, height);
	if (!scaled)
		return NULL;

	scaled->tile_w = width;
	scaled->tile_h = height;
	scaled->tile_cols = 1;
	scaled->tile_rows = 1;
	scaled->tiles.resize(1, NULL);
	scaled->tiles[0] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
	                                       SDL_TEXTUREACCESS_TARGET, width, height);

	if (tiles.size() == 1 && scaled->tiles.size() == 1) {
		SDL_SetRenderTarget(renderer, scaled->tiles[0]);
		SDL_RenderCopyEx(renderer, tiles[0], NULL, NULL, 0, NULL, SDL_FLIP_NONE);
		SDL_SetRenderTarget(renderer, NULL);
	}
	else {
		for (int row = 0; row < scaled->tile_rows; row++) {
			for (int col = 0; col < scaled->tile_cols; col++) {
				int dst_idx = scaled->getTileIndex(col, row);
				if (dst_idx < 0 || dst_idx >= static_cast<int>(scaled->tiles.size()) || !scaled->tiles[dst_idx])
					continue;

				int dst_x = col * scaled->tile_w;
				int dst_y = row * scaled->tile_h;
				int dst_w = (dst_x + scaled->tile_w > width) ? (width - dst_x) : scaled->tile_w;
				int dst_h = (dst_y + scaled->tile_h > height) ? (height - dst_y) : scaled->tile_h;

				if (dst_w <= 0 || dst_h <= 0)
					continue;

				int src_x = (dst_x * logical_width) / width;
				int src_y = (dst_y * logical_height) / height;
				int src_w = (dst_w * logical_width) / width;
				int src_h = (dst_h * logical_height) / height;

				if (src_w <= 0 || src_h <= 0)
					continue;

				SDL_SetRenderTarget(renderer, scaled->tiles[dst_idx]);

				int src_tile_col_start = src_x / tile_w;
				int src_tile_row_start = src_y / tile_h;
				int src_tile_col_end = (src_x + src_w - 1) / tile_w;
				int src_tile_row_end = (src_y + src_h - 1) / tile_h;

				for (int srow = src_tile_row_start; srow <= src_tile_row_end; srow++) {
					for (int scol = src_tile_col_start; scol <= src_tile_col_end; scol++) {
						int src_idx = getTileIndex(scol, srow);
						if (src_idx < 0 || src_idx >= static_cast<int>(tiles.size()) || !tiles[src_idx])
							continue;

						int stx = scol * tile_w;
						int sty = srow * tile_h;
						int stx_end = stx + tile_w;
						int sty_end = sty + tile_h;

						int cx0 = (src_x > stx) ? src_x : stx;
						int cy0 = (src_y > sty) ? src_y : sty;
						int cx1 = (src_x + src_w < stx_end) ? (src_x + src_w) : stx_end;
						int cy1 = (src_y + src_h < sty_end) ? (src_y + src_h) : sty_end;

						if (cx0 >= cx1 || cy0 >= cy1)
							continue;

						SDL_Rect src_rect = {cx0 - stx, cy0 - sty, cx1 - cx0, cy1 - cy0};

						int dx0 = static_cast<int>(static_cast<double>(cx0 - src_x) * dst_w / src_w);
						int dy0 = static_cast<int>(static_cast<double>(cy0 - src_y) * dst_h / src_h);
						int dx1 = static_cast<int>(static_cast<double>(cx1 - src_x) * dst_w / src_w);
						int dy1 = static_cast<int>(static_cast<double>(cy1 - src_y) * dst_h / src_h);

						SDL_Rect dst_rect = {dx0, dy0, dx1 - dx0, dy1 - dy0};

						SDL_RenderCopy(renderer, tiles[src_idx], &src_rect, &dst_rect);
					}
				}

				SDL_SetRenderTarget(renderer, NULL);
			}
		}
	}

	this->unref();
	return scaled;
}

void SDLHardwareImage::renderSelf(SDL_Renderer *rend, SDL_Rect *src, SDL_Rect *dest) {
	if (tiles.size() == 1) {
		SDL_RenderCopy(rend, tiles[0], src, dest);
		return;
	}

	int src_x = src ? src->x : 0;
	int src_y = src ? src->y : 0;
	int src_w = src ? src->w : logical_width;
	int src_h = src ? src->h : logical_height;

	double scale_x = 1.0;
	double scale_y = 1.0;
	if (dest && src_w > 0 && src_h > 0) {
		scale_x = static_cast<double>(dest->w) / src_w;
		scale_y = static_cast<double>(dest->h) / src_h;
	}

	int dest_base_x = dest ? dest->x : 0;
	int dest_base_y = dest ? dest->y : 0;

	int tile_col_start = src_x / tile_w;
	int tile_row_start = src_y / tile_h;
	int tile_col_end = (src_x + src_w - 1) / tile_w;
	int tile_row_end = (src_y + src_h - 1) / tile_h;

	for (int row = tile_row_start; row <= tile_row_end; row++) {
		for (int col = tile_col_start; col <= tile_col_end; col++) {
			int idx = getTileIndex(col, row);
			if (idx < 0 || idx >= static_cast<int>(tiles.size()) || !tiles[idx])
				continue;

			int tile_x_start = col * tile_w;
			int tile_y_start = row * tile_h;
			int tile_x_end = tile_x_start + tile_w;
			int tile_y_end = tile_y_start + tile_h;

			int cx0 = (src_x > tile_x_start) ? src_x : tile_x_start;
			int cy0 = (src_y > tile_y_start) ? src_y : tile_y_start;
			int cx1 = (src_x + src_w < tile_x_end) ? (src_x + src_w) : tile_x_end;
			int cy1 = (src_y + src_h < tile_y_end) ? (src_y + src_h) : tile_y_end;

			if (cx0 >= cx1 || cy0 >= cy1)
				continue;

			SDL_Rect src_rect = {cx0 - tile_x_start, cy0 - tile_y_start, cx1 - cx0, cy1 - cy0};

			SDL_Rect dst_rect;
			if (dest) {
				int dx0 = static_cast<int>((cx0 - src_x) * scale_x) + dest_base_x;
				int dy0 = static_cast<int>((cy0 - src_y) * scale_y) + dest_base_y;
				int dx1 = static_cast<int>((cx1 - src_x) * scale_x) + dest_base_x;
				int dy1 = static_cast<int>((cy1 - src_y) * scale_y) + dest_base_y;

				dst_rect.x = dx0;
				dst_rect.y = dy0;
				dst_rect.w = dx1 - dx0;
				dst_rect.h = dy1 - dy0;
			}
			else {
				dst_rect.x = 0;
				dst_rect.y = 0;
				dst_rect.w = src_rect.w;
				dst_rect.h = src_rect.h;
			}

			SDL_RenderCopy(rend, tiles[idx], &src_rect, &dst_rect);
		}
	}
}

void SDLHardwareImage::renderInto(SDL_Renderer *rend, Image *src_image,
                                   SDL_Rect *src, SDL_Rect *dest) {
	if (!src_image)
		return;

	int dest_x = dest ? dest->x : 0;
	int dest_y = dest ? dest->y : 0;
	int dest_w = dest ? dest->w : logical_width;
	int dest_h = dest ? dest->h : logical_height;

	if (tiles.size() == 1) {
		SDL_SetRenderTarget(rend, tiles[0]);
		static_cast<SDLHardwareImage*>(src_image)->renderSelf(rend, src, dest);
		SDL_SetRenderTarget(rend, NULL);
		return;
	}

	int tile_col_start = dest_x / tile_w;
	int tile_row_start = dest_y / tile_h;
	int tile_col_end = (dest_x + dest_w - 1) / tile_w;
	int tile_row_end = (dest_y + dest_h - 1) / tile_h;

	for (int row = tile_row_start; row <= tile_row_end; row++) {
		for (int col = tile_col_start; col <= tile_col_end; col++) {
			int idx = getTileIndex(col, row);
			if (idx < 0 || idx >= static_cast<int>(tiles.size()) || !tiles[idx])
				continue;

			int tile_x_start = col * tile_w;
			int tile_y_start = row * tile_h;
			int tile_x_end = tile_x_start + tile_w;
			int tile_y_end = tile_y_start + tile_h;

			int cx0 = (dest_x > tile_x_start) ? dest_x : tile_x_start;
			int cy0 = (dest_y > tile_y_start) ? dest_y : tile_y_start;
			int cx1 = (dest_x + dest_w < tile_x_end) ? (dest_x + dest_w) : tile_x_end;
			int cy1 = (dest_y + dest_h < tile_y_end) ? (dest_y + dest_h) : tile_y_end;

			if (cx0 >= cx1 || cy0 >= cy1)
				continue;

			SDL_Rect dst_rect;
			dst_rect.x = cx0 - tile_x_start;
			dst_rect.y = cy0 - tile_y_start;
			dst_rect.w = cx1 - cx0;
			dst_rect.h = cy1 - cy0;

			SDL_Rect src_rect;
			if (src) {
				int src_x_offset = cx0 - dest_x;
				int src_y_offset = cy0 - dest_y;

				src_rect.x = src->x + src_x_offset;
				src_rect.y = src->y + src_y_offset;
				src_rect.w = cx1 - cx0;
				src_rect.h = cy1 - cy0;
			}
			else {
				src_rect.x = cx0;
				src_rect.y = cy0;
				src_rect.w = cx1 - cx0;
				src_rect.h = cy1 - cy0;
			}

			SDL_SetRenderTarget(rend, tiles[idx]);
			static_cast<SDLHardwareImage*>(src_image)->renderSelf(rend, &src_rect, &dst_rect);
			SDL_SetRenderTarget(rend, NULL);
		}
	}
}

void SDLHardwareImage::setBlendModeAndColorMod(uint8_t blend_mode, const Color& color_mod, uint8_t alpha_mod) {
	SDL_BlendMode mode = (blend_mode == Renderable::BLEND_ADD) ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND;

	if (tiles.size() == 1) {
		if (tiles[0]) {
			SDL_SetTextureBlendMode(tiles[0], mode);
			SDL_SetTextureColorMod(tiles[0], color_mod.r, color_mod.g, color_mod.b);
			SDL_SetTextureAlphaMod(tiles[0], alpha_mod);
		}
		return;
	}

	for (size_t i = 0; i < tiles.size(); i++) {
		if (tiles[i]) {
			SDL_SetTextureBlendMode(tiles[i], mode);
			SDL_SetTextureColorMod(tiles[i], color_mod.r, color_mod.g, color_mod.b);
			SDL_SetTextureAlphaMod(tiles[i], alpha_mod);
		}
	}
}
SDLHardwareRenderDevice::SDLHardwareRenderDevice()
	: window(NULL)
	, renderer(NULL)
	, texture(NULL)
	, titlebar_icon(NULL)
	, title(NULL)
	, background_color(0,0,0,255)
	, max_texture_w(0)
	, max_texture_h(0)
{
	Utils::logInfo("Using Render Device: SDLHardwareRenderDevice (hardware, SDL 2, %s)", SDL_GetCurrentVideoDriver());

	fullscreen = settings->fullscreen;
	hwsurface = settings->hwsurface;
	vsync = settings->vsync;
	texture_filter = settings->texture_filter;

	min_screen.x = eset->resolutions.min_screen_w;
	min_screen.y = eset->resolutions.min_screen_h;

	SDL_DisplayMode desktop;
	if (SDL_GetDesktopDisplayMode(0, &desktop) == 0) {
		// we only support display #0
		Utils::logInfo("RenderDevice: %d display(s), using display 0 (%dx%d @ %dhz)", SDL_GetNumVideoDisplays(), desktop.w, desktop.h, desktop.refresh_rate);
	}

	// we store the gamma when launching the game in case we need to reset it
	// these are initilized to 0 since we set them properly with SDL_GetWindowGammaRamp() later
	for (int i = 0; i < 256; ++i) {
		gamma_r[i] = 0;
		gamma_g[i] = 0;
		gamma_b[i] = 0;
	}
}

int SDLHardwareRenderDevice::createContextInternal() {
#ifdef _WIN32
	// We make heavy use of SDL_TEXTUREACCESS_TARGET for things such as text and the minimap
	// If we use the 'direct3d' backend on Windows, these textures get lost on window resizing events
	// So to bypass this, we force 'opengl' on Windows
	SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "opengl", SDL_HINT_OVERRIDE);
#endif

	bool settings_changed = ((fullscreen != settings->fullscreen && destructive_fullscreen) ||
			                 hwsurface != settings->hwsurface ||
							 vsync != settings->vsync ||
							 texture_filter != settings->texture_filter ||
							 ignore_texture_filter != eset->resolutions.ignore_texture_filter);

	Uint32 w_flags = 0;
	Uint32 r_flags = 0;
	int window_w = settings->screen_w;
	int window_h = settings->screen_h;

	if (settings->fullscreen) {
		w_flags = w_flags | SDL_WINDOW_FULLSCREEN_DESKTOP;

		// make the window the same size as the desktop resolution
		SDL_DisplayMode desktop;
		if (SDL_GetDesktopDisplayMode(0, &desktop) == 0) {
			window_w = desktop.w;
			window_h = desktop.h;
		}
	}
	else if (fullscreen && is_initialized) {
		// if the game was previously in fullscreen, resize the window when returning to windowed mode
		window_w = eset->resolutions.min_screen_w;
		window_h = eset->resolutions.min_screen_h;
		w_flags = w_flags | SDL_WINDOW_SHOWN;
	}
	else {
		w_flags = w_flags | SDL_WINDOW_SHOWN;
	}

	w_flags = w_flags | SDL_WINDOW_RESIZABLE;

	if (settings->hwsurface) {
		r_flags = SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE;
	}
	else {
		r_flags = SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE;
		settings->vsync = false; // can't have software mode & vsync at the same time
	}
	if (settings->vsync) r_flags = r_flags | SDL_RENDERER_PRESENTVSYNC;

	if (settings_changed || !is_initialized) {
		destroyContext();

		window = SDL_CreateWindow(NULL, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, window_w, window_h, w_flags);
		if (window) {
			renderer = SDL_CreateRenderer(window, -1, r_flags);
			if (renderer) {
				if (settings->texture_filter && !eset->resolutions.ignore_texture_filter)
					SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, "1", SDL_HINT_OVERRIDE);
				else
					SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, "0", SDL_HINT_OVERRIDE);
			}

			SDL_SetWindowMinimumSize(window, eset->resolutions.min_screen_w, eset->resolutions.min_screen_h);
			// setting minimum size might move the window, so set position again
			SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

			// sdl2-compat doesn't set the window size with SDL_CreateWindow(), so we set it here
			SDL_SetWindowSize(window, window_w, window_h);

		}

		if (window && renderer) {
			if (!is_initialized) {
				// save the system gamma levels if we just created the window
				SDL_GetWindowGammaRamp(window, gamma_r, gamma_g, gamma_b);
				Utils::logInfo("RenderDevice: Window size is %dx%d", settings->screen_w, settings->screen_h);
			}

			fullscreen = settings->fullscreen;
			hwsurface = settings->hwsurface;
			vsync = settings->vsync;
			texture_filter = settings->texture_filter;
			ignore_texture_filter = eset->resolutions.ignore_texture_filter;
			is_initialized = true;

			Utils::logInfo("RenderDevice: Fullscreen=%d, Hardware surfaces=%d, Vsync=%d, Texture Filter=%d", fullscreen, hwsurface, vsync, texture_filter);

			SDL_RendererInfo renderer_info;
			SDL_GetRendererInfo(renderer, &renderer_info);
			Utils::logInfo("RenderDevice: Renderer driver is '%s'.", renderer_info.name);
			Utils::logInfo("RenderDevice: Max texture size %dx%d", renderer_info.max_texture_width, renderer_info.max_texture_height);

			max_texture_w = renderer_info.max_texture_width;
			max_texture_h = renderer_info.max_texture_height;

#if SDL_VERSION_ATLEAST(2, 0, 4)
			SDL_GetDisplayDPI(0, &ddpi, 0, 0);
			Utils::logInfo("RenderDevice: Display DPI is %f", ddpi);
#else
			Utils::logError("RenderDevice: The SDL version used to compile Flare does not support SDL_GetDisplayDPI(). The virtual_dpi setting will be ignored.");
#endif
		}
	}

	if (is_initialized) {
		// update minimum window size if it has changed
		if (min_screen.x != eset->resolutions.min_screen_w || min_screen.y != eset->resolutions.min_screen_h) {
			min_screen.x = eset->resolutions.min_screen_w;
			min_screen.y = eset->resolutions.min_screen_h;
			SDL_SetWindowMinimumSize(window, eset->resolutions.min_screen_w, eset->resolutions.min_screen_h);
			SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
		}

		windowResize();
		is_initialized = (texture != NULL);
	}

	if (is_initialized) {
		// update title bar text and icon
		updateTitleBar();

		// load persistent resources
		delete icons;
		icons = new IconManager();
		delete curs;
		curs = new CursorManager();

		if (settings->change_gamma)
			setGamma(settings->gamma);
		else {
			resetGamma();
			settings->change_gamma = false;
			settings->gamma = 1.0;
		}
	}

	return (is_initialized ? 0 : -1);
}

void SDLHardwareRenderDevice::createContextError() {
	Utils::logError("SDLHardwareRenderDevice: createContext() failed: %s", SDL_GetError());
	Utils::logErrorDialog("SDLHardwareRenderDevice: createContext() failed: %s", SDL_GetError());
}

int SDLHardwareRenderDevice::render(Renderable& r, Rect& dest) {
	dest.w = r.src.w;
	dest.h = r.src.h;
    SDL_Rect src = r.src;
    SDL_Rect _dest = dest;
	SDL_SetRenderTarget(renderer, texture);

	static_cast<SDLHardwareImage*>(r.image)->setBlendModeAndColorMod(r.blend_mode, r.color_mod, r.alpha_mod);
	static_cast<SDLHardwareImage*>(r.image)->renderSelf(renderer, &src, &_dest);

	return 0;
}

int SDLHardwareRenderDevice::render(Sprite *r) {
	if (r == NULL) {
		return -1;
	}
	if ( !localToGlobal(r) ) {
		return -1;
	}

	// negative x and y clip causes weird stretching
	// adjust for that here
	if (m_clip.x < 0) {
		m_clip.w -= abs(m_clip.x);
		m_dest.x += abs(m_clip.x);
		m_clip.x = 0;
	}
	if (m_clip.y < 0) {
		m_clip.h -= abs(m_clip.y);
		m_dest.y += abs(m_clip.y);
		m_clip.y = 0;
	}

	m_dest.w = m_clip.w;
	m_dest.h = m_clip.h;

    SDL_Rect src = m_clip;
    SDL_Rect dest = m_dest;
	SDL_SetRenderTarget(renderer, texture);

	Image *img = r->getGraphics();
	static_cast<SDLHardwareImage*>(img)->setBlendModeAndColorMod(Renderable::BLEND_NORMAL, r->color_mod, r->alpha_mod);
	static_cast<SDLHardwareImage*>(img)->renderSelf(renderer, &src, &dest);

	return 0;
}

int SDLHardwareRenderDevice::renderToImage(Image* src_image, Rect& src, Image* dest_image, Rect& dest) {
	if (!src_image || !dest_image)
		return -1;

	dest.w = src.w;
	dest.h = src.h;
    SDL_Rect _src = src;
    SDL_Rect _dest = dest;

	// Delegate to the destination image, which sets up its own render target(s)
	// (single texture or tile grid) and applies blend/color-mod from the source.
	static_cast<SDLHardwareImage*>(dest_image)->renderInto(renderer, src_image, &_src, &_dest);

	return 0;
}

Image * SDLHardwareRenderDevice::renderTextToImage(FontStyle* font_style, const std::string& text, const Color& color, bool blended) {
	SDL_Surface *cleanup;

	if (blended) {
		cleanup = TTF_RenderUTF8_Blended(static_cast<SDLFontStyle *>(font_style)->ttfont, text.c_str(), color);
	}
	else {
		cleanup = TTF_RenderUTF8_Solid(static_cast<SDLFontStyle *>(font_style)->ttfont, text.c_str(), color);
	}

	if (cleanup) {
		int w = cleanup->w;
		int h = cleanup->h;
		SDLHardwareImage *image = new SDLHardwareImage(this, renderer, w, h);

		image->tile_w = w;
		image->tile_h = h;
		image->tile_cols = 1;
		image->tile_rows = 1;
		image->tiles.resize(1, NULL);
		image->tiles[0] = SDL_CreateTextureFromSurface(renderer, cleanup);
		SDL_FreeSurface(cleanup);

		if (image->tiles[0]) {
			return image;
		}
		delete image;
	}

	return NULL;
}

void SDLHardwareRenderDevice::drawPixel(int x, int y, const Color& color) {
	SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
	SDL_RenderDrawPoint(renderer, x, y);
}

void SDLHardwareRenderDevice::drawLine(int x0, int y0, int x1, int y1, const Color& color) {
	SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
	SDL_RenderDrawLine(renderer, x0, y0, x1, y1);
}

void SDLHardwareRenderDevice::drawRectangle(const Point& p0, const Point& p1, const Color& color) {
	drawLine(p0.x, p0.y, p1.x, p0.y, color);
	drawLine(p1.x, p0.y, p1.x, p1.y, color);
	drawLine(p0.x, p0.y, p0.x, p1.y, color);
	drawLine(p0.x, p1.y, p1.x+1, p1.y, color);
}

void SDLHardwareRenderDevice::blankScreen() {
	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
	SDL_SetRenderTarget(renderer, NULL);
	SDL_RenderClear(renderer);
	SDL_SetRenderDrawColor(renderer, background_color.r, background_color.g, background_color.b, background_color.a);
	SDL_SetRenderTarget(renderer, texture);
	SDL_RenderClear(renderer);
	return;
}

void SDLHardwareRenderDevice::commitFrame() {
	SDL_SetRenderTarget(renderer, NULL);
	SDL_RenderCopy(renderer, texture, NULL, NULL);
	SDL_RenderPresent(renderer);
	inpt->window_resized = false;

	return;
}

void SDLHardwareRenderDevice::destroyContext() {
	resetGamma();

	// we need to free all loaded graphics as they may be tied to the current context
	RenderDevice::cacheRemoveAll();
	reload_graphics = true;

	if (icons) {
		delete icons;
		icons = NULL;
	}
	if (curs) {
		delete curs;
		curs = NULL;
	}

	SDL_FreeSurface(titlebar_icon);
	titlebar_icon = NULL;

	SDL_DestroyTexture(texture);
	texture = NULL;

	SDL_DestroyRenderer(renderer);
	renderer = NULL;

	SDL_DestroyWindow(window);
	window = NULL;

	if (title) {
		free(title);
		title = NULL;
	}

	return;
}

/**
 * create blank surface
 */
Image *SDLHardwareRenderDevice::createImage(int width, int height) {
	SDLHardwareImage *image = new SDLHardwareImage(this, renderer, width, height);
	if (!image) return NULL;

	if (width <= 0 || height <= 0)
		return image;

	SDL_RendererInfo info;
	int max_w = width;
	int max_h = height;
	if (SDL_GetRendererInfo(renderer, &info) == 0) {
		if (info.max_texture_width > 0) max_w = info.max_texture_width;
		if (info.max_texture_height > 0) max_h = info.max_texture_height;
	}

	image->tile_w = (width > max_w) ? max_w : width;
	image->tile_h = (height > max_h) ? max_h : height;
	image->tile_cols = (width + image->tile_w - 1) / image->tile_w;
	image->tile_rows = (height + image->tile_h - 1) / image->tile_h;

	image->tiles.resize(image->tile_cols * image->tile_rows, NULL);

	for (int row = 0; row < image->tile_rows; row++) {
		for (int col = 0; col < image->tile_cols; col++) {
			int idx = (row * image->tile_cols) + col;
			image->tiles[idx] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
			                                       SDL_TEXTUREACCESS_TARGET,
			                                       image->tile_w, image->tile_h);

			if (image->tiles[idx] == NULL) {
				Utils::logError("SDLHardwareRenderDevice: SDL_CreateTexture failed for tile (%d, %d): %s",
				                col, row, SDL_GetError());
			}
			else {
				SDL_SetRenderTarget(renderer, image->tiles[idx]);
				SDL_SetTextureBlendMode(image->tiles[idx], SDL_BLENDMODE_BLEND);
				SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
				SDL_RenderClear(renderer);
				SDL_SetRenderTarget(renderer, NULL);
			}
		}
	}

	return image;
}

void SDLHardwareRenderDevice::setGamma(float g) {
	Uint16 ramp[256];
	SDL_CalculateGammaRamp(g, ramp);
	SDL_SetWindowGammaRamp(window, ramp, ramp, ramp);
}

void SDLHardwareRenderDevice::resetGamma() {
	SDL_SetWindowGammaRamp(window, gamma_r, gamma_g, gamma_b);
}

void SDLHardwareRenderDevice::updateTitleBar() {
	if (title) free(title);
	title = NULL;
	if (titlebar_icon) SDL_FreeSurface(titlebar_icon);
	titlebar_icon = NULL;

	if (!window) return;

	title = Utils::strdup(msg->get(eset->misc.window_title));
	titlebar_icon = IMG_Load(mods->locate("images/logo/icon.png").c_str());

	if (title) SDL_SetWindowTitle(window, title);
	if (titlebar_icon) SDL_SetWindowIcon(window, titlebar_icon);
}

Image *SDLHardwareRenderDevice::loadImage(const std::string& filename, int error_type) {
	// lookup image in cache
	Image *img;
	img = cacheLookup(filename);
	if (img != NULL) return img;

	// load image
	SDL_Surface *loaded_surface = IMG_Load(mods->locate(filename).c_str());
	if (!loaded_surface) {
		if (error_type != ERROR_NONE)
			Utils::logError("SDLHardwareRenderDevice: Couldn't load image: '%s'. %s", filename.c_str(), IMG_GetError());

		if (error_type == ERROR_EXIT) {
			Utils::logErrorDialog("SDLHardwareRenderDevice: Couldn't load image: '%s'.\n%s", filename.c_str(), IMG_GetError());
			mods->resetModConfig();
			Utils::Exit(1);
		}

		return NULL;
	}

	SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer, loaded_surface);
	SDL_FreeSurface(loaded_surface);

	if (!tex) {
		if (error_type != ERROR_NONE)
			Utils::logError("SDLHardwareRenderDevice: Couldn't load image: '%s'. %s", filename.c_str(), IMG_GetError());

		if (error_type == ERROR_EXIT) {
			Utils::logErrorDialog("SDLHardwareRenderDevice: Couldn't load image: '%s'.\n%s", filename.c_str(), IMG_GetError());
			mods->resetModConfig();
			Utils::Exit(1);
		}

		return NULL;
	}

	int w, h;
	SDL_QueryTexture(tex, NULL, NULL, &w, &h);

	SDLHardwareImage *image = new SDLHardwareImage(this, renderer, w, h);
	if (!image) {
		SDL_DestroyTexture(tex);
		return NULL;
	}

	image->tile_w = w;
	image->tile_h = h;
	image->tile_cols = 1;
	image->tile_rows = 1;
	image->tiles.resize(1, NULL);
	image->tiles[0] = tex;

	// store image to cache
	cacheStore(filename, image);
	return image;
}

void SDLHardwareRenderDevice::getWindowSize(short unsigned *screen_w, short unsigned *screen_h) {
	int w,h;
	SDL_GetWindowSize(window, &w, &h);
	*screen_w = static_cast<unsigned short>(w);
	*screen_h = static_cast<unsigned short>(h);
}

void SDLHardwareRenderDevice::windowResize() {
	windowResizeInternal();

	SDL_RenderSetLogicalSize(renderer, settings->view_w, settings->view_h);

	if (texture) SDL_DestroyTexture(texture);
	texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, settings->view_w, settings->view_h);
	if (texture) SDL_SetRenderTarget(renderer, texture);

	settings->updateScreenVars();
}

void SDLHardwareRenderDevice::setBackgroundColor(Color color) {
	background_color = color;
	background_color.a = 255; // always 100% alpha
}

void SDLHardwareRenderDevice::setFullscreen(bool enable_fullscreen) {
	if (!destructive_fullscreen) {
		if (enable_fullscreen) {
			if (platform.fullscreen_bypass) {
				platform.setFullscreen(true);
			}
			else {
				SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
			}
			fullscreen = true;
		}
		else if (fullscreen) {
			if (platform.fullscreen_bypass) {
				platform.setFullscreen(false);
			}
			else {
				SDL_SetWindowFullscreen(window, 0);

				// restore window to the default size
				SDL_SetWindowMinimumSize(window, eset->resolutions.min_screen_w, eset->resolutions.min_screen_h);
				SDL_SetWindowSize(window, eset->resolutions.min_screen_w, eset->resolutions.min_screen_h);
				windowResize();
				// setting minimum size might move the window, so set position again
				SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
			}
			fullscreen = false;
		}
		windowResize();
	}
}

unsigned short SDLHardwareRenderDevice::getRefreshRate() {
	SDL_DisplayMode mode;
	SDL_GetCurrentDisplayMode(0, &mode);
	return static_cast<unsigned short>(mode.refresh_rate);
}

void SDLHardwareRenderDevice::loadQueuedImages() {
	if (image_queue.empty()) return;

	ImageLoadJob job;
	job.mutex = SDL_CreateMutex();
	job.all_done = SDL_CreateCond();
	job.queue = &image_queue;

	std::vector<SDL_Thread*> threads;
	if (settings->enable_threaded_image_load) {
		size_t worker_count = static_cast<size_t>(SDL_GetCPUCount());

		if (worker_count > image_queue.size())
			worker_count = image_queue.size();

		if (worker_count < 1)
			worker_count = 1;

		for (size_t i = 0; i < worker_count; ++i) {
			char thread_name[64];
			SDL_snprintf(thread_name, sizeof(thread_name), "Image loader %lu", i);
			SDL_Thread* thread = SDL_CreateThread(imageLoadWorker, thread_name, &job);
			if (thread) threads.push_back(thread);
		}
	}

	// the main thread also participates in loading
	imageLoadWorker(&job);

	if (!threads.empty()) {
		// wait until all queued images have been loaded by the workers
		SDL_LockMutex(job.mutex);
		while (job.jobs_done < image_queue.size()) {
			SDL_CondWait(job.all_done, job.mutex);
		}
		SDL_UnlockMutex(job.mutex);

		for (size_t i = 0; i < threads.size(); ++i) {
			SDL_WaitThread(threads[i], NULL);
		}
	}

	SDL_DestroyMutex(job.mutex);
	SDL_DestroyCond(job.all_done);

	for (size_t i = 0; i < image_queue.size(); ++i) {
		if (image_queue[i].surface) {
			SDL_Surface *surf = static_cast<SDL_Surface*>(image_queue[i].surface);
			int w = surf->w;
			int h = surf->h;
			SDLHardwareImage *image = new SDLHardwareImage(this, renderer, w, h);
			if (!image) return;

			image->tile_w = w;
			image->tile_h = h;
			image->tile_cols = 1;
			image->tile_rows = 1;
			image->tiles.resize(1, NULL);
			image->tiles[0] = SDL_CreateTextureFromSurface(renderer, surf);
			SDL_FreeSurface(surf);
			image_queue[i].surface = NULL;

			if (image->tiles[0] == NULL) {
				delete image;
				if (image_queue[i].error_type != ERROR_NONE)
					Utils::logError("SDLHardwareRenderDevice: Couldn't load image: '%s'. %s", image_queue[i].filename.c_str(), IMG_GetError());

				if (image_queue[i].error_type == ERROR_EXIT) {
					Utils::logErrorDialog("SDLHardwareRenderDevice: Couldn't load image: '%s'.\n%s", image_queue[i].filename.c_str(), IMG_GetError());
					mods->resetModConfig();
					Utils::Exit(1);
				}
			}
			else {
				// store image to cache
				cacheStore(image_queue[i].filename, image);
				image_queue_cleanup.push_back(static_cast<Image*>(image));
			}
		}
	}

	image_queue.clear();
}

int SDLHardwareRenderDevice::imageLoadWorker(void* data) {
	ImageLoadJob* job = static_cast<ImageLoadJob*>(data);

	while (true) {
		SDL_LockMutex(job->mutex);
		if (job->next_job >= job->queue->size()) {
			SDL_UnlockMutex(job->mutex);
			break;
		}
		size_t index = job->next_job++;
		SDL_UnlockMutex(job->mutex);

		QueuedImage* image = &(*job->queue)[index];
		image->surface = IMG_Load(image->loc_filename.c_str());

		SDL_LockMutex(job->mutex);
		job->jobs_done++;
		if (job->jobs_done == job->queue->size()) {
			SDL_CondSignal(job->all_done);
		}
		SDL_UnlockMutex(job->mutex);
	}
	return 0;
}

