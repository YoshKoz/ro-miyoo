/* SDL_mixer music + sound effects. See audio.h. */
#include "audio.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <stdio.h>
#include <string.h>

#define SFX_CACHE 48
#define MUSIC_VOLUME 64              /* of MIX_MAX_VOLUME (128): BGM under the effects, as in the client's default */
#define SFX_VOLUME 96                /* below full: overlapping hits clipped at 128 (host capture peaked at 32768) */

typedef struct { char name[48]; Mix_Chunk *c; int tried; } Sfx;

static int g_on;
static char g_dir[256];
static char g_bgm[16];
static Mix_Music *g_music;
static Sfx g_sfx[SFX_CACHE];

int ro_audio_init(const char *asset_dir) {
    snprintf(g_dir, sizeof g_dir, "%s", asset_dir);
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { fprintf(stderr, "audio: %s (sound off)\n", SDL_GetError()); return 0; }
    Mix_Init(MIX_INIT_MP3);
    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 1024) != 0) {
        fprintf(stderr, "audio: Mix_OpenAudio: %s (sound off)\n", Mix_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return 0;
    }
    Mix_AllocateChannels(16);
    Mix_Volume(-1, SFX_VOLUME);
    Mix_VolumeMusic(MUSIC_VOLUME);
    g_on = 1;
    printf("audio: %s, 44100 Hz\n", SDL_GetCurrentAudioDriver());
    return 1;
}

void ro_audio_quit(void) {
    if (!g_on) return;
    Mix_HaltMusic();
    Mix_HaltChannel(-1);
    if (g_music) Mix_FreeMusic(g_music);
    g_music = NULL;
    for (int i = 0; i < SFX_CACHE; i++) {
        if (g_sfx[i].c) Mix_FreeChunk(g_sfx[i].c);
        memset(&g_sfx[i], 0, sizeof g_sfx[i]);
    }
    g_bgm[0] = 0;
    Mix_CloseAudio();
    Mix_Quit();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    g_on = 0;
}

void ro_audio_map(const RoWorld *w) {
    if (!g_on || strcmp(w->map.bgm, g_bgm) == 0) return;
    snprintf(g_bgm, sizeof g_bgm, "%s", w->map.bgm);
    Mix_HaltMusic();
    if (g_music) Mix_FreeMusic(g_music);
    g_music = NULL;
    if (!g_bgm[0]) return;
    char path[512];
    snprintf(path, sizeof path, "%s/bgm/%s", g_dir, g_bgm);
    g_music = Mix_LoadMUS(path);
    if (!g_music) { fprintf(stderr, "audio: %s: %s\n", path, Mix_GetError()); return; }
    Mix_FadeInMusic(g_music, -1, 800);
}

void ro_audio_sfx_name(const RoSfx *e, char *out, int n) {
    const char *sprite = ro_mon_def(e->mon_type)->sprite;
    switch (e->kind) {
    case RO_SFX_SWING: snprintf(out, (size_t)n, "_attack_dagger"); break;
    case RO_SFX_HIT: snprintf(out, (size_t)n, "_hit_dagger"); break;
    case RO_SFX_BASH: snprintf(out, (size_t)n, "ef_bash"); break;
    case RO_SFX_MON_ATTACK: snprintf(out, (size_t)n, "%s_attack", sprite); break;
    case RO_SFX_MON_DAMAGE: snprintf(out, (size_t)n, "%s_damage", sprite); break;
    case RO_SFX_MON_DIE: snprintf(out, (size_t)n, "%s_die", sprite); break;
    case RO_SFX_HEAL: snprintf(out, (size_t)n, "_heal_effect"); break;
    case RO_SFX_LEVELUP: snprintf(out, (size_t)n, "levelup"); break;
    case RO_SFX_WARP: snprintf(out, (size_t)n, "ef_portal"); break;
    case RO_SFX_JOBCHANGE: snprintf(out, (size_t)n, "joblevelup"); break;
    case RO_SFX_REFINE_OK: snprintf(out, (size_t)n, "bs_refine_success"); break;
    case RO_SFX_REFINE_FAIL: snprintf(out, (size_t)n, "bs_refine_failed"); break;
    case RO_SFX_CARD: snprintf(out, (size_t)n, "ef_coin1"); break;
    case RO_SFX_SKILL_CAST: snprintf(out, (size_t)n, "ef_beginspell"); break;
    case RO_SFX_SKILL_BUFF: snprintf(out, (size_t)n, "_heal_effect"); break;
    case RO_SFX_PICKUP: snprintf(out, (size_t)n, "ef_coin1"); break;
    default: if (n > 0) out[0] = 0; break;
    }
}

/* Cached chunk for name; a name whose file is missing is remembered as missing (no retry every hit). */
static Mix_Chunk *chunk(const char *name) {
    Sfx *free_slot = NULL;
    for (int i = 0; i < SFX_CACHE; i++) {
        if (g_sfx[i].tried && strcmp(g_sfx[i].name, name) == 0) return g_sfx[i].c;
        if (!g_sfx[i].tried && !free_slot) free_slot = &g_sfx[i];
    }
    if (!free_slot) return NULL;                  /* more distinct sounds than slots: play none of the extras */
    snprintf(free_slot->name, sizeof free_slot->name, "%s", name);
    free_slot->tried = 1;
    char path[512];
    snprintf(path, sizeof path, "%s/wav/%s.wav", g_dir, name);
    free_slot->c = Mix_LoadWAV(path);
    return free_slot->c;
}

/* Fallback wav already present in base assets/wav/ when a dedicated optional wav is not staged. */
static const char *sfx_fallback(int kind) {
    switch (kind) {
    case RO_SFX_JOBCHANGE:
    case RO_SFX_REFINE_OK:   return "levelup";
    case RO_SFX_REFINE_FAIL:
    case RO_SFX_PICKUP:      return "_hit_dagger";
    case RO_SFX_CARD:
    case RO_SFX_SKILL_BUFF:  return "_heal_effect";
    case RO_SFX_SKILL_CAST:  return "ef_bash";
    default:                 return NULL;
    }
}

void ro_audio_events(RoWorld *w) {
    if (g_on)
        for (int i = 0; i < w->n_sfx; i++) {
            char name[48];
            ro_audio_sfx_name(&w->sfx[i], name, sizeof name);
            Mix_Chunk *c = name[0] ? chunk(name) : NULL;
            if (!c) {
                const char *fb = sfx_fallback(w->sfx[i].kind);
                if (fb) c = chunk(fb);
            }
            if (c) Mix_PlayChannel(-1, c, 0);
        }
    w->n_sfx = 0;
}
