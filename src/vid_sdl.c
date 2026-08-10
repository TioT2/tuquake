/*
Copyright (C) 1996-1997 Id Software, Inc.
Copyright (C) 2026-2027 TioT2

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/
// vid_sdl.c -- SDL3 video driver

#include "quakedef.h"
#include "d_local.h"

#include "sdlquake.h"

#include "menu.h"

/// Allocate using global memory allocator
void * GM_Alloc (size_t count, bool zeroed) {
	void *ptr = zeroed
		? calloc (count, 1)
		: malloc (count);

	if (!ptr)
		Sys_Error ("GM_Alloc: Failed global allocation of %zu%s bytes\n", count, zeroed ? " zeroed" : "");

	return ptr;
}

/// Free global-allocated memory
void GM_Free (void *ptr) {
	free (ptr);
}

extern viddef_t vid; // global video state
unsigned short d_8to16table[256];
unsigned d_8to24table[256];

constexpr int menu_key_num = 10;

/// Local menu display function
static void MenuDraw () {
	float r = 0.0f;
	qpic_t *p = nullptr;

	// Actually, menu subsystem thinks that it lives inside 320x200 world
	p = Draw_CachePic ("gfx/vidmodes.lmp");
	M_DrawPic ( (320 - p->width) / 2, 4, p);


	M_Print (16, 32, "      Resolution scale");
	r = (sdl.resolution_scale - 1) / (sdl.resolution_scale_max - 1.0f);
	Sys_Printf ("%f\n", r);
	M_DrawSlider (220, 32, r);
}

/// Key handling function
static void MenuHandleKey (int key) {
	switch (key) {
	case K_ESCAPE:
		M_Menu_Options_f ();
		break;

	case K_DOWNARROW:
		sdl.menu_current_key = (sdl.menu_current_key + 1) % menu_key_num;
		S_LocalSound ("misc/menu1.wav");
		break;

	case K_UPARROW:
		sdl.menu_current_key = (sdl.menu_current_key + menu_key_num - 1) % menu_key_num;
		S_LocalSound ("misc/menu1.wav");
		break;
	}

	int delta = (int)(key == K_RIGHTARROW) - (int)(key == K_LEFTARROW);

	if (sdl.menu_current_key == 0)
		Q_SDL_SetResolutionScale (sdl.resolution_scale + delta);
}

void (*vid_menudrawfn)(void) = MenuDraw;
void (*vid_menukeyfn)(int key) = MenuHandleKey;

sdlctx_t sdl = {};

void Q_SDL_WindowResize (uint32_t width, uint32_t height)
{
	sdl.window_width = width;
	sdl.window_height = height;

	int wmax = sdl.window_width / 320;
	int hmax = sdl.window_height / 200;
	sdl.resolution_scale_max = wmax < hmax ? wmax : hmax;

	if (sdl.resolution_scale > sdl.resolution_scale_max)
		sdl.resolution_scale = sdl.resolution_scale_max;

	Q_SDL_ResizeBuffers (
		sdl.window_width / sdl.resolution_scale,
		sdl.window_height / sdl.resolution_scale
	);
}

bool Q_SDL_SetResolutionScale (int resolution_scale)
{
	if (resolution_scale < 1 || resolution_scale > sdl.resolution_scale_max)
		return false;

	sdl.resolution_scale = resolution_scale;
	Q_SDL_ResizeBuffers (
		sdl.window_width / sdl.resolution_scale,
		sdl.window_height / sdl.resolution_scale
	);

	return true;
}

/// Resize vid buffer to certain dimensions
void Q_SDL_ResizeBuffers (uint32_t width, uint32_t height)
{
	Sys_Printf ("Resizing buffers to %dx%d\n", width, height);

	// Deallocate current buffers if they're non-null
	if (sdl.color_buffer_data != NULL || sdl.depth_buffer_data != NULL || sdl.cache_data != NULL)
	{
		D_FlushCaches ();
		GM_Free (sdl.color_buffer_data);
		GM_Free (sdl.depth_buffer_data);
		GM_Free (sdl.cache_data);
	}

	size_t cache_size = D_SurfaceCacheForRes (width, height);

	// So color experimentally determined that renderer writes after (rowbytes * height) color block
	// Or some surface cache variables are not cleaned up during rendering
	// uugh...
	sdl.color_buffer_data = GM_Alloc (sizeof (*sdl.color_buffer_data) * width * height, true);
	sdl.depth_buffer_data = GM_Alloc (sizeof (*sdl.depth_buffer_data) * width * height, true);
	sdl.cache_data        = GM_Alloc (cache_size, true);

	// Configure size and aspect

	vid.width    = vid.conwidth    = width;
	vid.height   = vid.conheight   = height;
	vid.rowbytes = vid.conrowbytes = width;
	vid.buffer   = vid.conbuffer   = sdl.color_buffer_data;

	vid.aspect = 1.0;

	vid.recalc_refdef = 1;
	Con_CheckResize ();

	D_InitCaches (sdl.cache_data, cache_size);
	d_pzbuffer = sdl.depth_buffer_data;
}

void VID_SetPalette (unsigned char *palette)
{
	for (int i = 0; i < 256; i++)
		sdl.palette->colors[i] = (SDL_Color)
		{
			.r = palette[i * 3 + 0],
			.g = palette[i * 3 + 1],
			.b = palette[i * 3 + 2],
			.a = 0,
		};
}

void VID_ShiftPalette (unsigned char *palette)
{
	VID_SetPalette (palette);
}

void VID_Init (unsigned char *palette)
{
	sdl = (sdlctx_t) {
		.resolution_scale = 1,
		.resolution_scale_max = 2,
		.window_width = 800,
		.window_height = 600,
	};

	// Initialize palette
	sdl.palette = SDL_CreatePalette (256);
	if (sdl.palette == nullptr)
		Sys_Error ("Cannot create palette: %s", SDL_GetError ());

	VID_SetPalette (palette);

	// Create window
	sdl.window = SDL_CreateWindow ("TUQUAKE", sdl.window_width, sdl.window_height, SDL_WINDOW_RESIZABLE);
	if (sdl.window == nullptr)
		Sys_Error ("Cannot create window: %s", SDL_GetError ());

	// respond on window size change
	Q_SDL_WindowResize (sdl.window_width, sdl.window_height);

	// Configured locally
	vid.colormap = host_colormap;
	vid.fullbright = 256 - LittleLong (*((int *)vid.colormap + 2048));
	vid.maxwarpwidth = WARP_WIDTH;
	vid.maxwarpheight = WARP_HEIGHT;
	vid.numpages = 1;
}

void VID_Shutdown (void)
{
	SDL_DestroyPalette (sdl.palette);
	SDL_DestroyWindow (sdl.window);
}

void VID_Update (vrect_t *rects)
{
	if (rects == nullptr)
		return;

	SDL_Surface *win_surface = SDL_GetWindowSurface (sdl.window);
	if (win_surface == NULL)
		return;

	SDL_Surface *surface = SDL_CreateSurfaceFrom (vid.width, vid.height, SDL_PIXELFORMAT_INDEX8, sdl.color_buffer_data, vid.width);
	if (surface == NULL)
		return;
	SDL_SetSurfacePalette (surface, sdl.palette);

	if (sdl.resolution_scale == 1) {
		int rectnum = 0;
		for (vrect_t *rect = rects; rect != NULL; rect = rect->pnext)
			rectnum++;

		SDL_Rect *const sdl_rects = Z_Malloc (sizeof(SDL_Rect) * rectnum);
		SDL_Rect *sdl_rect = sdl_rects;
		for (vrect_t *rect = rects; rect != NULL; rect = rect->pnext)
		{
			*sdl_rect = (SDL_Rect)
			{
				.x = rect->x,
				.y = rect->y,
				.w = rect->width,
				.h = rect->height,
			};

			SDL_BlitSurface (surface, sdl_rect, win_surface, sdl_rect);

			sdl_rect++;
		}

		SDL_UpdateWindowSurfaceRects (sdl.window, sdl_rects, rectnum);
		Z_Free (sdl_rects);
	} else {
		// Just whole-window without precise region selection
		const SDL_Rect src = { 0, 0, vid.width, vid.height };
		const SDL_Rect dst = { 0, 0, sdl.window_width, sdl.window_height };

		SDL_BlitSurfaceScaled (surface, &src, win_surface, &dst, SDL_SCALEMODE_NEAREST);
		SDL_UpdateWindowSurface (sdl.window);
	}

	SDL_DestroySurface (surface);
}

void D_BeginDirectRect (int x, int y, byte *pbitmap, int width, int height)
{
	// no direct rendering
}


void D_EndDirectRect (int x, int y, int width, int height)
{
	// no direct rendering
}
