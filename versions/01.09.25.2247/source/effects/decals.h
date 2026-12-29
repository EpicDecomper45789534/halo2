#ifndef __DECALS_H__
#define __DECALS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_decal_locked_bit = 0,
	_decal_permanent_bit
};

enum
{
	_decal_layer_primary = 0,
	_decal_layer_secondary,
	_decal_layer_light,
	_decal_layer_alpha_tested,
	_decal_layer_water,
	NUMBER_OF_DECAL_LAYERS
};

/* ---------- types */

struct decal_datum
{
	short identifier;
	word flags;
	short cluster_index;
	short layer;
	real_point3d position;
	long creation_time;
	char sequence_index;
	char unused_was_frames_remaining;
	char sprite_index;
	char bitmap_index;
	real lifetime;
	real decay_time;
	pixel32 color;
	byte intensity;
	byte pad;
	short quad_count;
	long definition_index;
	long prev_decal_index;
	long next_decal_index;
};

/* ---------- globals */

extern struct data_array *global_decal_data;

/* ---------- prototypes */

struct decal_editor_geometry;

void decals_unlock(boolean permanent);
void decal_delete(long decal_index);
long decal_get_first_decal_index(short cluster_index, short layer);

void decal_new(long definition_index, real_point3d const *origin, real_vector3d const *velocity, real radius_modifier, boolean permanent, short forced_sequence_index, struct decal_editor_geometry *editor_geometry);
void decals_delete_permanent_from_cluster(short cluster_index);
void structure_decals_update(unsigned long const *old_cluster_bits, unsigned long const *new_cluster_bits, short cluster_count);
void decals_initialize(void);
void decals_dispose(void);
void decals_initialize_for_new_map(void);
void decals_dispose_from_old_map(void);
void render_debug_decals(void);
void decals_update(void);
void decals_reconnect_to_structure_bsp(void);
void decals_disconnect_from_structure_bsp(void);
void decal_new_from_media_collision(long definition_index, struct collision_result *collision, real_vector3d const *velocity, real radius_modifier, boolean permanent, short forced_sequence_index, struct decal_editor_geometry *editor_geometry);
struct collision_result;
void decal_new_from_collision(long definition_index, struct collision_result *collision, real_vector3d const *velocity, real radius_modifier, boolean permanent, short forced_sequence_index, struct decal_editor_geometry *editor_geometry);

#endif
