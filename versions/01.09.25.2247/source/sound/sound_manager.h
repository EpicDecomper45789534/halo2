#ifndef __SOUND_MANAGER_H__
#define __SOUND_MANAGER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- forward declarations */

struct sound_environment;

/* ---------- types */

struct sound_location
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d translational_velocity;
	struct location game_location;
};

enum
{
	_looping_sound_refresh_start = 0,
	_looping_sound_refresh_loop,
	_looping_sound_refresh_stop
};

enum
{
	_sound_spatialization_mode_none = 0,
	_sound_spatialization_mode_absolute,
	_sound_spatialization_mode_relative,
	NUMBER_OF_SOUND_SPATIALIZATION_MODES
};

struct sound_source
{
	short spatialization_mode;
	real scale;
	real gain;
	struct sound_location location;
	real obstruction;
	real occlusion;
};

typedef boolean (*sound_track_proc)(long source_identifier, void const *track_data, struct sound_source *source);

/* ---------- prototypes */

void sound_initialize(void);
void sound_dispose(void);
void sound_initialize_for_new_map(void);
void sound_dispose_from_old_map(void);
void sound_render(void);
void sound_idle(void);
long sound_render_time(void);
void sound_pause(boolean paused);
void sound_reconnect_to_structure_bsp(void);
long sound_new_impulse(long definition_index, struct sound_source *source, long source_identifier, sound_track_proc track_proc, void const *track_data, short track_data_size);
void sound_stop_impulse(long sound_index);
void sound_stop_impulse_by_source_and_definition(long source_identifier, long definition_index);
boolean sound_refresh_looping(long definition_index, long loop_identifier, struct sound_source *source, short state, boolean alternate, real scale);
void sound_stop_all(void);
boolean sound_try_and_get(long sound_index);
boolean sound_is_active(void);
void sound_enable(boolean enable);
boolean sound_scripted_dialog_is_playing(void);
void sound_manager_set_sound_environment(struct sound_environment const *environment);

#endif
