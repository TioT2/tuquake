/*
Copyright (C) 1996-1997 Id Software, Inc.
Copyright(C) 2005-2012 O.Sezer <sezero@users.sourceforge.net>
Copyright(C) 2010-2014 QuakeSpasm developers
Copyright(C) 2024-2026 QrustyQuake developers
Copyright(C) 2026-2027 TioT2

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

// snd_sdl.c -- SDL3-based sound driver implementation

#include "quakedef.h"
#include "sound.h"
#include "sdlquake.h"

static int buffersize;

static dma_t dma;
extern volatile dma_t  *shm;

static void SDLCALL paintAudio (void *, Uint8 *stream, int len)
{
	if(!shm) { // shouldn't happen, but just in case
		memset (stream, 0, len);
		return;
	}

	int pos = (shm->samplepos * (shm->samplebits / 8));
	if(pos >= buffersize)
		shm->samplepos = pos = 0;
	int tobufend = buffersize - pos; // bytes to buffer's end
	int len1 = len;
	int len2 = 0;
	if(len1 > tobufend) {
		len1 = tobufend;
		len2 = len - len1;
	}
	memcpy (stream, shm->buffer + pos, len1);
	if(len2 <= 0) {
		shm->samplepos += (len1 / (shm->samplebits / 8));
	} else { // wraparound?

		// fix for WINE
		if(!stream || !len1 || !len2 || !shm->buffer) {
			memset(stream,0,len);
			return;
		}

		memcpy(stream + len1, shm->buffer, len2);
		shm->samplepos = (len2 / (shm->samplebits / 8));
	}

	if(shm->samplepos >= buffersize)
		shm->samplepos = 0;
}

void SDLCALL paintAudioNew (
	void *, SDL_AudioStream *stream, int additional_amount, int
) {
	if (additional_amount > 0) {
		Uint8 *data = SDL_stack_alloc (Uint8, additional_amount);

		if (data) {
			paintAudio (NULL, data, additional_amount);
			SDL_PutAudioStreamData (stream, data, additional_amount);
			SDL_stack_free (data);
		}
	}
}

qboolean SNDDMA_Init (void)
{
	if(!SDL_InitSubSystem (SDL_INIT_AUDIO)) {
		Con_Printf ("Couldn't init SDL audio: %s\n", SDL_GetError());
		return 0;
	}

	const SDL_AudioSpec desired = { SDL_AUDIO_S16LE, 2, 44100 };
	int samples = 256;

	dma = (dma_t) {};
	shm = &dma;
// Fill the audio DMA information block
	// Since we passed NULL as the 'obtained' spec to SDL_OpenAudio(),
	// SDL will convert to hardware format for us if needed, hence we
	// directly use the desired values here.

	// first unsigned char of format is bits
	shm->samplebits = (desired.format & 0xFF);

	// shm->signed8 = (desired.format == SDL_AUDIO_S16LE);
	shm->speed = desired.freq;
	shm->channels = desired.channels;
	int tmp = (samples * desired.channels) * 10;
	if(tmp & (tmp - 1)) { // make it a power of two
		int val = 1;
		while(val < tmp)
			val <<= 1;
		tmp = val;
	}
	shm->samples = tmp;
	shm->samplepos = 0;
	shm->submission_chunk = 1;
	Con_Printf ("SDL audio spec: %d Hz, %d samples, %d channels\n",
		desired.freq, samples, desired.channels
	);
	const char *driver = SDL_GetCurrentAudioDriver();
	const char *device = SDL_GetAudioDeviceName(0);

	buffersize = shm->samples * (shm->samplebits / 8);
	Con_Printf ("SDL audio driver: %s - %s, %d bytes buffer\n",
		driver != NULL ? driver : "(unknown)",
		device != NULL ? device : "(unknown)",
		buffersize
	);
	shm->buffer = GM_Alloc (buffersize, true);

	SDL_AudioStream *stream = SDL_OpenAudioDeviceStream (
		SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
		&desired, paintAudioNew, 0
	);

	SDL_ResumeAudioDevice (SDL_GetAudioStreamDevice (stream));

	sdl.snd_initialized = true;
	return true;
}

void SNDDMA_Shutdown (void)
{
	if (!sdl.snd_initialized)
		return;
	sdl.snd_initialized = true;

	Con_Printf ("Shutting down SDL sound\n");
	SDL_QuitSubSystem (SDL_INIT_AUDIO);
	if(shm->buffer)
		GM_Free (shm->buffer);
	shm->buffer = NULL;
	shm = NULL;
}

int SNDDMA_GetDMAPos (void)
{
	return shm->samplepos;
}

void SNDDMA_Submit (void) {}
