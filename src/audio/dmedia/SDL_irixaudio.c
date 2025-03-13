/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2018 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
#include "../../SDL_internal.h"

#ifdef SDL_AUDIO_DRIVER_DMEDIA

/* Allow access to a raw mixing buffer (For IRIX 6.5 and higher) */
/* patch for IRIX 5 by Georg Schwarz 18/07/2004 */

#include <errno.h>

#include "SDL_timer.h"
#include "SDL_audio.h"
#include "../SDL_audio_c.h"
#include "../SDL_audiodev_c.h"
#include "SDL_irixaudio.h"


#ifndef AL_RESOURCE /* as a test whether we use the old IRIX audio libraries */
#define OLD_IRIX_AUDIO
#define alClosePort(x) ALcloseport(x)
#define alFreeConfig(x) ALfreeconfig(x)
#define alGetFillable(x) ALgetfillable(x)
#define alNewConfig() ALnewconfig()
#define alOpenPort(x,y,z) ALopenport(x,y,z)
#define alSetChannels(x,y) ALsetchannels(x,y)
#define alSetQueueSize(x,y) ALsetqueuesize(x,y)
#define alSetSampFmt(x,y) ALsetsampfmt(x,y)
#define alSetWidth(x,y) ALsetwidth(x,y)
#endif

static void 
DMEDIA_WaitDevice(_THIS)
{
	Sint32 timeleft;

	timeleft = this->spec.samples - alGetFillable(this->hidden->audio_port);
	if (timeleft > 0 ) {
		timeleft /= (this->spec.freq/1000);
		SDL_Delay((Uint32)timeleft);
	}
}

static void 
DMEDIA_PlayDevice(_THIS)
{
	/* Write the audio data out */
	if (alWriteFrames(this->hidden->audio_port, this->hidden->mixbuf, this->spec.samples) < 0 ) {
		/* Assume fatal error, for now */
		SDL_OpenedAudioDeviceDisconnected(this);
	}
}

static Uint8 *
DMEDIA_GetDeviceBuf(_THIS)
{
	return(this->hidden->mixbuf);
}


static void
DMEDIA_CloseDevice(_THIS)
{
	if (this->hidden->audio_port != NULL ) {
		alClosePort(this->hidden->audio_port);
		this->hidden->audio_port = NULL;
	}

	SDL_free(this->hidden->mixbuf);
	SDL_free(this->hidden);
}

static int
DMEDIA_OpenDevice(_THIS, void *handle, const char *devname, int iscapture)
{
	long width = 0;
	long format = 0;
	int valid = 0;
	SDL_AudioFormat test_format = SDL_FirstAudioFormat(this->spec.format);


	/* We don't care what the devname is...we'll try to open anything. */		
	/*  ...but default to first name in the list... */
	if (devname == NULL) {
		devname = SDL_GetAudioDeviceName(0, iscapture);
		if (devname == NULL) {
			return SDL_SetError("No such audio device");
		}
	}

	/* Initialize all variables that we clean on shutdown */
	this->hidden = (struct SDL_PrivateAudioData *)
	SDL_malloc((sizeof *this->hidden));
	if (this->hidden == NULL) {
		return SDL_OutOfMemory();
	}
#ifdef OLD_IRIX_AUDIO
	{
		long audio_param[2];
		audio_param[0] = AL_OUTPUT_RATE;
		audio_param[1] = this->spec.freq;
		valid = (alsetparams(AL_DEFAULT_DEVICE, audio_param, 2) < 0);
	}
#else
	{
		ALpv audio_param;
		audio_param.param = AL_RATE;
		audio_param.value.i = this->spec.freq;
		valid = (alSetParams(AL_DEFAULT_OUTPUT, &audio_param, 1) < 0);
	}
#endif

	while ((!valid) && (test_format)) {
		valid = 1;
		this->spec.format = test_format;

		switch (test_format) {
			case AUDIO_S8:
				width = AL_SAMPLE_8;
				format = AL_SAMPFMT_TWOSCOMP;
				break;

			case AUDIO_S16SYS:
				width = AL_SAMPLE_16;
				format = AL_SAMPFMT_TWOSCOMP;
				break;

			default:
				valid = 0;
				test_format = SDL_NextAudioFormat();
				break;
		}

		if (valid) {
			ALconfig audio_config = alNewConfig();
			valid = 0;
			if (audio_config) {
				if (alSetChannels(audio_config, this->spec.channels) < 0) {
					if (this->spec.channels > 2) {  /* can't handle > stereo? */
						this->spec.channels = 2;  /* try again below. */
					}
				}

				if ((alSetSampFmt(audio_config, format) >= 0) &&
				    ((!width) || (alSetWidth(audio_config, width) >= 0)) &&
				    (alSetQueueSize(audio_config, this->spec.samples * 2) >= 0) &&
				    (alSetChannels(audio_config, this->spec.channels) >= 0)) {

					this->hidden->audio_port = alOpenPort("SDL audio", "w", audio_config);
					if (this->hidden->audio_port == NULL) {
						/* docs say AL_BAD_CHANNELS happens here, too. */
						int err = oserror();
						if (err == AL_BAD_CHANNELS) {
							this->spec.channels = 2;
							alSetChannels(audio_config, this->spec.channels);
							this->hidden->audio_port = alOpenPort("SDL audio", "w", audio_config);
						}
					}

					if (this->hidden->audio_port != NULL) {
						valid = 1;
					}
				}

				alFreeConfig(audio_config);
			}
		}
	}

	if (!valid) {
		SDL_SetError("Unsupported audio format");
		return (-1);
	}

	/* Update the fragment size as size in bytes */
	SDL_CalculateAudioSpec(&this->spec);

	/* Allocate mixing buffer */
	this->hidden->mixbuf = (Uint8 *) SDL_malloc(this->spec.size);
	if (this->hidden->mixbuf == NULL) {
		SDL_OutOfMemory();
		return (-1);
	}
	SDL_memset(this->hidden->mixbuf, this->spec.silence, this->spec.size);

	/* We're ready to rock and roll. :-) */
	return (0);
}


static int
DMEDIA_Init(SDL_AudioDriverImpl * impl)
{
	/* Set the function pointers */
	impl->OpenDevice = DMEDIA_OpenDevice;
	impl->PlayDevice = DMEDIA_PlayDevice;
	impl->WaitDevice = DMEDIA_WaitDevice;
	impl->GetDeviceBuf = DMEDIA_GetDeviceBuf;
	impl->CloseDevice = DMEDIA_CloseDevice;
  
	impl->AllowsArbitraryDeviceNames = 1;

	return 1; /* this audio target is available. */
}

AudioBootStrap DMEDIA_bootstrap = {
	"AL", "IRIX DMedia audio", DMEDIA_Init, 0

};


#endif /* SDL_AUDIO_DRIVER_DMEDIA */

/* vi: set ts=4 sw=4 expandtab: */
