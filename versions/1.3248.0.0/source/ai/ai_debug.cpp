#include "mcc/vista.h"

#ifdef TAG_BUILD // the tools have the state of ai_debug, but none of its code

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"

/* ---------- globals */

ai_debug_state ai_debug;

/* ---------- public code */

#else // the game

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/ai_dialogue.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_moving_vehicle_directional_ground.h"
#include "ai/actor_moving_vehicle_nondirectional_flying.h"
#include "ai/actor_moving_vehicle_nondirectional_ground.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_constants.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_dialogue_queue.h"
#include "ai/ai_flocks.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_orders.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_misc.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/joint_behavior.h"
#include "ai/path.h"
#include "ai/path_obstacle_avoidance.h"
#include "ai/path_obstacles.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "ai/ai_creatures.h"
#include "ai/zone.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "creatures/creatures.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs_scenario_definitions.h"
#include "interface/interface.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "render/old_render_debug.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/dialogue_definitions.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* the original is compiled without optimizations */
#pragma optimize("", off)

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_debug.cpp"

enum
{
	MAXIMUM_PATH_DEBUG_STORAGE = 1
};

/* ---------- prototypes */

void ai_debug_path_storage_update(void);
void ai_debug_clear_storage(void);
void ai_debug_select_zone(long zone_index);
real_point3d *ai_debug_drawstack_offset(real height);
void ai_debug_lineofsight_reset(void);
void ai_debug_idle_look_clear(long actor_index);
long ai_debug_lineofsight_storeray(short p0_index, short p1_index);
void ai_debug_render_lineoffire(void);
void ai_debug_render_ballistic_lineoffire(void);
void ai_debug_render_sector_bsps(void);
void ai_debug_render_lineofsight(void);
short ai_debug_lineofsight_findpoint(real_point3d const *point, short cluster_index);

void ai_debug_render_zone_firing_positions(void);
long ai_debug_actor_get_squad(long actor_index);
void ai_debug_render_behavior_stacks(void);
void ai_debug_render_link_specific(void);
void ai_debug_render_links(void);
void ai_debug_render_intersection_links(void);
void ai_debug_render_non_walkable_sectors(void);
void ai_debug_render_threshold_links(void);
void ai_debug_render_suppress_combat(void);
void ai_debug_perception_data(void);
void ai_debug_tracking_data(void);
void ai_debug_render_dialogue_variants(void);
void ai_debug_render_action_selection_failure(void);
void ai_debug_select_and_describe_actor(long actor_index);
void ai_debug_render_speech(void);
path_debug_storage *ai_debug_get_last_path(long actor_index);
void ai_debug_string(char const *string, short tab_count, short const *tabs, real_argb_color const *color);
void ai_debug_render_aiming_validity(void);
void ai_debug_render_decisions(void);
void debug_combat_status(void);
void render_command_scripts(void);

long ai_debug_get_this_actor(void);

void ai_debug_highlight_unit(long object_index, bool highlight_exclusive, real_argb_color const *color);
void ai_debug_render_path_line(real_point3d const *start_point, short step_count, path_step *steps, real_argb_color const *color);
void ai_debug_render_path_node(pathfinding_data const *pf_data, bool bsp_access_allowed, path_state const *state, path_node const *node, path_node const *child_node, real_point3d const *child_point, real_argb_color const *path_color, real_argb_color const *polygon_color, real_argb_color const *cost_color, real_argb_color const *attractor_distance_color, real_argb_color const *attractor_weight_color, real_argb_color const *closest_color);
void ai_debug_render_path_storage(path_debug_storage *path);
void ai_debug_render_path(void);
void ai_debug_render_paths_failed(void);

void ai_debug_render_sectors(void);
void ai_debug_render_unit_speech(void);

void ai_debug_render_scenes(void);
void ai_debug_render_actor(long actor_index, bool render_exclusive, long *pursuit_history_start_time);

/* ---------- globals */

real global_ai_debug_drawstack_height;
real_point3d global_ai_debug_drawstack_last_position;
real_point3d global_ai_debug_drawstack_next_position;
ai_debug_state ai_debug;
actor_debug_info *actor_debug_array = NULL;
path_debug_storage *actor_path_debug_array = NULL;

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.0174532925f)
short global_ai_debug_string_position;
long global_ai_debug_firing_position_color_count = NONE;

static char const *joint_status_names[k_joint_status_count] = { "Pending", "Started", "Finished", "Cancelled" };

static real_argb_color const global_ai_debug_firing_position_colors[] =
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
	{ 1.0f, 0.5f, 0.0f, 0.5f }
};

static firing_position global_debug_firing_positions[MAXIMUM_FIRING_POSITIONS_PER_ZONE];

/* ---------- code */

/* its name is ours */

void ai_debug_initialize_for_new_map(long game_state_proc_flags)
{
	long squad_index = squad_get_by_name(ai_debug.selected_squad_name);
	ai_debug_clear_storage();
	ai_debug_select_actor(squad_index, NONE);
}

void ai_debug_actor_deleted(long actor_index)
{
	for (short path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->actor_index == actor_index)
		{
			path->valid = false;
		}
	}
}

static real_argb_color global_temporary_render_color;

real_argb_color *actor_action_debug_color(long actor_index)
{
	global_temporary_render_color = *global_real_argb_black;
	return &global_temporary_render_color;
}

path_debug_storage *ai_debug_get_last_path(long actor_index)
{
	short found_path_index = NONE;
	long found_path_time = NONE;

	for (short path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->actor_index == actor_index && path->path_time > found_path_time)
		{
			found_path_index = path_index;
			found_path_time = path->path_time;
		}
	}

	return found_path_index == NONE ? NULL : &actor_path_debug_array[found_path_index];
}

void ai_debug_path_storage_update(void)
{
	for (short path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->failure)
		{
			for (short other_path_index = path_index + 1; other_path_index < MAXIMUM_PATH_DEBUG_STORAGE; other_path_index++)
			{
				path_debug_storage *other_path = &actor_path_debug_array[other_path_index];
				if (other_path->valid && other_path->failure)
				{
					if (other_path->actor_index == path->actor_index
						&& ai_distance_squared3d(&path->path_state.input.start_point, &other_path->path_state.input.start_point) < 0.09f
						&& path->path_state.destination_valid == other_path->path_state.destination_valid
						&& (!path->path_state.destination_valid || ai_distance_squared3d(&path->path_state.destination.point, &other_path->path_state.destination.point) < 0.09f))
					{
						if (path->path_time < other_path->path_time)
						{
							path->valid = false;
							break;
						}
						else
						{
							other_path->valid = false;
						}
					}
				}
			}
		}
	}
}

void ai_debug_select_squad(long squad_index)
{
	if (ai_debug.selected_squad_index != squad_index)
	{
		ai_debug.selected_squad_index = squad_index;
		ai_debug_select_actor(squad_index, NONE);
	}
}

void ai_debug_select_zone(long zone_index)
{
	if (ai_debug.selected_zone_index != zone_index)
	{
		ai_debug.selected_zone_index = zone_index;
	}
}

void ai_debug_render_squad(long squad_index)
{
	squad_actor_iterator iterator;

	squad_actor_iterator_new(&iterator, squad_index);
	while (squad_actor_iterator_next(&iterator) != NULL)
	{
		ai_debug_render_actor(iterator.index, false, NULL);
	}
}

void ai_debug_render_paths_failed(void)
{
	short path_index;
	real_point3d temp_point;

	for (path_index = 0; path_index < MAXIMUM_PATH_DEBUG_STORAGE; path_index++)
	{
		path_debug_storage *path = &actor_path_debug_array[path_index];
		if (path->valid && path->failure)
		{
			real_point3d drawstack_base;
			char aibuf[256];

			point_from_line3d(ai_point_get_position(&path->path_state.input.start_point, &temp_point), global_up3d, 1.0f, &drawstack_base);
			ai_debug_drawstack_setup(&drawstack_base);
			ai_describe_actor(path->actor_index, NONE, true, aibuf, sizeof(aibuf));
			render_debug_string_at_point(ai_debug_drawstack(), aibuf, global_real_argb_red);
			ai_debug_render_path_storage(path);
		}
	}
}

void ai_debug_select_actor(long squad_index, long actor_index)
{
	if (ai_debug.selected_squad_index != squad_index || ai_debug.selected_actor_index != actor_index)
	{
		ai_debug_select_squad(squad_index);
		ai_debug_select_zone(NONE);
		ai_debug.selected_actor_index = actor_index;
		ai_debug.selected_clump_index = NONE;

		if (actor_index != NONE)
		{
			actor_datum *actor = actor_try_and_get(actor_index);
			if (actor != NULL)
			{
				ai_debug.selected_clump_index = actor->meta.clump_index;
			}
		}

		ai_debug.refreshed_prop_index = NONE;
		ai_debug.firing_position_context_valid = false;
		for (short firing_position_index = 0; firing_position_index < MAXIMUM_FIRING_POSITIONS_PER_ZONE; firing_position_index++)
		{
			ai_debug.firing_positions[firing_position_index].evaluated = false;
		}

		ai_debug_idle_look_clear(actor_index);
	}
}

void ai_debug_lineofsight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index)
{
	ai_debug_lineofsight_storeray(
		ai_debug_lineofsight_findpoint(p0, p0_cluster_index),
		ai_debug_lineofsight_findpoint(p1, p1_cluster_index));
}

void ai_debug_drawstack_setup(real_point3d const *drawstack_base)
{
	s_observer_result const *camera = observer_get_camera(0);
	global_ai_debug_drawstack_last_position = *drawstack_base;
	global_ai_debug_drawstack_next_position = global_ai_debug_drawstack_last_position;

	if (camera != NULL)
	{
		real_vector3d vector_to_stack;
		vector_from_points3d(&global_ai_debug_drawstack_last_position, &camera->position, &vector_to_stack);
		global_ai_debug_drawstack_height = magnitude3d(&vector_to_stack) / 40.0f;
	}
	else
	{
		global_ai_debug_drawstack_height = 0.05f;
	}
}

void ai_debug_render_path(void)
{
	real_point3d temp_point;
	real_point3d temp_point2;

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
		else if (ai_debug.path_state.node_count >= PATH_NODE_LIST_SIZE)
		{
			color = global_real_argb_yellow;
		}
		else
		{
			color = global_real_argb_pink;
		}

		render_debug_line(
			true,
			ai_point_get_position(&ai_debug.path_start_point, &temp_point),
			ai_point_get_position(&ai_debug.path_destination.point, &temp_point2),
			color);
	}

	if (ai_debug.path_debug.valid)
	{
		ai_debug_drawstack_setup(ai_point_get_position(&ai_debug.path_debug.path_state.input.start_point, &temp_point));
		ai_debug_render_path_storage(&ai_debug.path_debug);
	}
}

real_point3d *ai_debug_drawstack(void)
{
	global_ai_debug_drawstack_last_position = global_ai_debug_drawstack_next_position;
	point_from_line3d(&global_ai_debug_drawstack_last_position, global_up3d, global_ai_debug_drawstack_height, &global_ai_debug_drawstack_next_position);
	return &global_ai_debug_drawstack_last_position;
}

real_point3d *ai_debug_drawstack_offset(real height)
{
	global_ai_debug_drawstack_last_position = global_ai_debug_drawstack_next_position;
	global_ai_debug_drawstack_next_position.z += height;
	return &global_ai_debug_drawstack_last_position;
}

void ai_debug_string(char const *string, short tab_count, short const *tabs, real_argb_color const *color)
{
	rectangle2d bounds;
	point2d cursor;
	bounds.x0 = 0;
	bounds.y0 = global_ai_debug_string_position;
	bounds.x1 = SHRT_MAX;
	bounds.y1 = SHRT_MAX;

	if (color == NULL)
	{
		color = global_real_argb_white;
	}

	interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
	draw_string_set_color(color);
	draw_string_set_tab_stops(tabs, tab_count);
	rasterizer_draw_string(&bounds, NULL, &cursor, 0, string);
	draw_string_reset_state();
	if (async_usable())
	{
		global_ai_debug_string_position -= (cursor.y - bounds.y0);
	}
}

void ai_debug_render_path_line(real_point3d const *start_point, short step_count, path_step *steps, real_argb_color const *color)
{
	real_point3d temp_point;
	real_point3d temp_point2;
	short index;

	if (step_count > 0)
	{
		if (steps[0].type != NONE)
		{
			render_debug_line_offset(true, start_point, ai_point_get_position(&steps[0].point, &temp_point), global_real_argb_white, 0.1f);
		}
		else
		{
			render_debug_line_offset(true, start_point, ai_point_get_position(&steps[0].point, &temp_point), color, 0.1f);
		}
	}

	for (index = 0; index < step_count; index++)
	{
		if (index > 0)
		{
			if (steps[index].type != NONE)
			{
				render_debug_line_offset(
					true,
					ai_point_get_position(&steps[index - 1].point, &temp_point),
					ai_point_get_position(&steps[index].point, &temp_point2),
					global_real_argb_white,
					0.1f);
			}
			else
			{
				render_debug_line_offset(
					true,
					ai_point_get_position(&steps[index - 1].point, &temp_point),
					ai_point_get_position(&steps[index].point, &temp_point2),
					color,
					0.1f);
			}
		}

		render_debug_tick(true, ai_point_get_position(&steps[index].point, &temp_point), global_up3d, 0.02f, color);
	}
}

void ai_debug_render_path_node(
	pathfinding_data const *pf_data,
	bool bsp_access_allowed,
	path_state const *state,
	path_node const *node,
	path_node const *child_node,
	real_point3d const *child_point,
	real_argb_color const *path_color,
	real_argb_color const *polygon_color,
	real_argb_color const *cost_color,
	real_argb_color const *attractor_distance_color,
	real_argb_color const *attractor_weight_color,
	real_argb_color const *closest_color)
{
	s_observer_result const *camera = observer_get_camera(0);
	real_point3d text_point;
	real text_increment_height;
	real_point3d position;

	midpoint3d(ai_point_get_position(&node->entry_point, &position), child_point, &text_point);
	point_from_line3d(&text_point, global_up3d, 0.1f, &text_point);

	if (camera != NULL)
	{
		real_vector3d camera_vector;
		vector_from_points3d(&text_point, &camera->position, &camera_vector);
		text_increment_height = magnitude3d(&camera_vector) / 40.0f;
	}
	else
	{
		text_increment_height = 0.05f;
	}

	if (path_color != NULL)
	{
		render_debug_line_offset(true, ai_point_get_position(&node->entry_point, &position), child_point, path_color, 0.03f);
		render_debug_tick(true, ai_point_get_position(&node->entry_point, &position), global_up3d, 0.02f, path_color);
		if (child_node == NULL)
		{
			render_debug_tick(true, child_point, global_up3d, 0.02f, path_color);
		}
	}

	if (polygon_color != NULL && bsp_access_allowed)
	{
		sector_render_debug(node->sector_index, pf_data, polygon_color);
	}

	if (cost_color != NULL)
	{
		render_debug_string_at_point(&text_point, csnzprintf(temporary, sizeof(temporary), "%.1f", node->linear_distance_to_entry_point), cost_color);
		point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
	}

	if (closest_color != NULL && node->closest_distance < k_real_max)
	{
		real_point3d closest_text_point = *ai_point_get_position(&node->closest_point, &position);
		real closest_text_increment_height;
		if (camera != NULL)
		{
			real_vector3d camera_vector;
			vector_from_points3d(&closest_text_point, &camera->position, &camera_vector);
			closest_text_increment_height = magnitude3d(&camera_vector) / 40.0f;
		}
		else
		{
			closest_text_increment_height = 0.05f;
		}

		render_debug_point(true, ai_point_get_position(&node->closest_point, &position), 0.15f, closest_color);
		point_from_line3d(&closest_text_point, global_up3d, 0.15f + closest_text_increment_height, &closest_text_point);
		render_debug_string_at_point(&closest_text_point, csnzprintf(temporary, sizeof(temporary), "%.1f", node->closest_distance), closest_color);
	}

	if (state != NULL && state->input.attractor_valid)
	{
		real attractor_distance = k_real_max;
		ai_point3d child_ai_point;

		child_ai_point.point = *child_point;
		child_ai_point.reference_frame = NONE;
		real attractor_weight = path_attractor_weight(state, &node->entry_point, &child_ai_point, &attractor_distance);

		if (attractor_distance_color != NULL)
		{
			render_debug_string_at_point(&text_point, csnzprintf(temporary, sizeof(temporary), "%.1f", attractor_distance), global_real_argb_yellow);
			point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
		}
		if (attractor_weight_color != NULL && attractor_weight > 0.0f)
		{
			render_debug_string_at_point(&text_point, csnzprintf(temporary, sizeof(temporary), "%.1f", state->input.attractor_weight), global_real_argb_red);
			if (attractor_distance_color != NULL)
			{
				point_from_line3d(&text_point, global_up3d, text_increment_height, &text_point);
			}
		}
	}
}

void ai_debug_highlight_unit(long object_index, bool highlight_exclusive, real_argb_color const *color)
{
	object_datum *object_data = object_get(object_index);
	biped_datum *unit_data = biped_try_and_get(object_index);
	object_datum *parent_object = NULL;
	unit_datum *parent_unit = NULL;

	if (object_data->object.parent_object_index != NONE)
	{
		parent_object = object_get(object_data->object.parent_object_index);
		parent_unit = unit_try_and_get(object_data->object.parent_object_index);
	}

	real_point3d base;
	real pill_height;
	real radius;
	if (unit_data != NULL)
	{
		if (parent_unit != NULL && parent_unit->unit.motion_control_unit_index == object_index)
		{
			object_get_bounding_sphere(unit_data->object.parent_object_index, &base, &radius);
			pill_height = 0.0f;
		}
		else
		{
			biped_get_physics_pill(object_index, &base, &pill_height, &radius);
		}
	}
	else
	{
		object_get_bounding_sphere(object_index, &base, &radius);
		pill_height = 0.0f;
	}

	if (highlight_exclusive && pill_height > 0.0f)
	{
		real_vector3d directedheight;
		set_real_vector3d(&directedheight, 0.0f, 0.0f, pill_height);
		render_debug_pill(true, &base, &directedheight, radius, color);
	}
	else
	{
		render_debug_sphere(true, &base, 0.75f * radius, color);
	}

	if (highlight_exclusive)
	{
		render_debug_point(true, &base, 1.8f * radius, color);
	}
}

void ai_debug_lineoffire_new(real_point3d *origin, real_vector3d *vector)
{
	ai_debug.lineoffire_valid = true;
	ai_debug.lineoffire_success = false;
	ai_debug.lineoffire_origin = *origin;
	ai_debug.lineoffire_vector = *vector;
	ai_debug.lineoffire_numpills = 0;
}

void ai_debug_lineoffire_success(bool success)
{
	ai_debug.lineoffire_success = success;
}

void ai_debug_render_lineoffire(void)
{
	if (ai_debug.lineoffire_valid)
	{
		real_point3d endpt;
		long itr;

		point_from_line3d(&ai_debug.lineoffire_origin, &ai_debug.lineoffire_vector, 1.0f, &endpt);
		render_debug_line(true, &ai_debug.lineoffire_origin, &endpt, ai_debug.lineoffire_success ? global_real_argb_green : global_real_argb_red);

		for (itr = 0; itr < ai_debug.lineoffire_numpills; itr++)
		{
			render_debug_pill(true, &ai_debug.lineoffire_pillbase[itr], &ai_debug.lineoffire_pilldirectedheight[itr], ai_debug.lineoffire_pillwidth[itr],
				ai_debug.lineoffire_pillhit[itr] ? global_real_argb_red : global_real_argb_blue);
		}
	}
}

void ai_debug_render_ballistic_lineoffire(void)
{
	if (ai_debug.ballistic_valid)
	{
		short itr;

		render_debug_point(true, &ai_debug.ballistic_origin, 0.1f, global_real_argb_yellow);
		render_debug_vector(true, &ai_debug.ballistic_origin, &ai_debug.ballistic_initial_velocity, 1.0f, global_real_argb_yellow);

		for (itr = 0; itr < ai_debug.ballistic_numpills; itr++)
		{
			render_debug_pill(true, &ai_debug.ballistic_pillbase[itr], &ai_debug.ballistic_pilldirectedheight[itr], ai_debug.ballistic_pillwidth[itr], global_real_argb_blue);
		}

		for (itr = 0; itr < ai_debug.ballistic_numpoints - 1; itr++)
		{
			real_argb_color const *color = ai_debug.ballistic_success
				? global_real_argb_green
				: (itr == ai_debug.ballistic_numpoints - 2 ? global_real_argb_orange : global_real_argb_red);
			render_debug_line(true, &ai_debug.ballistic_points[itr], &ai_debug.ballistic_points[itr + 1], color);
		}
	}
}

void ai_debug_lineofsight_reset(void)
{
	ai_debug.lineofsight_numpoints = 0;
	ai_debug.lineofsight_numrays = 0;
}

long ai_debug_lineofsight_storeray(short p0_index, short p1_index)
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
					error(_error_silent, "ai_debug_lineofsight: overflowed ray buffer (%d) with %d points and counting", MAXIMUM_LINEOFSIGHT_RAYS, ai_debug.lineofsight_numpoints);
					ai_debug.lineofsight_overflow = true;
				}
			}
		}

		if (index != NONE)
		{
			ai_debug.lineofsight_rays[index][2] += 1;
		}
	}

	return index;
}

void ai_debug_render_lineofsight(void)
{
	long index;
	long const max_lineofsight_colors = 13;
	real_argb_color const *const *lineofsight_colors[max_lineofsight_colors] =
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

	for (index = 0; index < ai_debug.lineofsight_numpoints; index++)
	{
		csnzprintf(temporary, sizeof(temporary), "%d", ai_debug.lineofsight_pointcounts[index]);
		render_debug_string_at_point(&ai_debug.lineofsight_points[index], temporary,
			*lineofsight_colors[MIN(ai_debug.lineofsight_pointcounts[index], max_lineofsight_colors - 1)]);
	}

	for (index = 0; index < ai_debug.lineofsight_numrays; index++)
	{
		render_debug_line(true,
			&ai_debug.lineofsight_points[ai_debug.lineofsight_rays[index][0]],
			&ai_debug.lineofsight_points[ai_debug.lineofsight_rays[index][1]],
			*lineofsight_colors[MIN(ai_debug.lineofsight_rays[index][2], max_lineofsight_colors - 1)]);
	}
}

long ai_debug_actor_get_squad(long actor_index)
{
	long squad_index = NONE;
	actor_datum *actor = (actor_datum *)datum_try_and_get(actor_data, actor_index);

	if (actor != NULL)
	{
		squad_index = actor->meta.squad_index;
	}

	return squad_index;
}

void ai_scripting_break_on_vocalization(string_id vocalization_name_id)
{
	ai_debug.break_on_vocalization = vocalization_name_id;
}

void ai_debug_idle_look_clear(long actor_index)
{
	ai_debug.idle_look_valid = actor_index != NONE;
	ai_debug.prop_idle_actor_index = actor_index;
	ai_debug.prop_idle_look_count = 0;
}

void ai_debug_render_spatial_effects(void)
{
	long current_time = game_time_get();

	for (short effect_index = ai_globals->spatial_effects_first_index; effect_index != ai_globals->spatial_effects_last_index; effect_index = NEXT_SPATIAL_EFFECT_INDEX(effect_index))
	{
		ai_sound_data *spatial_effect = &ai_globals->spatial_effects[effect_index];
		if (spatial_effect->type != NONE)
		{
			real_argb_color const *const *colors[5] = {
				&global_real_argb_darkgreen,
				&global_real_argb_green,
				&global_real_argb_blue,
				&global_real_argb_yellow,
				&global_real_argb_red
			};
			real_argb_color const *color = global_real_argb_white;
			if (spatial_effect->type >= 0 && spatial_effect->type < 5)
			{
				color = *colors[spatial_effect->type];
			}

			render_debug_sphere(true, &spatial_effect->spatial.position, 0.2f, color);
			real_point3d string_point;
			point_from_line3d(&spatial_effect->spatial.position, global_up3d, 0.3f, &string_point);
			render_debug_string_at_point(&string_point, csnzprintf(temporary, sizeof(temporary), "c%d t%d", spatial_effect->spatial.count, current_time - spatial_effect->spatial.last_tick), color);
		}
	}
}

void ai_debug_render_clumps(void);

void ai_debug_render_link_specific(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data != NULL)
	{
		sector_link_render_debug_full(ai_debug.render_link_specific, pf_data);
	}
}

void ai_debug_render_links(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data != NULL)
	{
		sector_render_links(pf_data);
	}
}

void ai_debug_render_sector_bsps(void)
{
	sector_bsps_debug();
}

void ai_debug_render_sector_link_errors(void);

void ai_debug_render_orders(void);

void ai_debug_perception_data(void)
{
	char buffer[500];

	csnzprintf(buffer, sizeof(buffer), "Total clumps: %i/%i|nTotal clump props: %i/%i|n, Total prop-refs: %i/%i|nTotal tracks:%i/%i",
		clump_data->actual_count, 20,
		prop_data->actual_count, 256,
		prop_ref_data->actual_count, 1024,
		tracking_data->actual_count, 100);
	rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
}

void debug_render_joint_behaviors(void);

void ai_debug_render_action_selection_failure(void)
{
	actor_iterator iterator;
	actor_datum *actor;

	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index)];

			if (actor_debug->action_selection_failed)
			{
				unit_render_debug_indicator(actor->meta.unit_index, global_real_argb_red);
			}

			if (actor_debug->no_firing_positions)
			{
				unit_render_debug_indicator(actor->meta.unit_index, global_real_argb_green);
			}
		}
	}
}

void ai_debug_select_and_describe_actor(long actor_index)
{
	if (actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);

		ai_describe_actor(actor_index, NONE, true, temporary, sizeof(temporary));
		console_printf("selected %s", temporary);
		ai_debug_select_actor(actor->meta.squad_index, actor_index);
	}
	else
	{
		ai_debug_select_actor(NONE, NONE);
	}
}

void ai_debug_select_this_actor(void)
{
	long actor_index = ai_debug_get_this_actor();

	ai_debug_select_and_describe_actor(actor_index);
	ai_debug.select_this_actor = false;
}

bool ai_behavior_modification_allowed(void)
{
	bool allowed = !game_is_networked();

	return allowed;
}

void ai_debug_set_path(real_point3d const *start_point, real_point3d const *end_point)
{
	if (distance3d(start_point, &ai_debug.cached_world_start_point) > 0.1f || distance3d(end_point, &ai_debug.cached_world_end_point) > 0.1f)
	{
		ai_debug.path_start_sector_index = sector_index_from_point(global_pathfinding_data_get(), start_point, &ai_debug.path_start_point);
		ai_debug.path_destination.sector_index = sector_index_from_point(global_pathfinding_data_get(), end_point, &ai_debug.path_destination.point);
		ai_debug.path_destination.target_radius = 0.0f;

		if (ai_debug.path_start_sector_index != NONE && ai_debug.path_destination.sector_index != NONE)
		{
			ai_debug.path_enable = true;
			ai_debug.path_start_valid = true;
			ai_debug.path_end_freeze = true;
			ai_debug.path_start_freeze = true;
			ai_debug.path_start_unit_index = NONE;
			ai_debug.path_destination_valid = true;
		}
		else
		{
			ai_debug.path_enable = false;
		}

		ai_debug.cached_world_start_point = *start_point;
		ai_debug.cached_world_end_point = *end_point;
	}
}

void ai_debug_render_all_actors(bool render_inactive)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, !render_inactive);

	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		ai_debug_render_actor(iterator.index, iterator.index == ai_debug.selected_actor_index, NULL);
	}
}

void ai_debug_render(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		rectangle2d bounds;
		rasterizer_get_screen_bounds(&bounds);
		global_ai_debug_string_position = bounds.y1 - 20;
		ai_debug.current_render_id = (ai_debug.current_render_id + 1) % 1000;

		if (ai_debug.selected_actor_index != NONE)
		{
			actor_datum *actor = actor_get(ai_debug.selected_actor_index);
			ai_debug.selected_squad_index = actor->meta.squad_index;
		}

		if (ai_debug.select_this_actor)
		{
			ai_debug_select_this_actor();
		}

		if (ai_debug.render)
		{
			if (ai_debug.render_all_firing_positions)
			{
				ai_debug_render_zone_firing_positions();
			}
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
			if (ai_debug.selected_squad_index != NONE && (ai_debug.selected_actor_index == NONE || ai_debug.render_all_actors))
			{
				ai_debug_render_squad(ai_debug.selected_squad_index);
			}
			if (ai_debug.selected_actor_index != NONE && !ai_debug.render_all_actors)
			{
				ai_debug_render_actor(ai_debug.selected_actor_index, true, NULL);
			}
			if (ai_debug.path_enable)
			{
				ai_debug_render_path();
			}
			if (ai_debug.render_paths_failed)
			{
				ai_debug_render_paths_failed();
			}
			if (ai_debug.render_aiming_validity)
			{
				ai_debug_render_aiming_validity();
			}
			if (ai_debug.render_all_actors)
			{
				ai_debug_render_all_actors(ai_debug.render_inactive_actors);
			}
			if (ai_debug.render_dialogue_triggers)
			{
				ai_dialogue_debug_triggers();
			}
			if (ai_debug.render_dialogue)
			{
				ai_debug_render_speech();
			}
			if (ai_debug.render_dialogue_queue)
			{
				ai_dialogue_render_queue();
			}
			if (ai_debug.render_dialogue_player_weights)
			{
				ai_dialogue_render_player_weights();
			}
			if (ai_debug.render_speech || ai_debug.print_speech)
			{
				ai_debug_render_unit_speech();
			}
			if (ai_debug.render_spatial_effects)
			{
				ai_debug_render_spatial_effects();
			}
			if (ai_debug.render_clumps || ai_debug.render_clump_props || ai_debug.render_clump_props_all)
			{
				ai_debug_render_clumps();
			}
			if (ai_debug.render_decisions)
			{
				ai_debug_render_decisions();
			}
			if (ai_debug.render_behavior_stack_all)
			{
				ai_debug_render_behavior_stacks();
			}
			if (ai_debug.render_sectors)
			{
				ai_debug_render_sectors();
			}
			if (ai_debug.render_sector_geometry_errors)
			{
				ai_render_sector_geometry_errors();
			}
			if (ai_debug.render_link_specific != NONE)
			{
				ai_debug_render_link_specific();
			}
			if (ai_debug.render_links)
			{
				ai_debug_render_links();
			}
			if (ai_debug.render_user_hints)
			{
				ai_render_user_hints();
			}
			if (ai_debug.render_hints)
			{
				ai_render_hints();
			}
			if (ai_debug.render_object_hints_all)
			{
				ai_render_object_hints(false);
			}
			else if (ai_debug.render_object_hints)
			{
				ai_render_object_hints(true);
			}
			if (ai_debug.render_object_properties)
			{
				ai_render_object_properties();
			}
			if (ai_debug.render_sector_bsps)
			{
				ai_debug_render_sector_bsps();
			}
			if (ai_debug.render_sector_link_errors)
			{
				ai_debug_render_sector_link_errors();
			}
			if (ai_debug.render_intersection_links)
			{
				ai_debug_render_intersection_links();
			}
			if (ai_debug.render_non_walkable_sectors)
			{
				ai_debug_render_non_walkable_sectors();
			}
			if (ai_debug.render_threshold_links)
			{
				ai_debug_render_threshold_links();
			}
			if (ai_debug.render_orders)
			{
				ai_debug_render_orders();
			}
			if (ai_debug.render_suppress_combat)
			{
				ai_debug_render_suppress_combat();
			}
			if (ai_debug.debug_tracking_data)
			{
				ai_debug_tracking_data();
			}
			if (ai_debug.debug_perception_data)
			{
				ai_debug_perception_data();
			}
			if (ai_debug.debug_combat_status)
			{
				debug_combat_status();
			}
			if (ai_debug.render_joint_behaviors)
			{
				debug_render_joint_behaviors();
			}
			if (ai_debug.render_flocks)
			{
				debug_render_flocks();
			}
			if (ai_debug.render_command_scripts)
			{
				render_command_scripts();
			}
			if (ai_debug.render_scenes)
			{
				ai_debug_render_scenes();
			}
			if (ai_debug.render_dialogue_variants)
			{
				ai_debug_render_dialogue_variants();
			}
			if (!ai_debug.hide_actor_errors)
			{
				ai_debug_render_action_selection_failure();
			}
			if (ai_debug.render_vehicle_interest)
			{
				debug_render_vehicle_interest();
			}
		}
	}
}

#endif
