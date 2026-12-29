#ifndef __GAME_SOUND_H__
#define __GAME_SOUND_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- types */

struct sound_attachment_data
{
	short function_index;
	short node_index;
	real_point3d position;
	real_vector3d forward;
};

/* ---------- forward declarations */

struct location;
struct sound_location;
struct sound_source;

/* ---------- prototypes */

void game_sound_initialize(void);
void game_sound_dispose(void);
void game_sound_initialize_for_new_map(void);
void game_sound_dispose_from_old_map(void);
void game_sound_clear(void);
void game_sound_restore(void);
void game_sound_update(real dt);
long game_looping_sound_new(long object_index, long definition_index, char const *marker_name, short function_index);
void game_looping_sound_delete(long looping_sound_index);
long object_impulse_sound_new(long object_index, long definition_index, short node_index, real_point3d const *position, real_vector3d const *forward, real scale);
long unattached_impulse_sound_new(long definition_index, struct sound_location const *location, struct location const *game_location, real scale);
long unspatialized_impulse_sound_new(long definition_index, real scale);
void scripted_sound_new(long definition_index, long source_object_index, real scale);
long scripted_sound_time(long definition_index);
void scripted_sound_stop(long definition_index);
void scripted_looping_sound_start(long definition_index, long source_object_index, real scale);
void scripted_looping_sound_stop(long definition_index);
void scripted_looping_sound_set_scale(long definition_index, real scale);
void scripted_looping_sound_set_alternate(long definition_index, boolean alternate);
long unattached_looping_sound_start(long definition_index, long source_object_index, real scale);
void unattached_looping_sound_stop(long looping_sound_index);
boolean track_object_impulse_sound(long object_index, struct sound_attachment_data const *attachment_data, struct sound_source *source);
void game_sound_set_mouth_aperture(long object_index, real mouth_aperture);
void compute_sound_obstruction(short local_player_index, struct sound_source *source, real distance);

boolean sound_scripted_dialog_is_playing(void);

#endif
