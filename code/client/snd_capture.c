/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General
Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
#include "client.h"

#ifdef USE_VOIP
#include <SDL3/SDL.h>

static SDL_AudioDeviceID captureDevice;
static SDL_AudioStream* captureStream;
static qboolean captureOwnsAudio;
static qboolean captureFailed;
static qboolean capturing;

static void S_CaptureOpen(void) {
    SDL_AudioSpec want;
    SDL_AudioSpec got;
    SDL_AudioSpec dst;

    if (captureStream || captureFailed)
        return;

    if (!SDL_WasInit(SDL_INIT_AUDIO)) {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            Com_Printf("SDL capture init failed: %s\n", SDL_GetError());
            captureFailed = qtrue;
            return;
        }
        captureOwnsAudio = qtrue;
    }

    SDL_zero(want);
    want.freq = 48000;
    want.format = SDL_AUDIO_S16;
    want.channels = 1;

    captureDevice = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &want);
    if (!captureDevice) {
        Com_Printf("SDL capture device failed to open: %s\n", SDL_GetError());
        captureFailed = qtrue;
        return;
    }

    SDL_PauseAudioDevice(captureDevice);
    if (!SDL_GetAudioDeviceFormat(captureDevice, &got, NULL)) {
        Com_Printf("SDL capture format failed: %s\n", SDL_GetError());
        SDL_CloseAudioDevice(captureDevice);
        captureDevice = 0;
        captureFailed = qtrue;
        return;
    }

    SDL_zero(dst);
    dst.freq = 48000;
    dst.format = SDL_AUDIO_S16;
    dst.channels = 1;

    captureStream = SDL_CreateAudioStream(&got, &dst);
    if (!captureStream || !SDL_BindAudioStream(captureDevice, captureStream)) {
        Com_Printf("SDL capture stream failed: %s\n", SDL_GetError());
        if (captureStream) {
            SDL_DestroyAudioStream(captureStream);
            captureStream = NULL;
        }
        SDL_CloseAudioDevice(captureDevice);
        captureDevice = 0;
        captureFailed = qtrue;
        return;
    }

    Com_Printf("SDL capture device opened.\n");
}

void S_StartCapture(void) {
    S_CaptureOpen();
    if (!captureStream)
        return;

    SDL_ClearAudioStream(captureStream);
    SDL_ResumeAudioStreamDevice(captureStream);
    capturing = qtrue;
}

int S_AvailableCaptureSamples(void) {
    int bytes;

    if (!captureStream || !capturing)
        return 0;

    bytes = SDL_GetAudioStreamAvailable(captureStream);
    if (bytes < 0)
        return 0;
    return bytes / (int)sizeof(short);
}

void S_Capture(int samples, byte* data) {
    int bytes;
    int got;

    bytes = samples * (int)sizeof(short);
    if (!captureStream || !capturing || samples <= 0) {
        Com_Memset(data, 0, bytes > 0 ? bytes : 0);
        return;
    }

    got = SDL_GetAudioStreamData(captureStream, data, bytes);
    if (got < 0)
        got = 0;
    if (got < bytes)
        Com_Memset(data + got, 0, bytes - got);
}

void S_StopCapture(void) {
    if (!capturing)
        return;

    if (captureStream) {
        SDL_PauseAudioStreamDevice(captureStream);
        SDL_ClearAudioStream(captureStream);
    }
    capturing = qfalse;
}

void S_CaptureShutdown(void) {
    S_StopCapture();

    if (captureStream) {
        SDL_DestroyAudioStream(captureStream);
        captureStream = NULL;
    }
    if (captureDevice) {
        SDL_CloseAudioDevice(captureDevice);
        captureDevice = 0;
    }
    if (captureOwnsAudio) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        captureOwnsAudio = qfalse;
    }
    captureFailed = qfalse;
}
#else
void S_StartCapture(void) {
}

int S_AvailableCaptureSamples(void) {
    return 0;
}

void S_Capture(int samples, byte* data) {
    if (samples > 0)
        Com_Memset(data, 0, samples * (int)sizeof(short));
}

void S_StopCapture(void) {
}

void S_CaptureShutdown(void) {
}
#endif
