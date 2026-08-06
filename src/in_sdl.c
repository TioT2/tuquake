/*
Copyright (C) 1996-1997 Id Software, Inc.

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
// in_sdl.c -- SDL3 mouse code

#include "quakedef.h"
#include "sdlquake.h"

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
