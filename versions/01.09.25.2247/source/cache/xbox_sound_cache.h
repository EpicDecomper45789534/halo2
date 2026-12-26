#ifndef __XBOX_SOUND_CACHE_H__
#define __XBOX_SOUND_CACHE_H__

/* ---------- headers */

#include "cseries/cseries.h"

struct sound_permutation;

/* ---------- globals */

extern boolean debug_sound_cache;
extern boolean debug_sound_reference_counts;

/* ---------- prototypes */

void sound_cache_new(void);
void sound_cache_delete(void);
void sound_cache_open(void);
void sound_cache_close(void);
void sound_cache_idle(void);
void sound_cache_flush(void);
void sound_cache_debug_render(void);
void sound_cache_sound_new(long tag_index, struct sound_permutation *sound);
void sound_cache_sound_delete(struct sound_permutation *sound);
void sound_cache_sound_finished(struct sound_permutation *sound);
void sound_cache_sound_hardware_lock(struct sound_permutation *sound);
void sound_cache_sound_hardware_unlock(struct sound_permutation *sound);
boolean _sound_cache_sound_request(struct sound_permutation *permutation, boolean block, boolean load, boolean reference);

#define sound_cache_sound_loaded(sound) _sound_cache_sound_request(sound, FALSE, FALSE, FALSE)

#endif
