/*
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
// sdlquake.h -- SDL-specific header

#include <SDL3/SDL.h>

/// SDL-specific context
typedef struct
{
	// software renderer specific data
#ifdef Q_RENDER_SOFT

	SDL_Palette *palette;
	uint8_t *color_buffer_data;
	int16_t *depth_buffer_data;

	/// Current menu key
	int menu_current_key;

	/// Current resolution scale
	int resolution_scale;

	/// Maximum value of resolution scale
	int resolution_scale_max;

#endif

	// OpenGL renderer specific data
#ifdef Q_RENDER_GL
	SDL_GLContext gl;
#endif

	/// Texture cache data pointer
	void *cache_data;

	/// Main window
	SDL_Window *window;

	/// Current window width
	int window_width;

	/// Current window height
	int window_height;

	/// Mouse state
	struct {
		float x, y;
		float dx, dy;
	} mouse;

	struct {
		/// Mouse initialization bitflag
		bool mouse_available : 1;

		/// Window focus flag
		bool window_focus : 1;

		/// Sound subsystem initialization flag
		bool snd_initialized : 1;
	};
} sdlctx_t;

extern sdlctx_t sdl;

/// Respond on window resize
void Q_SDL_WindowResize (uint32_t width, uint32_t height);

/// Set new resolution scale
bool Q_SDL_SetResolutionScale (int resolution_scale);

// Resize software output buffers
#ifdef Q_RENDER_SOFT
void Q_SDL_ResizeBuffers (uint32_t width, uint32_t height);
#endif

/// Allocate memory from heap
void * GM_Alloc (size_t count, bool zeroed);

/// Free global-allocated memory
void GM_Free (void *ptr);
