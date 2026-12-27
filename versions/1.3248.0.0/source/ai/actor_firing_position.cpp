#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_orders.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/path_flying.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_firing_position.cpp"

/* ---------- macros */

#define FIRING_POSITION_REF_KEY(ref) ((long const *)(ptrdiff_t)(*(long const *)&(ref)))

/* ---------- types */

struct pre_evaluator_table_entry
{
	short evaluation_mode_mask;
	void (*evaluation_function)(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
};

struct post_evaluator_table_entry
{
	short evaluation_mode_mask;
	bool (*evaluation_function)(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
};

/* ---------- prototypes */

void pre_evaluator_global(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
#ifdef DEBUG
void firing_position_store_evaluation_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, real evaluation, short evaluation_identifier);
#else
#define firing_position_store_evaluation_debug(evaluation_context, firing_position, value, evaluation_identifier) ((firing_position)->evaluation += (value))
#endif
static bool firing_position_reject_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, short evaluation_identifier);
void pre_evaluator_cornering(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_hint_plane(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_panic(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_guard(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_postsearch(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_hide(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
void pre_evaluator_combatmove(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
bool post_evaluator_flying(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
bool post_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
bool post_evaluator_hide(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
bool post_evaluator_vehicle_cover(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
bool post_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
bool post_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
void firing_position_compute_line_of_sight(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
void firing_position_pre_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
bool firing_position_post_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
bool firing_position_forced_evaluation(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
bool new_firing_position(firing_position_ref fp_index, firing_position *new_fp);
bool actor_mark_examined_pursuit_position(long actor_index, firing_position_ref position_index, long last_perceived_time);
bool actor_pursuit_position_already_examined(long actor_index, firing_position_ref firing_position_index, long last_perceived_time, short *actor_count, long *position_last_examined_time);

/* ---------- globals */

firing_position_ref FP_REF_NONE = { NONE, NONE };
short global_temporary_sort_firing_position_count;
firing_position const *global_temporary_sort_firing_position_array;
static bool const global_check_post_evaluation_bound = false;

static pre_evaluator_table_entry const global_pre_evaluator_table[] =
{
	{ -1, pre_evaluator_global },
	{ FLAG(_firing_point_evaluation_mode_fight), pre_evaluator_attack },
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_cover) | FLAG(_firing_point_evaluation_mode_uncover) | FLAG(_firing_point_evaluation_mode_avoid), pre_evaluator_combatmove },
	{ FLAG(_firing_point_evaluation_mode_fight), pre_evaluator_hint_plane },
	{ FLAG(_firing_point_evaluation_mode_guard), pre_evaluator_guard },
	{ FLAG(_firing_point_evaluation_mode_postsearch), pre_evaluator_postsearch },
	{ FLAG(_firing_point_evaluation_mode_panic) | FLAG(_firing_point_evaluation_mode_vehicle_cover), pre_evaluator_panic },
	{ FLAG(_firing_point_evaluation_mode_pursue), pre_evaluator_pursuit },
	{ FLAG(_firing_point_evaluation_mode_uncover), pre_evaluator_uncover },
	{ FLAG(_firing_point_evaluation_mode_panic) | FLAG(_firing_point_evaluation_mode_cover), pre_evaluator_hide },
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_cover) | FLAG(_firing_point_evaluation_mode_uncover), pre_evaluator_cornering },
	{ 0, NULL }
};

static post_evaluator_table_entry const global_post_evaluator_table[] =
{
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_avoid), post_evaluator_attack },
	{ FLAG(_firing_point_evaluation_mode_uncover), post_evaluator_uncover },
	{ FLAG(_firing_point_evaluation_mode_panic) | FLAG(_firing_point_evaluation_mode_cover), post_evaluator_hide },
	{ FLAG(_firing_point_evaluation_mode_pursue), post_evaluator_pursuit },
	{ FLAG(_firing_point_evaluation_mode_vehicle_cover), post_evaluator_vehicle_cover },
	{ -1, post_evaluator_flying },
	{ 0, NULL }
};

static real const k_firing_position_corner_ray_distance = 0.35f;

static profile_section ai_firing_position_get_available = { "ai_firing_position_get_available", NONE, true };
static profile_section ai_firing_position_post_eval = { "ai_firing_position_post_eval", NONE, true };
static profile_section ai_firing_position_line_of_sight = { "ai_firing_position_line_of_sight", NONE, true };
static profile_section ai_firing_position_pre_eval = { "ai_firing_position_pre_eval", NONE, true };
static profile_section ai_firing_position_dist_to_fp_pf = { "ai_firing_position_dist_to_fp_pf", NONE, true };
static profile_section ai_firing_position_dist_to_fp = { "ai_firing_position_dist_to_fp", NONE, true };
static profile_section ai_firing_position_dist_to_target_pf = { "ai_firing_position_dist_to_target_pf", NONE, true };
static profile_section ai_firing_position_dist_to_target = { "ai_firing_position_dist_to_target", NONE, true };
static profile_section ai_general_firing_position_select = { "ai_general_firing_position_select", NONE, true };
static profile_section ai_firing_position_get_owner = { "ai_firing_position_get_owner", NONE, true };

/* ---------- code */

static bool firing_position_reject_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, short evaluation_identifier)
{
	firing_position->rejected = true;
	return !evaluation_context->allow_rejected_positions;
}

bool post_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (firing_position)
	{
		if (evaluation_context->evaluation_data.pursue.friendly_pursuit)
		{
			real preference;
			/* the breaks are missing in the original: the preference is always 0 */
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_clear:
				preference = 10.0f;
			case _ai_line_of_sight_occluded:
				preference = 5.0f;
			default:
				preference = 0.0f;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_available);
		}
		else
		{
			long current_time = game_time_get();
			long position_last_examined_time = NONE;
			short actor_count = 0;
			bool available_position = true;
			short reject_identifier = NONE;

			if (firing_position->line_of_sight == _ai_line_of_sight_clear && firing_position->path_distance_from_actor < 6.0f)
			{
				actor_mark_examined_pursuit_position(actor_index, firing_position->original_index, evaluation_context->evaluation_data.pursue.last_perceived_time);
				position_last_examined_time = current_time;
				actor_count = 7;
				available_position = false;
				reject_identifier = _evaluator_pursuit_visible;
			}
			else if (actor_pursuit_position_already_examined(actor_index, firing_position->original_index, evaluation_context->evaluation_data.pursue.last_perceived_time, &actor_count, &position_last_examined_time))
			{
				available_position = false;
				reject_identifier = _evaluator_pursuit_examined_us;
			}

			if (evaluation_context->evaluation_data.pursue.tenacious)
			{
				if (available_position)
				{
					real preference = 15.0f;
					firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_available);
				}
			}
			else if (!available_position)
			{
				if (firing_position_reject_debug(evaluation_context, firing_position, reject_identifier))
				{
					firing_position->valid = false;
				}
			}

			if (firing_position->valid)
			{
				real evaluation = 0.0f;
				if (position_last_examined_time == NONE || position_last_examined_time + game_seconds_to_ticks_round(10.0f) < current_time)
				{
					evaluation = 10.0f;
				}
				else if (position_last_examined_time < current_time)
				{
					evaluation = game_ticks_to_seconds((real)(current_time - position_last_examined_time)) * 10.0f / 10.0f;
				}
				firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_pursuit_examined_us);

				real actor_evaluation = 0.0f;
				if (actor_count < 4)
				{
					actor_evaluation = (real)(4 - actor_count) * 5.0f;
				}
				firing_position_store_evaluation_debug(evaluation_context, firing_position, actor_evaluation, _evaluator_pursuit_examined_total);
			}
		}
	}

	return !firing_position ? false : firing_position->valid;
}

bool post_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 20.0f;
		}
		else
		{
			real preference = 0.0f;
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_clear:
				preference = 20.0f;
				break;
			case _ai_line_of_sight_occluded:
				preference = 10.0f;
				break;
			default:
			{
				real acceptable_closer_dist = (evaluation_context->target_current_distance - 7.5f);
				if (acceptable_closer_dist < 0.0f || firing_position->linear_distance_squared_to_target > acceptable_closer_dist * acceptable_closer_dist)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_uncover_blocked))
					{
						firing_position->valid = false;
					}
				}
				break;
			}
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_uncover_visible);
		}
	}

	return !firing_position ? true : firing_position->valid;
}

bool post_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += evaluation_context->target_line_of_sight_optional ? 6.0f : 15.0f;
		}
		else
		{
			real preference = 0.0f;
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_clear:
				preference = evaluation_context->target_line_of_sight_optional ? 6.0f : 15.0f;
				break;
			case _ai_line_of_sight_occluded:
				preference = evaluation_context->target_line_of_sight_optional ? 2.5f : 5.0f;
				break;
			default:
				if (!evaluation_context->target_line_of_sight_optional)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_attack_visible))
					{
						firing_position->valid = false;
					}
				}
				break;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_attack_visible);
		}
	}

	return !firing_position ? true : firing_position->valid;
}

void firing_position_pre_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	pre_evaluator_table_entry const *evaluator = global_pre_evaluator_table;
	while (evaluator->evaluation_function)
	{
		if (evaluator->evaluation_mode_mask & FLAG(evaluation_context->evaluation_mode))
		{
			evaluator->evaluation_function(actor_index, evaluation_context, firing_position_count, firing_positions);
		}
		evaluator++;
	}
}

bool firing_position_forced_evaluation(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();
	firing_position->evaluation = 0.0f;
	firing_position->pre_evaluation = 0.0f;
	firing_position->valid = true;
	firing_position->rejected = false;

	if (!evaluation_context->flying)
	{
		if (!pf_data || firing_position->definition->sector_index < 0 || firing_position->definition->sector_index >= pf_data->sectors.count)
		{
			firing_position->valid = false;
			firing_position->rejected = true;
		}
	}

	if (firing_position->valid)
	{
		firing_position_pre_evaluate(actor_index, evaluation_context, 1, firing_position);
		if (firing_position->valid)
		{
#ifdef DEBUG
			evaluation_context->debug_valid_count++;
#endif
		}
		if (!firing_position->rejected)
		{
#ifdef DEBUG
			evaluation_context->debug_nonrejected_count++;
#endif
		}

		if (firing_position->valid)
		{
			if (evaluation_context->has_target)
			{
				firing_position_compute_line_of_sight(actor_index, evaluation_context, firing_position);
			}
			firing_position->pre_evaluation = firing_position->evaluation;
			firing_position->valid = firing_position_post_evaluate(actor_index, evaluation_context, firing_position);
#ifdef DEBUG
			evaluation_context->debug_post_eval_count++;
#endif
		}
	}

	return firing_position->valid;
}

bool new_firing_position(firing_position_ref fp_index, firing_position *new_fp)
{
	bool result = false;
	firing_position_definition *fpoint = firing_position_ref_get_definition(fp_index);
	if (fpoint)
	{
		new_fp->definition = fpoint;
		new_fp->original_index = fp_index;
		new_fp->line_of_sight = _ai_line_of_sight_clear;
		new_fp->path_distance_from_actor = k_real_max;
		new_fp->path_direction_from_actor = *global_zero_vector3d;
		new_fp->path_distance_to_target = k_real_max;
		new_fp->direction_from_target = *global_zero_vector3d;
		new_fp->path_closest_approach_to_target = k_real_max;
		new_fp->path_direction_from_target = *global_zero_vector3d;
		new_fp->linear_distance_squared_to_target = 0.0f;
		new_fp->pre_evaluation = 0.0f;
		new_fp->evaluation = 0.0f;
		new_fp->valid = true;
		new_fp->rejected = false;
		new_fp->search_area = false;
		new_fp->goal_area = false;
		new_fp->perch_point = false;
		new_fp->flight_point = false;
		new_fp->cornering_type = _action_corner_none;
		ai_point_get_position(&fpoint->position, &new_fp->world_position);
		result = true;
	}
	return result;
}

firing_position_ref actor_change_firing_position(long actor_index, firing_position_ref firing_position_index, long previous_owner, path_state *cached_path_state, bool cached_path_state_valid)
{
	return actor_change_firing_position(actor_index, firing_position_index, previous_owner, cached_path_state, cached_path_state_valid, true);
}

firing_position_ref actor_change_firing_position(long actor_index, firing_position_ref firing_position_index, long previous_owner, path_state *cached_path_state, bool cached_path_state_valid, bool start_moving)
{
	actor_datum *actor = actor_get(actor_index);

	if (fp_ref_equals(firing_position_index, FP_REF_NONE))
	{
		actor_move_halt(actor_index);
		actor_set_current_firing_position(actor_index, FP_REF_NONE);
	}
	else
	{
		if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && !fp_ref_equals(actor->firing_positions.current_position_index, firing_position_index))
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, true);
		}

		if (previous_owner != NONE)
		{
			match_assert(THIS_FILE, 4067, actor_index != previous_owner);
			if (datum_try_and_get(actor_data, previous_owner))
			{
				actor_move_halt(previous_owner);
				actor_set_current_firing_position(previous_owner, FP_REF_NONE);
			}
		}

		if (!fp_ref_equals(actor->firing_positions.current_position_index, firing_position_index))
		{
			actor_set_current_firing_position(actor_index, firing_position_index);
			actor->firing_positions.current_position_found_outside_range = !cached_path_state_valid;
			actor->firing_positions.moved_away_from_firing_position = false;
		}

		if (start_moving)
		{
			firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
			bool success = false;
			if (firing_position)
			{
				if (TEST_BIT(firing_position->flags, _firing_position_perch_bit))
				{
					success = actor_move_to_perch(actor_index, firing_position_index, cached_path_state_valid ? cached_path_state : NULL);
				}
				else if (!TEST_BIT(firing_position->flags, _firing_position_ground_bit))
				{
					success = actor_move_to_air_position(actor_index, firing_position_index, cached_path_state_valid ? cached_path_state : NULL, true);
				}
				else
				{
					success = actor_move_to_firing_position(actor_index, firing_position_index, cached_path_state_valid ? cached_path_state : NULL, false);
				}
			}
			if (!success)
			{
				actor_set_current_firing_position(actor_index, FP_REF_NONE);
			}
		}
	}

	return actor->firing_positions.current_position_index;
}

void actor_discard_firing_position(long actor_index, firing_position_ref firing_position_index, bool temporary)
{
	if (!fp_ref_equals(firing_position_index, FP_REF_NONE))
	{
		actor_datum *actor = actor_get(actor_index);
		actor_discarded_firing_position *discarded_list = actor->firing_positions.discarded_firing_positions;
		bool valid = true;

		for (short discarded_index = 0; discarded_index < NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR; discarded_index++)
		{
			if (fp_ref_equals(firing_position_index, discarded_list[discarded_index].index))
			{
				valid = false;
				if (!temporary)
				{
					discarded_list[discarded_index].temporary = false;
				}
			}
		}

		if (valid)
		{
			actor->firing_positions.current_discarded_firing_positions_entry = (short)((actor->firing_positions.current_discarded_firing_positions_entry + 1) % NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR);
			discarded_list[actor->firing_positions.current_discarded_firing_positions_entry].temporary = temporary;
			discarded_list[actor->firing_positions.current_discarded_firing_positions_entry].index = firing_position_index;
		}
	}
}

bool actor_mark_examined_pursuit_position(long actor_index, firing_position_ref position_index, long last_perceived_time)
{
	return false;
}

bool actor_pursuit_position_already_examined(long actor_index, firing_position_ref firing_position_index, long last_perceived_time, short *actor_count, long *position_last_examined_time)
{
	return false;
}

void actor_set_current_firing_position(long actor_index, firing_position_ref fpindex)
{
	actor_datum *actor = actor_get(actor_index);
	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		g_actor_firing_position_hash.remove(FIRING_POSITION_REF_KEY(actor->firing_positions.current_position_index));
#ifdef DEBUG
		long debug_index;
		g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(actor->firing_positions.current_position_index), &debug_index);
#endif
	}

	if (!fp_ref_equals(fpindex, FP_REF_NONE))
	{
		long previous_owner_index = NONE;
		g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(fpindex), &previous_owner_index);
		if (previous_owner_index != NONE)
		{
			actor_datum *prev_owner = actor_get(previous_owner_index);
			match_assert(THIS_FILE, 4262, fp_ref_equals(prev_owner->firing_positions.current_position_index, fpindex));
			prev_owner->firing_positions.current_position_index = FP_REF_NONE;
			g_actor_firing_position_hash.set_data(FIRING_POSITION_REF_KEY(fpindex), &actor_index);
#ifdef DEBUG
			long debug_index = NONE;
			g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(fpindex), &debug_index);
			match_assert(THIS_FILE, 4272, debug_index == actor_index);
#endif
		}
		else
		{
			g_actor_firing_position_hash.add(FIRING_POSITION_REF_KEY(fpindex), &actor_index);
#ifdef DEBUG
			long debug_index = NONE;
			g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(fpindex), &debug_index);
			match_assert(THIS_FILE, 4284, debug_index == actor_index);
#endif
		}
	}

	actor->firing_positions.current_position_index = fpindex;
}

firing_position_definition *firing_position_ref_get_definition(firing_position_ref ref)
{
	firing_position_definition *result = NULL;
	if (!fp_ref_equals(ref, FP_REF_NONE))
	{
		if (FIRING_POSITION_REF_DYNAMIC(ref))
		{
			result = dynamic_firing_position_ref_get_definition(ref);
		}
		else
		{
			long position_index = ref.firing_position_index;
			match_assert(THIS_FILE, 4384, FIRING_POSITION_REF_STATIC(ref));
			zone_definition *zone_def = zone_definition_get(ref.source_index);
			if (position_index >= 0 && position_index < match_assert_return(THIS_FILE, 4387, zone_def)->firing_points.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, position_index, firing_position_definition);
			}
		}
	}
	return result;
}

short firing_position_get_area(firing_position_ref ref)
{
	short result = NONE;
	firing_position_definition *firing_position = firing_position_ref_get_definition(ref);
	if (firing_position)
	{
		result = firing_position->area_index;
	}
	return result;
}
