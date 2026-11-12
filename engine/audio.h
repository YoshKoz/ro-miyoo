/* Music and sound effects through SDL_mixer: the map's BGM (assets/bgm/<file>, looped, switched on map change)
 * and the client's wav files for the core's sound events (assets/wav/<name>.wav). Every failure (no audio
 * device, missing file) only makes the game quieter; nothing here can stop it. */
#ifndef RO_AUDIO_H
#define RO_AUDIO_H

#include "core.h"

int  ro_audio_init(const char *asset_dir);   /* 1 if a device opened */
void ro_audio_quit(void);
/* Play the map's BGM (no-op when it is already playing or the map has none). */
void ro_audio_map(const RoWorld *w);
/* Play and clear the world's pending sound events. */
void ro_audio_events(RoWorld *w);
/* wav name for a sound event (without .wav), "" when there is none; exposed for tests */
void ro_audio_sfx_name(const RoSfx *e, char *out, int n);

#endif
