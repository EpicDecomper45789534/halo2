#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "effects/player_effects.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_render.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\observer.cpp"

enum
{
	OBSERVER_SIGNATURE = 'rad!'
};

enum
{
	_observer_line_positions = 0,
	_observer_line_velocities,
	_observer_line_accelerations,
	_observer_line_displacements,
	k_number_of_observer_lines
};

static real const k_observer_default_aspect_ratio = 4.0f / 3.0f;
static real const k_world_min = -50000.0f;
static real const k_world_max = 50000.0f;
static real const k_distance_min = 0.0f;
static real const k_time_min = 0.0f;
static real const k_time_max = 3600.0f;
static real const k_maximum_time_extension = 2.0f;
static real const k_safe_distance = 0.02f;

/* ---------- types */

struct s_observer_derivative
{
	union
	{
		struct
		{
			real_vector3d focus_position;
			real_vector3d focus_offset;
			real_vector2d view_offset;
			real focus_distance;
			real field_of_view;
			real_vector3d rotation;
		};
		real n[k_observer_real_velocities_count];
	};
};

struct s_observer
{
	long header_signature;
	s_observer_command *pending_command;
	s_observer_command last_command;
	bool updated_for_frame;
	bool first_command;
	bool is_relative;
	s_observer_result result;
	union
	{
		struct
		{
			real_point3d focus_position;
			real_vector3d focus_offset;
			real_vector2d view_offset;
			real focus_distance;
			real horizontal_field_of_view;
			real_vector3d forward;
			real_vector3d up;
		};
		real positions[k_observer_real_parameters_count];
	};
	real_matrix4x3 focus_space;
	s_observer_derivative velocities;
	s_observer_derivative accelerations;
	real a[k_observer_real_velocities_count];
	real b[k_observer_real_velocities_count];
	real c[k_observer_real_velocities_count];
	real d[k_observer_real_velocities_count];
	real e[k_observer_real_velocities_count];
	real f[k_observer_real_velocities_count];
	s_observer_derivative displacements;
	long trailer_signature;
};

struct s_observer_globals
{
	real dtime;
	s_observer observers[k_number_of_users];
	bool first_call;
	bool bsp_lightmap_block_requested_for_next_tick;
	bool full_block_requested_for_next_tick;
};

/* Part of the saved game. */
struct s_observer_gamestate_globals
{
	long structure_bsp_index;
	long cluster_indices[k_number_of_users];
};

/* ---------- prototypes */

#ifdef DEBUG
s_observer *observer_get(long user_index);
#else
#define observer_get(user_index) (&observer_globals.observers[user_index])
#endif
void observer_clear_all(void);

/* ---------- globals */

static short observer_parameter_real_counts[k_observer_parameters_count] = {3, 3, 2, 1, 1, 6};
static short observer_parameter_derivative_real_counts[k_observer_parameters_count] = {3, 3, 2, 1, 1, 3};

static real const observer_maximum_accelerations[k_observer_parameters_count] =
{
	1500.0f, 1500.0f, 1500.0f, 100000.0f, 100000.0f, 100000.0f
};

static s_observer_globals observer_globals;
static s_observer_gamestate_globals *observer_gamestate_globals;

real g_camera_speed = 1.0f;
char const *k_global_camera_parameters_name = "definitions";
bool observer_meter_display;
bool g_debug_observer_render;
s_status_line observer_meters[k_number_of_observer_lines];

static real k_distance_max = k_world_max;

/* ---------- code */

void observer_initialize(void)
{
	observer_gamestate_globals = (s_observer_gamestate_globals *)game_state_malloc("observer globals", NULL, sizeof(s_observer_gamestate_globals));
	status_lines_initialize(observer_meters, &observer_meter_display, NUMBEROF(observer_meters));
}

void observer_initialize_after_load_saved_game(long game_state_proc_flags)
{
	if (!game_is_networked())
	{
		observer_block_for_one_frame();
	}
}

void observer_initialize_for_new_map(void)
{
	observer_clear_all();

	observer_gamestate_globals->structure_bsp_index = NONE;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		observer_gamestate_globals->cluster_indices[user_index] = NONE;
	}
}

void observer_block_for_one_frame(void)
{
	observer_globals.full_block_requested_for_next_tick = true;
}

void observer_game_tick(void)
{
	if (observer_globals.bsp_lightmap_block_requested_for_next_tick)
	{
		if (!game_is_multiplayer())
		{
			main_render_start_blocking_frame();
			geometry_cache_block_for_one_frame(_geometry_block_type_bsp_geometry);
			texture_cache_block_for_one_frame(_texture_cache_block_type_lightmaps);
		}

		observer_globals.bsp_lightmap_block_requested_for_next_tick = false;
	}

	if (observer_globals.full_block_requested_for_next_tick)
	{
		if (!game_is_multiplayer())
		{
			main_update_pending_structure_bsp_switch();
			main_render_start_blocking_frame();
			geometry_cache_block_for_one_frame(_geometry_block_type_all);
			texture_cache_block_for_one_frame(_texture_cache_block_type_all);
		}

		observer_globals.full_block_requested_for_next_tick = false;
	}
}

bool valid_world_real(real x)
{
	bool result = valid_real(x) && IN_RANGE_INCLUSIVE(x, k_world_min, k_world_max);
	return result;
}

bool valid_world_real_point3d(real_point3d *point)
{
	bool result = valid_world_real(point->x) && valid_world_real(point->y) && valid_world_real(point->z);
	return result;
}
