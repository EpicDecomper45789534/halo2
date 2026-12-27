#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/cheats.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\props.cpp"

/* ---------- macros */

#define SQUAD_GET_ABSOLUTE(index) (DATUM_GET_ABSOLUTE(squad_data, (index), squad_datum))
#define UNIT_TRY_AND_GET(index) ((unit_datum *)object_try_and_get_and_verify_type((index), _object_mask_unit))

/* ---------- types */

class c_allocation_base;
class c_gamestate_allocation;

/* ---------- prototypes */

long prop_new_tracking_datum(long actor_index, long prop_index, short importance);

/* ---------- globals */

s_data_array *prop_data;
s_data_array *prop_ref_data;
s_data_array *tracking_data;

prop_type global_prop_types[k_prop_type_count] =
{
	{ _prop_type_unused, 0, NONE, NONE, NONE, NULL },
	{ _prop_type_enemy, 5, _prop_acknowledge_never, _prop_update_never, _prop_track_always, NULL },
	{ _prop_type_friend, 2, _prop_acknowledge_never, _prop_update_on_observation, _prop_track_never, NULL },
	{ _prop_type_danger_zone, 5, _prop_acknowledge_never, _prop_update_on_observation, _prop_track_never, NULL },
	{ _prop_type_vehicle, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_neutral_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_enemy_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_friend_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_interesting_object, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL }
};

static real const k_prop_orphan_lifespan = 30.0f;
static real const k_active_camouflage_invisible_threshold = 0.8f;
static real const k_player_active_camouflage_invisible_threshold = 0.05f;
static real const k_you_snooze_you_lose_your_tracking_datums_timeout = 15.0f;

static profile_section ai_prop_state_refresh = { "ai_prop_state_refresh", NONE, true };
static profile_section ai_prop_perceive = { "ai_prop_perceive", NONE, true };

/* ---------- code */

void props_initialize_for_new_map(void)
{
	data_make_valid(prop_data);
	data_make_valid(prop_ref_data);
	data_make_valid(tracking_data);
}

void props_dispose_from_old_map(void)
{
	data_make_invalid(prop_data);
	data_make_invalid(prop_ref_data);
	data_make_invalid(tracking_data);
}

void prop_ref_delete(long actor_index, long clump_index, long prop_ref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_ref_index);
	if (actor_index != NONE)
	{
		actor_remove_prop_ref(pref);
	}
	if (clump_index != NONE)
	{
		clump_remove_prop_ref(pref);
	}
	if (pref->tracking_index != NONE)
	{
		datum_delete(tracking_data, pref->tracking_index);
	}
	datum_delete(prop_ref_data, prop_ref_index);
}

bool prop_acknowledge(long actor_index, long prop_index, short importance)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_index);
	prop_datum *cprop = PROP_GET(pref->prop_index);
	bool first_acknowledgement = false;
	bool was_immediate = false;

	match_assert(THIS_FILE, 144, pref->actor_index == actor_index);

	pref->type = cprop->type;
	pref->salience = MAX(importance, MAX(cprop->importance, pref->salience));

	first_acknowledgement = pref->status == _prop_status_unacknowledged;
	was_immediate = pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned;
	pref->status = _prop_status_acknowledged;

	if (track_prop_ref(pref) && !tracking_prop_ref(pref))
	{
		prop_new_tracking_datum(actor_index, prop_index, pref->salience);
	}

	if (!was_immediate)
	{
		actor_position_data sense_position;
		actor_position_data prop_position_data;

		prop_state_get(pref)->needs_update = true;
		if (cprop->status <= _prop_status_unacknowledged && global_prop_types[cprop->type].acknowledgement_policy == _prop_acknowledge_once)
		{
			clump_prop_acknowledge(cprop, NULL);
		}

		actor_perception_find_target_data(pref->object_index, &prop_position_data);
		if (actor_perception_find_sense_position(actor_index, &prop_position_data.body_position, &sense_position))
		{
			actor_prop_state_refresh(actor_index, prop_index, &sense_position, &prop_position_data, false);
		}

		actor_stimulus_prop_acknowledged(actor_index, prop_index, first_acknowledgement);
	}

	return true;
}

long track_prop_ref(long actor_index, long prop_index, short importance)
{
	long result = NONE;
	prop_ref_datum *pref = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 189, !tracking_prop_ref(pref));

	if (pref->status < _prop_status_acknowledged)
	{
		prop_acknowledge(actor_index, prop_index, importance);
		result = pref->tracking_index;
	}
	else
	{
		result = prop_new_tracking_datum(actor_index, prop_index, importance);
	}

	return result;
}

void prop_initialize_state(prop_state *state)
{
	state->parent_object_index = NONE;
	state->dangerous_vehicle_driver = false;
	state->fighting = false;
	state->dead = false;
	state->flying = false;
	state->in_combat = false;
	state->just_died = false;
	state->last_update_time = NONE;
	state->noncombat = true;
	state->shooting = false;
	state->underwater = false;
	state->vehicle_gunner = false;
	state->vehicle_index = NONE;
	state->preferred_target = false;
	state->pathfinding_point.point = *global_origin3d;
	state->pathfinding_point.reference_frame = NONE;
	state->pathfinding_sector_index = NONE;
	state->pathfinding_data_valid = false;
}

void prop_initialize_view(prop_view *view)
{
	view->awareness_of_me = 0.0f;
	view->damage_inflicted_on_me = 0.0f;
	view->damage_inflicted_by_me = 0.0f;
	view->scariness = 0.0f;
	view->last_new_position_valid = false;
	view->last_visible_time = NONE;
	view->first_sighted_time = NONE;
	view->last_unreachable_time = NONE;
	view->line_of_sight = _ai_line_of_sight_obstructed;
	view->orphan_los = _ai_line_of_sight_obstructed;
	view->orphan_visibility = 0;
	view->orphan_hint_vector = *global_zero_vector3d;
	view->orphaned_time = NONE;
	view->advancing = false;
	view->advancing_ticks = 0;
	prop_view_reset_search(view);
}

void prop_view_reset_search(prop_view *view)
{
	view->tried_to_presearch = false;
	view->abandoned_search = false;
	view->abandoned_search_restricted = false;
	view->pursuit_location.type = _pursuit_location_target;
	view->initiate_search = true;
	view->initiate_presearch = true;
	view->orphan_inspected = false;
	view->orphan_inspection_ticks = 0;
	view->orphan_visibility = 0;
}

long prop_new_tracking_datum(long actor_index, long prop_index, short importance)
{
	actor_datum *actor = actor_get(actor_index);
	short lowest_importance;
	short slot;
	prop_ref_datum *pdatum;
	long result;
	long chosen_update_time;

	slot = NONE;
	chosen_update_time = NONE;
	lowest_importance = NONE;
	result = NONE;
	pdatum = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 295, track_prop_ref(pdatum));

	for (short i = 0; i < MAXIMUM_TRACKED_PROPS_PER_ACTOR; i++)
	{
		long index = actor->meta.tracks[i];
		if (index != NONE)
		{
			prop_ref_datum *pref = PROP_REF_TRY_AND_GET(index);
			if (pref != NULL)
			{
				if (pref->salience < importance
					&& (slot == NONE
						|| pref->salience < lowest_importance
						|| (pref->salience == lowest_importance
							&& prop_state_get(pref)->last_update_time < chosen_update_time)))
				{
					slot = i;
					lowest_importance = pref->salience;
					chosen_update_time = prop_state_get(pref)->last_update_time;
				}
			}
			else
			{
				actor->meta.tracks[i] = NONE;
				slot = i;
				break;
			}
		}
		else
		{
			slot = i;
			break;
		}
	}

	if (slot != NONE)
	{
		long index = actor->meta.tracks[slot];
		if (index != NONE)
		{
			prop_ref_datum *pref = PROP_REF_GET(index);

			match_assert(THIS_FILE, 340, index != prop_index);

			prop_unacknowledge(pref->actor_index, index);
		}

		result = datum_new(tracking_data);
		if (result == NONE && tracking_data_cleanup())
		{
			result = datum_new(tracking_data);
		}

		if (result != NONE)
		{
			prop_ref_datum *pref = PROP_REF_GET(prop_index);
			pref->tracking_index = result;
			actor->meta.tracks[slot] = prop_index;

			tracking_datum *tracking = TRACKING_GET(result);
			prop_initialize_state(&tracking->state);
			prop_initialize_view(&tracking->view);
		}
		else
		{
			actor->meta.tracks[slot] = NONE;
		}
	}

	return result;
}

void prop_remove_tracking(long actor_index, long prop_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 376, pref->tracking_index != NONE);

	datum_delete(tracking_data, pref->tracking_index);
	pref->tracking_index = NONE;

	actor_datum *actor = actor_get(actor_index);
	for (short i = 0; i < MAXIMUM_TRACKED_PROPS_PER_ACTOR; i++)
	{
		if (actor->meta.tracks[i] == prop_index)
		{
			actor->meta.tracks[i] = NONE;
			break;
		}
	}

	if (track_prop_ref(pref))
	{
		pref->status = _prop_status_unacknowledged;
	}
	else if (pref->status >= _prop_status_orphan || pref->status == _prop_status_becoming_orphaned)
	{
		pref->status = _prop_status_acknowledged;
	}
}

void prop_unacknowledge(long actor_index, long prop_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_index);
	if (pref->tracking_index != NONE)
	{
		prop_remove_tracking(actor_index, prop_index);
	}
	pref->status = _prop_status_unacknowledged;
	pref->awareness = 0.0f;
}

short prop_get_ineffability(long actor_index, long pref_index)
{
	short ineffability = 0;
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	if (pref->stimulus == _prop_stimulus_magic_sight)
	{
		ineffability = _actor_perception_unmistakable;
	}
	return ineffability;
}

void actor_unacknowledge_orphans(long actor_index)
{
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->status >= _prop_status_orphan)
		{
			prop_unacknowledge(actor_index, iterator.index);
		}
	}
}

prop_state *prop_state_get(long prop_ref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_ref_index);
	return prop_state_get(pref);
}

prop_state *prop_state_get(prop_ref_datum *pref)
{
	prop_state *result = NULL;
	if (global_prop_types[match_assert_return(THIS_FILE, 1142, pref)->type].update_policy == _prop_update_on_observation)
	{
		prop_datum *cprop = PROP_GET(pref->prop_index);
		result = &cprop->state;
	}
	else if (pref->tracking_index != NONE)
	{
		tracking_datum *tracking = TRACKING_GET(pref->tracking_index);
		result = &tracking->state;
	}
	else
	{
		prop_datum *cprop = PROP_GET(pref->prop_index);
		result = &cprop->state;
	}

	match_assert(THIS_FILE, 1165, result != NULL);

	return result;
}

prop_view *prop_view_get(long prop_ref_index);

prop_view *prop_view_get(prop_ref_datum *pref);

bool uninspected_orphan(prop_ref_datum *pref)
{
	if (pref->status >= _prop_status_orphan)
	{
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			return !view->orphan_inspected;
		}
	}
	return false;
}

bool pref_unreachable(long pref_index)
{
	bool result = false;
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_view *view = prop_view_get(pref);
	if (view != NULL)
	{
		result = view->last_unreachable_time != NONE;
	}
	return result;
}

real pref_target_weight(prop_ref_datum *pref)
{
	prop_view *view = prop_view_get(pref);
	if (view != NULL)
	{
		return view->target_weight;
	}
	return 0.0f;
}

bool pref_inspected_orphan(prop_ref_datum *pref)
{
	if (pref->status >= _prop_status_orphan)
	{
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			return view->orphan_inspected;
		}
		return false;
	}
	return false;
}

bool track_prop_ref(prop_ref_datum *pref)
{
	return global_prop_types[pref->type].track_policy == _prop_track_always;
}

void tracking_datum_iterator_new(tracking_datum_iterator *iterator)
{
	iterator->iterator.begin(tracking_data);
}

short actor_flush_prop_tracks(long actor_index)
{
	short deleted_count = 0;
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->tracking_index != NONE)
		{
			prop_unacknowledge(actor_index, iterator.index);

			match_assert(THIS_FILE, 1466, !tracking_prop_ref(pref));

			deleted_count++;
		}
	}

	return deleted_count;
}

bool tracking_data_cleanup(void)
{
	short deleted_count = 0;
	if (ai_globals->last_prop_track_cleanup_time < game_time_get())
	{
		long time = game_time_get();
		actor_datum *actor;
		actor_iterator iterator;

		actor_iterator_new(&iterator, false);
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			if (!actor->meta.active
				&& actor->meta.structure_bsp_index != global_structure_bsp_index_get()
				&& time - actor->meta.last_active_time > game_seconds_to_ticks_round(k_you_snooze_you_lose_your_tracking_datums_timeout))
			{
				deleted_count += actor_flush_prop_tracks(iterator.index);
			}
		}

		if (deleted_count < 5)
		{
			actor_iterator_new(&iterator, false);
			while ((actor = actor_iterator_next(&iterator)) != NULL)
			{
				if (!actor->meta.active
					&& (actor->meta.structure_bsp_index != global_structure_bsp_index_get()
						|| time - actor->meta.last_active_time > game_seconds_to_ticks_round(k_you_snooze_you_lose_your_tracking_datums_timeout)))
				{
					deleted_count += actor_flush_prop_tracks(iterator.index);
				}
			}
		}

		if (deleted_count < 5)
		{
			actor_iterator_new(&iterator, false);
			while ((actor = actor_iterator_next(&iterator)) != NULL)
			{
				if (!actor->meta.active)
				{
					deleted_count += actor_flush_prop_tracks(iterator.index);
				}
			}
		}

		if (AI_DEBUG_ENABLED(naimad_spew))
		{
			error(_error_silent, "AI TRACKING: Freed %i tracking datums", deleted_count);
		}
	}

	return deleted_count > 0;
}
