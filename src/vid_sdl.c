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

#include <SDL3/SDL.h>

#include "quakedef.h"
#include "d_local.h"

extern viddef_t vid; // global video state
unsigned short d_8to16table[256];
unsigned	d_8to24table[256];
void (*vid_menudrawfn)(void);
void (*vid_menukeyfn)(int key);

/// SDL-specific context structure
typedef struct
{
	SDL_Palette *palette;
	uint8_t * color_buffer_data;
	int16_t * depth_buffer_data;
	long high_hunk_mark;

	/// Main window
	SDL_Window *window;

	struct {
		/// Mouse initialization flag
		bool mouse_init : 1;
	};
} sdlctx_t;

static sdlctx_t sdl = {};

static size_t AlignSize (size_t v) {
	return (v + 15) / 16 * 16;
}

/// Resize vid buffer to certain dimensions
static bool ResizeBuffers (uint32_t width, uint32_t height)
{
	printf ("RESIZE TO %dx%d HIGHMARK: %X\n", width, height, sdl.high_hunk_mark);

	// Deallocate current buffers if needed
	if (sdl.color_buffer_data != NULL || sdl.depth_buffer_data != NULL)
	{
		printf ("DEALLOC\n");
		D_FlushCaches ();
		Hunk_FreeToHighMark (sdl.high_hunk_mark);
		sdl.color_buffer_data = NULL;
		sdl.depth_buffer_data = NULL;
	}

	size_t depth_buffer_size = AlignSize (sizeof (*sdl.depth_buffer_data) * width * height);
	size_t color_buffer_size = AlignSize (sizeof (*sdl.color_buffer_data) * width * height);
	size_t cache_size = AlignSize (D_SurfaceCacheForRes (width, height));

	sdl.high_hunk_mark = Hunk_HighMark ();
	uint8_t *buffers = Hunk_HighAllocName (color_buffer_size + depth_buffer_size + cache_size, "video");
	if (buffers == NULL)
	{
		printf ("FAIL\n");
		return false;
	}

	printf ("SUCCESS\n");

	// So color experimentally determined that renderer writes after (rowbytes * height) color block
	// Or some surface cache variables are not cleaned up during rendering
	// uugh...
	sdl.color_buffer_data = (uint8_t *) (buffers);
	sdl.depth_buffer_data = (int16_t *) (buffers + color_buffer_size);

	// Configure size and aspect

	vid.width    = vid.conwidth    = width;
	vid.height   = vid.conheight   = height;
	vid.rowbytes = vid.conrowbytes = width;
	vid.buffer   = vid.conbuffer   = sdl.color_buffer_data;

	vid.aspect = (float)width / height;

	vid.recalc_refdef = 1;
	Con_CheckResize ();

	D_InitCaches (buffers + depth_buffer_size + color_buffer_size, cache_size);
	d_pzbuffer = sdl.depth_buffer_data;

	return true;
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
	// Initial frame dimensions
	const int init_width = 800;
	const int init_height = 600;

	// Initialize palette
	sdl.palette = SDL_CreatePalette (256);
	VID_SetPalette (palette);

	// Create window
	sdl.window = SDL_CreateWindow ("TUQUAKE", init_width, init_height, 0);

	// Configured locally
	vid.colormap = host_colormap;
	vid.fullbright = 256 - LittleLong (*((int *)vid.colormap + 2048));
	vid.maxwarpwidth = WARP_WIDTH;
	vid.maxwarpheight = WARP_HEIGHT;
	vid.numpages = 1;

	if (!ResizeBuffers (init_width, init_height))
		Sys_Error ("Cannot initialize color and depth buffers\n");
}

void VID_Shutdown (void)
{
	SDL_DestroyPalette (sdl.palette);
	SDL_DestroyWindow (sdl.window);
}

void VID_Update (vrect_t *rects)
{
	int rectnum = 0;
	for (vrect_t *rect = rects; rect != NULL; rect = rect->pnext)
		rectnum++;
	if (rectnum == 0)
		return;

	SDL_Surface *win_surface = SDL_GetWindowSurface (sdl.window);
	if (win_surface == NULL)
		return;

	SDL_Surface *surface = SDL_CreateSurfaceFrom (vid.width, vid.height, SDL_PIXELFORMAT_INDEX8, sdl.color_buffer_data, vid.width);
	if (surface == NULL)
		return;
	SDL_SetSurfacePalette (surface, sdl.palette);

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

		SDL_BlitSurface(surface, sdl_rect, win_surface, sdl_rect);

		sdl_rect++;
	}
	SDL_DestroySurface (surface);

	SDL_UpdateWindowSurfaceRects (sdl.window, sdl_rects, rectnum);
	Z_Free (sdl_rects);
}

void D_BeginDirectRect (int x, int y, byte *pbitmap, int width, int height)
{
	// no direct rendering
}


void D_EndDirectRect (int x, int y, int width, int height)
{
	// no direct rendering
}

//
// Part of SYS module
//

static int TranslateSdlMouseButton (uint8_t button)
{
	switch (button)
	{
	case 0: return K_MOUSE1;
	case 1: return K_MOUSE2;
	case 2: return K_MOUSE3;
	}
}

/// Translate SDL keycode to key
static int TranslateSdlKey (SDL_Keycode key)
{
	switch (key)
	{
	case SDLK_TAB       : return K_TAB;
	case SDLK_RETURN    : return K_ENTER;
	case SDLK_ESCAPE    : return K_ESCAPE;
	case SDLK_SPACE     : return K_SPACE;

	case SDLK_0         : return '0';
	case SDLK_1         : return '1';
	case SDLK_2         : return '2';
	case SDLK_3         : return '3';
	case SDLK_4         : return '4';
	case SDLK_5         : return '5';
	case SDLK_6         : return '6';
	case SDLK_7         : return '7';
	case SDLK_8         : return '8';
	case SDLK_9         : return '9';

	case SDLK_A         : return 'a';
	case SDLK_B         : return 'b';
	case SDLK_C         : return 'c';
	case SDLK_D         : return 'd';
	case SDLK_E         : return 'e';
	case SDLK_F         : return 'f';
	case SDLK_G         : return 'g';
	case SDLK_H         : return 'h';
	case SDLK_I         : return 'i';
	case SDLK_J         : return 'j';
	case SDLK_K         : return 'k';
	case SDLK_L         : return 'l';
	case SDLK_M         : return 'm';
	case SDLK_N         : return 'n';
	case SDLK_O         : return 'o';
	case SDLK_P         : return 'p';
	case SDLK_Q         : return 'q';
	case SDLK_R         : return 'r';
	case SDLK_S         : return 's';
	case SDLK_T         : return 't';
	case SDLK_U         : return 'u';
	case SDLK_V         : return 'v';
	case SDLK_W         : return 'w';
	case SDLK_X         : return 'x';
	case SDLK_Y         : return 'y';
	case SDLK_Z         : return 'z';

	case SDLK_BACKSPACE : return K_BACKSPACE;
	case SDLK_LEFT      : return K_LEFTARROW;
	case SDLK_RIGHT     : return K_RIGHTARROW;
	case SDLK_DOWN      : return K_DOWNARROW;
	case SDLK_UP        : return K_UPARROW;

	case SDLK_F1        : return K_F1;
	case SDLK_F2        : return K_F2;
	case SDLK_F3        : return K_F3;
	case SDLK_F4        : return K_F4;
	case SDLK_F5        : return K_F5;
	case SDLK_F6        : return K_F6;
	case SDLK_F7        : return K_F7;
	case SDLK_F8        : return K_F8;
	case SDLK_F9        : return K_F9;
	case SDLK_F10       : return K_F10;
	case SDLK_F11       : return K_F11;

	case SDLK_LALT      :
	case SDLK_RALT      : return K_ALT;

	case SDLK_LCTRL     :
	case SDLK_RCTRL     : return K_CTRL;

	case SDLK_LSHIFT    :
	case SDLK_RSHIFT    : return K_SHIFT;

	case SDLK_INSERT    : return K_INS;
	case SDLK_DELETE    : return K_DEL;
	case SDLK_PAGEDOWN  : return K_PGDN;
	case SDLK_PAGEUP    : return K_PGUP;
	case SDLK_HOME      : return K_HOME;
	case SDLK_END       : return K_END;
	case SDLK_PAUSE     : return K_PAUSE;
// // normal keys should be passed as lowercased ascii
	default: return 0;
	}
	// Undefined key
	return 0;
}

void Sys_SendKeyEvents (void)
{
	SDL_Event event = {};
	while (SDL_PollEvent (&event))
	{
		switch (event.type)
		{
		case SDL_EVENT_KEY_DOWN:
			Key_Event (TranslateSdlKey (event.key.key), true);
			break;

		case SDL_EVENT_KEY_UP:
			Key_Event (TranslateSdlKey (event.key.key), false);
			break;

		case SDL_EVENT_MOUSE_BUTTON_DOWN:
			if (sdl.mouse_init)
				Key_Event (TranslateSdlMouseButton (event.button.button), true);
			break;

		case SDL_EVENT_MOUSE_BUTTON_UP:
			if (sdl.mouse_init)
				Key_Event (TranslateSdlMouseButton (event.button.button), false);
			break;

		case SDL_EVENT_QUIT:
			// uugh, bad solution
			Sys_Quit ();
			break;

		case SDL_EVENT_WINDOW_RESIZED:
			ResizeBuffers (event.window.data1, event.window.data2);
			break;
		}
	}
}

//
// IN module part
//

void IN_Init (void)
{
	sdl.mouse_init = SDL_SetWindowRelativeMouseMode (sdl.window, true);
}

void IN_Shutdown (void)
{
	if (!sdl.mouse_init)
		return;

	SDL_SetWindowRelativeMouseMode (sdl.window, false);
}

void IN_Commands (void)
{
	if (!sdl.mouse_init)
		return;
}

void IN_Move (usercmd_t *cmd)
{
	if (!sdl.mouse_init)
		return;
}
