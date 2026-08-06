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
// sys_sdl.c -- SDL3 system interface code

#include <errno.h>
#include "quakedef.h"

#include "sdlquake.h"

qboolean isDedicated = false;

/*
===============================================================================

FILE IO

===============================================================================
*/

#define MAX_HANDLES 10
FILE    *sys_handles[MAX_HANDLES];

static int FindHandle (void)
{
	int             i;
	
	for (i=1 ; i<MAX_HANDLES ; i++)
		if (!sys_handles[i])
			return i;
	Sys_Error ("out of handles");
	return -1;
}

static int FileLength (FILE *f)
{
	int             pos;
	int             end;

	pos = ftell (f);
	fseek (f, 0, SEEK_END);
	end = ftell (f);
	fseek (f, pos, SEEK_SET);

	return end;
}

int Sys_FileOpenRead (char *path, int *hndl)
{
	FILE    *f;
	int             i;
	
	i = FindHandle ();

	f = fopen(path, "rb");
	if (!f)
	{
		*hndl = -1;
		return -1;
	}
	sys_handles[i] = f;
	*hndl = i;
	
	return FileLength (f);
}

int Sys_FileOpenWrite (char *path)
{
	FILE    *f;
	int             i;
	
	i = FindHandle ();

	f = fopen(path, "wb");
	if (!f)
		Sys_Error ("Error opening %s: %s", path,strerror(errno));
	sys_handles[i] = f;
	
	return i;
}

void Sys_FileClose (int handle)
{
	fclose (sys_handles[handle]);
	sys_handles[handle] = NULL;
}

void Sys_FileSeek (int handle, int position)
{
	fseek (sys_handles[handle], position, SEEK_SET);
}

int Sys_FileRead (int handle, void *dest, int count)
{
	return fread (dest, 1, count, sys_handles[handle]);
}

int Sys_FileWrite (int handle, void *data, int count)
{
	return fwrite (data, 1, count, sys_handles[handle]);
}

int Sys_FileTime (char *path)
{
	FILE    *f;
	
	f = fopen(path, "rb");
	if (f)
	{
		fclose(f);
		return 1;
	}
	
	return -1;
}

void Sys_mkdir (char *path)
{
	SDL_CreateDirectory(path);
}


/*
===============================================================================

SYSTEM IO

===============================================================================
*/

void Sys_Error (char *error, ...)
{
	va_list argptr;

	printf ("Sys_Error: ");   
	va_start (argptr,error);
	vprintf (error,argptr);
	va_end (argptr);
	printf ("\n");

	exit (1);
}

void Sys_Printf (char *fmt, ...)
{
	va_list argptr;
	
	va_start (argptr,fmt);
	vprintf (fmt,argptr);
	va_end (argptr);
}

// Do something about it
void Sys_Quit (void)
{
	exit (0);
}

double Sys_FloatTime (void)
{
	return (double) SDL_GetPerformanceCounter () / SDL_GetPerformanceFrequency ();
}

char *Sys_ConsoleInput (void)
{
	return NULL;
}

void Sys_Sleep (void)
{
	SDL_DelayNS(1);
}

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
			Q_SDL_ResizeBuffers (event.window.data1, event.window.data2);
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

//=============================================================================

int main (int argc, char **argv)
{
	static quakeparms_t    parms = {};

	if (!SDL_Init (SDL_INIT_VIDEO))
		return 1;
	// Bind SDL deinitialization on exit
	atexit (SDL_Quit);

	// Allocate 256mb buffer by default
	parms.memsize = 256 * 1024 * 1024;
	parms.membase = malloc (parms.memsize);
	parms.basedir = ".";

	COM_InitArgv (argc, argv);

	parms.argc = com_argc;
	parms.argv = com_argv;

	isDedicated = (COM_CheckParm ("-dedicated") != 0);

	Sys_Printf ("Host_Init\n");
	Host_Init (&parms);

	double time;
	double newtime;
	double oldtime = Sys_FloatTime () - 0.01;

	for (;;)
	{
		if (isDedicated)
		{
			newtime = Sys_FloatTime ();
			time = newtime - oldtime;

			while (time < sys_ticrate.value)
			{
				Sys_Sleep ();
				newtime = Sys_FloatTime ();
				time = newtime - oldtime;
			}
		}
		else
		{
			newtime = Sys_FloatTime ();
			time = newtime - oldtime;
		}

		Host_Frame (time);
		oldtime = newtime;
	}
}
