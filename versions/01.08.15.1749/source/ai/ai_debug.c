/*
AI_DEBUG.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "ai/actions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actors.h"
#include "units/unit_control.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"
#include "ai/actor_perception.h"
#include "ai/actor_moving.h"
#include "ai/actor_definitions.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/encounters.h"
#include "ai/path.h"
#include "ai/path_obstacle_avoidance.h"
#include "ai/path_obstacles.h"
#include "ai/props.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/errors.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "main/console.h"
#include "main/main.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\ai_debug.c"

enum
{
	MAXIMUM_ACTOR_DEBUG_INFOS = 256,
	MAXIMUM_NUMBER_OF_FIRING_POSITION_GROUPS = 8,
	MAXIMUM_VOCALIZATION_TYPE_BITS = 2048,
	NUMBER_OF_AI_COMMUNICATION_TYPES = 57,
	NUMBER_OF_AI_RENDER_SPRAY_MODES = 3,
	AI_DEBUG_METER_HISTORY_TICKS = 60
};

/* ---------- types */

struct speak_list
{
	char const *name;
	short vocalization_type;
	boolean skip_unused;
};

#define AI_DEBUG_RENDER_CROSS(p0, p1, color) \
	{ \
		(p0).x -= 0.2f; (p1).x += 0.2f; \
		render_debug_line(TRUE, &(p0), &(p1), color); \
		(p0).x += 0.2f; (p1).x -= 0.2f; \
		(p0).y -= 0.2f; (p1).y += 0.2f; \
		render_debug_line(TRUE, &(p0), &(p1), color); \
		(p0).y += 0.2f; (p1).y -= 0.2f; \
		(p0).z -= 0.2f; (p1).z += 0.2f; \
		render_debug_line(TRUE, &(p0), &(p1), color); \
	}

struct ai_meter_definition
{
	short meter_id;
	short (*update)(void);
};

/* ---------- prototypes */

static void ai_debug_render_path_line(real_point3d const *start_point, short step_count, struct path_step const *steps, real_argb_color const *color);
static void ai_debug_render_surface(struct structure_bsp const *structure, long surface_index, real offset, real_argb_color const *color);
static void point_from_axes(real_point3d const *origin, real_vector3d const *axis1, real a, real_vector3d const *axis2, real b, real_point3d *out);
static void ai_debug_string(real_argb_color const *color, char const *string, short tab_count, short const *tab_stops);
static void ai_debug_render_lineoffire(void);
static void ai_debug_render_ballistic_lineoffire(void);
static short ai_debug_lineofsight_findpoint(real_point3d const *point, short cluster_index);
static long ai_debug_lineofsight_storeray(short p0_index, short p1_index);
static void ai_debug_render_lineofsight(void);
static void ai_debug_render_spray(void);
static void ai_debug_update_metering(void);
static short ai_debug_meter_encounter(void);
static short ai_debug_meter_actor(void);
static short ai_debug_meter_actor_swarm(void);
static short ai_debug_meter_prop(void);
static short ai_debug_meter_swarm(void);
static short ai_debug_meter_swarm_component(void);
static void ai_debug_show_sound_distance(void);
static void ai_debug_show_stats(void);
static void ai_debug_show_swarms(void);
static void ai_debug_show_prop_types(void);
static void ai_debug_show_line_of_sight(void);
static void ai_debug_show_paths(void);
static long ai_debug_get_this_actor(void);
static void ai_debug_render_aiming_validity(void);
static void ai_debug_speech_update(void);
static void ai_debug_communication_toggle_bits(long name_count, char const **names, unsigned long *flags, unsigned long vector_size, short (*lookup)(char const *name));
static void ai_debug_render_idle_look(void);
static void ai_debug_render_spatial_effects(void);
static void ai_debug_drawstack_setup(real_point3d const *drawstack_base);
static real_point3d *ai_debug_drawstack(void);
static void ai_debug_render_path_node(struct structure_bsp const *structure, struct path_state const *state, struct path_node const *node, struct path_node const *child_node, real_point3d const *child_point, real_argb_color const *path_color, real_argb_color const *polygon_color, real_argb_color const *cost_color, real_argb_color const *attractor_distance_color, real_argb_color const *attractor_weight_color, real_argb_color const *closest_color);
static void ai_debug_highlight_unit(long unit_index, boolean render_exclusive, real_argb_color const *color);
static void ai_debug_select_this_actor(void);
static void ai_debug_render_speech(void);
static void ai_debug_render_vehicles_enterable(void);
static void ai_debug_render_path_nodes(struct path_state *state, boolean render_all_nodes, boolean render_polygons, boolean render_costs, boolean render_closest);
static void ai_debug_render_path_storage(struct path_debug_storage *path);
static void ai_debug_render_path(void);
static void ai_debug_render_actor(long actor_index, boolean render_exclusive, long *pursuit_history_start_time);
static void ai_debug_render_all_actors(boolean render_inactive);
static void ai_debug_render_encounter(long encounter_index);

/* ---------- globals */

short global_ai_debug_string_position;
real global_ai_debug_drawstack_height;
real_point3d global_ai_debug_drawstack_last_position;
real_point3d global_ai_debug_drawstack_next_position;
struct ai_debug_globals ai_debug;
struct actor_debug_info *actor_debug_array = NULL;
struct path_debug_storage *actor_path_debug_array = NULL;
long global_ai_debug_firing_position_color_count = NONE;
real_argb_color const global_ai_debug_firing_position_colors[] =
{
	{ 1.0f, 1.0f, 0.0f, 1.0f },
	{ 1.0f, 0.0f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 1.0f, 0.5f },
	{ 1.0f, 0.5f, 0.0f, 1.0f },
	{ 1.0f, 1.0f, 0.0f, 0.5f },
	{ 1.0f, 0.5f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 1.0f },
	{ 1.0f, 0.5f, 0.0f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 0.0f, 0.5f },
	{ 1.0f, 1.0f, 1.0f, 0.5f },
	{ 1.0f, 1.0f, 0.5f, 1.0f },
	{ 1.0f, 0.5f, 1.0f, 1.0f },
	{ 1.0f, 0.5f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 0.5f },
	{ 1.0f, 0.5f, 0.0f, 0.5f },
	{ 3.402823466e+38f, 3.402823466e+38f, 3.402823466e+38f, 3.402823466e+38f }
};
struct ai_meter_definition global_ai_debug_meter_definitions[MAXIMUM_NUMBER_OF_AI_METERS] =
{
	{ 0, ai_debug_meter_encounter },
	{ 1 },
	{ 2, ai_debug_meter_actor },
	{ 3, ai_debug_meter_actor_swarm },
	{ 4 },
	{ 5 },
	{ 6, ai_debug_meter_prop },
	{ 7 },
	{ 8 },
	{ 9 },
	{ 10 },
	{ 11 },
	{ 12 },
	{ 13 },
	{ 14 },
	{ 15 },
	{ 16, ai_debug_meter_swarm },
	{ 17, ai_debug_meter_swarm_component },
	{ 18 },
	{ 19 },
	{ 20 },
	{ 21 },
	{ 22 },
	{ 23 },
	{ 24 }
};
static char const *ai_debug_render_spray_names[NUMBER_OF_AI_RENDER_SPRAY_MODES] =
{
	"none",
	"actions",
	"activation status"
};

/* ---------- public code */

void ai_debug_initialize(void)
{
	csmemset(&ai_debug, 0, sizeof(ai_debug));
	ai_debug.selected_encounter_index = NONE;
	ai_debug.selected_actor_index = NONE;
	ai_debug.current_render_id = 1;
	ai_debug.render = TRUE;

	if (!actor_debug_array)
	{
		actor_debug_array = match_malloc(THIS_FILE, 181, MAXIMUM_ACTOR_DEBUG_INFOS * sizeof(struct actor_debug_info));
	}
	if (!actor_path_debug_array)
	{
		actor_path_debug_array = match_malloc(THIS_FILE, 182, MAXIMUM_PATH_DEBUG_STORAGE * sizeof(struct path_debug_storage));
	}
	match_assert(THIS_FILE, 184, actor_debug_array && actor_path_debug_array);
}

void ai_debug_dispose(void)
{
	if (actor_debug_array)
	{
		match_free(THIS_FILE, 194, actor_debug_array);
		actor_debug_array = NULL;
	}
	if (actor_path_debug_array)
	{
		match_free(THIS_FILE, 200, actor_path_debug_array);
		actor_path_debug_array = NULL;
	}
}

void ai_debug_dispose_from_old_map(void)
{
	struct scenario *scenario = global_scenario_try_and_get();

	if (scenario && ai_debug.selected_encounter_index != NONE)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_encounter_index), struct encounter_definition);

		csstrncpy(ai_debug.selected_encounter_name, encounter_definition->name, sizeof(ai_debug.selected_encounter_name));
		ai_debug.selected_encounter_name[sizeof(ai_debug.selected_encounter_name) - 1] = 0;
	}
	else
	{
		csstrcpy(ai_debug.selected_encounter_name, "");
	}
}

void ai_debug_clear_storage(void)
{
	match_assert(THIS_FILE, 243, actor_debug_array);
	csmemset(actor_debug_array, 0, MAXIMUM_ACTOR_DEBUG_INFOS * sizeof(struct actor_debug_info));
	match_assert(THIS_FILE, 246, actor_path_debug_array);
	csmemset(actor_path_debug_array, 0, MAXIMUM_PATH_DEBUG_STORAGE * sizeof(struct path_debug_storage));
}

void ai_debug_actor_deleted(long actor_index)
{
	short index;

	for (index = 0; index < MAXIMUM_PATH_DEBUG_STORAGE; index++)
	{
		struct path_debug_storage *path = &actor_path_debug_array[index];

		if (path->valid && path->actor_index == actor_index)
		{
			path->valid = FALSE;
		}
	}
}

struct path_debug_storage *ai_debug_get_last_path(long actor_index)
{
	short best_index = NONE;
	long best_time = NONE;
	short index;

	for (index = 0; index < MAXIMUM_PATH_DEBUG_STORAGE; index++)
	{
		struct path_debug_storage *path = &actor_path_debug_array[index];

		if (path->valid && path->actor_index == actor_index && path->path_time > best_time)
		{
			best_index = index;
			best_time = path->path_time;
		}
	}

	return best_index == NONE ? NULL : &actor_path_debug_array[best_index];
}

struct path_debug_storage *ai_debug_get_path_storage(long actor_index)
{
	short best_index = NONE;
	short index;

	for (index = 0; index < MAXIMUM_PATH_DEBUG_STORAGE; index++)
	{
		struct path_debug_storage *path = &actor_path_debug_array[index];

		if (path->actor_index == actor_index)
		{
			best_index = index;
			break;
		}
		if (best_index == NONE && !path->valid)
		{
			best_index = index;
		}
	}

	if (best_index == NONE)
	{
		short oldest_index = NONE;
		long oldest_time = LONG_MAX;

		for (index = 0; index < MAXIMUM_PATH_DEBUG_STORAGE; index++)
		{
			struct path_debug_storage *path = &actor_path_debug_array[index];

			match_assert(THIS_FILE, 307, path->valid);
			if (path->path_time < oldest_time)
			{
				oldest_time = path->path_time;
				oldest_index = index;
			}
		}
		best_index = oldest_index;
	}

	if (best_index != NONE)
	{
		struct path_debug_storage *path = &actor_path_debug_array[best_index];

		csmemset(path, 0, sizeof(*path));
		path->valid = TRUE;
		path->actor_index = actor_index;
		path->path_time = game_time_get();
		return path;
	}

	return NULL;
}

void ai_debug_select_encounter(long encounter_index)
{
	if (ai_debug.selected_encounter_index != encounter_index)
	{
		ai_debug.selected_encounter_index = encounter_index;
		ai_debug.firing_position_context_valid = FALSE;
		csmemset(&ai_debug.firing_position_context, 0, sizeof(ai_debug.firing_position_context));
		csmemset(ai_debug.firing_positions, 0, sizeof(ai_debug.firing_positions));
		ai_debug_select_actor(encounter_index, NONE);
	}
}

void ai_debug_sound_point_set(void)
{
	if (game_connection() == _game_connection_local)
	{
		struct observer_result const *camera = observer_get_camera(0);

		if (camera)
		{
			ai_debug.sound_point_valid = TRUE;
			ai_debug.sound_point = camera->position;
		}
	}
}

static void ai_debug_render_path_line(
	real_point3d const *start_point,
	short step_count,
	struct path_step const *steps,
	real_argb_color const *color)
{
	short step_index;

	if (step_count > 0)
	{
		render_debug_line_offset(TRUE, start_point, &steps[0].point, color, 0.1f);
	}

	for (step_index = 0; step_index < step_count; step_index++)
	{
		if (step_index > 0)
		{
			render_debug_line_offset(TRUE, &steps[step_index - 1].point, &steps[step_index].point, color, 0.1f);
		}
		render_debug_tick(TRUE, &steps[step_index].point, global_up3d, 0.02f, color);
	}
}

static void ai_debug_render_surface(
	struct structure_bsp const *structure,
	long surface_index,
	real offset,
	real_argb_color const *color)
{
	struct collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	struct collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, struct collision_surface);
	long edge_index = surface->first_edge_index;

	offset += 0.015f;

	do
	{
		struct collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, struct collision_edge);
		boolean reverse = edge->surface_indices[1] == surface_index;
		struct collision_vertex *vertex0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], struct collision_vertex);
		struct collision_vertex *vertex1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], struct collision_vertex);

		render_debug_line_offset(TRUE, &vertex0->point, &vertex1->point, color, offset);
		edge_index = edge->edge_indices[reverse];
	}
	while (edge_index != surface->first_edge_index);
}

void ai_debug_lineoffire_new(
	real_point3d const *origin,
	real_vector3d const *vector)
{
	ai_debug.lineoffire_valid = TRUE;
	ai_debug.lineoffire_success = FALSE;
	ai_debug.lineoffire_origin = *origin;
	ai_debug.lineoffire_vector = *vector;
	ai_debug.lineoffire_numpills = 0;
}

void ai_debug_lineoffire_addpill(
	real_point3d const *base,
	real_vector3d const *directedheight,
	real width,
	boolean hit)
{
	match_assert(THIS_FILE, 3843, ai_debug.lineoffire_valid);

	if (ai_debug.lineoffire_numpills < MAXIMUM_LINEOFFIRE_PILLS)
	{
		ai_debug.lineoffire_pillhit[ai_debug.lineoffire_numpills] = hit;
		ai_debug.lineoffire_pillbase[ai_debug.lineoffire_numpills] = *base;
		ai_debug.lineoffire_pilldirectedheight[ai_debug.lineoffire_numpills] = *directedheight;
		ai_debug.lineoffire_pillwidth[ai_debug.lineoffire_numpills] = width;
		ai_debug.lineoffire_numpills++;
	}
}

void ai_debug_lineoffire_success(boolean success)
{
	ai_debug.lineoffire_success = success;
}

static void point_from_axes(real_point3d const *origin, real_vector3d const *axis1, real a, real_vector3d const *axis2, real b, real_point3d *out)
{
	out->x = a * axis1->i + b * axis2->i + origin->x;
	out->y = a * axis1->j + b * axis2->j + origin->y;
	out->z = a * axis1->k + b * axis2->k + origin->z;
}

static void ai_debug_string(real_argb_color const *color, char const *string, short tab_count, short const *tab_stops)
{
	rectangle2d bounds;
	point2d cursor;

	bounds.y0 = global_ai_debug_string_position;
	bounds.x0 = 0;
	bounds.x1 = SHRT_MAX;
	bounds.y1 = SHRT_MAX;

	if (!color)
	{
		color = global_real_argb_white;
	}

	interface_set_bitmap_text_draw_mode(1, NONE, 0, 0, 5, 0);
	draw_string_set_color(color);
	draw_string_set_tab_stops(tab_stops, tab_count);
	rasterizer_draw_string(&bounds, NULL, &cursor, 0, string);
	draw_string_set_tab_stops(NULL, 0);

	global_ai_debug_string_position += bounds.y0 - cursor.y;
}

static void ai_debug_render_lineoffire(void)
{
	if (ai_debug.lineoffire_valid)
	{
		real_point3d end_point;
		long pill_index;

		end_point.x = ai_debug.lineoffire_origin.x + ai_debug.lineoffire_vector.i;
		end_point.y = ai_debug.lineoffire_origin.y + ai_debug.lineoffire_vector.j;
		end_point.z = ai_debug.lineoffire_origin.z + ai_debug.lineoffire_vector.k;
		render_debug_line(TRUE, &ai_debug.lineoffire_origin, &end_point, ai_debug.lineoffire_success ? global_real_argb_green : global_real_argb_red);

		for (pill_index = 0; pill_index < ai_debug.lineoffire_numpills; pill_index++)
		{
			render_debug_pill(TRUE, &ai_debug.lineoffire_pillbase[pill_index], &ai_debug.lineoffire_pilldirectedheight[pill_index], ai_debug.lineoffire_pillwidth[pill_index], ai_debug.lineoffire_pillhit[pill_index] ? global_real_argb_red : global_real_argb_blue);
		}
	}
}

static void ai_debug_render_ballistic_lineoffire(void)
{
	if (ai_debug.ballistic_valid)
	{
		short index;

		render_debug_point(TRUE, &ai_debug.ballistic_origin, 0.1f, global_real_argb_yellow);
		render_debug_vector(TRUE, &ai_debug.ballistic_origin, &ai_debug.ballistic_initial_velocity, 1.0f, global_real_argb_yellow);

		for (index = 0; index < ai_debug.ballistic_numpills; index++)
		{
			render_debug_pill(TRUE, &ai_debug.ballistic_pillbase[index], &ai_debug.ballistic_pilldirectedheight[index], ai_debug.ballistic_pillwidth[index], global_real_argb_blue);
		}

		for (index = 0; index < ai_debug.ballistic_numpoints - 1; index++)
		{
			real_argb_color const *color;

			if (ai_debug.ballistic_success)
			{
				color = global_real_argb_green;
			}
			else if (index == ai_debug.ballistic_numpoints - 2)
			{
				color = global_real_argb_orange;
			}
			else
			{
				color = global_real_argb_red;
			}
			render_debug_line(TRUE, &ai_debug.ballistic_points[index], &ai_debug.ballistic_points[index + 1], color);
		}
	}
}

boolean ai_debug_highlight_cluster(
	short index,
	real_argb_color const **highlight_color)
{
	static unsigned long cluster_bit_vector[16];
	static long last_encounter_index = NONE;
	static long last_time;
	boolean result = FALSE;

	if (ai_debug.render_encounter_activeregion && ai_debug.selected_encounter_index != NONE)
	{
		if (last_time != game_time_get() || last_encounter_index != ai_debug.selected_encounter_index)
		{
			encounter_compute_activation_cluster_bit_vector(ai_debug.selected_encounter_index, FALSE, 512, NULL, cluster_bit_vector);
			last_time = game_time_get();
			last_encounter_index = ai_debug.selected_encounter_index;
		}

		match_assert(THIS_FILE, 3940, highlight_color);

		if (BIT_VECTOR_TEST_FLAG(cluster_bit_vector, index))
		{
			struct encounter_datum *encounter = encounter_get(ai_debug.selected_encounter_index);

			if (encounter->active)
			{
				*highlight_color = global_real_argb_yellow;
			}
			else
			{
				*highlight_color = global_real_argb_blue;
			}
		}
		else
		{
			*highlight_color = global_real_argb_grey;
		}
		result = TRUE;
	}

	return result;
}

short ai_debug_change_render_spray(void)
{
	ai_debug.render_spray = (ai_debug.render_spray + 1) % NUMBER_OF_AI_RENDER_SPRAY_MODES;
	console_printf(FALSE, "AI line-spray: %s", ai_debug_render_spray_names[ai_debug.render_spray]);

	return ai_debug.render_spray;
}

static void ai_debug_render_spray(void)
{
	struct observer_result const *camera = observer_get_camera(0);

	if (ai_debug.render_spray > 0 && camera)
	{
		struct actor_iterator iterator;
		struct actor_datum *actor;
		real_point3d origin;
		boolean active_only = TRUE;

		switch (ai_debug.render_spray)
		{
		case 2:
			active_only = FALSE;
			break;
		}

		origin.x = camera->forward.i * 0.05f + camera->position.x;
		origin.y = camera->forward.j * 0.05f + camera->position.y;
		origin.z = camera->forward.k * 0.05f + camera->position.z;

		actor_iterator_new(&iterator, active_only);
		while (actor = actor_iterator_next(&iterator))
		{
			actor = actor_get(iterator.index);
			switch (ai_debug.render_spray)
			{
			case 1:
				render_debug_line(TRUE, &origin, &actor->input.position.head_position, actor_action_debug_color(iterator.index));
				break;
			case 2:
				render_debug_line(TRUE, &origin, &actor->input.position.head_position, actor_activation_debug_color(iterator.index));
				break;
			}
		}
	}
}

void ai_debug_lineofsight_reset(void)
{
	ai_debug.lineofsight_numpoints = 0;
	ai_debug.lineofsight_numrays = 0;
}

static short ai_debug_lineofsight_findpoint(
	real_point3d const *point,
	short cluster_index)
{
	long index;

	for (index = 0; index < ai_debug.lineofsight_numpoints; index++)
	{
		if (ai_debug.lineofsight_pointclusters[index] == cluster_index && distance_squared3d(point, &ai_debug.lineofsight_points[index]) < 0.001f * 0.001f)
		{
			break;
		}
	}

	if (index >= ai_debug.lineofsight_numpoints)
	{
		if (ai_debug.lineofsight_numpoints < MAXIMUM_LINEOFSIGHT_POINTS)
		{
			index = ai_debug.lineofsight_numpoints++;
			ai_debug.lineofsight_points[index] = *point;
			ai_debug.lineofsight_pointcounts[index] = 0;
			ai_debug.lineofsight_pointclusters[index] = cluster_index;
		}
		else
		{
			index = NONE;
			if (!ai_debug.lineofsight_overflow)
			{
				error(2, "ai_debug_lineofsight: overflowed point buffer (%d) with %d rays and counting", MAXIMUM_LINEOFSIGHT_POINTS, ai_debug.lineofsight_numrays);
				ai_debug.lineofsight_overflow = TRUE;
			}
		}
	}

	if (index != NONE)
	{
		match_assert(THIS_FILE, 4089, index <= SHORT_MAX);
		ai_debug.lineofsight_pointcounts[index]++;
	}

	return (short)index;
}

static long ai_debug_lineofsight_storeray(
	short p0_index,
	short p1_index)
{
	long index = NONE;

	if (p0_index != NONE && p1_index != NONE)
	{
		for (index = 0; index < ai_debug.lineofsight_numrays; index++)
		{
			if (ai_debug.lineofsight_rays[index][0] == p0_index && ai_debug.lineofsight_rays[index][1] == p1_index)
			{
				break;
			}
		}

		if (index >= ai_debug.lineofsight_numrays)
		{
			if (ai_debug.lineofsight_numrays < MAXIMUM_LINEOFSIGHT_RAYS)
			{
				index = ai_debug.lineofsight_numrays++;
				ai_debug.lineofsight_rays[index][0] = p0_index;
				ai_debug.lineofsight_rays[index][1] = p1_index;
				ai_debug.lineofsight_rays[index][2] = 0;
			}
			else
			{
				index = NONE;
				if (!ai_debug.lineofsight_overflow)
				{
					error(2, "ai_debug_lineofsight: overflowed ray buffer (%d) with %d points and counting", MAXIMUM_LINEOFSIGHT_RAYS, ai_debug.lineofsight_numpoints);
					ai_debug.lineofsight_overflow = TRUE;
				}
			}
		}

		if (index != NONE)
		{
			ai_debug.lineofsight_rays[index][2]++;
		}
	}

	return index;
}

static void ai_debug_render_lineofsight(void)
{
	real_argb_color const **colors[] =
	{
		&global_real_argb_black,
		&global_real_argb_blue,
		&global_real_argb_lightblue,
		&global_real_argb_cyan,
		&global_real_argb_green,
		&global_real_argb_purple,
		&global_real_argb_salmon,
		&global_real_argb_pink,
		&global_real_argb_magenta,
		&global_real_argb_red,
		&global_real_argb_orange,
		&global_real_argb_yellow,
		&global_real_argb_white
	};
	long index;

	for (index = 0; index < ai_debug.lineofsight_numpoints; index++)
	{
		long color_index;

		sprintf(temporary, "%d", ai_debug.lineofsight_pointcounts[index]);
		color_index = ai_debug.lineofsight_pointcounts[index];
		render_debug_string_at_point(TRUE, &ai_debug.lineofsight_points[index], temporary, *colors[CEILING(color_index, (long)NUMBEROF(colors) - 1)]);
	}

	for (index = 0; index < ai_debug.lineofsight_numrays; index++)
	{
		long color_index = ai_debug.lineofsight_rays[index][2];

		render_debug_line(TRUE, &ai_debug.lineofsight_points[ai_debug.lineofsight_rays[index][0]], &ai_debug.lineofsight_points[ai_debug.lineofsight_rays[index][1]], *colors[CEILING(color_index, (long)NUMBEROF(colors) - 1)]);
	}
}

char *ai_debug_describe_actor(
	long actor_index,
	long unit_index,
	boolean include_squad,
	char *buffer,
	long bufsize)
{
	char squad_string[256];
	char name_string[256];
	char const *unit_name;

	csstrcpy(squad_string, "");

	if (include_squad && actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);

		unit_index = actor->meta.unit_index;
		if (actor->meta.encounter_index == NONE)
		{
			csstrcpy(squad_string, "encounterless ");
		}
		else
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, actor->meta.squad_index, struct squad_definition);
			struct platoon_definition *platoon_definition = actor->meta.platoon_index != NONE ? TAG_BLOCK_GET_ELEMENT(&encounter_definition->platoons, actor->meta.platoon_index, struct platoon_definition) : NULL;

			if (!platoon_definition)
			{
				sprintf(squad_string, "%s/%s ", encounter_definition->name, squad_definition->name);
			}
			else
			{
				sprintf(squad_string, "%s/(%s) %s ", encounter_definition->name, platoon_definition->name, squad_definition->name);
			}
		}
	}

	unit_name = "";
	csstrcpy(name_string, "");

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_definition *definition = unit_definition_get(unit->definition_index);

		unit_name = tag_name_strip_path(definition->object.model.name);
		if (unit->object.name_index != NONE)
		{
			sprintf(name_string, " (%s)", TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, unit->object.name_index, struct scenario_object_name)->name);
		}
	}

	_snprintf(buffer, bufsize, "%s%s%s", squad_string, unit_name, name_string);

	return buffer;
}

static long ai_debug_get_this_actor(void)
{
	long actor_index = NONE;
	struct observer_result const *camera = observer_get_camera(0);

	if (camera)
	{
		long player_unit_index = NONE;
		real_vector3d vector;
		struct collision_result collision;

		if (director_get_perspective(0) == 0)
		{
			player_unit_index = player_get(local_player_get_player_index(0))->unit_index;
		}
		vector.i = camera->forward.i * 50.0f;
		vector.j = camera->forward.j * 50.0f;
		vector.k = camera->forward.k * 50.0f;

		if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_objects_bit), &camera->position, &vector, player_unit_index, &collision) &&
			collision.type == 3 &&
			collision.object_index != NONE)
		{
			struct unit_datum *unit = unit_try_and_get(collision.object_index);

			if (unit)
			{
				actor_index = unit->unit.swarm_actor_index != NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;
				if (actor_index == NONE && unit->unit.driver_object_index != NONE)
				{
					struct unit_datum *gunner = unit_get(unit->unit.driver_object_index);

					actor_index = gunner->unit.swarm_actor_index != NONE ? gunner->unit.swarm_actor_index : gunner->unit.actor_index;
				}
			}
		}
	}

	return actor_index;
}

static void ai_debug_render_aiming_validity(void)
{
	if (ai_debug.aiming_validity_actor_index != ai_debug.selected_actor_index)
	{
		ai_debug.aiming_validity_actor_index = ai_debug.selected_actor_index;
		ai_debug.aiming_validity_aiming_stored = FALSE;
		ai_debug.aiming_validity_looking_stored = FALSE;
	}

	if (ai_debug.aiming_validity_actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(ai_debug.aiming_validity_actor_index);
		struct observer_result const *camera = observer_get_camera(0);

		if (camera)
		{
			real_vector3d vector;

			vector_from_points3d(&actor->input.position.head_position, &camera->position, &vector);
			if (normalize3d(&vector) > 0.0f)
			{
				boolean valid_aim;
				boolean valid_look;

				actor_looking_test_validity(ai_debug.aiming_validity_actor_index, &vector, &valid_aim, &valid_look);
				if (valid_aim)
				{
					ai_debug.aiming_validity_aiming_stored = TRUE;
					ai_debug.aiming_validity_aiming_stored_vector = vector;
				}
				if (valid_look)
				{
					ai_debug.aiming_validity_looking_stored = TRUE;
					ai_debug.aiming_validity_looking_stored_vector = vector;
				}
				render_debug_vector(TRUE, &actor->input.position.head_position, &vector, 1.0f, global_real_argb_white);
				render_debug_vector(TRUE, &actor->input.position.head_position, &actor->input.facing_vector, 1.0f, global_real_argb_red);
			}
		}

		if (ai_debug.aiming_validity_aiming_stored)
		{
			real_point3d point;

			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &point);
			render_debug_vector(TRUE, &point, &ai_debug.aiming_validity_aiming_stored_vector, 1.0f, global_real_argb_green);
		}
		if (ai_debug.aiming_validity_looking_stored)
		{
			real_point3d point;

			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &point);
			render_debug_vector(TRUE, &point, &ai_debug.aiming_validity_looking_stored_vector, 1.0f, global_real_argb_blue);
		}
	}
}

void ai_debug_vocalize(
	char const *speech_priority_name,
	char const *vocalization_type_name)
{
	if (ai_debug.selected_actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(ai_debug.selected_actor_index);

		ai_debug.render_speech = TRUE;
		if (actor->meta.unit_index != NONE)
		{
			short priority = unit_get_speech_priority_by_name(speech_priority_name);
			short vocalization_type = dialogue_get_vocalization_type_by_name(vocalization_type_name);

			if (priority > 0 && vocalization_type != NONE)
			{
				long sound_definition_index = NONE;
				short play_type = unit_test_speech(actor->meta.unit_index, priority, TRUE, TRUE, NULL, &vocalization_type, &sound_definition_index);

				if (play_type)
				{
					struct unit_speech_item speech;

					csmemset(&speech, 0, sizeof(speech));
					speech.priority = priority;
					speech.vocalization_type = vocalization_type;
					speech.sound_definition_index = sound_definition_index;
					ai_communication_packet_new(&speech.ai);
					unit_speak(actor->meta.unit_index, play_type, &speech);
				}
			}
		}
	}
}

static void ai_debug_speech_update(void)
{
	if (ai_debug.speak_active && ai_debug.speaking_unit_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(ai_debug.speaking_unit_index);

		if (unit && !TEST_FLAG(unit->object.damage_flags, 2))
		{
			if (unit->unit.speech.current.priority)
			{
				return;
			}
			if (ai_debug.speak_delay_timer > 0)
			{
				if (--ai_debug.speak_delay_timer > 0)
				{
					return;
				}
			}

			if (ai_debug.vocalization_type >= 0 && ai_debug.vocalization_type < NUMBER_OF_VOCALIZATION_TYPES)
			{
				char const *name;
				short vocalization_type = ai_debug.vocalization_type;
				long sound_definition_index = NONE;
				short play_type = unit_test_speech(ai_debug.speaking_unit_index, _unit_speech_talk, FALSE, FALSE, NULL, &vocalization_type, &sound_definition_index);

				if (play_type >= 2)
				{
					struct unit_speech_item speech;

					csmemset(&speech, 0, sizeof(speech));
					speech.vocalization_type = vocalization_type;
					speech.sound_definition_index = sound_definition_index;
					speech.priority = _unit_speech_communicate;
					speech.pause_time = 15;
					ai_communication_packet_new(&speech.ai);
					unit_speak(ai_debug.speaking_unit_index, play_type, &speech);
				}

				if (play_type >= 2 && sound_definition_index != NONE)
				{
					char const *path;

					name = tag_get_name(sound_definition_index);
					path = strstr(name, "conditional");
					if (path)
					{
						path = strchr(path, '\\');
						if (path)
						{
							path++;
							if (path)
							{
								name = path;
							}
						}
					}
				}
				else
				{
					name = "<none>";
				}

				console_printf(FALSE, "%s: %s", dialogue_get_vocalization_name(ai_debug.vocalization_type, FALSE), name);

				if (ai_debug.speak_list)
				{
					ai_debug.speak_delay_timer = 15;
					do
					{
						ai_debug.vocalization_type++;
						if (csstrcmp(dialogue_get_vocalization_name(ai_debug.vocalization_type, FALSE), "unused"))
						{
							break;
						}
						if (!ai_debug.speak_list_skip_unused)
						{
							ai_debug.vocalization_type = NONE;
							break;
						}
					}
					while (ai_debug.vocalization_type < NUMBER_OF_VOCALIZATION_TYPES);
				}
				else
				{
					ai_debug.vocalization_type = NONE;
				}
			}

			if (ai_debug.vocalization_type >= 0 && ai_debug.vocalization_type < NUMBER_OF_VOCALIZATION_TYPES)
			{
				return;
			}
			console_printf(FALSE, "speech done");
		}

		ai_debug.speak_active = FALSE;
	}
}

void ai_debug_speak(char const *vocalization_type_name)
{
	if (ai_debug.selected_actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(ai_debug.selected_actor_index);
		short vocalization_type = dialogue_get_vocalization_type_by_name(vocalization_type_name);

		if (actor->meta.unit_index != NONE && vocalization_type != NONE)
		{
			ai_debug.render_speech = TRUE;
			ai_debug.speak_active = TRUE;
			ai_debug.speak_delay_timer = 0;
			ai_debug.speak_list = FALSE;
			ai_debug.speaking_unit_index = actor->meta.unit_index;
			ai_debug.vocalization_type = vocalization_type;
		}
	}
}

void ai_debug_speak_list(char const *name)
{
	if (ai_debug.selected_actor_index != NONE)
	{
		struct speak_list lists[] =
		{
			{ "all", 0, TRUE },
			{ "idle", 0, FALSE },
			{ "involuntary", 6, FALSE },
			{ "hurting people", 21, FALSE },
			{ "being hurt", 29, FALSE },
			{ "killing people", 49, FALSE },
			{ "player kill comments", 80, FALSE },
			{ "friends dying", 96, FALSE },
			{ "shouting", 108, FALSE },
			{ "group communication", 123, FALSE },
			{ "actions", 148, FALSE },
			{ "exclamations", 177, FALSE },
			{ "post-combat actions", 188, FALSE },
			{ "post-combat chatter", 197, FALSE },
			{ NULL, NONE, FALSE }
		};
		struct actor_datum *actor = actor_get(ai_debug.selected_actor_index);
		struct speak_list *list;

		for (list = lists; list->name; list++)
		{
			if (!_stricmp(list->name, name))
			{
				break;
			}
		}

		if (!list->name)
		{
			console_printf(FALSE, "ai_speak_list: couldn't find the list '%s'... here are the known lists:", name);
			for (list = lists; list->name; list++)
			{
				console_printf(FALSE, "    %s", list->name);
			}
		}
		else if (actor->meta.unit_index != NONE && list->vocalization_type != NONE)
		{
			ai_debug.render_speech = TRUE;
			ai_debug.speak_active = TRUE;
			ai_debug.speak_delay_timer = 0;
			ai_debug.speak_list = TRUE;
			ai_debug.speak_list_skip_unused = list->skip_unused;
			ai_debug.speaking_unit_index = actor->meta.unit_index;
			ai_debug.vocalization_type = list->vocalization_type;
		}
	}
}

static void ai_debug_communication_toggle_bits(
	long name_count,
	char const **names,
	unsigned long *flags,
	unsigned long vector_size,
	short (*lookup)(char const *name))
{
	unsigned long vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_VOCALIZATION_TYPE_BITS)];
	short clear_count = 0;
	short set_count = 0;
	long name_index;
	long bit_index;

	match_assert(THIS_FILE, 4813, lookup);
	match_assert(THIS_FILE, 4814, vector_size <= 2048);

	csmemset(vector, 0, BIT_VECTOR_SIZE_IN_BYTES(vector_size));

	for (name_index = 0; name_index < name_count; name_index++)
	{
		short comm_type = lookup(names[name_index]);

		if (comm_type != NONE)
		{
			match_assert(THIS_FILE, 4823, (comm_type >= 0) && (comm_type < vector_size));
			vector[comm_type >> LONG_BITS_BITS] |= FLAG(comm_type & (LONG_BITS - 1));
		}
		else if (!csstrcmp(names[name_index], "all"))
		{
			csmemset(vector, NONE, BIT_VECTOR_SIZE_IN_BYTES(vector_size));
		}
	}

	for (bit_index = 0; bit_index < vector_size; bit_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(vector, bit_index))
		{
			if (BIT_VECTOR_TEST_FLAG(flags, bit_index))
			{
				clear_count++;
			}
			else
			{
				set_count++;
			}
		}
	}

	if (set_count)
	{
		bit_vector_or((short)vector_size, vector, flags, flags);
		console_printf(FALSE, "set %d flags", set_count);
	}
	else if (clear_count)
	{
		bit_vector_not((short)vector_size, vector, vector);
		bit_vector_and((short)vector_size, vector, flags, flags);
		console_printf(FALSE, "cleared %d flags", clear_count);
	}
}

void ai_debug_communication_suppress(long name_count, char const **names)
{
	ai_debug_communication_toggle_bits(name_count, names, ai_debug.communication_suppress_flags, NUMBER_OF_AI_COMMUNICATION_TYPES, ai_communication_get_type_by_name);
}

void ai_debug_communication_ignore(long name_count, char const **names)
{
	ai_debug_communication_toggle_bits(name_count, names, ai_debug.communication_ignore_flags, NUMBER_OF_AI_COMMUNICATION_TYPES, ai_communication_get_type_by_name);
}

void ai_debug_communication_focus(long name_count, char const **names)
{
	ai_debug_communication_toggle_bits(name_count, names, ai_debug.vocalization_focus_flags, NUMBER_OF_VOCALIZATION_TYPES, dialogue_get_vocalization_type_by_name);
}

void ai_debug_idle_look_clear(long actor_index)
{
	ai_debug.idle_look_valid = actor_index != NONE;
	ai_debug.prop_idle_actor_index = actor_index;
	ai_debug.prop_idle_look_count = 0;
}

void ai_debug_idle_look_addprop(long prop_index, real distance)
{
	match_assert(THIS_FILE, 4907, ai_debug.idle_look_valid);

	if (ai_debug.prop_idle_look_count < MAXIMUM_IDLE_LOOK_PROPS)
	{
		ai_debug.prop_idle_look_indices[ai_debug.prop_idle_look_count] = prop_index;
		ai_debug.prop_idle_look_distances[ai_debug.prop_idle_look_count] = distance;
		ai_debug.prop_idle_look_count++;
	}
}

static void ai_debug_render_idle_look(void)
{
	if (ai_debug.idle_look_valid)
	{
		struct actor_datum *actor = datum_try_and_get(actor_data, ai_debug.prop_idle_actor_index);

		if (actor)
		{
			short index;

			for (index = 0; index < ai_debug.prop_idle_look_count; index++)
			{
				struct prop_datum *prop = datum_try_and_get(prop_data, ai_debug.prop_idle_look_indices[index]);

				if (prop)
				{
					real_point3d point;
					real_argb_color const *color;

					point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &point);
					point_from_line3d(&point, &prop->actor_to_prop, 0.9f, &point);
					if (actor->control.idle_major_active &&
						actor->control.idle_major_direction.type == 1 &&
						actor->control.idle_major_direction.prop_index == ai_debug.prop_idle_look_indices[index])
					{
						color = global_real_argb_yellow;
					}
					else
					{
						color = global_real_argb_white;
					}
					render_debug_string_at_point(TRUE, &point, csprintf(temporary, "%.2f", ai_debug.prop_idle_look_distances[index]), color);
				}
			}
		}
	}
}

static void ai_debug_render_spatial_effects(void)
{
	long time = game_time_get();
	short index;

	for (index = ai_globals->spatial_effects_first_index; index != ai_globals->spatial_effects_last_index; index = (short)((index + 1) & 31))
	{
		struct ai_spatial_effect *effect = &ai_globals->spatial_effects[index];

		if (effect->type != NONE)
		{
			real_argb_color const *color = global_real_argb_white;
			real_argb_color const **colors[] =
			{
				&global_real_argb_blue,
				&global_real_argb_yellow,
				&global_real_argb_red
			};
			real_point3d point;

			if (effect->type >= 0 && effect->type < NUMBEROF(colors))
			{
				color = *colors[effect->type];
			}
			render_debug_sphere(TRUE, &effect->position, 0.2f, color);
			point_from_line3d(&effect->position, global_up3d, 0.3f, &point);
			render_debug_string_at_point(TRUE, &point, csprintf(temporary, "c%d t%d", effect->count, time - effect->last_tick), color);
		}
	}
}

static void ai_debug_update_metering(void)
{
	short index;

	for (index = 0; index < MAXIMUM_NUMBER_OF_AI_METERS; index++)
	{
		struct ai_meter_definition *definition = &global_ai_debug_meter_definitions[index];
		struct ai_meter *meter = &ai_debug.meters[index];

		match_assert(THIS_FILE, 5086, definition->meter_id == index);

		if (definition->update)
		{
			meter->current_count = definition->update();
		}

		meter->last_count = meter->current_count;
		meter->current_count = 0;

		match_assert(THIS_FILE, 5097, (meter->history_next_index >= 0) && (meter->history_next_index < AI_DEBUG_METER_HISTORY_TICKS));

		if (meter->history_next_index < meter->history_max_index)
		{
			meter->average_total -= meter->history_count[meter->history_next_index];
		}

		meter->history_count[meter->history_next_index] = meter->last_count;
		meter->history_next_index++;
		meter->history_max_index = MAX(meter->history_max_index, meter->history_next_index);
		meter->history_next_index %= AI_DEBUG_METER_HISTORY_TICKS;
		meter->average_count = meter->average_total / (real)meter->history_max_index;
	}
}

static short ai_debug_meter_encounter(void)
{
	return encounter_data->actual_count;
}

static short ai_debug_meter_actor(void)
{
	return actor_data->actual_count;
}

static short ai_debug_meter_actor_swarm(void)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;
	short count = 0;

	actor_iterator_new(&iterator, FALSE);

	while (actor = actor_iterator_next(&iterator))
	{
		if (actor->meta.swarm)
		{
			count++;
		}
	}

	return count;
}

static short ai_debug_meter_prop(void)
{
	return prop_data->actual_count;
}

static short ai_debug_meter_swarm(void)
{
	return swarm_data->actual_count;
}

static short ai_debug_meter_swarm_component(void)
{
	return swarm_component_data->actual_count;
}

static void ai_debug_show_sound_distance(void)
{
	struct observer_result const *camera = observer_get_camera(0);

	if (camera)
	{
		struct location sound_location;
		struct location camera_location;
		char buffer[512];
		boolean obstructed = FALSE;
		real distance;

		if (!ai_debug.sound_point_valid)
		{
			ai_debug.sound_point = camera->position;
			ai_debug.sound_point_valid = TRUE;
		}

		scenario_location_from_point(&sound_location, &ai_debug.sound_point);
		scenario_location_from_point(&camera_location, &camera->position);
		distance = distance3d(&camera->position, &ai_debug.sound_point);

		if (sound_location.cluster_index != NONE && camera_location.cluster_index != NONE)
		{
			byte encoded_distance = structure_bsp_get_cluster_encoded_sound_distance(global_structure_bsp_get(), sound_location.cluster_index, camera_location.cluster_index);

			distance = (encoded_distance & ~0x80) * 256.0f / 127.0f;
			obstructed = (encoded_distance & 0x80) != 0;
		}

		sprintf(buffer, "sound dist: %.1f", distance);
		if (distance != -1.0f && !obstructed)
		{
			csstrcat(buffer, csprintf(temporary, ", %.1f", -1.0f));
		}
		else
		{
			csstrcat(buffer, ", NONE");
		}

		if (sound_location.cluster_index == NONE)
		{
			csstrcat(buffer, " (NONE");
		}
		else
		{
			csstrcat(buffer, csprintf(temporary, " (%d", sound_location.cluster_index));
		}
		if (camera_location.cluster_index == NONE)
		{
			csstrcat(buffer, ", NONE)");
		}
		else
		{
			csstrcat(buffer, csprintf(temporary, ", %d)", camera_location.cluster_index));
		}

		ai_debug_string(global_real_argb_blue, buffer, 0, NULL);
		render_debug_point(TRUE, &ai_debug.sound_point, 0.1f, global_real_argb_blue);
		render_debug_line(TRUE, &ai_debug.sound_point, &camera->position, global_real_argb_blue);
	}
}

static void ai_debug_show_stats(void)
{
	short tab_stops[2] = { 150, 300 };

	ai_debug_string(global_real_argb_white, csprintf(temporary, "encounters %d/%d|tactors %d/%d/%d|tprops %d/%d",
		ai_debug.meters[1].last_count,
		ai_debug.meters[0].last_count,
		ai_debug.meters[5].last_count,
		ai_debug.meters[4].last_count,
		ai_debug.meters[2].last_count,
		ai_debug.meters[6].last_count,
		MAXIMUM_NUMBER_OF_PROPS), 2, tab_stops);
}

static void ai_debug_show_swarms(void)
{
	short tab_stops[1] = { 150 };

	ai_debug_string(global_real_argb_white, csprintf(temporary, "swarms %d/%d/%d|tcomponents %d/%d",
		ai_debug.meters[16].last_count,
		ai_debug.meters[3].last_count,
		MAXIMUM_NUMBER_OF_ACTIVE_SWARMS,
		ai_debug.meters[17].last_count,
		MAXIMUM_NUMBER_OF_SWARM_COMPONENTS), 1, tab_stops);
}

static void ai_debug_show_prop_types(void)
{
	short tab_stops[3] = { 150, 300, 450 };

	ai_debug_string(global_real_argb_white, csprintf(temporary, "props a/o/u:|tenemy %d/%d/%d|tfriend %d/%d/%d|tdead %d/%d/%d",
		ai_debug.meters[10].last_count,
		ai_debug.meters[11].last_count,
		ai_debug.meters[12].last_count,
		ai_debug.meters[13].last_count,
		ai_debug.meters[14].last_count,
		ai_debug.meters[15].last_count,
		ai_debug.meters[7].last_count,
		ai_debug.meters[8].last_count,
		ai_debug.meters[9].last_count), 3, tab_stops);
}

static void ai_debug_show_line_of_sight(void)
{
	short tab_stops[3] = { 150, 300, 450 };

	ai_debug_string(global_real_argb_white, csprintf(temporary, "collisions %d|tlineofsight %d|tlineoffire %d|tfiringpoint %d",
		ai_debug.meters[18].last_count,
		ai_debug.meters[19].last_count,
		ai_debug.meters[20].last_count,
		ai_debug.meters[24].last_count), 3, tab_stops);
}

static void ai_debug_show_paths(void)
{
	short tab_stops[3] = { 150, 300, 450 };

	ai_debug_string(global_real_argb_white, csprintf(temporary, "path_flood %d|tpath_find %d|taction_change %d",
		ai_debug.meters[21].last_count,
		ai_debug.meters[22].last_count,
		ai_debug.meters[23].last_count), 3, tab_stops);
}

void ai_debug_update(void)
{
	if (ai_debug.render_lineofsight)
	{
		ai_debug_lineofsight_reset();
	}

	if (ai_debug.path_enable)
	{
		if (!ai_debug.path_start_freeze)
		{
			long unit_index = player_control_get_unit_index(0);

			if (unit_index != NONE && object_try_and_get_and_verify_type(unit_index, _object_mask_biped))
			{
				real_point3d point;
				long surface_index = biped_find_pathfinding_surface_index(unit_index, &point);

				if (surface_index != NONE)
				{
					ai_debug.path_start_point = point;
					ai_debug.path_start_surface_index = surface_index;
					ai_debug.path_start_unit_index = unit_index;
					ai_debug.path_start_valid = TRUE;
				}
			}
		}

		if (!ai_debug.path_end_freeze)
		{
			struct observer_result const *camera = observer_get_camera(0);

			if (camera)
			{
				real_vector3d vector;
				struct collision_result collision;

				ai_debug.meters[_ai_meter_collision_vector].current_count++;
				vector.i = global_down3d->i * 1000.0f;
				vector.j = global_down3d->j * 1000.0f;
				vector.k = global_down3d->k * 1000.0f;

				if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit), &camera->position, &vector, NONE, &collision))
				{
					ai_debug.path_destination.point = collision.point;
					ai_debug.path_destination_valid = TRUE;
					ai_debug.path_destination.surface_index = collision.surface_index;
					ai_debug.path_destination.target_radius = 0.0f;
				}
			}
		}

		if (ai_debug.path_start_valid)
		{
			struct path_input input;

			path_input_new(&input, 0.2f, FALSE, ai_debug.path_start_unit_index);
			path_input_set_start(&input, &ai_debug.path_start_point, ai_debug.path_start_surface_index);
			if (ai_debug.path_maximum_radius > 0.0f)
			{
				path_input_set_search_bounds(&input, ai_debug.path_maximum_radius);
			}

			if (ai_debug.path_attractor)
			{
				long unit_index = player_control_get_unit_index(0);

				if (unit_index != NONE)
				{
					real_point3d origin;
					real weight;
					real radius;

					object_get_and_verify_type(unit_index, _object_mask_unit);
					object_get_origin(unit_index, &origin);
					weight = ai_debug.path_attractor_weight == 0.0f ? 20.0f : ai_debug.path_attractor_weight;
					radius = ai_debug.path_attractor_radius == 0.0f ? 8.0f : ai_debug.path_attractor_radius;
					path_input_set_attractor(&input, &origin, radius, weight);
				}
			}

			path_state_new(&input, &ai_debug.path_state, &ai_debug.path_debug);
			if (ai_debug.path_destination_valid && !ai_debug.path_flood)
			{
				path_state_destination(&ai_debug.path_state, &ai_debug.path_destination.point, ai_debug.path_destination.surface_index, ai_debug.path_accept_radius);
			}
			path_state_find(&ai_debug.path_state);
			if (ai_debug.path_destination_valid && ai_debug.path_flood)
			{
				path_state_destination(&ai_debug.path_state, &ai_debug.path_destination.point, ai_debug.path_destination.surface_index, ai_debug.path_accept_radius);
			}
			path_state_build_path(&ai_debug.path_state, &ai_debug.path);
			ai_debug.path_state_valid = TRUE;
			ai_debug.path_debug.valid = TRUE;
			ai_debug.path_debug.path_time = game_time_get();
			ai_debug.path_debug.actor_index = NONE;
		}
	}

	if (ai_debug.fix_defending_guard_firing_positions && game_in_editor())
	{
		struct scenario *scenario = global_scenario_get();
		long squad_count = 0;
		short encounter_index;

		for (encounter_index = 0; encounter_index < scenario->ai_encounters.count; encounter_index++)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, encounter_index, struct encounter_definition);
			short squad_index;

			for (squad_index = 0; squad_index < encounter_definition->squads.count; squad_index++)
			{
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);
				short state;

				for (state = 6; state > 2; state--)
				{
					squad_definition->firing_position_groups[state] = squad_definition->firing_position_groups[state - 1];
				}
				squad_definition->firing_position_groups[2] = squad_definition->firing_position_groups[0];
				squad_count++;
			}
		}

		console_printf(FALSE, "updated all %d squads' guard positions. glory!", squad_count);
		ai_debug.fix_defending_guard_firing_positions = FALSE;
	}

	if (ai_debug.fix_actor_variants && game_in_editor())
	{
		struct scenario *scenario = global_scenario_get();
		long location_count = 0;
		short encounter_index;

		for (encounter_index = 0; encounter_index < scenario->ai_encounters.count; encounter_index++)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, encounter_index, struct encounter_definition);
			short squad_index;

			for (squad_index = 0; squad_index < encounter_definition->squads.count; squad_index++)
			{
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);
				short location_index;

				for (location_index = 0; location_index < squad_definition->starting_locations.count; location_index++)
				{
					struct actor_starting_location_definition *location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, location_index, struct actor_starting_location_definition);

					location->actor_palette_index = NONE;
					location_count++;
				}
			}
		}

		console_printf(FALSE, "reset the actor variant in all %d starting locations. glory!", location_count);
		ai_debug.fix_actor_variants = FALSE;
	}

	ai_debug_speech_update();
	ai_debug_update_metering();
}

void ai_debug_change_selected_encounter(boolean search_forwards)
{
	long encounter_index = search_forwards ?
		data_next_index(encounter_data, ai_debug.selected_encounter_index) :
		data_prev_index(encounter_data, ai_debug.selected_encounter_index);
	struct encounter_datum *encounter = datum_try_and_get(encounter_data, encounter_index);

	if (!encounter)
	{
		console_printf(FALSE, "no more encounters");
		ai_debug_select_encounter(NONE);
	}
	else
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
		char description[256];
		char bsp_string[256];

		if (TEST_FLAG(encounter_definition->flags, 5))
		{
			csstrcpy(description, "3d-positions");
		}
		else
		{
			if (encounter_definition->manual_structure_bsp_reference_index == NONE)
			{
				csstrcpy(bsp_string, "NONE");
			}
			else
			{
				sprintf(bsp_string, "%d", encounter_definition->manual_structure_bsp_reference_index);
			}
			sprintf(description, "%s-bsp %s", TEST_FLAG(encounter_definition->flags, 6) ? "manual" : "auto", bsp_string);
		}

		console_printf(FALSE, "encounter %s [%s %s] (%d actors)", encounter_definition->name, encounter->active ? "active" : "inactive", description, encounter->current_count);
		ai_debug_select_encounter(encounter_index);
	}
}

void ai_debug_teleport_to(long encounter_index)
{
	if (encounter_index != NONE)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);

		if (encounter_definition->player_starting_locations.count > 0)
		{
			struct data_iterator iterator;
			struct player_datum *player;
			short index = 0;

			data_iterator_new(&iterator, player_data);
			while ((player = data_iterator_next(&iterator)) != NULL)
			{
				if (player->unit_index != NONE)
				{
					struct scenario_player *location = TAG_BLOCK_GET_ELEMENT(&encounter_definition->player_starting_locations, index % encounter_definition->player_starting_locations.count, struct scenario_player);
					real_vector3d forward;

					forward.i = (real)cos(location->facing);
					forward.j = (real)sin(location->facing);
					forward.k = 0.0f;
					object_set_position(player->unit_index, &location->position, &forward, NULL);
					index++;
				}
			}
		}
	}
}

void ai_debug_select_actor(
	long encounter_index,
	long actor_index)
{
	if (ai_debug.selected_encounter_index != encounter_index || ai_debug.selected_actor_index != actor_index)
	{
		short position_index;

		ai_debug_select_encounter(encounter_index);
		ai_debug.selected_actor_index = actor_index;
		ai_debug.firing_position_context_valid = FALSE;
		for (position_index = 0; position_index < MAXIMUM_DEBUG_FIRING_POSITIONS; position_index++)
		{
			ai_debug.firing_positions[position_index].evaluated = FALSE;
		}
		ai_debug_idle_look_clear(actor_index);
	}
}

static void ai_debug_drawstack_setup(real_point3d const *drawstack_base)
{
	struct observer_result const *camera = observer_get_camera(0);

	global_ai_debug_drawstack_last_position = *drawstack_base;
	global_ai_debug_drawstack_next_position = global_ai_debug_drawstack_last_position;

	if (camera)
	{
		real_vector3d vector;

		vector_from_points3d(&global_ai_debug_drawstack_last_position, &camera->position, &vector);
		global_ai_debug_drawstack_height = magnitude3d(&vector) * 0.025f;
	}
	else
	{
		global_ai_debug_drawstack_height = 0.05f;
	}
}

static real_point3d *ai_debug_drawstack(void)
{
	global_ai_debug_drawstack_last_position = global_ai_debug_drawstack_next_position;
	point_from_line3d(&global_ai_debug_drawstack_last_position, global_up3d, global_ai_debug_drawstack_height, &global_ai_debug_drawstack_next_position);
	return &global_ai_debug_drawstack_last_position;
}

static void ai_debug_render_path_node(
	struct structure_bsp const *structure,
	struct path_state const *state,
	struct path_node const *node,
	struct path_node const *child_node,
	real_point3d const *child_point,
	real_argb_color const *path_color,
	real_argb_color const *polygon_color,
	real_argb_color const *cost_color,
	real_argb_color const *attractor_distance_color,
	real_argb_color const *attractor_weight_color,
	real_argb_color const *closest_color)
{
	struct observer_result const *camera = observer_get_camera(0);
	real_point3d midpoint;
	real height;

	midpoint3d(child_point, &node->entry_point, &midpoint);
	point_from_line3d(&midpoint, global_up3d, 0.1f, &midpoint);
	if (camera)
	{
		real_vector3d vector;

		vector_from_points3d(&midpoint, &camera->position, &vector);
		height = magnitude3d(&vector) * 0.025f;
	}
	else
	{
		height = 0.05f;
	}

	if (path_color)
	{
		render_debug_line_offset(TRUE, &node->entry_point, child_point, path_color, 0.03f);
		render_debug_tick(TRUE, &node->entry_point, global_up3d, 0.02f, path_color);
		if (!child_node)
		{
			render_debug_tick(TRUE, child_point, global_up3d, 0.02f, path_color);
		}
	}

	if (polygon_color)
	{
		ai_debug_render_surface(structure, node->surface_index, 0.0f, polygon_color);
	}

	if (cost_color)
	{
		render_debug_string_at_point(TRUE, &midpoint, csprintf(temporary, "%.1f", node->linear_distance_to_entry_point), cost_color);
		point_from_line3d(&midpoint, global_up3d, height, &midpoint);
	}

	if (closest_color && node->closest_distance < 3.402823466e+38f)
	{
		real_point3d point = node->closest_point;
		real point_height;

		if (camera)
		{
			real_vector3d vector;

			vector_from_points3d(&point, &camera->position, &vector);
			point_height = magnitude3d(&vector) * 0.025f;
		}
		else
		{
			point_height = 0.05f;
		}
		render_debug_point(TRUE, &node->closest_point, 0.15f, closest_color);
		point_from_line3d(&point, global_up3d, point_height + 0.15f, &point);
		render_debug_string_at_point(TRUE, &point, csprintf(temporary, "%.1f", node->closest_distance), closest_color);
	}

	if (state && state->input.attractor_valid)
	{
		real distance = 3.402823466e+38f;
		real weight = path_attractor_weight(state, &node->entry_point, child_point, &distance);

		if (attractor_distance_color)
		{
			render_debug_string_at_point(TRUE, &midpoint, csprintf(temporary, "%.1f", distance), global_real_argb_yellow);
			point_from_line3d(&midpoint, global_up3d, height, &midpoint);
		}
		if (attractor_weight_color && weight > 0.0f)
		{
			render_debug_string_at_point(TRUE, &midpoint, csprintf(temporary, "%.1f", state->input.attractor_weight), global_real_argb_red);
		}
	}
}

static void ai_debug_highlight_unit(
	long unit_index,
	boolean render_exclusive,
	real_argb_color const *color)
{
	struct unit_datum *unit = object_try_and_get_and_verify_type(unit_index, _object_mask_biped);

	if (unit)
	{
		struct unit_datum *vehicle = unit_try_and_get(unit->object.parent_object_index);
		real_point3d center;
		real radius;
		real height;

		if (vehicle && vehicle->unit.driver_object_index == unit_index)
		{
			object_get_bounding_sphere(unit->object.parent_object_index, &center, &radius);
			height = 0.0f;
		}
		else
		{
			biped_get_physics_pill(unit_index, &center, &height, &radius);
		}

		if (render_exclusive && height > 0.0f)
		{
			real_vector3d vector;

			set_real_vector3d(&vector, 0.0f, 0.0f, height);
			render_debug_pill(TRUE, &center, &vector, radius, color);
		}
		else
		{
			render_debug_sphere(TRUE, &center, radius * 0.75f, color);
		}

		if (render_exclusive)
		{
			render_debug_point(TRUE, &center, radius * 1.8f, color);
		}
	}
}

void ai_debug_lineofsight(
	real_point3d const *p0,
	short p0_cluster_index,
	real_point3d const *p1,
	short p1_cluster_index)
{
	ai_debug_lineofsight_storeray(ai_debug_lineofsight_findpoint(p0, p0_cluster_index), ai_debug_lineofsight_findpoint(p1, p1_cluster_index));
}

static void ai_debug_select_this_actor(void)
{
	long actor_index = ai_debug_get_this_actor();

	if (actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);

		ai_debug_describe_actor(actor_index, NONE, TRUE, temporary, sizeof(temporary));
		console_printf(FALSE, "selected %s", temporary);
		ai_debug_select_actor(actor->meta.encounter_index, actor_index);
	}
	else
	{
		ai_debug_select_actor(NONE, NONE);
	}

	ai_debug.select_this_actor = FALSE;
}

static void ai_debug_render_speech(void)
{
	struct object_iterator iterator;
	struct unit_datum *unit;

	object_iterator_new(&iterator, _object_mask_unit, 0);

	while ((unit = object_iterator_next(&iterator)) != NULL)
	{
		real_point3d head_position;
		real_point3d point;

		unit_get_head_position(iterator.index, &head_position);
		point_from_line3d(&head_position, global_up3d, 0.1f, &point);
		ai_debug_drawstack_setup(&point);

		if (ai_debug.render_dialogue_variants)
		{
			struct unit_definition *definition = unit_definition_get(unit->definition_index);

			if (definition->unit.dialogue_variants.count > 0)
			{
				char const *name = "<none>";
				short variant_number = NONE;
				short variant_index;

				for (variant_index = 0; variant_index < definition->unit.dialogue_variants.count; variant_index++)
				{
					struct dialogue_variant_definition *variant = TAG_BLOCK_GET_ELEMENT(&definition->unit.dialogue_variants, variant_index, struct dialogue_variant_definition);

					if (variant->dialogue_variant.index == unit->unit.dialogue_index)
					{
						variant_number = variant->variant_number;
						break;
					}
				}

				if (unit->unit.dialogue_index != NONE)
				{
					name = tag_name_strip_path(tag_get_name(unit->unit.dialogue_index));
				}

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "variant %d dialogue %d %s", unit->object.variant_number, variant_number, name), global_real_argb_pink);
			}
		}

		if (ai_debug.render_speech)
		{
			if (unit->unit.speech.current.priority > 0)
			{
				char const *sound_name = unit->unit.speech.current.sound_definition_index == NONE ? "NONE" : tag_name_strip_path(tag_get_name(unit->unit.speech.current.sound_definition_index));
				char const *vocalization_name = unit->unit.speech.current.vocalization_type == NONE ? "NONE" : dialogue_get_vocalization_name(unit->unit.speech.current.vocalization_type, FALSE);

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%s %s %s (%d %d)", unit_get_speech_priority_name(unit->unit.speech.current.priority), vocalization_name, sound_name, unit->unit.speech.sound_timer, unit->unit.speech.post_delay_timer), global_real_argb_white);
			}
			if (unit->unit.speech.queued.priority > 0)
			{
				char const *sound_name = unit->unit.speech.queued.sound_definition_index == NONE ? "NONE" : tag_name_strip_path(tag_get_name(unit->unit.speech.queued.sound_definition_index));
				char const *vocalization_name = unit->unit.speech.queued.vocalization_type == NONE ? "NONE" : dialogue_get_vocalization_name(unit->unit.speech.queued.vocalization_type, FALSE);

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%s %s %s", unit_get_speech_priority_name(unit->unit.speech.queued.priority), vocalization_name, sound_name), global_real_argb_yellow);
			}
		}

		if (ai_debug.print_speech && !ai_debug.render_speech)
		{
			short priority = unit->unit.speech.current.priority;

			if (priority > 0)
			{
				char buffer[512];
				real_argb_color const *color;

				switch (priority)
				{
				case _unit_speech_pain:
				case _unit_speech_involuntary:
				case _unit_speech_death:
					color = global_real_argb_red;
					break;
				case _unit_speech_scripted:
					color = global_real_argb_blue;
					break;
				default:
					color = global_real_argb_white;
					break;
				}

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), unit_describe_speech(iterator.index, FALSE, sizeof(buffer), buffer), color);
			}
		}
	}
}

static void ai_debug_render_vehicles_enterable(void)
{
	short index;

	for (index = 0; index < ai_globals->enterable_vehicle_count; index++)
	{
		struct ai_vehicle_enterable *enterable = &ai_globals->enterable_vehicles[index];

		if (unit_try_and_get(enterable->vehicle_index))
		{
			real_point3d origin;

			object_get_origin(enterable->vehicle_index, &origin);
			point_from_line3d(&origin, global_up3d, 0.5f, &origin);
			ai_debug_drawstack_setup(&origin);
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "enterable: dist %.1f", enterable->radius), global_real_argb_pink);

			if (enterable->team_bitmask)
			{
				char const *team_names[] =
				{
					"default",
					"player",
					"human",
					"covenant",
					"flood",
					"sentinel",
					"unused6",
					"unused7",
					"unused8",
					"unused9"
				};
				short team_index;

				sprintf(temporary, "teams:");
				for (team_index = 0; team_index < NUMBEROF(team_names); team_index++)
				{
					if (TEST_FLAG(enterable->team_bitmask, team_index))
					{
						csstrcat(temporary, " ");
						csstrcat(temporary, team_names[team_index]);
					}
				}
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_pink);
			}

			if (enterable->actor_type_bitmask)
			{
				char const *actor_type_names[] =
				{
					"elite",
					"jackal",
					"grunt",
					"hunter",
					"engineer",
					"assassin",
					"player",
					"marine",
					"crew",
					"combat form",
					"infection form",
					"carrier form",
					"monitor",
					"sentinel",
					"none",
					"mounted weapon"
				};
				short type_index;

				sprintf(temporary, "actor types:");
				for (type_index = 0; type_index < NUMBEROF(actor_type_names); type_index++)
				{
					if (TEST_FLAG(enterable->actor_type_bitmask, type_index))
					{
						csstrcat(temporary, " ");
						csstrcat(temporary, actor_type_names[type_index]);
					}
				}
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_pink);
			}

			if (enterable->ai_indices_count > 0)
			{
				short ai_index;

				sprintf(temporary, "actors:");
				for (ai_index = 0; ai_index < enterable->ai_indices_count; ai_index++)
				{
					char string[256];

					ai_index_to_string(enterable->ai_indices[ai_index], global_scenario_get(), string, sizeof(string));
					csstrcat(temporary, " ");
					csstrcat(temporary, string);
				}
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_pink);
			}
		}
	}
}

void ai_debug_initialize_for_new_map(void)
{
	long encounter_index = encounter_get_by_name(ai_debug.selected_encounter_name);

	csmemset(actor_debug_array, 0, MAXIMUM_ACTOR_DEBUG_INFOS * sizeof(struct actor_debug_info));
	csmemset(ai_debug.meters, 0, sizeof(ai_debug.meters));
	ai_debug_select_actor(encounter_index, NONE);
}

void ai_debug_change_selected_actor(boolean search_forwards)
{
	struct encounter_datum *encounter = datum_try_and_get(encounter_data, ai_debug.selected_encounter_index);

	if (!encounter)
	{
		console_printf(FALSE, "no encounter selected (use F2/F3)");
		ai_debug_select_actor(NONE, NONE);
	}
	else
	{
		struct encounter_actor_iterator iterator;
		struct actor_datum *actor;
		short count = 0;

		encounter_actor_iterator_new(&iterator, ai_debug.selected_encounter_index);
		if (ai_debug.selected_actor_index != NONE)
		{
			while (encounter_actor_iterator_next(&iterator) && iterator.index != ai_debug.selected_actor_index)
			{
				count++;
			}
		}

		if (search_forwards)
		{
			actor = encounter_actor_iterator_next(&iterator);
			count++;
		}
		else
		{
			actor = encounter_actor_iterator_prev(&iterator);
			count--;
		}

		if (actor)
		{
			ai_debug_describe_actor(iterator.index, NONE, TRUE, temporary, sizeof(temporary));
			console_printf(FALSE, "actor %d/%d: %s", count + 1, encounter->current_count, temporary);
			ai_debug_select_actor(ai_debug.selected_encounter_index, iterator.index);
		}
		else
		{
			console_printf(FALSE, "no more actors");
			ai_debug_select_actor(ai_debug.selected_encounter_index, NONE);
		}
	}
}

static void ai_debug_render_path_nodes(
	struct path_state *state,
	boolean render_all_nodes,
	boolean render_polygons,
	boolean render_costs,
	boolean render_closest)
{
	static short render_traverse_index;
	real_argb_color const *polygon_color = render_polygons ? global_real_argb_purple : NULL;
	real_argb_color const *cost_color = render_costs ? global_real_argb_white : NULL;
	real_argb_color const *attractor_distance_color = render_costs ? global_real_argb_yellow : NULL;
	real_argb_color const *attractor_weight_color = render_costs ? global_real_argb_red : NULL;
	real_argb_color const *closest_color = render_closest ? global_real_argb_yellow : NULL;

	render_traverse_index++;

	if (state->destination_valid)
	{
		short node_index = path_node_from_hash_table(state, state->destination.surface_index);
		struct path_node *child_node = NULL;

		while (node_index != NONE)
		{
			struct path_node *node = path_get_node(state, node_index);

			ai_debug_render_path_node(state->structure, state, node, child_node,
				!child_node ? &state->destination.point : &child_node->entry_point,
				global_real_argb_red, polygon_color, cost_color, attractor_distance_color, attractor_weight_color, closest_color);
			node->debug_render_traverse_index = render_traverse_index;
			child_node = node;
			node_index = node->parent_node_index;
		}
	}

	if (render_all_nodes)
	{
		struct collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&state->structure->collision_bsp, 0, struct collision_bsp);
		short start_index;

		for (start_index = state->node_count - 1; start_index >= 0; start_index--)
		{
			struct path_node *child_node = NULL;
			short node_index = start_index;

			while (node_index != NONE)
			{
				struct path_node *node = path_get_node(state, node_index);
				real_point3d point;

				if (node->debug_render_traverse_index == render_traverse_index)
				{
					if (child_node)
					{
						render_debug_line_offset(TRUE, &child_node->entry_point, &node->entry_point, global_real_argb_blue, 0.1f);
					}
					break;
				}

				point = *global_origin3d;
				if (!child_node)
				{
					struct collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, node->surface_index, struct collision_surface);
					long edge_index = surface->first_edge_index;
					long vertex_count = 0;

					do
					{
						struct collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, struct collision_edge);
						boolean side = edge->surface_indices[1] == node->surface_index;
						struct collision_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[side], struct collision_vertex);

						point.x += vertex->point.x;
						point.y += vertex->point.y;
						point.z += vertex->point.z;
						vertex_count++;
						edge_index = edge->edge_indices[side];
					}
					while (edge_index != surface->first_edge_index);

					{
						real scale = 1.0f / vertex_count;

						point.x *= scale;
						point.y *= scale;
						point.z *= scale;
					}
				}

				ai_debug_render_path_node(state->structure, state, node, child_node,
					child_node ? &node->entry_point : &point,
					global_real_argb_blue, polygon_color, cost_color, attractor_distance_color, attractor_weight_color, closest_color);
				node->debug_render_traverse_index = render_traverse_index;
				child_node = node;
				node_index = node->parent_node_index;
			}
		}
	}
}

static void ai_debug_render_path_storage(struct path_debug_storage *path)
{
	if (path && path->valid)
	{
		char const *traverse_result_names[] =
		{
			"none",
			"invalid start",
			"not close enough",
			"exhausted search",
			"overflowed nodes",
			"success"
		};
		char const *build_result_names[] =
		{
			"none",
			"no destination",
			"cached node missing",
			"not close enough",
			"obstacles blocked",
			"success"
		};
		real_argb_color const *color;
		short segment_index;

		match_assert(THIS_FILE, 3756, (path->path_traverse_result >= 0) && (path->path_traverse_result < NUMBER_OF_PATH_TRAVERSE_RESULTS));
		match_assert(THIS_FILE, 3757, (path->path_build_result >= 0) && (path->path_build_result < NUMBER_OF_PATH_BUILD_RESULTS));

		if (path->path_traverse_result == _path_traverse_result_success && path->path_build_result == _path_build_result_success)
		{
			color = global_real_argb_green;
		}
		else
		{
			color = global_real_argb_red;
		}
		render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%s / %s (%d)", traverse_result_names[path->path_traverse_result], build_result_names[path->path_build_result], game_time_get() - path->path_time), color);

		if (ai_debug.render_paths_destination)
		{
			if (path->path_state.destination_valid)
			{
				render_debug_point(TRUE, &path->path_state.destination.point, 0.3f, global_real_argb_green);
				if (path->path_state.destination.target_radius > 0.0f)
				{
					render_debug_sphere(TRUE, &path->path_state.destination.point, path->path_state.destination.target_radius, global_real_argb_green);
				}
				if (path->path_state.destination.surface_index != NONE)
				{
					ai_debug_render_surface(path->path_state.structure, path->path_state.destination.surface_index, 0.05f, global_real_argb_green);
				}
			}
			else
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), "undirected", global_real_argb_green);
			}
		}

		if (ai_debug.render_paths_raw)
		{
			ai_debug_render_path_line(&path->path_state.input.start_point, path->raw_step_count, path->raw_steps, global_real_argb_red);
		}
		if (ai_debug.render_paths_smoothed)
		{
			ai_debug_render_path_line(&path->path_state.input.start_point, path->smoothed_step_count, path->smoothed_steps, global_real_argb_green);
		}
		if (ai_debug.render_paths_avoided)
		{
			ai_debug_render_path_line(&path->path_state.input.start_point, path->avoided_step_count, path->avoided_steps, global_real_argb_blue);
		}

		segment_index = ai_debug.render_paths_avoidance_segment;
		if (segment_index >= 0 && segment_index < path->stored_obstacle_step_count)
		{
			if (ai_debug.render_paths_avoidance_obstacles)
			{
				render_debug_obstacles(&path->path_obstacles[segment_index], path->path_obstacle_paths[segment_index].radius);
			}
			if (ai_debug.render_paths_avoidance_search)
			{
				render_debug_path(&path->path_obstacle_paths[ai_debug.render_paths_avoidance_segment]);
			}
		}

		if (ai_debug.render_paths_nodes)
		{
			ai_debug_render_path_nodes(&path->path_state, ai_debug.render_paths_nodes_all, ai_debug.render_paths_nodes_polygons, ai_debug.render_paths_nodes_costs, ai_debug.render_paths_nodes_closest);
		}
	}
}

static void ai_debug_render_path(void)
{
	if (ai_debug.path_start_valid && ai_debug.path_destination_valid && !ai_debug.path.valid)
	{
		real_argb_color const *color;

		if (!ai_debug.path_flood && !ai_debug.path_state.destination_valid)
		{
			color = global_real_argb_blue;
		}
		else if (ai_debug.path_state.node_count == 0)
		{
			color = global_real_argb_green;
		}
		else if (ai_debug.path_state.node_count < PATH_NODE_LIST_SIZE)
		{
			color = global_real_argb_pink;
		}
		else
		{
			color = global_real_argb_yellow;
		}
		render_debug_line(TRUE, &ai_debug.path_start_point, &ai_debug.path_destination.point, color);
	}

	if (ai_debug.path_debug.valid)
	{
		ai_debug_drawstack_setup(&ai_debug.path_debug.path_state.input.start_point);
		ai_debug_render_path_storage(&ai_debug.path_debug);
	}
}

static void ai_debug_render_actor(
	long actor_index,
	boolean render_exclusive,
	long *pursuit_history_start_time)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

	if (actor_debug->last_render_id != ai_debug.current_render_id)
	{
		struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
		struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
		struct path_debug_storage *path = ai_debug_get_last_path(actor_index);
		struct unit_datum *unit = NULL;
		struct unit_definition *unit_definition = NULL;

		if (actor->meta.unit_index != NONE)
		{
			unit = unit_get(actor->meta.unit_index);
			unit_definition = unit_definition_get(unit->definition_index);
		}

		actor_debug->last_render_id = ai_debug.current_render_id;

		if (pursuit_history_start_time && actor->state.combat_status >= 2 && actor->target.target_prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(actor->target.target_prop_index);

			if (*pursuit_history_start_time == NONE || prop->last_perceived_time < *pursuit_history_start_time)
			{
				*pursuit_history_start_time = prop->last_perceived_time;
			}
		}

		{
			real_point3d stack_base;

			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
			ai_debug_drawstack_setup(&stack_base);
		}

		if (actor->meta.swarm)
		{
			if (actor->meta.swarm_cache_index != NONE)
			{
				struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
				short unit_number;

				for (unit_number = 0; unit_number < swarm->unit_count; unit_number++)
				{
					ai_debug_highlight_unit(swarm->unit_indices[unit_number], render_exclusive, actor_action_debug_color(actor_index));
				}
			}
		}
		else
		{
			ai_debug_highlight_unit(actor->meta.unit_index, render_exclusive, actor_action_debug_color(actor_index));
		}

		if (ai_debug.render_lineoffire_crouching && TEST_FLAG(actor_definition->flags, 30) | TEST_FLAG(actor_definition->flags, 31))
		{
			if (actor->emotions.crouch_blocking_line_of_fire || actor->emotions.crouch_friends_in_line_of_fire || actor->emotions.crouch_blocking_player_line_of_fire)
			{
				char const *friends_string = actor->emotions.crouch_friends_in_line_of_fire ? "friends-blocking" : "";
				char const *blocking_string = actor->emotions.crouch_blocking_player_line_of_fire ? "blocking-player " :
					(actor->emotions.crouch_blocking_line_of_fire ? "blocking " : "");

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%s%s", blocking_string, friends_string), global_real_argb_orange);
			}

			if (actor->emotions.moving_into_player_line_of_fire || actor->emotions.moving_into_fire_timer > 0)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%sforce-stop %d", actor->emotions.moving_into_player_line_of_fire ? "moving-into-fire" : "", actor->emotions.moving_into_fire_timer), global_real_argb_pink);
			}
		}

		if (ai_debug.render_player_aiming_blocked)
		{
			short player_obstruction = 0;
			boolean found_player = FALSE;
			struct prop_iterator iterator;
			struct prop_datum *prop;

			prop_iterator_new(&iterator, actor_index);
			while ((prop = prop_iterator_next(&iterator)) != NULL)
			{
				if (prop_acknowledged(prop) && !prop->enemy && prop->player)
				{
					real_vector3d aiming_vector;
					short obstruction;

					found_player = TRUE;
					unit_get_aiming_vector(prop->unit_index, &aiming_vector);
					obstruction = actor_perception_aiming_vector_test_blockage(&prop->body_position, &aiming_vector, &actor->input.position.body_position, NULL);
					player_obstruction = MAX(player_obstruction, obstruction);
				}
			}

			if (found_player)
			{
				switch (player_obstruction)
				{
				case 0:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "not-occluding-player", global_real_argb_green);
					break;
				case 1:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "occluding-player", global_real_argb_blue);
					break;
				case 2:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "blocking-player", global_real_argb_red);
					break;
				default:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "aiming occlusion error", global_real_argb_pink);
					break;
				}
			}
		}

		if (ai_debug.render_vector_avoidance
			&& actor_debug->vector_avoidance_time != NONE
			&& actor_debug->vector_avoidance_time + TICKS_PER_SECOND > game_time_get())
		{
			if (ai_debug.render_vector_avoidance_rays)
			{
				short ray_index;

				for (ray_index = 0; ray_index < 5; ray_index++)
				{
					real_argb_color const *color = global_real_argb_white;

					switch (actor_debug->sense_ray_result[ray_index])
					{
					case 1:
						color = global_real_argb_magenta;
						break;
					case 2:
						color = global_real_argb_red;
						break;
					}

					if (actor_debug->sense_ray_result[ray_index] > 0)
					{
						real_point3d hit_point;
						real_point3d end_point;

						point_from_line3d(&actor_debug->sense_ray_origin[ray_index], &actor_debug->sense_ray_direction[ray_index], actor_debug->sense_ray_t[ray_index], &hit_point);
						point_from_line3d(&actor_debug->sense_ray_origin[ray_index], &actor_debug->sense_ray_direction[ray_index], 1.0f, &end_point);
						render_debug_line(TRUE, &actor_debug->sense_ray_origin[ray_index], &hit_point, global_real_argb_blue);
						render_debug_point(TRUE, &hit_point, 0.2f, color);
						render_debug_line(TRUE, &hit_point, &end_point, color);

						if (ai_debug.render_vector_avoidance_sense_t)
						{
							point_from_line3d(&hit_point, global_up3d, 0.25f, &hit_point);
							render_debug_string_at_point(TRUE, &hit_point, csprintf(temporary, "%.3f", actor_debug->sense_ray_t[ray_index]), color);
						}
					}
					else
					{
						render_debug_vector(TRUE, &actor_debug->sense_ray_origin[ray_index], &actor_debug->sense_ray_direction[ray_index], 1.0f, global_real_argb_blue);
					}
				}
			}

			{
				short direction_index;

				for (direction_index = 0; direction_index < 8; direction_index++)
				{
					short ray_index;

					for (ray_index = 0; ray_index < 3; ray_index++)
					{
						if (ai_debug.render_vector_avoidance_rays)
						{
							real_argb_color const *color = global_real_argb_white;

							switch (actor_debug->avoid_ray_result[direction_index][ray_index])
							{
							case 1:
								color = global_real_argb_aqua;
								break;
							case 2:
								color = global_real_argb_yellow;
								break;
							}

							if (actor_debug->avoid_ray_result[direction_index][ray_index] > 0)
							{
								real_point3d hit_point;
								real_point3d end_point;

								point_from_line3d(&actor_debug->avoid_ray_origin[direction_index][ray_index], &actor_debug->avoid_ray_direction[direction_index][ray_index], actor_debug->avoid_ray_t[direction_index][ray_index], &hit_point);
								point_from_line3d(&actor_debug->avoid_ray_origin[direction_index][ray_index], &actor_debug->avoid_ray_direction[direction_index][ray_index], 1.0f, &end_point);
								render_debug_line(TRUE, &actor_debug->avoid_ray_origin[direction_index][ray_index], &hit_point, global_real_argb_blue);
								render_debug_point(TRUE, &hit_point, 0.2f, color);
								render_debug_line(TRUE, &hit_point, &end_point, color);

								if (ai_debug.render_vector_avoidance_avoid_t)
								{
									point_from_line3d(&hit_point, global_up3d, 0.25f, &hit_point);
									render_debug_string_at_point(TRUE, &hit_point, csprintf(temporary, "%.3f", actor_debug->avoid_ray_t[direction_index][ray_index]), color);
								}
							}
							else
							{
								render_debug_vector(TRUE, &actor_debug->avoid_ray_origin[direction_index][ray_index], &actor_debug->avoid_ray_direction[direction_index][ray_index], 1.0f, global_real_argb_blue);

								if (ai_debug.render_vector_avoidance_clear_time)
								{
									real_point3d string_point;

									point_from_line3d(&actor_debug->avoid_ray_origin[direction_index][ray_index], &actor_debug->avoid_ray_direction[direction_index][ray_index], 0.1f, &string_point);
									point_from_line3d(&string_point, global_up3d, 0.15f, &string_point);
									render_debug_string_at_point(TRUE, &string_point, csprintf(temporary, "c%d", actor->control.vector_avoidance_clear_times[direction_index][ray_index]), global_real_argb_white);
								}
							}
						}

						if (ai_debug.render_vector_avoidance_weights && ray_index == 2)
						{
							real_point3d string_point;

							point_from_line3d(&actor_debug->avoid_ray_origin[direction_index][ray_index], &actor_debug->avoid_ray_direction[direction_index][ray_index], 0.25f, &string_point);
							point_from_line3d(&string_point, global_up3d, 0.15f, &string_point);
							render_debug_string_at_point(TRUE, &string_point, csprintf(temporary, "%d: w%.2f", direction_index, actor_debug->avoidance_weights[direction_index]), global_real_argb_green);
						}
					}
				}
			}

			if (ai_debug.render_vector_avoidance_intermediate)
			{
				real_vector3d avoidance_direction;

				render_debug_vector(TRUE, &actor_debug->avoidance_data.origin, &actor_debug->forward, 5.0f, global_real_argb_yellow);
				render_debug_vector(TRUE, &actor_debug->avoidance_data.origin, &actor_debug->movement_direction, 1.0f, global_real_argb_purple);

				actor_move_get_avoidance_vector((struct vector_avoidance_data *)&actor_debug->avoidance_data, (real)actor_debug->best_avoidance_direction, &avoidance_direction);
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "best %.2f at %d", actor_debug->best_avoidance_weight, actor_debug->best_avoidance_direction), global_real_argb_cyan);
				render_debug_vector(TRUE, &actor_debug->avoidance_data.origin, &avoidance_direction, 2.0f, global_real_argb_cyan);

				actor_move_get_avoidance_vector((struct vector_avoidance_data *)&actor_debug->avoidance_data, actor_debug->movement_direction_approximation, &avoidance_direction);
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "curr ~%.2f at %.2f", actor_debug->movement_avoidance_weight_approximation, actor_debug->movement_direction_approximation), global_real_argb_green);
				render_debug_vector(TRUE, &actor_debug->avoidance_data.origin, &avoidance_direction, 2.0f, global_real_argb_green);

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "danger %.2f turncos %.2f", actor_debug->avoidance_weight_difference, actor_debug->forward_projection), global_real_argb_yellow);
			}

			if (ai_debug.render_vector_avoidance_objects)
			{
				short avoidance_object_index;

				for (avoidance_object_index = 0; avoidance_object_index < actor_debug->avoidance_data.avoidance_object_count; avoidance_object_index++)
				{
					struct actor_debug_avoidance_object *avoidance_object = &actor_debug->avoidance_data.avoidance_objects[avoidance_object_index];
					real_vector3d height;

					set_real_vector3d(&height, 0.0f, 0.0f, avoidance_object->height);
					render_debug_pill(TRUE, &avoidance_object->base, &height, avoidance_object->width, global_real_argb_aqua);
				}
			}

			{
				boolean show_emergency = FALSE;

				switch (actor_debug->avoidance_decision)
				{
				case 0:
					sprintf(temporary, "clear");
					break;
				case 1:
					sprintf(temporary, "sensed at %f, turn %f", actor_debug->maximum_obstruction, actor_debug->turn_rotation_angle);
					show_emergency = TRUE;
					break;
				case 2:
					sprintf(temporary, "sign no-danger %f < %f", actor_debug->avoidance_weight_difference, 2.5f);
					break;
				case 3:
					sprintf(temporary, "sign too-far cosangle %f < %f", actor_debug->direction_cosangle, 0.5);
					break;
				case 4:
					sprintf(temporary, "sign rotated %f", actor_debug->rotation_angle);
					show_emergency = TRUE;
					break;
				case 5:
					sprintf(temporary, "sharp snap move");
					show_emergency = TRUE;
					break;
				default:
					sprintf(temporary, "<error>");
					break;
				}
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_orange);

				if (show_emergency)
				{
					render_debug_vector(TRUE, &actor_debug->avoidance_data.origin, &actor_debug->avoidance_rotation, 1.0f, global_real_argb_pink);
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "move emergency %.2f", actor_debug->emergency_amount), global_real_argb_pink);
				}
			}
		}

		if (ai_debug.render_activation)
		{
			{
				char squad_string[256];
				real_argb_color const *color;

				if (actor->meta.encounter_index != NONE)
				{
					struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
					struct encounter_datum *encounter = DATUM_GET(encounter_data, actor->meta.encounter_index, struct encounter_datum);
					boolean outside_bsp = FALSE;

					if (encounter_definition->runtime_structure_bsp_reference_index == NONE)
					{
						sprintf(squad_string, "%s (no-bsp)", encounter_definition->name);
					}
					else
					{
						outside_bsp = encounter_definition->runtime_structure_bsp_reference_index != global_structure_bsp_index;
						sprintf(squad_string, "%s (bsp %d)", encounter_definition->name, encounter_definition->runtime_structure_bsp_reference_index);
					}

					color = encounter->active ? global_real_argb_green : (outside_bsp ? global_real_argb_red : global_real_argb_purple);
				}
				else
				{
					color = global_real_argb_blue;
					sprintf(squad_string, "encounterless");
				}

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), squad_string, color);
			}

			{
				real_argb_color const *actor_color = actor_activation_debug_color(actor_index);
				long unit_index = actor->meta.unit_index;
				short swarm_index = 0;
				struct swarm_datum *swarm = NULL;
				struct observer_result const *camera = observer_get_camera(0);
				unsigned long const *combined_pvs = players_get_combined_pvs();

				if (actor->meta.swarm && actor->meta.swarm_cache_index != NONE)
				{
					swarm = swarm_get(actor->meta.swarm_cache_index);
				}

				while (TRUE)
				{
					if (unit_index != NONE)
					{
						real_point3d base_point;
						real_vector3d offset_vector;
						short cluster_index;

						unit_get_head_position(unit_index, &base_point);
						point_from_line3d(&base_point, global_up3d, 0.2f, &base_point);

						if (!camera)
						{
							offset_vector = *global_forward3d;
						}
						else
						{
							cross_product3d(&camera->forward, global_up3d, &offset_vector);
							if (normalize3d(&offset_vector) == 0.0f)
							{
								offset_vector = *global_forward3d;
							}
						}

						cluster_index = object_get(object_get_ultimate_parent(unit_index))->object.location.cluster_index;

						if (cluster_index == NONE)
						{
							real_point3d p0, p1, p2, p3;

							point_from_line3d(&base_point, &offset_vector, 0.1f, &p0);
							point_from_line3d(&base_point, &offset_vector, -0.1f, &p3);
							point_from_line3d(&p0, global_up3d, 0.2f, &p1);
							point_from_line3d(&p3, global_up3d, 0.2f, &p2);
							render_debug_line(TRUE, &p0, &p1, actor_color);
							render_debug_line(TRUE, &p1, &p2, actor_color);
							render_debug_line(TRUE, &p2, &p3, actor_color);
							render_debug_line(TRUE, &p3, &p0, actor_color);
						}
						else if (BIT_VECTOR_TEST_FLAG(combined_pvs, cluster_index))
						{
							real_point3d mid_point;
							real_point3d p1, p2, p3;
							real_point3d p0 = base_point;

							point_from_line3d(&base_point, global_up3d, 0.2f, &p2);
							point_from_line3d(&base_point, global_up3d, 0.1f, &mid_point);
							point_from_line3d(&mid_point, &offset_vector, 0.1f, &p1);
							point_from_line3d(&mid_point, &offset_vector, -0.1f, &p3);
							render_debug_line(TRUE, &p0, &p1, actor_color);
							render_debug_line(TRUE, &p1, &p2, actor_color);
							render_debug_line(TRUE, &p2, &p3, actor_color);
							render_debug_line(TRUE, &p3, &p0, actor_color);
						}
						else
						{
							real_point3d p0, p1, p2, p3;

							point_from_line3d(&base_point, &offset_vector, 0.1f, &p0);
							point_from_line3d(&base_point, &offset_vector, -0.1f, &p3);
							point_from_line3d(&p0, global_up3d, 0.2f, &p1);
							point_from_line3d(&p3, global_up3d, 0.2f, &p2);
							render_debug_line(TRUE, &p0, &p2, actor_color);
							render_debug_line(TRUE, &p1, &p3, actor_color);
						}
					}

					if (swarm && swarm_index < swarm->unit_count)
					{
						unit_index = swarm->unit_indices[swarm_index++];
					}
					else
					{
						break;
					}
				}
			}
		}

		if (ai_debug.render_support_surfaces)
		{
			struct swarm_datum *swarm = NULL;
			long unit_index = NONE;
			short swarm_unit_index = 0;

			if (actor->meta.swarm && actor->meta.swarm_cache_index != NONE)
			{
				swarm = swarm_get(actor->meta.swarm_cache_index);
				if (swarm->unit_count > 0)
				{
					unit_index = swarm->unit_indices[0];
				}
			}
			else
			{
				unit_index = actor->meta.unit_index;
			}

			while (unit_index != NONE)
			{
				struct biped_datum *biped = (struct biped_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_biped);

				if (biped && biped->biped.support_surface_index != NONE)
				{
					ai_debug_render_surface(global_structure_bsp_get(), biped->biped.support_surface_index, 0.0f, global_real_argb_pink);
				}
				else
				{
					real_point3d origin;

					object_get_origin(unit_index, &origin);
					render_debug_sphere(TRUE, &origin, 0.3f, global_real_argb_pink);
					if (!actor->meta.swarm)
					{
						if (actor->input.pathfinding_surface_index == NONE)
						{
							render_debug_sphere(TRUE, &actor->input.position.body_position, 0.4f, global_real_argb_red);
						}
						else
						{
							render_debug_sphere(TRUE, &actor->input.pathfinding_point, 0.4f, global_real_argb_orange);
							ai_debug_render_surface(global_structure_bsp_get(), actor->input.pathfinding_surface_index, 0.0f, global_real_argb_orange);
						}
					}
				}

				swarm_unit_index += 1;
				unit_index = NONE;
				if (swarm && swarm_unit_index < swarm->unit_count)
				{
					unit_index = swarm->unit_indices[swarm_unit_index];
				}
			}
		}

		if (ai_debug.render_vitality)
		{
			if (actor->input.body_vitality > 0.0f)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "body %3.2f", actor->input.body_vitality), global_real_argb_red);
			}
			if (actor->input.shield_vitality > 0.0f)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "shld %3.2f", actor->input.shield_vitality), global_real_argb_blue);
			}
		}

		if (ai_debug.render_recent_damage)
		{
			if (actor->input.recent_body_damage > 0.0f)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "b/dmg %3.2f", actor->input.recent_body_damage), global_real_argb_yellow);
			}
			if (actor->input.recent_shield_damage > 0.0f)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "s/dmg %3.2f", actor->input.recent_shield_damage), global_real_argb_green);
			}
		}

		if (ai_debug.render_active_cover_seeking && actor_debug->active_cover_valid)
		{
			char const *decision_names[] =
			{
				"wrongaction",
				"visibletarget",
				"repeattimer",
				"visibletimer",
				"shielded",
				"unavailable",
				"success",
				"panic"
			};

			render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%s %d %.2f", decision_names[actor_debug->active_cover_decision], actor_debug->active_cover_target_visible_ticks, actor_debug->active_cover_shield_vitality), global_real_argb_yellow);
		}

		if (ai_debug.render_threats && actor->situation.known_enemies)
		{
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "enemy %d", actor->situation.known_enemies), global_real_argb_red);
			if (actor->situation.specific_threats[1])
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "vis %d/%d", actor->situation.specific_threats[1], actor->situation.cumulative_threats[1]), global_real_argb_white);
			}
			if (actor->situation.specific_threats[2])
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "facing %d/%d", actor->situation.specific_threats[2], actor->situation.cumulative_threats[2]), global_real_argb_lightblue);
			}
			if (actor->situation.specific_threats[3])
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "aim at %d/%d", actor->situation.specific_threats[3], actor->situation.cumulative_threats[3]), global_real_argb_blue);
			}
			if (actor->situation.specific_threats[4])
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "shoot %d/%d", actor->situation.specific_threats[4], actor->situation.cumulative_threats[4]), global_real_argb_yellow);
			}
			if (actor->situation.specific_threats[5])
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "s/near %d/%d", actor->situation.specific_threats[5], actor->situation.cumulative_threats[5]), global_real_argb_orange);
			}
			if (actor->situation.specific_threats[6])
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "s/at me %d/%d", actor->situation.specific_threats[6], actor->situation.cumulative_threats[6]), global_real_argb_red);
			}
			if (actor->situation.specific_threats[7])
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "ex.close %d/%d", actor->situation.specific_threats[7], actor->situation.cumulative_threats[7]), global_real_argb_magenta);
			}
			if (actor->situation.specific_threats[8])
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "dmging %d/%d", actor->situation.specific_threats[8], actor->situation.cumulative_threats[8]), global_real_argb_magenta);
			}
		}

		if (ai_debug.render_emotions)
		{
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "dngr %3.2f/%3.2f", actor->emotions.instantaneous_danger, actor->emotions.perceived_danger), global_real_argb_yellow);

			if (actor->emotions.unopposable_retreat_timer > 0)
			{
				struct prop_datum *prop = prop_get(actor->emotions.unopposable_retreat_prop_index);
				real_point3d p0;

				point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &p0);
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "retreat t%d", actor->emotions.unopposable_retreat_timer), global_real_argb_red);
				render_debug_line(TRUE, &p0, &prop->head_position, global_real_argb_red);
			}

			if (TEST_FLAG(actor_definition->flags, 29))
			{
				if (actor->control.desire_stationary_facing)
				{
					if (actor->control.fixed_stationary_facing)
					{
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), "fixed-facing", global_real_argb_orange);
						render_debug_vector(TRUE, &actor->input.position.head_position, &actor->control.fixed_stationary_facing_vector, 1.5f, global_real_argb_orange);
					}
					else
					{
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), "desire-fixed-facing", global_real_argb_orange);
					}
				}
				else
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "nostationary%s", actor->control.moving ? " (moving)" : ""), global_real_argb_orange);
				}
			}
		}

		if (ai_debug.render_teams)
		{
			char const *team_names[] =
			{
				"default",
				"player",
				"human",
				"covenant",
				"flood",
				"sentinel",
				"unused6",
				"unused7",
				"unused8",
				"unused9"
			};

			render_debug_string_at_point(TRUE, ai_debug_drawstack(), actor->meta.team_index == NONE ? "none" : team_names[actor->meta.team_index], global_real_argb_green);
		}

		if (ai_debug.render_player_ratings && actor->meta.unit_index != NONE)
		{
			real rating = ai_communication_get_player_rating(actor->meta.unit_index, TRUE, NULL, NULL);

			render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%.1f", rating), rating == 0.0f ? global_real_argb_blue : global_real_argb_white);
		}

		if (ai_debug.render_audibility && actor_debug->audibility_valid)
		{
			char const *audibility_type;
			real_argb_color const *color;
			char audibility_string[256];

			if (actor_debug->audibility_result == 0)
			{
				color = global_real_argb_red;
				audibility_type = "none";
			}
			else if (actor_debug->audibility_result == 1)
			{
				color = global_real_argb_blue;
				audibility_type = "part";
			}
			else
			{
				color = global_real_argb_green;
				audibility_type = "full";
			}

			sprintf(audibility_string, "aud/%s %.1fp/%.1fd", audibility_type, actor_debug->audibility_perception_distance, actor_debug->audibility_straight_distance);
			if (actor_debug->audibility_propagation_distance != -1.0f)
			{
				csstrcat(audibility_string, csprintf(temporary, "/%.1fs/%.1ff", actor_debug->audibility_propagation_distance, actor_debug->audibility_final_distance));
			}
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), audibility_string, color);
		}

		if (ai_debug.render_props || ai_debug.render_props_web)
		{
			struct prop_iterator iterator;
			struct prop_datum *prop;
			real_point3d prop_start_point;
			short dead_count = 0;
			short friend_count = 0;
			short enemy_count = 0;
			short orphan_count = 0;
			short total_count = 0;

			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.2f, &prop_start_point);

			prop_iterator_new(&iterator, actor_index);
			while ((prop = prop_iterator_next(&iterator)) != NULL)
			{
				total_count++;
				if (prop->dead)
				{
					dead_count++;
				}
				else if (prop->state >= 4 && prop->state <= 5)
				{
					match_assert(THIS_FILE, 2186, prop->enemy);
					orphan_count++;
				}
				else if (prop->enemy)
				{
					enemy_count++;
				}
				else
				{
					friend_count++;
				}

				if ((render_exclusive || ai_debug.render_props_web) && (prop->enemy || !ai_debug.render_props_no_friends))
				{
					real_point3d string_point;

					point_from_line3d(&prop->head_position, global_up3d, 0.2f, &string_point);

					switch (prop->state)
					{
					case 2:
					case 3:
						render_debug_line(TRUE, &prop_start_point, &prop->head_position, global_real_argb_yellow);
						break;
					case 1:
						{
							real_point3d origin;

							set_real_point3d(
								&origin,
								(1.0f - prop->awareness) * prop_start_point.x + prop->awareness * prop->head_position.x,
								(1.0f - prop->awareness) * prop_start_point.y + prop->awareness * prop->head_position.y,
								(1.0f - prop->awareness) * prop_start_point.z + prop->awareness * prop->head_position.z);
							render_debug_line(TRUE, &prop_start_point, &origin, global_real_argb_yellow);
							render_debug_line(TRUE, &origin, &prop->head_position, global_real_argb_black);
						}
						break;
					case 0:
						render_debug_line(TRUE, &prop_start_point, &prop->head_position, global_real_argb_black);
						break;
					case 4:
					case 5:
						render_debug_line(TRUE, &prop_start_point, &prop->head_position, iterator.index == actor->meta.interesting_orphan_index ? global_real_argb_purple : global_real_argb_blue);
						if (!prop->definitely_located)
						{
							real_argb_color const *orphan_color = prop->state == 4 ? global_real_argb_yellow : global_real_argb_blue;
							real_vector3d hint_vector;

							set_real_vector3d(&hint_vector, prop->orphan_hint_vector.i, prop->orphan_hint_vector.j, 0.0f);
							render_debug_sphere(TRUE, &prop->head_position, 0.2f, orphan_color);
							render_debug_vector(TRUE, &prop->head_position, &hint_vector, 1.0f, orphan_color);
						}
						break;
					}

					point_from_line3d(&prop_start_point, global_up3d, 0.03f, &prop_start_point);

					if (prop->required_ticks > 0 || (prop->state >= 4 && prop->state <= 5))
					{
						if (prop->required_ticks > 0)
						{
							sprintf(temporary, "r%d ", prop->required_ticks);
						}
						else
						{
							csstrcpy(temporary, "");
						}
						if (prop->state >= 4 && prop->state <= 5)
						{
							char buffer[256];

							csstrcpy(buffer, temporary);
							sprintf(temporary, "%so%d ", buffer, prop->orphan_lifespan_ticks);
						}
						if (prop->state == 4)
						{
							char buffer[256];

							csstrcpy(buffer, temporary);
							sprintf(temporary, "%si%d ", buffer, prop->orphan_inspection_ticks);
						}
						render_debug_string_at_point(TRUE, &string_point, temporary, global_real_argb_pink);
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
					}

					if (ai_debug.render_props_target_weight)
					{
						render_debug_string_at_point(TRUE, &string_point, csprintf(temporary, "%.2f", prop->target_weight),
							prop->ignore ? global_real_argb_blue : (prop->preferred_target ? global_real_argb_pink : global_real_argb_red));
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
						if (iterator.index == actor->target.target_prop_index)
						{
							render_debug_string_at_point(TRUE, &string_point, "target", global_real_argb_white);
							point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
						}
					}

					if (ai_debug.render_props_unreachable && prop->unreachable_ticks > 0)
					{
						render_debug_string_at_point(TRUE, &string_point,
							csprintf(temporary, "unr %d %d", prop->unreachable_ticks, prop->last_unreachable_time == NONE ? NONE : game_time_get() - prop->last_unreachable_time),
							global_real_argb_darkgreen);
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
					}

					if (ai_debug.render_props_unopposable && prop->unopposable_enemy)
					{
						sprintf(temporary, "unopp c%d(%d) t%d", prop->unopposable_casualties_inflicted, prop->unopposable_casualty_decay_timer, prop->unopposable_trigger_timer);
						if (prop->unopposable_trigger_timer > 0)
						{
							char buffer[256];

							sprintf(buffer, "/%d h%d", prop->unopposable_trigger_threshold, prop->unopposable_trigger_hysteresis);
							csstrcat(temporary, buffer);
						}
						render_debug_string_at_point(TRUE, &string_point, temporary, global_real_argb_pink);
						point_from_line3d(&string_point, global_up3d, 0.05f, &string_point);
						render_debug_line(TRUE, &prop_start_point, &prop->head_position, global_real_argb_pink);
						point_from_line3d(&prop_start_point, global_up3d, 0.03f, &prop_start_point);
					}
				}
			}

			if (ai_debug.render_props_unopposable && actor->emotions.unopposable_retreat_timer > 0)
			{
				struct prop_datum *enemy_prop = prop_get(actor->emotions.unopposable_retreat_prop_index);
				real_point3d head;

				point_from_line3d(&actor->input.position.head_position, global_up3d, 0.03f, &head);
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "retreat t%d", actor->emotions.unopposable_retreat_timer), global_real_argb_red);
				render_debug_line(TRUE, &head, &enemy_prop->head_position, global_real_argb_red);
			}

			if (render_exclusive || ai_debug.render_props_web)
			{
				sprintf(temporary, "d%d o%d e%d f%d", dead_count, orphan_count, enemy_count, friend_count);
			}
			else
			{
				sprintf(temporary, "%d", total_count);
			}
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_green);
		}

		if (ai_debug.render_secondary_looking && actor->control.secondary_look_type > 0)
		{
			char const *type_names[] =
			{
				"none", "noise", "moving", "impact", "ack", "bumped", "deton", "shoot", "comm", "comm/d", "combat", "damage", "danger", "script"
			};
			char const *priority_names[] =
			{
				"none", "def", "i/look", "i/aim", "aim", "turn/a", "stop/a", "over", "over/f"
			};
			char const *direction_names[7] =
			{
				"move", "prop", "targ", "point", "vector", "danger"
			};

			render_debug_string_at_point(TRUE, ai_debug_drawstack(),
				csprintf(temporary, "%s %s %s %d", direction_names[actor->control.secondary_look_direction.type], type_names[actor->control.secondary_look_type], priority_names[actor->control.secondary_look_priority], actor->control.secondary_look_timer),
				global_real_argb_magenta);

			switch (actor->control.secondary_look_direction.type)
			{
			case _direction_specification_prop:
				{
					struct prop_datum *prop = prop_get(actor->control.secondary_look_direction.prop_index);

					render_debug_line(TRUE, &actor->input.position.head_position, &prop->head_position, global_real_argb_magenta);
				}
				break;
			case _direction_specification_target:
				if (actor->target.target_prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(actor->target.target_prop_index);

					render_debug_line(TRUE, &actor->input.position.head_position, &prop->head_position, global_real_argb_magenta);
				}
				break;
			case _direction_specification_point:
				render_debug_line(TRUE, &actor->input.position.head_position, &actor->control.secondary_look_direction.point, global_real_argb_magenta);
				break;
			case _direction_specification_vector:
				{
					real_point3d p1;

					point_from_line3d(&actor->input.position.head_position, &actor->control.secondary_look_direction.vector, 1.0f, &p1);
					render_debug_line(TRUE, &actor->input.position.head_position, &p1, global_real_argb_magenta);
				}
				break;
			}
		}

		if (ai_debug.render_pursuit)
		{
			struct pursuit_location *pursuit_location = actor_get_pursuit_location(actor_index);

			if (pursuit_location)
			{
				if (pursuit_location->type == 0 && actor->target.target_prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(actor->target.target_prop_index);

					render_debug_line(TRUE, &actor->input.position.head_position, &prop->body_position, actor_action_debug_color(actor_index));
				}
				else if (pursuit_location->type == 1)
				{
					render_debug_line(TRUE, &actor->input.position.head_position, &pursuit_location->position, actor_action_debug_color(actor_index));
				}
			}
		}

		if (render_exclusive && ai_debug.render_aiming_vectors && actor->meta.unit_index != NONE)
		{
			real_point3d p0;
			real_point3d p1;
			real_vector3d facing_vector;

			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.01f, &p0);
			point_from_line3d(&actor->input.position.head_position, &actor->control.desired_facing_vector, 1.5f, &p1);
			point_from_line3d(&p1, global_up3d, 0.01f, &p1);
			render_debug_line(TRUE, &p0, &p1, global_real_argb_orange);

			point_from_line3d(&actor->input.position.head_position, &actor->control.desired_aiming_vector, 1.4f, &p1);
			point_from_line3d(&p1, global_up3d, 0.02f, &p1);
			render_debug_line(TRUE, &p0, &p1, global_real_argb_green);

			point_from_line3d(&actor->input.position.head_position, &actor->control.desired_looking_vector, 1.3f, &p1);
			point_from_line3d(&p1, global_up3d, 0.03f, &p1);
			render_debug_line(TRUE, &p0, &p1, global_real_argb_cyan);

			point_from_line3d(&actor->input.position.head_position, global_up3d, -0.04f, &p0);
			unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
			render_debug_vector(TRUE, &p0, &facing_vector, 1.0f, global_real_argb_red);
			render_debug_vector(TRUE, &p0, &unit->unit.aiming_vector, 1.0f, global_real_argb_darkgreen);
			render_debug_vector(TRUE, &p0, &unit->unit.looking_vector, 1.0f, global_real_argb_blue);

			if (unit->object.type == _object_type_biped && unit->object.parent_object_index == NONE)
			{
				struct biped_definition *biped = biped_definition_get(unit->definition_index);
				real_vector3d throttle_vector;

				unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
				if (TEST_FLAG(biped->biped.flags, _biped_definition_flying_bit))
				{
					real_vector3d left_vector, up_vector;

					biped_build_flying_axes(&facing_vector, &left_vector, &up_vector);
					scale_vector3d(&facing_vector, actor->output.throttle.i, &throttle_vector);
					point_from_line3d((real_point3d *)&throttle_vector, &left_vector, actor->output.throttle.j, (real_point3d *)&throttle_vector);
					point_from_line3d((real_point3d *)&throttle_vector, &up_vector, actor->output.throttle.k, (real_point3d *)&throttle_vector);
				}
				else
				{
					real_vector3d planar_left;

					set_real_vector3d(&planar_left, -facing_vector.j, facing_vector.i, 0.0f);
					scale_vector3d(&facing_vector, actor->output.throttle.i, &throttle_vector);
					point_from_line3d((real_point3d *)&throttle_vector, &planar_left, actor->output.throttle.j, (real_point3d *)&throttle_vector);
				}

				point_from_line3d(&actor->input.position.body_position, global_up3d, 0.1f, &p0);
				render_debug_vector(TRUE, &p0, &throttle_vector, 1.6f, global_real_argb_pink);
			}
		}

		if (ai_debug.render_gun_positions && actor->meta.unit_index != NONE)
		{
			real_vector3d *gun_offset = NULL;
			real_argb_color const *color = global_real_argb_red;
			real_vector3d aiming_facing = actor->input.aiming_vector;
			real_point3d gun_point;

			if (normalize2d((real_vector2d *)&aiming_facing) > 0.0f)
			{
				aiming_facing.k = 0.0f;
			}
			else
			{
				aiming_facing = actor->input.facing_vector;
			}

			if (actor->control.crouching)
			{
				if (magnitude_squared3d(&variant_definition->ranged_combat.gun_offset_crouch) > 0.0001f)
				{
					gun_offset = &variant_definition->ranged_combat.gun_offset_crouch;
					color = global_real_argb_magenta;
				}
				else if (magnitude_squared3d(&actor_definition->perception.gun_offset_crouch) > 0.0001f)
				{
					gun_offset = &actor_definition->perception.gun_offset_crouch;
					color = global_real_argb_pink;
				}
			}
			else
			{
				if (magnitude_squared3d(&variant_definition->ranged_combat.gun_offset_stand) > 0.0001f)
				{
					gun_offset = &variant_definition->ranged_combat.gun_offset_stand;
					color = global_real_argb_magenta;
				}
				else if (magnitude_squared3d(&actor_definition->perception.gun_offset_stand) > 0.0001f)
				{
					gun_offset = &actor_definition->perception.gun_offset_stand;
					color = global_real_argb_pink;
				}
			}

			if (!gun_offset)
			{
				gun_point = actor->input.position.head_position;
			}
			else
			{
				unit_estimate_position(actor->meta.unit_index, 3, &actor->input.position.body_position, &aiming_facing, gun_offset, &gun_point);
			}
			render_debug_vector(TRUE, &gun_point, &actor->input.aiming_vector, 1.0f, color);
		}

		if ((ai_debug.render_targets || ai_debug.render_targets_last_visible) && actor->target.target_type && actor->target.target_prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(actor->target.target_prop_index);
			real_argb_color const *target_color = global_real_argb_white;
			real_point3d p0;
			real_point3d p1;

			switch (actor->target.target_type)
			{
			case 1: target_color = global_real_argb_grey; break;
			case 2: target_color = global_real_argb_green; break;
			case 3: target_color = global_real_argb_salmon; break;
			case 4: target_color = global_real_argb_blue; break;
			case 5: target_color = global_real_argb_lightblue; break;
			case 6: target_color = global_real_argb_cyan; break;
			case 7: target_color = global_real_argb_purple; break;
			case 8: target_color = global_real_argb_yellow; break;
			case 9: target_color = global_real_argb_orange; break;
			case 10: target_color = global_real_argb_red; break;
			case 11: target_color = global_real_argb_magenta; break;
			default: match_halt(THIS_FILE, 2584); break;
			}

			point_from_line3d(&actor->input.position.head_position, global_down3d, 0.01f, &p0);
			point_from_line3d(&prop->head_position, global_down3d, 0.01f, &p1);
			render_debug_line(TRUE, &p0, &p1, target_color);

			if (ai_debug.render_targets_last_visible && prop->last_visible_time != NONE)
			{
				render_debug_sphere(TRUE, &prop->last_visible_head_position, 0.2f, target_color);
			}

			if (prop->unreachable_ticks > 0 && (!ai_debug.render_props || !ai_debug.render_props_unreachable))
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(),
					csprintf(temporary, "unr %d %d", prop->unreachable_ticks, prop->last_unreachable_time == NONE ? NONE : game_time_get() - prop->last_unreachable_time),
					global_real_argb_darkgreen);
			}
		}

		if (ai_debug.render_states)
		{
			struct observer_result const *camera = observer_get_camera(0);

			if (camera)
			{
				real_point3d from_point;

				point_from_line3d(&camera->position, &camera->forward, 0.05f, &from_point);
				render_debug_line(TRUE, &from_point, &actor->input.position.head_position, actor_action_debug_color(actor_index));
			}
		}

		if (ai_debug.render_current_state)
		{
			if (actor->meta.encounter_index != NONE)
			{
				struct encounter_datum *encounter = DATUM_GET(encounter_data, actor->meta.encounter_index, struct encounter_datum);
				struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, actor->meta.squad_index, struct squad_definition);
				struct squad_datum *squad = encounter_get_squad(encounter, actor->meta.squad_index);

				if (squad->delay_timer > 0)
				{
					if (squad->delay_timer_started)
					{
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "delaying %d", squad->delay_timer), global_real_argb_green);
					}
					else if (TEST_FLAG(squad_definition->flags, 3))
					{
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), "delay forever", global_real_argb_green);
					}
					else
					{
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), "delay not triggered", global_real_argb_green);
					}
				}
			}

			switch (actor->state.action)
			{
			case _actor_action_flee:
				if (actor->state.action_data.flee.has_approach_point)
				{
					render_debug_sphere(TRUE, &actor->state.action_data.flee.approach_point, 0.25f, actor_action_debug_color(actor_index));
				}
				break;

			case _actor_action_fight:
				if (actor->state.action_data.fight.firing_position_timer > 0)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "change %d", actor->state.action_data.fight.firing_position_timer), actor_action_debug_color(actor_index));
				}
				break;

			case _actor_action_guard:
				if (actor->state.action_data.guard.wait_ticks > 0)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "wait %d", actor->state.action_data.guard.wait_ticks), actor_action_debug_color(actor_index));
				}
				if (actor->state.action_data.guard.look_ticks > 0)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "look %d", actor->state.action_data.guard.look_ticks), actor_action_debug_color(actor_index));
				}
				if (actor->state.action_data.guard.cower)
				{
					if (actor->state.action_data.guard.cower_from_retreat)
					{
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "retreat %d", actor->emotions.unopposable_retreat_timer), actor_action_debug_color(actor_index));
					}
					else
					{
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%s %d", actor->state.action_data.guard.cower_panicked ? "panic" : "hide", actor->state.action_data.guard.cower_ticks), actor_action_debug_color(actor_index));
					}
				}
				if (actor->state.action_data.guard.has_guard_direction)
				{
					render_debug_vector(TRUE, &actor->input.position.head_position, &actor->state.action_data.guard.guard_direction, 2.5f, actor_action_debug_color(actor_index));
				}
				break;

			case _actor_action_uncover:
			case _actor_action_search:
				{
					struct pursuit_location *pursuit_location = actor_get_pursuit_location(actor_index);
					long delay = 0;

					match_assert(THIS_FILE, 2704, pursuit_location != NULL);
					switch (pursuit_location->type)
					{
					case 0:
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "targ(%d)", actor->firing_positions.pursuit_positions_count), actor_action_debug_color(actor_index));
						break;
					case 1:
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "pt(%d)", actor->firing_positions.pursuit_positions_count), actor_action_debug_color(actor_index));
						break;
					default:
						render_debug_string_at_point(TRUE, ai_debug_drawstack(), "undirected", actor_action_debug_color(actor_index));
						break;
					}

					if (actor->state.action == _actor_action_uncover)
					{
						delay = actor->state.action_data.uncover.uncover_remaining_time;
					}
					else if (actor->state.action == _actor_action_search)
					{
						delay = MIN(actor->state.action_data.search.search_remaining_time, 120 - actor->state.action_data.search.search_failure_timer);
					}
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "delay %d", delay), actor_action_debug_color(actor_index));
				}
				break;

			case _actor_action_vehicle:
				if (actor->state.action_data.vehicle.started_entry)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "entering", global_real_argb_darkgreen);
				}
				else
				{
					char vehicle_string[1024];

					csstrcpy(vehicle_string, "");
					if (actor->state.action_data.vehicle.currently_correct_facing)
					{
						csstrcat(vehicle_string, "facing-ok ");
					}
					if (actor->state.action_data.vehicle.currently_within_range)
					{
						csstrcat(vehicle_string, "range-ok ");
					}
					if (actor->state.action_data.vehicle.fake_entry_potential_timer > 0)
					{
						csstrcat(vehicle_string, csprintf(temporary, "fake-entry %d ", actor->state.action_data.vehicle.fake_entry_potential_timer));
					}
					if (actor_path_has_path(actor_index))
					{
						if (actor_path_at_destination(actor_index))
						{
							csstrcat(vehicle_string, "destination-");
						}
						csstrcat(vehicle_string, "moving ");
					}
					if (actor->state.action_data.vehicle.lock_facing)
					{
						csstrcat(vehicle_string, "locked ");
					}
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), vehicle_string, global_real_argb_darkgreen);
					render_debug_line(TRUE, &actor->input.position.body_position, &actor->state.action_data.vehicle.destination_point, global_real_argb_darkgreen);
					render_debug_vector(TRUE, &actor->state.action_data.vehicle.destination_point, &actor->state.action_data.vehicle.destination_facing, 1.0f, global_real_argb_yellow);
				}
				break;

			case _actor_action_charge:
				switch (actor->state.action_data.charge.goal)
				{
				case 0:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "charge", global_real_argb_red);
					break;
				case 1:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(),
						csprintf(temporary, "stalk%s %s disc%d",
							actor->state.action_data.charge.stalking_catch_target ? " catchtarget" : "",
							actor->state.action_data.charge.stalking_currently_exposed ? " exposed" : "",
							actor->state.action_data.charge.stalking_discovery_timer),
						global_real_argb_blue);
					break;
				case 2:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "melee", global_real_argb_red);
					break;
				case 3:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "melee-leap", global_real_argb_red);
					break;
				case 4:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "strafe", global_real_argb_red);
					break;
				case 5:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "ramming", global_real_argb_red);
					break;
				}
				if (actor->emotions.berserk)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "berserk", global_real_argb_red);
				}
				break;

			case _actor_action_obey:
				if (actor->state.action_data.obey.command_list_index != NONE)
				{
					struct ai_command_list *command_list = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, actor->state.action_data.obey.command_list_index, struct ai_command_list);
					struct ai_command_definition *command = NULL;

					if (!actor->meta.swarm)
					{
						render_debug_string_at_point(TRUE, ai_debug_drawstack(),
							csprintf(temporary, "command-list %s: #%d of #%d", command_list->name, (byte)actor->state.action_data.obey.simple_control.current_command_index + 1, command_list->commands.count),
							global_real_argb_purple);

						if ((byte)actor->state.action_data.obey.simple_control.current_command_index < command_list->commands.count)
						{
							command = TAG_BLOCK_GET_ELEMENT(&command_list->commands, (byte)actor->state.action_data.obey.simple_control.current_command_index, struct ai_command_definition);
						}

						if (actor->state.action_data.obey.simple_control.metadata_flags & FLAG(1))
						{
							render_debug_string_at_point(TRUE, ai_debug_drawstack(), "finished", global_real_argb_purple);
						}

						if (command)
						{
							boolean render_second_point = FALSE;
							boolean render_angle = FALSE;

							switch (command->atom_type)
							{
							case 2:
								render_second_point = TRUE;
							case 1:
								if (actor->state.action_data.obey.complex_control.destination_valid)
								{
									render_debug_sphere(TRUE, &actor->state.action_data.obey.complex_control.destination_point,
										actor->state.action_data.obey.complex_control.destination_radius_valid ? actor->state.action_data.obey.complex_control.destination_radius : 0.5f,
										global_real_argb_purple);
								}
								goto render_points;
							case 3:
								render_angle = TRUE;
							case 4:
							case 7:
							case 8:
							render_points:
								{
									short point_index = command->point1_index;
									real_point3d label_point;

									if (point_index >= 0 && point_index < command_list->points.count)
									{
										struct ai_command_point_definition *point = TAG_BLOCK_GET_ELEMENT(&command_list->points, point_index, struct ai_command_point_definition);

										render_debug_line(TRUE, &actor->input.position.head_position, &point->position, global_real_argb_purple);
										point_from_line3d(&point->position, global_up3d, 0.1f, &label_point);
										render_debug_string_at_point(TRUE, &label_point, csprintf(temporary, "%d", command->point1_index), global_real_argb_purple);
									}
									else if (render_angle && command->parameter2 >= 0.0f && command->parameter2 < 360.0f)
									{
										vector3d_from_angle((real_vector3d *)&label_point, command->parameter2);
										render_debug_vector(TRUE, &actor->input.position.head_position, (real_vector3d *)&label_point, 1.5f, global_real_argb_purple);
									}
									else
									{
										render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "error: invalid point 1 specified (%d)", point_index), global_real_argb_purple);
									}

									if (render_second_point)
									{
										point_index = command->point2_index;

										if (point_index >= 0 && point_index < command_list->points.count)
										{
											struct ai_command_point_definition *point = TAG_BLOCK_GET_ELEMENT(&command_list->points, point_index, struct ai_command_point_definition);

											render_debug_line(TRUE, &actor->input.position.head_position, &point->position, global_real_argb_purple);
											point_from_line3d(&point->position, global_up3d, 0.1f, &label_point);
											render_debug_string_at_point(TRUE, &label_point, csprintf(temporary, "%d", command->point2_index), global_real_argb_purple);
										}
										else
										{
											render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "error: invalid point 2 specified (%d)", point_index), global_real_argb_purple);
										}
									}
								}
								break;
							}

							action_obey_describe_command(global_scenario_get(), command, temporary, 256);
							render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_purple);
						}
					}
				}
				break;
			}
		}

		if (ai_debug.render_shooting)
		{
			if (actor_debug->firing_decision != 3)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(),
					csprintf(temporary, "%srof %.1f err %.1f dmg %.1f blk %d",
						actor_move_animation_busy(actor_index) ? "busy " : "",
						actor_debug->shooting_rof,
						actor->control.burst_error,
						actor->control.burst_damage_modifier,
						actor->control.blocked_communication_timer),
					global_real_argb_white);

				if (actor->emotions.berserk)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "berserk", global_real_argb_yellow);
				}
				else if (actor->control.firing_at_new_target)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "newtarget %d", variant_definition->ranged_combat.new_target_pattern_time * 30.0f - actor->control.current_fire_target_timer), global_real_argb_blue);
				}
				else if (actor->control.firing_while_moving)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "moving", global_real_argb_green);
				}

				switch (actor->control.fire_state)
				{
				case 0:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "none", global_real_argb_red);
					break;
				case 1:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "delay %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case 2:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "burst %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case 3:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "pause %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				case 4:
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "wildfire %d", actor->control.fire_state_timer), global_real_argb_red);
					break;
				default:
					match_halt(THIS_FILE, 3012);
					break;
				}
			}

			if (actor_debug->firing_decision >= 0 && actor_debug->firing_decision < 20)
			{
				char const *firing_decision_names[] =
				{
					"firing disabled",
					"animation busy",
					"wrong target",
					"no target",
					"outside active region",
					"not visible",
					"outside range",
					"blocked",
					"first burst align",
					"first burst delay",
					"burst pause align",
					"burst pause",
					"firing wildly",
					"bursting",
					"in midair",
					"not crouching",
					"not standing",
					"not stationary",
					"underwater",
					"minimum range"
				};

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), firing_decision_names[actor_debug->firing_decision], global_real_argb_blue);
			}
		}

		if (ai_debug.render_grenades)
		{
			if (actor_debug->grenade_eval_time != NONE && actor_debug->grenade_eval_time + TICKS_PER_SECOND / 4 >= game_time_get())
			{
				switch (actor_debug->grenade_decision)
				{
				case 0: csstrcpy(temporary, "in vehicle"); break;
				case 1: csstrcpy(temporary, "unit busy"); break;
				case 2: sprintf(temporary, "dmg %.2f", actor_debug->grenade_current_damage); break;
				case 3: csstrcpy(temporary, "no grenades"); break;
				case 4: sprintf(temporary, "random %.2f > %.2f", actor_debug->grenade_random_value, actor_debug->grenade_random_chance); break;
				case 5: sprintf(temporary, "encounter time %d", actor_debug->grenade_encounter_timeout_ticks); break;
				case 6: csstrcpy(temporary, "no target"); break;
				case 7: sprintf(temporary, "not enough enemy %d < %d", actor_debug->grenade_enemy_count, actor_debug->grenade_required_enemy_count); break;
				case 8: csstrcpy(temporary, "collateral dmg"); break;
				case 9: csstrcpy(temporary, "no trajectory"); break;
				case 10: csstrcpy(temporary, "success"); break;
				default: csstrcpy(temporary, "<unknown>"); break;
				}
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_pink);
			}

			if (actor->control.grenade_trying_to_throw)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(),
					csprintf(temporary, "trying: %sbusy dmg %.1f",
						(actor->meta.unit_index != NONE && unit_is_busy(actor->meta.unit_index)) ? "" : "not-",
						unit ? unit->object.current_body_damage : 0.0f),
					global_real_argb_pink);
			}
		}

		if (ai_debug.render_danger_zones && actor->danger_zone.danger_type > 0)
		{
			real_argb_color const *color = actor->danger_zone.currently_perceived
				? (actor->danger_zone.acknowledgement_timer > 0 ? global_real_argb_white : (actor->danger_zone.noticed_danger ? global_real_argb_yellow : global_real_argb_blue))
				: global_real_argb_darkgreen;

			render_debug_line(TRUE, &actor->input.position.head_position, &actor->danger_zone.position, color);
			render_debug_sphere(TRUE, &actor->danger_zone.position, actor->danger_zone.danger_radius, global_real_argb_red);
			render_debug_vector(TRUE, &actor->danger_zone.position, &actor->danger_zone.velocity, 45.0f, global_real_argb_red);
			render_debug_sphere(TRUE, &actor->danger_zone.bounding_sphere_center, actor->danger_zone.bounding_sphere_radius, global_real_argb_orange);

			if (actor->danger_zone.danger_type == 2)
			{
				render_debug_string_at_point(TRUE, &actor->danger_zone.position,
					actor->danger_zone.projectile.time_until_explosion == NONE ? "NONE" : csprintf(temporary, "%d", actor->danger_zone.projectile.time_until_explosion),
					color);
			}
			if (actor->danger_zone.danger_type == 1)
			{
				render_debug_string_at_point(TRUE, &actor->danger_zone.position,
					actor->danger_zone.suicide.time_until_death == NONE ? "NONE" : csprintf(temporary, "%d", actor->danger_zone.suicide.time_until_death),
					color);
			}

			if (actor_debug->danger_avoidance_time != NONE && actor_debug->danger_avoidance_time + TICKS_PER_SECOND / 2 >= game_time_get())
			{
				boolean render_decision = TRUE;

				if (actor_debug->danger_abandoned_path)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "discarded fp", global_real_argb_magenta);
				}

				switch (actor_debug->danger_decision)
				{
				case 0: render_decision = FALSE; break;
				case 1: csstrcpy(temporary, "unnoticed"); break;
				case 2: csstrcpy(temporary, "animation busy"); break;
				case 3: csstrcpy(temporary, "in vehicle"); break;
				case 4: sprintf(temporary, "far away (%.1f > %.1f)", actor_debug->danger_far_distance, actor_debug->danger_far_radius); break;
				case 5: sprintf(temporary, "outside (%.1f > %.1f)", actor_debug->danger_zone_distance, actor_debug->danger_zone_radius); break;
				case 6: csstrcpy(temporary, "evasion not allowed"); break;
				case 7: csstrcpy(temporary, "no safe direction"); break;
				case 8:
					if (actor_debug->danger_intersect_time == REAL_MAX)
					{
						csstrcpy(temporary, "no desire (no int'n)");
					}
					else
					{
						sprintf(temporary, "no desire (int'n %.1f)", actor_debug->danger_intersect_time);
					}
					break;
				case 9: csstrcpy(temporary, "can avoid"); break;
				case 10: csstrcpy(temporary, "imminent explosion"); break;
				case 11: csstrcpy(temporary, "imminent impact"); break;
				case 12: csstrcpy(temporary, "no animation"); break;
				case 13: csstrcpy(temporary, "attached to us"); break;
				default: csstrcpy(temporary, "<error>"); break;
				}

				if (render_decision)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_magenta);
				}
			}

			if (actor_debug->dive_decision_time != NONE && actor_debug->dive_decision_time + TICKS_PER_SECOND / 2 >= game_time_get())
			{
				switch (actor_debug->dive_decision)
				{
				case 0: csstrcpy(temporary, "not attempted"); break;
				case 1: csstrcpy(temporary, "cannot move"); break;
				case 2: csstrcpy(temporary, "animation unavailable"); break;
				case 3: csstrcpy(temporary, "animation failed"); break;
				case 4: csstrcpy(temporary, "success"); break;
				default: csstrcpy(temporary, "<error>"); break;
				}
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_purple);
			}
		}

		if (ai_debug.render_trigger && TEST_FLAG(actor->output.control_flags, _unit_control_weapon_primary_trigger_bit))
		{
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "trigger %.1f", actor->output.analog_primary_trigger), global_real_argb_yellow);
		}

		if (ai_debug.render_control && actor->meta.unit_index != NONE)
		{
			char const *control_flag_names[] =
			{
				"crouch",
				"jump",
				"user1",
				"user2",
				"light",
				"exactfacing",
				"action",
				"equipment",
				"lookdontturn",
				"forcealert",
				"reload",
				"trigger",
				"trigger2",
				"grenade"
			};
			short num_flags = 0;
			short i;

			csstrcpy(temporary, "");
			for (i = 0; i < 15; i++)
			{
				if (TEST_FLAG(actor->output.control_flags, i))
				{
					if (num_flags > 0)
					{
						csstrcat(temporary, " ");
					}
					if (i < NUMBEROF(control_flag_names))
					{
						csstrcat(temporary, control_flag_names[i]);
					}
					else
					{
						char buffer[80];

						sprintf(buffer, "<unknown %d>", i);
						csstrcat(temporary, buffer);
					}
					num_flags++;
				}
			}
			if (num_flags > 0)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_yellow);
			}

			num_flags = 0;
			csstrcpy(temporary, "");
			for (i = 0; i < 15; i++)
			{
				if (TEST_FLAG(actor->output.persistent_control_flags, i))
				{
					if (num_flags > 0)
					{
						csstrcat(temporary, " ");
					}
					if (i < NUMBEROF(control_flag_names))
					{
						csstrcat(temporary, control_flag_names[i]);
					}
					else
					{
						char buffer[80];

						sprintf(buffer, "<unknown %d>", i);
						csstrcat(temporary, buffer);
					}
					num_flags++;
				}
			}
			if (num_flags > 0)
			{
				char buffer[80];

				sprintf(buffer, ": persistent %d", actor->output.persistent_control_ticks);
				csstrcat(temporary, buffer);
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_orange);
			}

			{
				char const *movement_names[5] = { "noncombat", "asleep", "combat", "flee" };
				char const *aiming_speed_names[] = { "alert", "casual" };

				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "m-%s a-%s", movement_names[actor->output.movement_type], aiming_speed_names[actor->output.aiming_speed]), global_real_argb_magenta);
			}

			if (TEST_FLAG(actor->output.control_flags, _unit_control_weapon_primary_trigger_bit))
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "analog %.2f", actor->output.analog_primary_trigger), global_real_argb_cyan);
			}

			if (actor->output.animation.impulse != NONE)
			{
				real_point3d base_point;
				real_vector3d alignment_vector;

				point_from_line3d(&actor->input.position.body_position, global_up3d, 0.2f, &base_point);
				*(real_vector2d *)&alignment_vector = actor->output.animation.alignment_vector;
				alignment_vector.k = 0.0f;
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "animation %d", actor->output.animation.impulse), global_real_argb_pink);
				render_debug_vector(TRUE, &base_point, &alignment_vector, 1.0f, global_real_argb_pink);
			}

			{
				real_point3d p0;
				real_point3d p1;

				point_from_line3d(&actor->input.position.head_position, global_up3d, 0.01f, &p0);
				point_from_line3d(&actor->input.position.head_position, &actor->output.facing_vector, 1.3f, &p1);
				point_from_line3d(&p1, global_up3d, 0.01f, &p1);
				render_debug_line(TRUE, &p0, &p1, global_real_argb_red);

				point_from_line3d(&actor->input.position.head_position, &actor->output.aiming_vector, 1.2f, &p1);
				point_from_line3d(&p1, global_up3d, 0.02f, &p1);
				render_debug_line(TRUE, &p0, &p1, global_real_argb_green);

				point_from_line3d(&actor->input.position.head_position, &actor->output.looking_vector, 1.1f, &p1);
				point_from_line3d(&p1, global_up3d, 0.03f, &p1);
				render_debug_line(TRUE, &p0, &p1, global_real_argb_blue);

				if (unit->object.type == _object_type_biped && unit->object.parent_object_index == NONE)
				{
					struct biped_definition *biped = biped_definition_get(unit->definition_index);
					real_vector3d facing_vector;
					real_vector3d throttle_vector;

					unit_get_facing_vector(actor->meta.unit_index, &facing_vector);
					if (TEST_FLAG(biped->biped.flags, _biped_definition_flying_bit))
					{
						real_vector3d left_vector, up_vector;

						biped_build_flying_axes(&facing_vector, &left_vector, &up_vector);
						scale_vector3d(&facing_vector, actor->output.throttle.i, &throttle_vector);
						point_from_line3d((real_point3d *)&throttle_vector, &left_vector, actor->output.throttle.j, (real_point3d *)&throttle_vector);
						point_from_line3d((real_point3d *)&throttle_vector, &up_vector, actor->output.throttle.k, (real_point3d *)&throttle_vector);
					}
					else
					{
						real_vector3d planar_left;

						set_real_vector3d(&planar_left, -facing_vector.j, facing_vector.i, 0.0f);
						scale_vector3d(&facing_vector, actor->output.throttle.i, &throttle_vector);
						point_from_line3d((real_point3d *)&throttle_vector, &planar_left, actor->output.throttle.j, (real_point3d *)&throttle_vector);
					}

					point_from_line3d(&actor->input.position.body_position, global_up3d, 0.1f, &p0);
					render_debug_vector(TRUE, &p0, &throttle_vector, 1.0f, global_real_argb_purple);
				}
			}
		}

		if (ai_debug.render_charge_decisions
			&& actor_debug->charge_last_time != NONE
			&& actor_debug->charge_last_time + TICKS_PER_SECOND >= game_time_get())
		{
			switch (actor_debug->charge_decision)
			{
			case 0: csstrcpy(temporary, "vehicle-success"); break;
			case 1: csstrcpy(temporary, "vehicle-notdriver"); break;
			case 2: csstrcpy(temporary, "melee-swarmcan't"); break;
			case 3: csstrcpy(temporary, "melee-inhibited"); break;
			case 4: csstrcpy(temporary, "melee-notarget"); break;
			case 5: sprintf(temporary, "melee-noanimation (%sairborne)", actor_debug->charge_leaping ? "" : "not-"); break;
			case 6: sprintf(temporary, "melee-cannotmove (%f)", actor_debug->charge_accept_radius); break;
			case 7: sprintf(temporary, "melee-success (%sairborne)", actor_debug->charge_leaping ? "" : "not-"); break;
			case 8: csstrcpy(temporary, "stalking-success"); break;
			case 9: csstrcpy(temporary, "close-success"); break;
			default: sprintf(temporary, "<unknown charge-setup decision %d>", actor_debug->charge_decision); break;
			}
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_red);
		}

		if (ai_debug.render_melee_check
			&& actor_debug->last_melee_time != NONE
			&& actor_debug->last_melee_time + TICKS_PER_SECOND >= game_time_get())
		{
			render_debug_vector(TRUE, &actor_debug->melee_origin, &actor_debug->melee_facing_vector, 1.5f, global_real_argb_red);
			render_debug_point(TRUE, &actor_debug->melee_target_position, 0.2f, global_real_argb_red);
			if (!actor_debug->melee_point_blank)
			{
				real_point3d p0, p1, center;
				real_vector3d perpendicular;

				render_debug_line(TRUE, &actor_debug->melee_target_position, &actor_debug->melee_estimated_target_position, global_real_argb_purple);
				render_debug_sphere(TRUE, &actor_debug->melee_estimated_target_position, 0.2f, global_real_argb_purple);

				point_from_line3d(&actor_debug->melee_origin, &actor_debug->melee_vector_to_target, actor_debug->melee_maximum_range, &p0);
				render_debug_line(TRUE, &actor_debug->melee_origin, &p0, global_real_argb_green);
				point_from_line3d(&actor_debug->melee_origin, &actor_debug->melee_vector_to_target, actor_debug->melee_minimum_range, &center);
				perpendicular3d(&actor_debug->melee_vector_to_target, &perpendicular);
				point_from_line3d(&center, &perpendicular, 0.3f, &p0);
				point_from_line3d(&center, &perpendicular, -0.3f, &p1);
				render_debug_line(TRUE, &p0, &p1, global_real_argb_green);
			}
			render_debug_vector(TRUE, &actor_debug->melee_origin, &actor_debug->melee_vector_to_target, 2.0f,
				actor_debug->melee_attack
					? (actor_debug->melee_point_blank ? global_real_argb_yellow : global_real_argb_purple)
					: global_real_argb_white);
		}

		if (ai_debug.render_vehicle_avoidance
			&& actor_debug->vehicle_avoidance_time != NONE
			&& actor_debug->vehicle_avoidance_time + TICKS_PER_SECOND >= game_time_get())
		{
			real_point3d p0, p1;
			real_point3d hit_point;
			real_vector3d vector;

			render_debug_line(TRUE, &actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_intended_entry_point, global_real_argb_green);
			render_debug_sphere(TRUE, &actor_debug->vehicle_center, actor_debug->vehicle_radius, global_real_argb_yellow);

			p0 = p1 = actor_debug->vehicle_intended_entry_point;
			AI_DEBUG_RENDER_CROSS(p0, p1, global_real_argb_red);

			vector_from_points3d(&actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_intended_entry_point, &vector);
			point_from_line3d(&actor_debug->vehicle_avoidance_point, &vector, actor_debug->vehicle_intersect_t, &hit_point);
			p0 = p1 = hit_point;
			AI_DEBUG_RENDER_CROSS(p0, p1, global_real_argb_blue);

			if (actor_debug->vehicle_modified)
			{
				render_debug_line(TRUE, &actor_debug->vehicle_center, &actor_debug->vehicle_modified_point, global_real_argb_yellow);
				render_debug_line(TRUE, &actor_debug->vehicle_avoidance_point, &actor_debug->vehicle_modified_point, global_real_argb_red);
				p0 = p1 = actor_debug->vehicle_modified_point;
				AI_DEBUG_RENDER_CROSS(p0, p1, global_real_argb_blue);
			}
		}

		if (ai_debug.render_projectile_aiming
			&& actor_debug->aim_last_time != NONE
			&& actor_debug->aim_last_time + TICKS_PER_SECOND / 2 >= game_time_get())
		{
			real_point3d p0, p1;

			p0 = p1 = actor_debug->aim_last_origin;
			AI_DEBUG_RENDER_CROSS(p0, p1, global_real_argb_blue);

			render_debug_vector(TRUE, &actor_debug->aim_last_origin, &actor_debug->aim_last_vector, 2.0f, actor_debug->aim_last_by_vector ? global_real_argb_blue : global_real_argb_red);
			if (!actor_debug->aim_last_by_vector)
			{
				render_debug_sphere(TRUE, &actor_debug->aim_last_target, 0.2f, global_real_argb_red);
			}
			if (actor_debug->aim_last_rotated)
			{
				render_debug_vector(TRUE, &actor->input.position.head_position, &actor_debug->aim_last_rotated_original_vector, 1.0f, global_real_argb_white);
				render_debug_vector(TRUE, &actor_debug->aim_last_origin, &actor_debug->aim_last_rotated_vector, 2.0f, global_real_argb_purple);
			}
		}

		if (ai_debug.render_burst_geometry && actor->control.fire_state == 2)
		{
			real_point3d p0, p1;

			render_debug_line(TRUE, &actor->control.burst_initial_position, &actor_debug->burst_last_known_position, global_real_argb_green);
			if (magnitude_squared3d(&actor_debug->burst_lead_vector) > 0.0001f)
			{
				render_debug_vector(TRUE, &actor_debug->burst_tracked_position, &actor_debug->burst_lead_vector, 1.0f, global_real_argb_purple);
			}

			p0 = p1 = actor->control.burst_origin;
			AI_DEBUG_RENDER_CROSS(p0, p1, global_real_argb_blue);

			render_debug_sphere(TRUE, &actor->control.burst_target, 0.1f, global_real_argb_red);
			render_debug_vector(TRUE, &actor->control.burst_target, &actor->control.burst_adjustment, 5.0f, global_real_argb_red);
		}

		if (render_exclusive && ai_debug.render_vision_cones)
		{
			real maximum_distance;
			real perception_factor;
			real_point3d last_points[2][2][2];
			real const angle_step = DEGREES_TO_RADIANS(5.0f);
			real_argb_color const *const *colors[2] = { &global_real_argb_red, &global_real_argb_blue };
			real angle;

			maximum_distance = actor_definition->perception.maximum_vision_distance;
			perception_factor = 1.0f;

			render_debug_vector(TRUE, &actor->input.position.head_position, &actor->input.looking_vector, maximum_distance * perception_factor, global_real_argb_yellow);

			for (angle = 0.0f; angle < actor_definition->perception.peripheral_vision_angle + angle_step; angle += angle_step)
			{
				real_point3d current_points[2][2][2];
				real distances[2];
				real_vector3d direction_vector[2][2];
				short ring_index;
				short side_index;
				short height_index;
				real actual_angle = MIN(angle, actor_definition->perception.peripheral_vision_angle);

				{
					real cosine_vertical_angle[2];
					real cosine_horizontal_angle = cosine(actual_angle);
					real sine_horizontal_angle = sine(actual_angle);
					real sine_vertical_angle[2];

					cosine_vertical_angle[0] = cosine(DEGREES_TO_RADIANS(30.0f));
					sine_vertical_angle[0] = sine(DEGREES_TO_RADIANS(30.0f));
					cosine_vertical_angle[1] = cosine(DEGREES_TO_RADIANS(45.0f));
					sine_vertical_angle[1] = -sine(DEGREES_TO_RADIANS(45.0f));

					for (side_index = 0; side_index < 2; side_index++)
					{
						for (height_index = 0; height_index < 2; height_index++)
						{
							real_vector3d headspace_vector;

							headspace_vector.i = cosine_horizontal_angle * cosine_vertical_angle[height_index];
							headspace_vector.j = (real)(side_index == 0 ? 1 : -1) * sine_horizontal_angle * cosine_vertical_angle[height_index];
							headspace_vector.k = sine_vertical_angle[height_index];

							direction_vector[side_index][height_index] = *global_zero_vector3d;
							point_from_line3d((real_point3d *)&direction_vector[side_index][height_index], &actor->input.looking_vector, headspace_vector.i, (real_point3d *)&direction_vector[side_index][height_index]);
							point_from_line3d((real_point3d *)&direction_vector[side_index][height_index], &actor->input.looking_left_vector, headspace_vector.j, (real_point3d *)&direction_vector[side_index][height_index]);
							point_from_line3d((real_point3d *)&direction_vector[side_index][height_index], &actor->input.looking_up_vector, headspace_vector.k, (real_point3d *)&direction_vector[side_index][height_index]);
						}
					}
				}

				actor_get_vision_distances(actor_index, maximum_distance, perception_factor, actual_angle, &distances[0], &distances[1]);

				for (ring_index = 0; ring_index < 2; ring_index++)
				{
					for (side_index = 0; side_index < 2; side_index++)
					{
						for (height_index = 0; height_index < 2; height_index++)
						{
							point_from_line3d(&actor->input.position.head_position, &direction_vector[side_index][height_index], distances[ring_index], &current_points[ring_index][side_index][height_index]);
							if (angle > 0.0f || side_index == 0)
							{
								render_debug_line(TRUE, &current_points[ring_index][side_index][height_index], &actor->input.position.head_position, *colors[ring_index]);
							}
							if (angle > 0.0f)
							{
								render_debug_line(TRUE, &last_points[ring_index][side_index][height_index], &current_points[ring_index][side_index][height_index], *colors[ring_index]);
							}
						}
						if (angle > 0.0f || side_index == 0)
						{
							render_debug_line(TRUE, &current_points[ring_index][side_index][0], &current_points[ring_index][side_index][1], *colors[ring_index]);
						}
					}
				}
				csmemcpy(last_points, current_points, sizeof(last_points));
			}
		}

		if (render_exclusive && ai_debug.render_detailed_state)
		{
			short tabs[] = { 100, 175, 250, 325, 400, 475, 550 };
			char detail_buffer[1024];
			struct prop_iterator iterator;
			struct prop_datum *prop;

			sprintf(detail_buffer, "|n|n|n|n");

			if (actor->meta.unit_index != NONE)
			{
				sprintf(detail_buffer + csstrlen(detail_buffer), "body|t%3.2f|t[0.0,%3.2f]|nshield|t%3.2f|t[0.0,%3.2f]|n|n",
					object_get_actual_body_vitality(actor->meta.unit_index),
					object_get_maximum_body_vitality(actor->meta.unit_index),
					object_get_actual_shield_vitality(actor->meta.unit_index),
					object_get_maximum_shield_vitality(actor->meta.unit_index));
			}

			sprintf(detail_buffer + csstrlen(detail_buffer), "|ntype|tstate|tvis|taud|tlos|ttarget|tlook|n");

			prop_iterator_new(&iterator, actor_index);
			while ((prop = prop_iterator_next(&iterator)) != NULL)
			{
				char const *states[] = { "-----", "->ack", "ack->", " ack ", "u/orph", "i/orph" };
				char const *perceptions[4] = { "", "part", "full" };
				char const *lines_of_sight[] = { "clear", "occl", "f/cvr", "to/cvr", "obstr" };
				char const *light_levels[] = { " (dark)", " (dim)", "" };

				sprintf(detail_buffer + csstrlen(detail_buffer), "%s|t%s|t%s%s|t%s|t%s|t%3.2f|t%3.2f|n",
					tag_get_name(object_get(prop->unit_index)->definition_index),
					states[prop->state],
					perceptions[prop->visibility],
					light_levels[prop->lighting],
					perceptions[prop->audibility],
					lines_of_sight[prop->line_of_sight],
					prop->target_weight,
					prop->look_interest);
			}

			draw_string_set_tab_stops(tabs, NUMBEROF(tabs));
			draw_string_set_color(global_real_argb_white);
			rasterizer_draw_string(NULL, NULL, NULL, 0, detail_buffer);
			draw_string_set_tab_stops(NULL, 0);
		}

		if (ai_debug.render_paths && (!ai_debug.render_paths_selected_only || render_exclusive))
		{
			if (ai_debug.render_paths_current && actor_path_has_path(actor_index))
			{
				real_argb_color const *color = actor->control.path.at_destination
					? global_real_argb_yellow
					: (actor->control.path.path.steps_finish_path ? global_real_argb_pink : global_real_argb_purple);
				short first_index = actor->control.path.path.step_index;
				real_point3d offset_point;
				short index;

				render_debug_line_offset(TRUE, &actor->input.position.body_position, &actor->control.path.path.steps[first_index].point, color, 0.1f);
				for (index = first_index; index < actor->control.path.path.step_count; index++)
				{
					if (index > first_index)
					{
						render_debug_line_offset(TRUE, &actor->control.path.path.steps[index - 1].point, &actor->control.path.path.steps[index].point, color, 0.1f);
					}
					point_from_line3d(&actor->control.path.path.steps[index].point, global_up3d, 0.1f, &offset_point);
					render_debug_tick(TRUE, &offset_point, global_up3d, 0.02f, color);
				}

				point_from_line3d(&actor->control.path.path.endpoint.point, global_up3d, 0.1f, &offset_point);
				render_debug_sphere(TRUE, &offset_point, 0.15f, color);
			}

			if (actor_path_has_path(actor_index))
			{
				sprintf(temporary, "following path (%d/%d%s)",
					actor->control.path.path.step_index,
					actor->control.path.path.step_count,
					actor_path_at_destination(actor_index) ? " (at destination)" : "");
			}
			else
			{
				csstrcpy(temporary, "no current path");
			}

			if (actor->emotions.ignorant_of_broken_surfaces)
			{
				csstrcat(temporary, " [ignorant]");
			}
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), temporary, global_real_argb_orange);

			if (actor_debug->last_path_refresh_time == NONE || actor_debug->last_path_refresh_time + 5 * TICKS_PER_SECOND < game_time_get())
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), "not refreshing path", global_real_argb_blue);
			}
			else
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "path refreshed (%d)", game_time_get() - actor_debug->last_path_refresh_time), global_real_argb_blue);

				if (!path || !path->valid)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), "path debugging not available", global_real_argb_red);
				}
				else
				{
					ai_debug_render_path_storage(path);
				}
			}
		}

	}
}

static void ai_debug_render_all_actors(boolean render_inactive)
{
	struct actor_iterator iterator;

	actor_iterator_new(&iterator, !render_inactive);

	while (actor_iterator_next(&iterator))
	{
		ai_debug_render_actor(iterator.index, iterator.index == ai_debug.selected_actor_index, NULL);
	}
}

static void ai_debug_render_encounter(long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	long pursuit_history_start_time = NONE;
	long owner_actor_indices[MAXIMUM_DEBUG_FIRING_POSITIONS];
	short position_index;

	{
		struct encounter_actor_iterator iterator;

		encounter_actor_iterator_new(&iterator, encounter_index);
		while (encounter_actor_iterator_next(&iterator))
		{
			boolean selected = ai_debug.selected_actor_index == iterator.index;

			if (selected || ai_debug.selected_actor_index == NONE || ai_debug.render_all_actors)
			{
				ai_debug_render_actor(iterator.index, selected, &pursuit_history_start_time);
			}
		}
	}

	if (global_ai_debug_firing_position_color_count == NONE)
	{
		for (global_ai_debug_firing_position_color_count = 0;
			global_ai_debug_firing_position_colors[global_ai_debug_firing_position_color_count].alpha <= 1.0f &&
			global_ai_debug_firing_position_colors[global_ai_debug_firing_position_color_count].red <= 1.0f &&
			global_ai_debug_firing_position_colors[global_ai_debug_firing_position_color_count].green <= 1.0f &&
			global_ai_debug_firing_position_colors[global_ai_debug_firing_position_color_count].blue <= 1.0f;
			global_ai_debug_firing_position_color_count++)
		{
		}
	}

	encounter_build_firing_position_owner_actor_indices(encounter_index, owner_actor_indices);

	for (position_index = 0; position_index < encounter_definition->firing_positions.count; position_index++)
	{
		struct firing_position_definition *position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, position_index, struct firing_position_definition);
		real_argb_color const *colors[MAXIMUM_NUMBER_OF_FIRING_POSITION_GROUPS];
		boolean outline[MAXIMUM_NUMBER_OF_FIRING_POSITION_GROUPS];
		real_point3d quad[4];
		long num_firing_position_colors = 0;
		real_point3d point;
		long color_index;

		quad[0].z = quad[1].z = quad[2].z = quad[3].z = position->position.z + 0.05f;
		quad[0].x = quad[3].x = position->position.x - 0.25f;
		quad[1].x = quad[2].x = position->position.x + 0.25f;
		quad[0].y = quad[1].y = position->position.y - 0.25f;
		quad[2].y = quad[3].y = position->position.y + 0.25f;
		csmemset(outline, 0, sizeof(outline));

		if (ai_debug.selected_actor_index == NONE || actor_get(ai_debug.selected_actor_index)->meta.encounter_index != ai_debug.selected_encounter_index)
		{
			if (!game_in_editor())
			{
				colors[num_firing_position_colors++] = &global_ai_debug_firing_position_colors[position->group_index % global_ai_debug_firing_position_color_count];
			}
		}
		else
		{
			real_argb_color const **group_colors[] =
			{
				&global_real_argb_red,
				&global_real_argb_orange,
				&global_real_argb_green,
				&global_real_argb_blue,
				&global_real_argb_lightblue,
				&global_real_argb_green,
				&global_real_argb_aqua
			};
			struct actor_datum *actor = actor_get(ai_debug.selected_actor_index);
			struct encounter_definition *actor_encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&actor_encounter_definition->squads, actor->meta.squad_index, struct squad_definition);
			short first_group;
			short second_group;

			if (squad_definition->firing_position_groups[(short)((actor->emotions.currently_defending ? 3 : 0) + 2)] & FLAG(position->group_index))
			{
				colors[num_firing_position_colors++] = global_real_argb_green;
			}

			if (actor->state.searching)
			{
				first_group = (actor->emotions.currently_defending ? 3 : 0) + 1;
				second_group = actor->emotions.currently_defending ? 3 : 0;
			}
			else
			{
				first_group = actor->emotions.currently_defending ? 3 : 0;
				second_group = (actor->emotions.currently_defending ? 3 : 0) + 1;
			}

			if (squad_definition->firing_position_groups[first_group] & FLAG(position->group_index))
			{
				outline[num_firing_position_colors] = TRUE;
				colors[num_firing_position_colors++] = *group_colors[first_group];
			}
			else if (squad_definition->firing_position_groups[second_group] & FLAG(position->group_index))
			{
				outline[num_firing_position_colors] = TRUE;
				colors[num_firing_position_colors++] = *group_colors[second_group];
			}

			if (squad_definition->firing_position_groups[6] & FLAG(position->group_index))
			{
				colors[num_firing_position_colors++] = global_real_argb_aqua;
			}

			if (num_firing_position_colors == 0)
			{
				colors[0] = global_real_argb_white;
				num_firing_position_colors = 1;
			}
			else
			{
				match_assert(THIS_FILE, 950, num_firing_position_colors < MAXIMUM_NUMBER_OF_FIRING_POSITION_GROUPS);
			}
		}

		if (owner_actor_indices[position_index] != NONE)
		{
			real_point3d owner_quad[4];

			actor_get(owner_actor_indices[position_index]);
			owner_quad[0].z = owner_quad[1].z = owner_quad[2].z = owner_quad[3].z = position->position.z + 0.05f;
			owner_quad[0].x = owner_quad[3].x = position->position.x - 0.375f;
			owner_quad[1].x = owner_quad[2].x = position->position.x + 0.375f;
			owner_quad[0].y = owner_quad[1].y = position->position.y - 0.375f;
			owner_quad[2].y = owner_quad[3].y = position->position.y + 0.375f;
			render_debug_polygon(owner_quad, 4, actor_action_debug_color(owner_actor_indices[position_index]));
		}

		if (ai_debug.render_firing_positions)
		{
			real_argb_color const *color = position->surface_index == NONE ? global_real_argb_red : global_real_argb_white;
			real_point3d p0;
			real_point3d p1;

			p0 = p1 = position->position;
			p0.z += 0.5f;
			p1.z -= 0.5f;
			render_debug_line(TRUE, &p0, &p1, color);
			p0.z -= 0.5f;
			p1.z += 0.5f;
			p0.x -= 0.1f;
			p1.x += 0.1f;
			render_debug_line(TRUE, &p0, &p1, color);
			p0.x += 0.1f;
			p1.x -= 0.1f;
			p0.y -= 0.1f;
			p1.y += 0.1f;
			render_debug_line(TRUE, &p0, &p1, color);
		}

		for (color_index = 0; color_index < num_firing_position_colors; color_index++)
		{
			quad[0].z = quad[1].z = quad[2].z = quad[3].z = quad[0].z + 0.05f;
			if (outline[color_index])
			{
				render_debug_line(TRUE, &quad[0], &quad[2], colors[color_index]);
				render_debug_line(TRUE, &quad[1], &quad[3], colors[color_index]);
			}
			else
			{
				render_debug_polygon_edges(quad, 4, colors[color_index]);
			}
		}

		point_from_line3d(&position->position, global_up3d, 0.2f, &point);
		ai_debug_drawstack_setup(&point);

		if (ai_debug.render_pursuit && ai_debug.firing_positions[position_index].pursuit_position)
		{
			struct ai_debug_firing_position *debug_position = &ai_debug.firing_positions[position_index];
			boolean current = FALSE;
			short actor_count;
			boolean examined;
			real_argb_color const *color;

			if (ai_debug.selected_actor_index != NONE)
			{
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%3.2f", debug_position->last_evaluation.evaluation), debug_position->last_evaluation.valid ? global_real_argb_white : global_real_argb_red);
				if (ai_debug.selected_actor_index != NONE)
				{
					struct pursuit_location *location = actor_get_pursuit_location(ai_debug.selected_actor_index);

					current = location && location->type == 1 && location->firing_position_index == position_index;
				}
			}

			examined = encounter_pursuit_position_already_examined(encounter_index, ai_debug.selected_actor_index, position_index,
				pursuit_history_start_time == NONE ? 0 : pursuit_history_start_time, &actor_count, NULL);
			if (ai_debug.selected_actor_index == NONE)
			{
				examined = FALSE;
			}

			if (current)
			{
				color = global_real_argb_yellow;
			}
			else if (examined)
			{
				color = global_real_argb_blue;
			}
			else
			{
				color = global_real_argb_white;
			}
			render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%d", actor_count), color);

			if (ai_debug.firing_position_context_valid &&
				ai_debug.firing_position_context.find_path_direction_from_target &&
				ai_debug.firing_position_context.specific_target_enable &&
				debug_position->evaluated &&
				debug_position->last_evaluation.valid)
			{
				real_point3d end_point;

				end_point.x = ai_debug.firing_position_context.target_point.x + debug_position->last_evaluation.path_direction_from_target.i;
				end_point.y = ai_debug.firing_position_context.target_point.y + debug_position->last_evaluation.path_direction_from_target.j;
				end_point.z = ai_debug.firing_position_context.target_point.z + debug_position->last_evaluation.path_direction_from_target.k;
				render_debug_line(TRUE, &ai_debug.firing_position_context.target_point, &end_point, global_real_argb_yellow);
				render_debug_line(TRUE, &end_point, &position->position, global_real_argb_green);
			}
		}
		else if (ai_debug.render_evaluations)
		{
			struct ai_debug_firing_position *debug_position = &ai_debug.firing_positions[position_index];

			if (debug_position->evaluated && !debug_position->pursuit_position && ai_debug.selected_actor_index != NONE)
			{
				real_argb_color const *pre_color = NULL;
				real_argb_color const *color;

				if (!debug_position->last_evaluation.valid)
				{
					color = global_real_argb_red;
				}
				else if (debug_position->last_evaluation.pre_evaluation > 0.0f)
				{
					pre_color = global_real_argb_white;
					color = owner_actor_indices[position_index] == ai_debug.selected_actor_index ? global_real_argb_yellow : global_real_argb_blue;
				}
				else
				{
					color = global_real_argb_white;
				}

				if (pre_color)
				{
					render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%3.2f", debug_position->last_evaluation.pre_evaluation), pre_color);
				}
				render_debug_string_at_point(TRUE, ai_debug_drawstack(), csprintf(temporary, "%3.2f", debug_position->last_evaluation.evaluation), color);
			}
		}
	}
}

void ai_debug_render(void)
{
	global_ai_debug_string_position = rasterizer_globals.screen_bounds.y1 - 20;
	ai_debug.current_render_id = (ai_debug.current_render_id + 1) % 1000;

	if (ai_debug.selected_actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(ai_debug.selected_actor_index);

		ai_debug.selected_encounter_index = actor->meta.encounter_index;
	}

	if (ai_debug.select_this_actor)
	{
		ai_debug_select_this_actor();
	}

	if (ai_debug.render)
	{
		ai_debug_render_spray();
		if (ai_debug.render_lineoffire)
		{
			ai_debug_render_lineoffire();
		}
		if (ai_debug.render_lineofsight)
		{
			ai_debug_render_lineofsight();
		}
		if (ai_debug.render_ballistic_lineoffire)
		{
			ai_debug_render_ballistic_lineoffire();
		}
		if (ai_debug.selected_encounter_index != NONE)
		{
			ai_debug_render_encounter(ai_debug.selected_encounter_index);
		}
		if (ai_debug.selected_actor_index != NONE)
		{
			ai_debug_render_actor(ai_debug.selected_actor_index, TRUE, NULL);
		}
		if (ai_debug.path_enable)
		{
			ai_debug_render_path();
		}
		if (ai_debug.render_aiming_validity)
		{
			ai_debug_render_aiming_validity();
		}
		if (ai_debug.render_all_actors)
		{
			ai_debug_render_all_actors(ai_debug.render_inactive_actors);
		}
		if (ai_debug.render_speech || ai_debug.print_speech || ai_debug.render_dialogue_variants)
		{
			ai_debug_render_speech();
		}
		if (ai_debug.render_idle_look)
		{
			ai_debug_render_idle_look();
		}
		if (ai_debug.render_spatial_effects)
		{
			ai_debug_render_spatial_effects();
		}
		if (ai_debug.render_vehicles_enterable)
		{
			ai_debug_render_vehicles_enterable();
		}
	}

	if (ai_debug.show)
	{
		if (ai_debug.show_sound_distance)
		{
			ai_debug_show_sound_distance();
		}
		if (ai_debug.show_prop_types)
		{
			ai_debug_show_prop_types();
		}
		if (ai_debug.show_line_of_sight)
		{
			ai_debug_show_line_of_sight();
		}
		if (ai_debug.show_paths)
		{
			ai_debug_show_paths();
		}
		if (ai_debug.show_swarms)
		{
			ai_debug_show_swarms();
		}
		if (ai_debug.show_stats)
		{
			ai_debug_show_stats();
		}
	}
}
