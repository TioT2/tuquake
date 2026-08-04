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

void (*vid_menudrawfn)(void);
void (*vid_menukeyfn)(int key);

/// SDL-specific context structure
typedef struct
{
	SDL_Palette *palette;
	uint8_t * color_buffer_data;
	int16_t * depth_buffer_data;
	void * cache_data;

	/// Main window
	SDL_Window *window;

	/// Mouse state
	struct {
		float x, y;
		float dx, dy;
	} mouse;

	struct {
		/// Mouse initialization bitflag
		bool mouse_available : 1;

		/// Window is focused now
		bool window_focus : 1;
	};
} sdlctx_t;

static sdlctx_t sdl = {};

/// Resize vid buffer to certain dimensions
static void ResizeBuffers (uint32_t width, uint32_t height)
{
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

	// Magic formula from other vid_* implementations works worse...
	vid.aspect = 1.0; // ((float)height / width) * (320.0f / 240.0f);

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
	// Initial frame dimensions
	const int init_width = 800;
	const int init_height = 600;

	// Initialize palette
	sdl.palette = SDL_CreatePalette (256);
	VID_SetPalette (palette);

	// Create window
	sdl.window = SDL_CreateWindow ("TUQUAKE", init_width, init_height, SDL_WINDOW_RESIZABLE);

	// Configured locally
	vid.colormap = host_colormap;
	vid.fullbright = 256 - LittleLong (*((int *)vid.colormap + 2048));
	vid.maxwarpwidth = WARP_WIDTH;
	vid.maxwarpheight = WARP_HEIGHT;
	vid.numpages = 1;

	ResizeBuffers (init_width, init_height);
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

		SDL_BlitSurface (surface, sdl_rect, win_surface, sdl_rect);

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
	case 1: return K_MOUSE1;
	case 2: return K_MOUSE2;
	case 3: return K_MOUSE3;
	}

	return 0;
}

/// Translate SDL keycode to key
static int TranslateSdlKey (SDL_Keycode key)
{
	// SDLK === ASCII in this part
	if (key >= SDLK_SPACE && key <= SDLK_DELETE)
		return (char) key;

	// Special keys
	switch (key)
	{
	case SDLK_TAB       : return K_TAB;
	case SDLK_RETURN    : return K_ENTER;
	case SDLK_ESCAPE    : return K_ESCAPE;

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
	}

	return 0;
}

void Sys_SendKeyEvents (void)
{
	// Clear relative movement
	sdl.mouse.dx = 0.f;
	sdl.mouse.dy = 0.f;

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
			if (sdl.mouse_available)
				Key_Event (TranslateSdlMouseButton (event.button.button), true);
			break;

		case SDL_EVENT_MOUSE_BUTTON_UP:
			if (sdl.mouse_available)
				Key_Event (TranslateSdlMouseButton (event.button.button), false);
			break;

		case SDL_EVENT_QUIT:
			// uugh, bad solution
			Sys_Quit ();
			break;

		case SDL_EVENT_WINDOW_RESIZED:
			// Or do resize somewhere in other place?
			ResizeBuffers (event.window.data1, event.window.data2);
			break;

		case SDL_EVENT_MOUSE_MOTION:
			sdl.mouse.x = event.motion.x;
			sdl.mouse.y = event.motion.y;

			sdl.mouse.dx += event.motion.xrel;
			sdl.mouse.dy += event.motion.yrel;
			break;

		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			sdl.window_focus = true;
			break;

		case SDL_EVENT_WINDOW_FOCUS_LOST:
			sdl.window_focus = false;
			break;
		}
	}
}

//
// IN module part
//

void IN_Init (void)
{
	sdl.mouse_available = !COM_CheckParm ("-nomouse");
}

void IN_Shutdown (void)
{
}

void IN_Commands (void)
{
}

void IN_Move (usercmd_t *cmd)
{
	if (!sdl.mouse_available)
		return;

	if (key_dest != key_game || !sdl.window_focus) {
		SDL_SetWindowRelativeMouseMode (sdl.window, false);
		return;
	}

	SDL_SetWindowRelativeMouseMode (sdl.window, true);

	float mdx = sdl.mouse.dx * sensitivity.value;
	float mdy = sdl.mouse.dy * sensitivity.value;

	// Mouselook button is essentially mlook
	bool mlook = (bool) mouselook.value ^ (in_mlook.state & 1);

	if ( (in_strafe.state & 1) || (lookstrafe.value && mlook ))
		cmd->sidemove += m_side.value * mdx;
	else
		cl.viewangles[YAW] -= m_yaw.value * mdx;

	if (mlook)
		V_StopPitchDrift ();

	if ( mlook && !(in_strafe.state & 1))
	{
		cl.viewangles[PITCH] += m_pitch.value * mdy;
		if (cl.viewangles[PITCH] > 80)
			cl.viewangles[PITCH] = 80;
		if (cl.viewangles[PITCH] < -70)
			cl.viewangles[PITCH] = -70;
	}
	else
	{
		if ((in_strafe.state & 1) && noclip_anglehack)
			cmd->upmove -= m_forward.value * mdy;
		else
			cmd->forwardmove -= m_forward.value * mdy;
	}
}
