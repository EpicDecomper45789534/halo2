#include "mcc/vista.h"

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

void ai_debug_render_firing_position(firing_position_ref firing_position_index, real_argb_color const *color, bool fill, bool diagonal, bool corner);
void ai_debug_render_zone_firing_positions(void);
void ai_debug_render_failed_link(path_step_source *source, real_argb_color const *color);
long ai_debug_actor_get_squad(long actor_index);
void ai_debug_render_dynamic_firing_set(long actor_index);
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
void ai_debug_render_sector(pathfinding_data const *pf_data, long sector_index, real offset, real_argb_color const *color);
void ai_debug_render_aiming_validity(void);
void ai_debug_idle_look_addprop(long prop_index, real distance);
void ai_debug_render_decisions(void);
void debug_combat_status(void);
void render_command_scripts_helper(actor_datum *actor, long cs_index);
void render_command_scripts(void);

long ai_debug_get_this_actor(void);

void ai_debug_highlight_unit(long object_index, bool highlight_exclusive, real_argb_color const *color);
void ai_debug_render_path_line(real_point3d const *start_point, short step_count, path_step *steps, real_argb_color const *color);
void ai_debug_render_path_node(pathfinding_data const *pf_data, bool bsp_access_allowed, path_state const *state, path_node const *node, path_node const *child_node, real_point3d const *child_point, real_argb_color const *path_color, real_argb_color const *polygon_color, real_argb_color const *cost_color, real_argb_color const *attractor_distance_color, real_argb_color const *attractor_weight_color, real_argb_color const *closest_color);
void ai_debug_render_path_nodes(path_state *path_state, bool bsp_access_allowed, bool render_all_nodes, bool render_polygons, bool render_costs, bool render_closest);
void ai_debug_render_path_storage(path_debug_storage *path);
void ai_debug_render_path(void);
void ai_debug_render_paths_failed(void);
void ai_debug_render_idle_look(long actor_index);

void ai_debug_render_firing_position_with_info(firing_position_ref firing_position_index, bool fill);
void ai_debug_render_firing_positions(long actor_index);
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
inline bool sector_index_is_none(word sector_index)
{
	return sector_index == static_cast<unsigned short>(NONE) || sector_index == UNSIGNED_SHORT_MAX;
}

void ai_debug_initialize_for_new_map(long game_state_proc_flags)
{
	long squad_index = squad_get_by_name(ai_debug.selected_squad_name);
	ai_debug_clear_storage();
	ai_debug_select_actor(squad_index, NONE);
}

void ai_debug_dispose_from_old_map(void)
{
	scenario *scenario = global_scenario_try_and_get();

	if (scenario == NULL || ai_debug.selected_squad_index == NONE)
	{
		csstrnzcpy(ai_debug.selected_squad_name, "", sizeof(ai_debug.selected_squad_name));
	}
	else
	{
		squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_squad_index), struct squad_definition);
		match_assert(THIS_FILE, 283, squad_definition);

		csstrnzcpy(ai_debug.selected_squad_name, squad_definition->name, sizeof(ai_debug.selected_squad_name));
	}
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

void ai_debug_render_firing_position_with_info(firing_position_ref firing_position_index, bool fill)
{
	real_argb_color const *color = NULL;
	zone_definition *zone = NULL;
	bool is_vehicle_area = false;
	bool corner = false;
	firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
	match_assert(THIS_FILE, 1149, firing_position);

	if (FIRING_POSITION_REF_STATIC(firing_position_index))
	{
		short zone_index = firing_position_index.source_index;
		if (zone_index != NONE)
		{
			zone = zone_definition_get(zone_index);
			match_assert(THIS_FILE, 1157, zone);
			if (zone->runtime_structure_bsp_reference_index != global_structure_bsp_index)
			{
				color = global_real_argb_grey;
			}
			else if (firing_position->area_index >= 0 && firing_position->area_index < zone->areas.count)
			{
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, firing_position->area_index, area_definition);
				is_vehicle_area = TEST_BIT(area->flags, _area_flags_vehicle_bit);
			}
		}
	}

	corner = TEST_BIT(firing_position->flags, _firing_position_wall_lean_bit);

	if (color == NULL)
	{
		if (!ai_debug.render_firing_position_info)
		{
			if (firing_position->area_index != NONE)
			{
				color = &global_ai_debug_firing_position_colors[firing_position->area_index % k_number_of_global_colors];
			}
			else
			{
				color = global_real_argb_red;
			}
		}
		else
		{
			if (TEST_BIT(firing_position->flags, _firing_position_open_bit))
			{
				color = global_real_argb_green;
			}
			else if (TEST_BIT(firing_position->flags, _firing_position_partial_bit))
			{
				color = global_real_argb_yellow;
			}
			else if (TEST_BIT(firing_position->flags, _firing_position_closed_bit))
			{
				color = global_real_argb_red;
			}
			else
			{
				color = global_real_argb_grey;
			}

			if (TEST_BIT(firing_position->flags, _firing_position_wall_lean_bit))
			{
				real_point3d world_position;
				ai_point_get_position(&firing_position->position, &world_position);
				render_debug_string_at_point(&world_position, "wall lean", global_real_argb_blue);
			}
			else if (TEST_BIT(firing_position->flags, _firing_position_perch_bit))
			{
				real_point3d world_position;
				ai_point_get_position(&firing_position->position, &world_position);
				render_debug_string_at_point(&world_position, "perch", global_real_argb_blue);
			}
		}
	}

	ai_debug_render_firing_position(firing_position_index, color, fill, is_vehicle_area, corner);
}

void ai_debug_render_zone_firing_positions(void)
{
	scenario *scenario = global_scenario_get();

	for (short zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone = zone_definition_get(zone_index);

		for (short firing_position_index = 0; firing_position_index < zone->firing_points.count; firing_position_index++)
		{
			firing_position_ref ref;

			ref.firing_position_index = firing_position_index;
			ref.source_index = zone_index;
			ai_debug_render_firing_position(ref, global_real_argb_white, false, false, false);
		}
	}
}

void ai_debug_render_firing_positions(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (ai_debug.render_discarded_firing_positions)
	{
		for (short index = 0; index < NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR; index++)
		{
			if (!fp_ref_equals(actor->firing_positions.discarded_firing_positions[index].index, FP_REF_NONE))
			{
				firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.discarded_firing_positions[index].index);
				if (firing_position != NULL)
				{
					ai_debug_render_firing_position(actor->firing_positions.discarded_firing_positions[index].index, global_real_argb_red, true, false, false);
				}
			}
		}
	}

	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.current_position_index);
		if (firing_position != NULL)
		{
			ai_debug_render_firing_position(actor->firing_positions.current_position_index, global_real_argb_white, true, false, false);
		}
	}

	{
		short num_firing_positions = actor_get_available_firing_positions(actor_index, global_debug_firing_positions, MAXIMUM_FIRING_POSITIONS_PER_ZONE, NULL);
		for (short index = 0; index < num_firing_positions; index++)
		{
			firing_position *firing_position = &global_debug_firing_positions[index];
			firing_position = firing_position;
			ai_debug_render_firing_position_with_info(firing_position->original_index, false);
		}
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

void ai_debug_render_path_nodes(struct path_state *path_state, bool bsp_access_allowed, bool render_all_nodes, bool render_polygons, bool render_costs, bool render_closest);

void ai_debug_render_path_storage(path_debug_storage *path)
{
	real_point3d temp_point;
	real_point3d temp_point2;

	if (path != NULL && path->valid && path->last_render_id != ai_debug.current_render_id)
	{
		char const *traverse_strings[NUMBER_OF_PATH_TRAVERSE_RESULTS] =
		{
			"none",
			"invalid start",
			"not close enough",
			"exhausted search",
			"overflowed nodes",
			"success"
		};
		char const *build_strings[NUMBER_OF_PATH_BUILD_RESULTS] =
		{
			"none",
			"no destination",
			"cached node missing",
			"not close enough",
			"obstacles blocked",
			"success"
		};

		bool valid_bsp = path->structure_bsp_index == global_structure_bsp_index_get();

		match_assert(THIS_FILE, 3935, NUMBEROF(traverse_strings) == NUMBER_OF_PATH_TRAVERSE_RESULTS);
		match_assert(THIS_FILE, 3936, NUMBEROF(build_strings) == NUMBER_OF_PATH_BUILD_RESULTS);
		match_assert(THIS_FILE, 3938, (path->path_traverse_result >= 0) && (path->path_traverse_result < NUMBER_OF_PATH_TRAVERSE_RESULTS));
		match_assert(THIS_FILE, 3939, (path->path_build_result >= 0) && (path->path_build_result < NUMBER_OF_PATH_BUILD_RESULTS));

		render_debug_string_at_point(
			ai_debug_drawstack(),
			csnzprintf(temporary, sizeof(temporary), "error stage: %d", path->result.error_info.error_stage),
			global_real_argb_red);

		render_debug_string_at_point(
			ai_debug_drawstack(),
			csnzprintf(temporary, sizeof(temporary), "%s / %s (%d)",
				traverse_strings[path->path_traverse_result],
				build_strings[path->path_build_result],
				game_time_get() - path->path_time),
			(path->path_traverse_result == _path_traverse_result_success && path->path_build_result == _path_build_result_success)
				? global_real_argb_green
				: global_real_argb_red);

		if (ai_debug.render_paths_destination)
		{
			if (path->path_state.destination_valid)
			{
				render_debug_line_offset(
					true,
					ai_point_get_position(&path->path_state.input.start_point, &temp_point),
					ai_point_get_position(&path->path_state.destination.point, &temp_point2),
					global_real_argb_pink,
					0.1f);
				render_debug_point(
					true,
					ai_point_get_position(&path->path_state.destination.point, &temp_point),
					0.3f,
					global_real_argb_green);
				if (path->path_state.destination.target_radius > 0.0f)
				{
					render_debug_sphere(
						true,
						ai_point_get_position(&path->path_state.destination.point, &temp_point),
						path->path_state.destination.target_radius,
						global_real_argb_green);
				}
				if (path->path_state.destination.sector_index != NONE && valid_bsp)
				{
					ai_debug_render_sector(path->path_state.pathfinding_data, path->path_state.destination.sector_index, 0.05f, global_real_argb_green);
				}
			}
			else
			{
				render_debug_string_at_point(ai_debug_drawstack(), "undirected", global_real_argb_green);
			}
		}

		if (ai_debug.render_paths_raw)
		{
			ai_debug_render_path_line(
				ai_point_get_position(&path->path_state.input.start_point, &temp_point),
				path->raw_step_count,
				path->raw_steps,
				global_real_argb_red);
		}
		if (ai_debug.render_paths_smoothed)
		{
			ai_debug_render_path_line(
				ai_point_get_position(&path->path_state.input.start_point, &temp_point),
				path->smoothed_step_count,
				path->smoothed_steps,
				global_real_argb_green);
		}
		if (ai_debug.render_paths_avoided)
		{
			ai_debug_render_path_line(
				ai_point_get_position(&path->path_state.input.start_point, &temp_point),
				path->avoided_step_count,
				path->avoided_steps,
				global_real_argb_blue);
		}

		for (short segment_index = 0; segment_index < path->stored_obstacle_step_count; segment_index++)
		{
			if (ai_debug.render_paths_avoidance_obstacles)
			{
				render_debug_obstacles(&path->path_obstacles[segment_index], path->path_obstacle_paths[segment_index].radius);
			}
			if (ai_debug.render_paths_avoidance_search && valid_bsp)
			{
				render_debug_path(&path->path_obstacle_paths[segment_index]);
			}
		}

		if (ai_debug.render_paths_error_thresholds)
		{
			for (short threshold_index = 0; threshold_index < path->result.error_info.num_thresholds; threshold_index++)
			{
				if (TEST_BIT(path->result.error_info.error_stage, threshold_index))
				{
					path_step_source *source = &path->result.error_info.failed_threshold[threshold_index];
					ai_debug_render_failed_link(source, global_real_argb_red);
				}
			}
		}

		if (ai_debug.render_paths_nodes)
		{
			ai_debug_render_path_nodes(
				&path->path_state,
				valid_bsp,
				ai_debug.render_paths_nodes_all,
				ai_debug.render_paths_nodes_polygons,
				ai_debug.render_paths_nodes_costs,
				ai_debug.render_paths_nodes_closest);
		}

		path->last_render_id = ai_debug.current_render_id;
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

void ai_debug_render_sector(pathfinding_data const *pf_data, long sector_index, real offset, real_argb_color const *color)
{
	sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1604, pf_data)->sectors, sector_index, struct sector);
	long link_index = match_assert_return(THIS_FILE, 1605, sector)->first_link_index;

	do
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1609, pf_data)->sector_links, link_index, sector_link);
		match_assert(THIS_FILE, 1610, link);
		bool edge_reversed = link->sectors[1] == sector_index;
		real_point3d *point0 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1612, pf_data)->sector_vertices, link->index, real_point3d);
		real_point3d *point1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1613, pf_data)->sector_vertices, link->index2, real_point3d);
		render_debug_line_offset(true, point0, point1, color, 0.015f + offset);
		link_index = link->links[edge_reversed];
	}
	while (link_index != sector->first_link_index);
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

void ai_debug_lineoffire_addpill(real_point3d *base, real_vector3d *directedheight, real width, bool hit)
{
	match_assert(THIS_FILE, 4049, ai_debug.lineoffire_valid);
	if (VALID_INDEX(ai_debug.lineoffire_numpills, MAXIMUM_LINEOFFIRE_PILLS))
	{
		ai_debug.lineoffire_pillhit[ai_debug.lineoffire_numpills] = hit;
		ai_debug.lineoffire_pillbase[ai_debug.lineoffire_numpills] = *base;
		ai_debug.lineoffire_pilldirectedheight[ai_debug.lineoffire_numpills] = *directedheight;
		ai_debug.lineoffire_pillwidth[ai_debug.lineoffire_numpills] = width;
		ai_debug.lineoffire_numpills++;
	}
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

short ai_debug_lineofsight_findpoint(real_point3d const *point, short cluster_index)
{
	long index;
	for (index = 0; index < ai_debug.lineofsight_numpoints; index++)
	{
		if (ai_debug.lineofsight_pointclusters[index] == cluster_index
			&& distance_squared3d(point, &ai_debug.lineofsight_points[index]) < 0.001f * 0.001f)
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
				error(_error_silent, "ai_debug_lineofsight: overflowed point buffer (%d) with %d rays and counting", MAXIMUM_LINEOFSIGHT_POINTS, ai_debug.lineofsight_numrays);
				ai_debug.lineofsight_overflow = true;
			}
		}
	}

	if (index != NONE)
	{
		match_assert(THIS_FILE, 4185, index <= SHORT_MAX);
		ai_debug.lineofsight_pointcounts[index] += 1;
	}

	return (short)index;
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

long ai_debug_object_get_actor(long object_index)
{
	long actor_index = NONE;
	object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);

	if (TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_datum *unit = (unit_datum *)object;

		actor_index = unit->unit.actor_index;
		if (actor_index == NONE && unit->unit.motion_control_unit_index != NONE)
		{
			unit_datum *control_unit = unit_get(unit->unit.motion_control_unit_index);

			actor_index = control_unit->unit.actor_index;
		}
	}
	else if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm ? (swarm_creature_state *)object_header_block_get(object_index, &creature->creature.ai_state_storage) : NULL;

		if (creature_state != NULL)
		{
			actor_index = creature_state->actor_index;
		}
	}

	return actor_index;
}

void ai_debug_render_aiming_validity(void)
{
	if (ai_debug.aiming_validity_actor_index != ai_debug.selected_actor_index)
	{
		ai_debug.aiming_validity_actor_index = ai_debug.selected_actor_index;
		ai_debug.aiming_validity_aiming_stored = false;
		ai_debug.aiming_validity_looking_stored = false;
	}

	if (ai_debug.aiming_validity_actor_index != NONE)
	{
		actor_datum *actor = actor_get(ai_debug.aiming_validity_actor_index);
		s_observer_result const *camera = observer_get_camera(0);

		if (camera != NULL)
		{
			real_vector3d to_camera;
			vector_from_points3d(&actor->input.position.head_position, &camera->position, &to_camera);
			if (normalize3d(&to_camera) > 0.0f)
			{
				bool looking_valid;
				bool aiming_valid;
				actor_looking_test_validity(ai_debug.aiming_validity_actor_index, &to_camera, &aiming_valid, &looking_valid);
				if (aiming_valid)
				{
					ai_debug.aiming_validity_aiming_stored = true;
					ai_debug.aiming_validity_aiming_stored_vector = to_camera;
				}
				if (looking_valid)
				{
					ai_debug.aiming_validity_looking_stored = true;
					ai_debug.aiming_validity_looking_stored_vector = to_camera;
				}

				render_debug_vector(true, &actor->input.position.head_position, &to_camera, 1.0f, global_real_argb_white);
				render_debug_vector(true, &actor->input.position.head_position, &actor->input.facing_vector, 1.0f, global_real_argb_red);
			}
		}

		if (ai_debug.aiming_validity_aiming_stored)
		{
			real_point3d pos;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &pos);
			render_debug_vector(true, &pos, &ai_debug.aiming_validity_aiming_stored_vector, 1.0f, global_real_argb_green);
		}

		if (ai_debug.aiming_validity_looking_stored)
		{
			real_point3d pos;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.05f, &pos);
			render_debug_vector(true, &pos, &ai_debug.aiming_validity_looking_stored_vector, 1.0f, global_real_argb_blue);
		}
	}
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

void ai_debug_idle_look_addprop(long prop_index, real distance)
{
	match_assert(THIS_FILE, 4891, ai_debug.idle_look_valid);
	if (ai_debug.prop_idle_look_count < MAXIMUM_IDLE_LOOK_PROPS)
	{
		ai_debug.prop_idle_look_indices[ai_debug.prop_idle_look_count] = prop_index;
		ai_debug.prop_idle_look_distances[ai_debug.prop_idle_look_count] = distance;
		ai_debug.prop_idle_look_count++;
	}
}

void ai_debug_render_idle_look(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.idle_major_timer > 0)
	{
		real_vector3d direction;
		if (actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, NULL, &direction, NULL, NULL))
		{
			real_point3d end_point;
			point_from_line3d(&actor->input.position.head_position, &direction, 0.5f, &end_point);
			render_debug_line(true, &actor->input.position.head_position, &end_point, global_real_argb_blue);
			render_debug_string_at_point(&end_point, "Major direction", global_real_argb_blue);
		}
		else
		{
			render_debug_string_at_point(ai_debug_drawstack(), "Invalid major idle look axis", global_real_argb_red);
		}
	}

	if (actor->control.idle_minor_timer > 0)
	{
		real_vector3d direction;
		if (actor_look_decode_direction(actor_index, &actor->control.idle_minor_direction, NULL, &direction, NULL, NULL))
		{
			real_point3d end_point;
			point_from_line3d(&actor->input.position.head_position, &direction, 0.5f, &end_point);
			render_debug_line(true, &actor->input.position.head_position, &end_point, global_real_argb_green);
			render_debug_string_at_point(&end_point, "Minor direction", global_real_argb_green);
		}
		else
		{
			render_debug_string_at_point(ai_debug_drawstack(), "Invalid minor idle look axis", global_real_argb_red);
		}
	}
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

void ai_debug_render_dynamic_firing_set(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->firing_positions.dynamic_firing_set_index != NONE)
	{
		dynamic_firing_set_datum *firing_set = (dynamic_firing_set_datum *)datum_get(dynamic_firing_set_data, actor->firing_positions.dynamic_firing_set_index);
		real_point3d position;

		render_debug_line(true, ai_point_get_position(&firing_set->position, &position), &actor->input.position.head_position, global_real_argb_red);
		render_debug_string_at_point(ai_point_get_position(&firing_set->position, &position),
			csnzprintf(temporary, sizeof(temporary), "Dynamic firing set: %i", DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->firing_positions.dynamic_firing_set_index)),
			global_real_argb_red);
	}
}

void ai_debug_render_clumps(void)
{
	actor_iterator iterator;
	actor_datum *actor;
	clump_iterator c_iterator;
	clump_datum *clump;
	real_argb_color const *cur_color;
	real_point3d stack_base;
	real_argb_color const *color_table[8] = {
		global_real_argb_red,
		global_real_argb_orange,
		global_real_argb_green,
		global_real_argb_blue,
		global_real_argb_lightblue,
		global_real_argb_green,
		global_real_argb_aqua,
		global_real_argb_yellow
	};

	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.clump_index != NONE)
		{
			clump = clump_get(actor->meta.clump_index);
			if (ai_debug.render_clump_props_all)
			{
				cur_color = global_real_argb_black;
			}
			else if (ai_debug.render_clump_props)
			{
				if (ai_debug.selected_clump_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_clump_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.clump_index))
				{
					cur_color = global_real_argb_darkgreen;
				}
				else
				{
					continue;
				}
			}
			else
			{
				cur_color = color_table[clump->behavior_state % 8];
			}

			render_debug_line(true, &clump->position, &actor->input.position.head_position, cur_color);
		}
	}

	clump_iterator_new(&c_iterator);
	while ((clump = clump_iterator_next(&c_iterator)) != NULL)
	{
		if (ai_debug.render_clump_props_all)
		{
			if (clump->active)
			{
				cur_color = global_real_argb_green;
			}
			else
			{
				cur_color = global_real_argb_darkgreen;
			}
		}
		else if (ai_debug.render_clump_props)
		{
			if (ai_debug.selected_clump_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_clump_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(c_iterator.index))
			{
				if (clump->active)
				{
					cur_color = global_real_argb_green;
				}
				else
				{
					cur_color = global_real_argb_darkgreen;
				}
			}
			else
			{
				continue;
			}
		}
		else
		{
			cur_color = color_table[clump->behavior_state % 8];
		}

		render_debug_sphere(true, &clump->position, 0.5f, cur_color);
		point_from_line3d(&clump->position, global_up3d, 0.1f, &stack_base);
		ai_debug_drawstack_setup(&stack_base);

		char clumpbuf[1024];
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Min salience: %s", salience_names[clump->importance_threshold]), cur_color);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "State: %s", clump_state_names[clump->behavior_state]), cur_color);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Props: %i", clump_num_props(c_iterator.index)), cur_color);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Members: %i", clump->num_members), cur_color);

		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Relevant: %s",
			clump->last_relevance_time == NONE
				? "Never"
				: csnzprintf(temporary, sizeof(temporary), "%.1fsec ago", game_ticks_to_seconds((real)(game_time_get() - clump->last_relevance_time)))), cur_color);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(clumpbuf, sizeof(clumpbuf), "Clump %i", c_iterator.index), cur_color);

		if ((ai_debug.render_clump_props && ai_debug.selected_clump_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_clump_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(c_iterator.index))
			|| ai_debug.render_clump_props_all)
		{
			clump_prop_iterator cp_iterator;
			clump_prop_iterator_new(&cp_iterator, c_iterator.index);
			prop_datum *prop;
			while ((prop = clump_prop_iterator_next(&cp_iterator)) != NULL)
			{
				object_datum *object = object_try_and_get(prop->object_index);
				if (object != NULL)
				{
					real_point3d origin;
					object_get_origin(prop->object_index, &origin);
					if (!ai_debug.render_clump_props_all || clump->active)
					{
						render_debug_line(true, &clump->position, &origin, color_table[prop->importance]);
					}
					else
					{
						render_debug_line(true, &clump->position, &origin, global_real_argb_darkgreen);
					}
				}
			}
		}
	}
}

void ai_debug_render_decisions(void)
{
	real_point3d drawstack_position;
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &drawstack_position);
		ai_debug_drawstack_setup(&drawstack_position);
		actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index)];
		render_debug_string_at_point(ai_debug_drawstack(), actor_debug->actor_decisions, global_real_argb_green);
	}
}

void ai_debug_render_behavior_stacks(void)
{
	real_point3d drawstack_position;
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &drawstack_position);
		ai_debug_drawstack_setup(&drawstack_position);

		for (short layer = 0; layer <= actor->state.leaf_layer; layer++)
		{
			short bindex = actor->state.behavior_states[layer].behavior_index;
			render_debug_string_at_point(ai_debug_drawstack(), behavior_names[bindex], global_real_argb_green);
		}
	}
}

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

void ai_debug_render_sectors(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data == NULL)
	{
		return;
	}

	long max = ai_debug.render_sectors_max;
	if (max == NONE)
	{
		max = pf_data->sectors.count;
	}

	long min = ai_debug.render_sectors_min;
	if (min == NONE)
	{
		min = 0;
	}

	long link_index;
	for (link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5244, pf_data)->sector_links, link_index, sector_link);
		if ((link->sectors[0] >= min && link->sectors[0] <= max)
			|| (link->sectors[1] >= min && link->sectors[1] <= max))
		{
			long sector_index = NONE;
			if (!sector_index_is_none(link->sectors[0]))
			{
				sector_index = link->sectors[0];
			}
			else
			{
				sector_index = link->sectors[1];
			}
			match_assert(THIS_FILE, 5255, sector_index != NONE);
			struct sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5257, pf_data)->sectors, sector_index, struct sector);
			match_assert(THIS_FILE, 5258, link->index != static_cast<unsigned short>(NONE));

			real_point3d v0 = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5260, pf_data)->sector_vertices, link->index, real_point3d);
			real_point3d v1 = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5261, pf_data)->sector_vertices, link->index2, real_point3d);

			if (TEST_BIT(sector->flags, _sector_mobile))
			{
				short reference_frame = sector_find_reference_frame(link->sectors[0]);
				if (reference_frame != NONE)
				{
					ai_reference_frame_transform_point(reference_frame, &v0, &v0);
					ai_reference_frame_transform_point(reference_frame, &v1, &v1);
				}
			}

			render_debug_line(true, &v0, &v1, global_real_argb_red);
		}
	}
}

void ai_debug_render_sector_bsps(void)
{
	sector_bsps_debug();
}

void ai_debug_render_sector_link_errors(void);

void ai_debug_render_intersection_links(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data == NULL)
	{
		return;
	}

	for (long link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5386, pf_data)->sector_links, link_index, sector_link);

		if (TEST_FLAG(link->flags, 1))
		{
			sector_link_render_debug(link_index, pf_data, global_real_argb_yellow);
		}
	}
}

void ai_debug_render_non_walkable_sectors(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data == NULL)
	{
		return;
	}

	for (long sector_index = 0; sector_index < pf_data->sectors.count; sector_index++)
	{
		sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5401, pf_data)->sectors, sector_index, struct sector);

		if (TEST_FLAG(sector->flags, 4) && TEST_FLAG(sector->flags, 10))
		{
			sector_render_debug(sector_index, pf_data, global_real_argb_yellow);
		}
	}

	for (long sector_index = 0; sector_index < pf_data->sectors.count; sector_index++)
	{
		sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5411, pf_data)->sectors, sector_index, struct sector);

		if (TEST_FLAG(sector->flags, 4) && !TEST_FLAG(sector->flags, 0))
		{
			sector_render_debug(sector_index, pf_data, global_real_argb_red);
		}
	}
}

void ai_debug_render_threshold_links(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data == NULL)
	{
		return;
	}

	for (long link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5426, pf_data)->sector_links, link_index, sector_link);

		if (TEST_FLAG(link->flags, 7))
		{
			sector_link_render_debug(link_index, pf_data, global_real_argb_orange);
		}
	}
}

void ai_debug_render_orders(void)
{
	real_point3d drawstack_position;
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);

	real_argb_color const *color_table[8] = {
		global_real_argb_red,
		global_real_argb_orange,
		global_real_argb_green,
		global_real_argb_blue,
		global_real_argb_lightblue,
		global_real_argb_green,
		global_real_argb_aqua,
		global_real_argb_darkgreen
	};
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &drawstack_position);
		ai_debug_drawstack_setup(&drawstack_position);

		if (actor->meta.squad_index != NONE)
		{
			squad_datum *squad = (squad_datum *)datum_get_absolute(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index));
			squad_definition *def = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_definition);

			if (squad->orders_index != NONE)
			{
				orders_definition *order = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->orders_index, orders_definition);
				render_debug_string_at_point(ai_debug_drawstack(), order->name, color_table[actor->meta.squad_index % 8]);

				if (squad->next_order_index != NONE)
				{
					orders_definition *next_order = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->next_order_index, orders_definition);

					render_debug_string_at_point(ai_debug_drawstack(),
						csnzprintf(temporary, sizeof(temporary), "(pending %s - %d)", next_order->name, squad->next_order_timer),
						color_table[actor->meta.squad_index % 8]);
				}
			}
			else
			{
				render_debug_string_at_point(ai_debug_drawstack(), "NONE", color_table[actor->meta.squad_index % 8]);
			}

			render_debug_string_at_point(ai_debug_drawstack(), def->name, color_table[actor->meta.squad_index % 8]);
		}
		else
		{
			render_debug_string_at_point(ai_debug_drawstack(), "NONE", global_real_argb_red);
			render_debug_string_at_point(ai_debug_drawstack(), "NONE", global_real_argb_red);
		}
	}
}

void ai_debug_render_suppress_combat(void)
{
	actor_iterator iterator;
	actor_datum *actor;

	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->state.suppress_combat)
		{
			render_debug_string_at_point(&actor->input.position.head_position, "COMBAT SUPPRESSED", global_real_argb_blue);
		}
	}
}

void ai_debug_tracking_data(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	short total = 0;
	char buff[50];
	real_point3d stack_base;
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
		ai_debug_drawstack_setup(&stack_base);

		short track_count = 0;
		for (short track_index = 0; track_index < MAXIMUM_TRACKED_PROPS_PER_ACTOR; track_index++)
		{
			if (actor->meta.tracks[track_index] != NONE)
			{
				prop_ref_datum *pref = PROP_REF_TRY_AND_GET(actor->meta.tracks[track_index]);
				if (pref != NULL)
				{
					tracking_datum *tracking = (tracking_datum *)datum_try_and_get(tracking_data, pref->tracking_index);
					if (tracking != NULL)
					{
						track_count++;
					}
				}
			}
		}

		csnzprintf(buff, sizeof(buff), "Tracking data: %i", track_count);
		render_debug_string_at_point(ai_debug_drawstack(), buff, global_real_argb_green);
		total += track_count;
	}

	csnzprintf(buff, sizeof(buff), "Total tracking data: %i", total);
	ai_debug_string(buff, 0, NULL, global_real_argb_green);
}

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

void debug_combat_status(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	real_point3d stack_base;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
		ai_debug_drawstack_setup(&stack_base);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Combat status: %i", actor->state.combat_status), global_real_argb_green);
		render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "Highest prop class: %i", actor->situation.highest_prop_class), global_real_argb_green);
	}
}

void debug_render_joint_behaviors(void)
{
	joint_state_iterator iterator;
	joint_state_iterator_new(&iterator);
	joint_state_datum *joint;

	while ((joint = joint_state_iterator_next(&iterator)) != NULL)
	{
		actor_datum *actor = actor_try_and_get(joint->participants[0].actor_index);
		if (actor != NULL)
		{
			real_point3d leader_origin;
			real_point3d position;
			short current_behavior = NONE;
			for (long index = 0; index <= actor->state.leaf_layer; index++)
			{
				behavior_state *bstate = &actor->state.behavior_states[index];
				if (bstate->behavior_index != NONE && bstate->joint.jindex == iterator.index)
				{
					current_behavior = bstate->behavior_index;
					break;
				}
			}

			object_get_origin(actor->meta.unit_index, &leader_origin);
			point_from_line3d(&leader_origin, global_up3d, 0.4f, &leader_origin);
			render_debug_sphere(true, &leader_origin, 0.5f, global_real_argb_green);

			point_from_line3d(&leader_origin, global_up3d, 0.2f, &position);
			ai_debug_drawstack_setup(&position);
			render_debug_string_at_point(ai_debug_drawstack(), joint_status_names[joint->status], global_real_argb_green);
			if (current_behavior != NONE)
			{
				render_debug_string_at_point(ai_debug_drawstack(), behavior_names[current_behavior], global_real_argb_green);
			}

			for (long index = 1; index < MAX_JOINT_PARTICIPANTS; index++)
			{
				if (joint->participants[index].actor_index != NONE)
				{
					actor = actor_try_and_get(joint->participants[index].actor_index);
					if (actor != NULL)
					{
						object_get_origin(actor->meta.unit_index, &position);
						switch (joint->participants[index].status)
						{
						case _joint_actor_refused:
							render_debug_line(true, &leader_origin, &position, global_real_argb_black);
							break;
						case _joint_actor_undecided:
							render_debug_line(true, &leader_origin, &position, global_real_argb_darkgreen);
							break;
						case _joint_actor_accepted:
							render_debug_line(true, &leader_origin, &position, global_real_argb_green);
							break;
						}
					}
				}
			}
		}
	}
}

void render_command_scripts(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, false);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->commands.first_command_script_index != NONE)
		{
			real_point3d stack_base;
			point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_base);
			ai_debug_drawstack_setup(&stack_base);
			render_command_scripts_helper(actor, actor->commands.first_command_script_index);
		}
	}
}

void ai_debug_render_dialogue_variants(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, false);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(actor->meta.unit_index, unit, &unit->unit.speech_storage);
			if (unit_speech->dialogue_index != NONE)
			{
				s_dialogue_definition *dialogue_definition = dialogue_definition_get(unit_speech->dialogue_index);
				char designator[128];
				string_id_get_string(dialogue_definition->designator, designator);
				render_debug_string_at_point(&actor->input.position.head_position, designator, global_real_argb_white);
			}
		}
	}
}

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

void ai_debug_select_actor_by_object(long object_index)
{
	long actor_index = NONE;
	object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);

	if (TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_datum *unit = (unit_datum *)object;

		actor_index = unit->unit.actor_index;
	}
	else if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm ? (swarm_creature_state *)object_header_block_get(object_index, &creature->creature.ai_state_storage) : NULL;

		if (creature_state != NULL)
		{
			actor_index = creature_state->actor_index;
		}
	}

	if (actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);

		ai_debug_select_actor(actor->meta.squad_index, actor_index);
	}
}

void ai_debug_render_speech(void)
{
	c_object_iterator<unit_datum> iterator;
	iterator.begin(_object_mask_unit, 0);

	while (iterator.next())
	{
		long unit_index = iterator.get_index();
		unit_datum *unit = iterator.get_datum();
		s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);
		if (unit_speech->current.priority > 0 && !unit_speech->finished)
		{
			real_point3d head_position;
			unit_get_head_position(iterator.get_index(), &head_position);
			render_debug_string_at_point(
				&head_position,
				csnzprintf(temporary, sizeof(temporary), "%s", vocalization_get_line(unit_speech->current.vocalization_index)),
				global_real_argb_white);
		}
	}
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

void ai_debug_render_unit_speech(void)
{
	c_object_iterator<unit_datum> iterator;
	iterator.begin(_object_mask_unit, 0);

	while (iterator.next())
	{
		long unit_index = iterator.get_index();
		unit_datum *unit = iterator.get_datum();
		s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &unit->unit.speech_storage);

		{
			real_point3d stack_base;
			real_point3d head_position;

			unit_get_head_position(iterator.get_index(), &head_position);
			point_from_line3d(&head_position, global_up3d, 0.1f, &stack_base);
			ai_debug_drawstack_setup(&stack_base);
		}

		if (ai_debug.render_speech && unit_speech->current.priority > 0)
		{
			char temp[128];
			vocalization_get_name(unit_speech->current.vocalization_index, temp, sizeof(temp));
			render_debug_string_at_point(
				ai_debug_drawstack(),
				csnzprintf(temporary, sizeof(temporary), "%s %s %s (%d %d)",
					dialogue_priority_get_name(unit_speech->current.priority),
					unit_speech->current.vocalization_index == NONE ? "NONE" : temp,
					unit_speech->current.sound_definition_index == NONE ? "NONE" : tag_name_strip_path(tag_get_name(unit_speech->current.sound_definition_index)),
					unit_speech->sound_timer,
					unit_speech->post_delay_timer),
				global_real_argb_white);
		}

		if (ai_debug.print_speech && !ai_debug.render_speech && unit_speech->current.priority > 0)
		{
			real_argb_color const *color;
			switch (unit_speech->current.priority)
			{
			case _dialogue_priority_involuntary:
			case _dialogue_priority_death:
				color = global_real_argb_red;
				break;
			case _dialogue_priority_scripted:
				color = global_real_argb_blue;
				break;
			default:
				color = global_real_argb_white;
				break;
			}

			char speechbuf[512];
			render_debug_string_at_point(
				ai_debug_drawstack(),
				unit_describe_speech(iterator.get_index(), false, sizeof(speechbuf), speechbuf),
				color);
		}
	}
}

void ai_debug_render_scenes(void)
{
	scenario *scenario = global_scenario_get();
	c_data_iterator<joint_command_script_datum> iterator;
	iterator.begin(joint_command_script_data);

	while (iterator.next())
	{
		joint_command_script_datum *joint_cs = iterator.get_datum();
		if (joint_cs->scene_index != NONE && joint_cs->scene_index >= 0 && joint_cs->scene_index < scenario->ai_mission_dialogue_scenes.count)
		{
			ai_scene *scene = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5748, scenario)->ai_mission_dialogue_scenes, joint_cs->scene_index, ai_scene);
			real_point3d average = *global_origin3d;
			real count = 0.0f;
			real_point3d stack_point;

			for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
			{
				if (joint_cs->members[member_index].actor_index != NONE)
				{
					actor_datum *actor = actor_get(joint_cs->members[member_index].actor_index);
					point_from_line3d(&actor->input.position.head_position, global_up3d, 0.1f, &stack_point);
					ai_debug_drawstack_setup(&stack_point);

					match_assert(THIS_FILE, 5765, (joint_cs->members[member_index].role_index >= 0) && (joint_cs->members[member_index].role_index < scene->roles.count));
					ai_scene_role *role = TAG_BLOCK_GET_ELEMENT(&scene->roles, joint_cs->members[member_index].role_index, ai_scene_role);
					char role_string[128];
					string_id_get_string(role->name, role_string);
					render_debug_string_at_point(ai_debug_drawstack(), role_string, global_real_argb_green);

					add_vectors3d((real_vector3d *)&actor->input.position.body_position, (real_vector3d *)&average, (real_vector3d *)&average);
					count += 1.0f;
				}
			}

			if (count > 0.0f)
			{
				scale_vector3d((real_vector3d *)&average, 1.0f / count, (real_vector3d *)&average);
				char scene_name[128];
				string_id_get_string(scene->name, scene_name);
				render_debug_string_at_point(&average, scene_name, global_real_argb_green);
			}

			for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
			{
				if (joint_cs->members[member_index].actor_index != NONE)
				{
					actor_datum *actor = actor_get(joint_cs->members[member_index].actor_index);
					render_debug_line(true, &average, &actor->input.position.head_position, global_real_argb_green);
				}
			}
		}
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
		rasterizer_get_resolution(&bounds);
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

void ai_debug_speech_update(void);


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
			long unit_index = player_get_unit_index_from_user_index(players_first_active_user());

			if (unit_index != NONE)
			{
				biped_datum *biped = (biped_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_biped);

				if (biped != NULL)
				{
					long start_surface_index;
					long pathfinding_object_index;
					real_point3d start_point;
					long start_sector_index;
					unsigned long bsp_reference;

					biped_find_pathfinding_location(unit_index, &start_surface_index, &start_sector_index, &start_point, &pathfinding_object_index, &bsp_reference);

					if (start_surface_index != NONE)
					{
						ai_point3d_new(&start_point, pathfinding_object_index, bsp_reference, &ai_debug.path_start_point);
						ai_debug.path_start_surface_index = start_surface_index;
						ai_debug.path_start_sector_index = start_sector_index;
						ai_debug.path_start_unit_index = unit_index;
						ai_debug.path_start_valid = true;
					}
				}
			}
			else
			{
				ai_debug.path_start_valid = false;
			}
		}

		if (!ai_debug.path_end_freeze)
		{
			s_observer_result const *camera = observer_get_camera(0);

			if (camera != NULL)
			{
				collision_result collision;
				real_vector3d collision_vector;

				ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
				collision_log_begin_user(THIS_FILE, 520, _collision_user_debugging);

				scale_vector3d(global_down3d, 1000.0f, &collision_vector);
				collision.object_index = NONE;

				if (collision_test_vector(
						FLAG(_collision_test_front_facing_surfaces_bit) |
							FLAG(_collision_test_structure_bit) |
							FLAG(_collision_test_instanced_geometry_bit) |
							FLAG(_collision_test_objects_bit) |
							FLAG(_collision_test_ignore_nonpathfindable_objects_bit),
						&camera->position, &collision_vector, NONE, NONE, &collision))
				{
					ai_debug.path_destination_valid = true;
					ai_point3d_new(&collision.point, collision.object_index, collision.bsp_reference, &ai_debug.path_destination.point);
					match_assert(THIS_FILE, 541, (collision.type != _collision_result_structure) || (collision.object_index==NONE));
					ai_debug.path_destination.sector_index = collision_surface_get_sector(collision.surface_index, collision.instanced_geometry_instance_index, collision.object_index, collision.bsp_reference, &collision.point);
					ai_debug.path_destination.target_radius = 0.0f;
				}

				collision_log_end_user(THIS_FILE, 552);
			}
		}

		if (ai_debug.path_start_valid)
		{
			path_input input;
			path_input_new(&input, 0.2f, false, ai_debug.path_start_unit_index, 0.0f);
			path_input_set_start(&input, &ai_debug.path_start_point, ai_debug.path_start_sector_index);

			if (ai_debug.path_maximum_radius > 0.0f)
			{
				path_input_set_search_bounds(&input, ai_debug.path_maximum_radius);
			}

			if (ai_debug.path_attractor)
			{
				long unit_index = player_get_unit_index_from_user_index(players_first_active_user());

				if (unit_index != NONE)
				{
					real_point3d origin;

					object_get_origin(unit_index, &origin);
					path_input_set_attractor(&input, &origin,
						ai_debug.path_attractor_radius == 0.0f ? 8.0f : ai_debug.path_attractor_radius, NONE,
						ai_debug.path_attractor_weight == 0.0f ? 20.0f : ai_debug.path_attractor_weight, true);
				}
			}

			match_assert(THIS_FILE, 594, k_hint_type_count < 32);
			struct special_movement special_movement;

			special_movement.flags = 0xff;
			special_movement.jump_height_flags = 0x3f;
			special_movement.jump_infinite = true;
			special_movement.hint_type_flags = 0xffff;
			special_movement.ignore_size = 1;
			special_movement.swipable_size = 0;
			special_movement.leapable_size_min = 0;
			special_movement.leapable_size_max = 0;
			special_movement.ignored_obstacle_object_index = NONE;

			ai_debug.path.error_info.error_stage = 0;
			ai_debug.path.error_info.num_thresholds = 0;
			path_state_new(&input, &ai_debug.path_state, &ai_debug.path.error_info, &ai_debug.path_debug, &special_movement);

			if (ai_debug.path_destination_valid && !ai_debug.path_flood)
			{
				path_state_destination(&ai_debug.path_state, &ai_debug.path_destination.point, ai_debug.path_destination.sector_index, ai_debug.path_accept_radius);
			}

			path_state_find(&ai_debug.path_state);

			if (ai_debug.path_destination_valid && ai_debug.path_flood)
			{
				path_state_destination(&ai_debug.path_state, &ai_debug.path_destination.point, ai_debug.path_destination.sector_index, ai_debug.path_accept_radius);
			}

			ai_debug.path_state.force_destructible = ai_debug.path_destructible;
			path_state_build_path(NONE, &ai_debug.path_state, &ai_debug.path);
			ai_debug.path_state_valid = true;
			ai_debug.path_debug.valid = true;
			ai_debug.path_debug.path_time = game_time_get();
			ai_debug.path_debug.actor_index = NONE;
		}
	}

	if (ai_debug.fix_defending_guard_firing_positions && game_in_editor())
	{
		long count = 0;

		console_printf("updated all %d squads' guard positions. glory!", count);
		ai_debug.fix_defending_guard_firing_positions = false;
	}

	if (ai_debug.fix_actor_variants && game_in_editor())
	{
		scenario *scenario = global_scenario_get();
		long count = 0;

		for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
		{
			squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_definition);

			for (short location_index = 0; location_index < squad->starting_locations.count; location_index++)
			{
				actor_starting_location_definition *location = TAG_BLOCK_GET_ELEMENT(&squad->starting_locations, location_index, actor_starting_location_definition);

				location->character_palette_index = NONE;
				count++;
			}
		}

		console_printf("reset the actor variant in all %d starting locations. glory!", count);
		ai_debug.fix_actor_variants = false;
	}

	ai_debug_speech_update();
	ai_debug_path_storage_update();
}

long ai_debug_get_this_actor(void)
{
	long actor_index = NONE;
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		long ignore_object_index = NONE;
		long object_index = NONE;
		collision_result collision;
		real_vector3d v;
		s_observer_result const *camera = observer_get_camera(user_index);
		match_assert(THIS_FILE, 4452, camera != NULL);

		if (director_get_perspective(user_index) == _director_perspective_first_person)
		{
			ignore_object_index = player_get_unit_index_from_user_index(user_index);
		}

		scale_vector3d(&camera->forward, 50.0f, &v);
		collision_log_begin_user(THIS_FILE, 4460, _collision_user_debugging);
		if (collision_test_vector(FLAG(_collision_test_objects_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &camera->position, &v, ignore_object_index, NONE, &collision)
			&& collision.type == _collision_result_object)
		{
			object_index = collision.object_index;
		}

		collision_log_end_user(THIS_FILE, 4468);

		if (object_index != NONE)
		{
			actor_index = ai_debug_object_get_actor(object_index);
		}
	}

	return actor_index;
}
