#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_structures.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_player.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_audibility.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_perception.cpp"

enum
{
	_actor_knowledge_none = 0,
	_actor_knowledge_combat,
	_actor_knowledge_alert,
	_actor_knowledge_unused,
	NUMBER_OF_ACTOR_KNOWLEDGE_TYPES
};

enum
{
	_actor_acknowledgement_never = 0,
	_actor_acknowledgement_slow,
	_actor_acknowledgement_default,
	_actor_acknowledgement_fast,
	_actor_acknowledgement_instant
};

enum
{
	k_max_trackable_props = 50,
	k_max_vehicle_seats = 64
};

/* ---------- macros */

#define command_script_get(index) (DATUM_GET(command_script_data, index, command_script_datum))
#define squad_get_absolute(index) (DATUM_GET_ABSOLUTE(squad_data, index, squad_datum))
#define prop_acknowledged_living(pref) ((pref)->status >= _prop_status_acknowledged && (pref)->status <= _prop_status_becoming_orphaned)
#define pref_enemy(pref) (PROP_GET((pref)->prop_index)->enemy)
#define pref_dead(pref) (prop_state_get(pref)->dead)

/* ---------- types */

struct trackable_prop
{
	long pref_index;
	short salience;
};

/* ---------- prototypes */

int __cdecl perception_qsort_compare_tracks(void const *p1, void const *p2);
void actor_visibility_test_frustum(long actor_index, real_vector3d *relative_position, real_vector3d *forward, real_vector3d *left, real_vector3d *up, real vision_distance, real perception_factor, real *full_vision_distance, real *partial_vision_distance);
void set_awareness(prop_ref_datum *pref, prop_view *view);
bool unit_has_scary_weapon(long unit_index);
void set_scariness(long actor_index, prop_ref_datum const *pref, prop_datum const *cprop, prop_view *view);
real get_awareness_delta(long actor_index, long prop_index, short perception);

/* ---------- globals */

static real const k_vehicle_interest_min_seconds = 2.0f;
static real const k_vehicle_interest_max_seconds = 4.0f;

static short const global_combat_status_table[NUMBER_OF_PROP_CLASSES] =
{
	_actor_combat_status_idle,
	_actor_combat_status_idle,
	_actor_combat_status_alert,
	_actor_combat_status_active,
	_actor_combat_status_uninspected,
	_actor_combat_status_certain,
	_actor_combat_status_visible,
	_actor_combat_status_clear_los,
	_actor_combat_status_clear_los,
	_actor_combat_status_dangerous,
	_actor_combat_status_dangerous,
	_actor_combat_status_dangerous,
	_actor_combat_status_dangerous
};

static short const global_awareness_delta_table[NUMBER_OF_ACTOR_KNOWLEDGE_TYPES][NUMBER_OF_ACTOR_PERCEPTION_TYPES] =
{
	{ _actor_acknowledgement_never, _actor_acknowledgement_never, _actor_acknowledgement_slow, _actor_acknowledgement_fast },
	{ _actor_acknowledgement_never, _actor_acknowledgement_slow, _actor_acknowledgement_default, _actor_acknowledgement_fast },
	{ _actor_acknowledgement_never, _actor_acknowledgement_default, _actor_acknowledgement_fast, _actor_acknowledgement_instant },
	{ _actor_acknowledgement_never, _actor_acknowledgement_fast, _actor_acknowledgement_instant, _actor_acknowledgement_instant }
};

static real const k_prop_awareness_extreme = 1.0f;
static real const k_prop_awareness_high = 0.8f;
static real const k_prop_awareness_moderate = 0.6f;
static real const k_prop_awareness_low = 0.3f;
static real const k_prop_awareness_none = 0.0f;
static real const k_clump_relevance_distance = 25.0f;

static profile_section ai_props_state_machine = { "ai_props_state_machine", NONE, true };
static profile_section ai_general_perception_update = { "ai_general_perception_update", NONE, true };
static profile_section ai_prop_acknowledged_props_update = { "ai_prop_acknowledged_props_update", NONE, true };
static profile_section ai_prop_actor_prop_state_refresh = { "ai_prop_actor_prop_state_refresh", NONE, true };
static profile_section ai_prop_status_refresh_los = { "ai_prop_status_refresh_los", NONE, true };
static profile_section ai_prop_status_refresh = { "ai_prop_status_refresh", NONE, true };
static profile_section ai_prop_target_weight = { "ai_prop_target_weight", NONE, true };

/* ---------- code */

int __cdecl perception_qsort_compare_tracks(void const *p1, void const *p2)
{
	trackable_prop const *tp1 = (trackable_prop const *)p1;
	trackable_prop const *tp2 = (trackable_prop const *)p2;

	if (tp1->salience >= tp2->salience)
	{
		return -1;
	}
	return 1;
}

void actor_visibility_test_frustum(long actor_index, real_vector3d *relative_position, real_vector3d *forward, real_vector3d *left, real_vector3d *up, real vision_distance, real perception_factor, real *full_vision_distance, real *partial_vision_distance)
{
	real_vector3d head_relative_vector;
	head_relative_vector.i = dot_product3d(relative_position, forward);
	head_relative_vector.j = dot_product3d(relative_position, left);
	head_relative_vector.k = dot_product3d(relative_position, up);
	real horizontal_distance = magnitude2d((real_vector2d const *)&head_relative_vector);
	real vertical_angle = arctangent(head_relative_vector.k, horizontal_distance);

	if (vertical_angle > 30.0f * k_degrees_to_radians || vertical_angle < -(45.0f * k_degrees_to_radians))
	{
		*full_vision_distance = 0.0f;
		*partial_vision_distance = 0.0f;
	}
	else
	{
		real horizontal_angle = arctangent(head_relative_vector.j, head_relative_vector.i);
		actor_get_vision_distances(actor_index, vision_distance, perception_factor, fabs(horizontal_angle), full_vision_distance, partial_vision_distance);
	}
}

short actor_get_perception_knowledge(long actor_index, long prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = NONE;

	if (result == NONE)
	{
		if (actor->state.combat_status >= _actor_combat_status_active)
		{
			result = _actor_knowledge_alert;
		}
		else if (actor->state.mode < _actor_mode_combat)
		{
			result = _actor_knowledge_none;
		}
		else
		{
			result = _actor_knowledge_combat;
		}
	}

	return result;
}

void actor_get_vision_distances(long actor_index, real maximum_vision_distance, real perception_factor, real horizontal_angle, real *full_distance_reference, real *partial_distance_reference)
{
	character_perception_properties *perception_properties = actor_perception_properties_get(actor_index);
	real full_distance = 0.0f;
	real partial_distance = 0.0f;

	if (perception_properties != NULL)
	{
		if (horizontal_angle > perception_properties->peripheral_vision_angle)
		{
			partial_distance = 0.0f;
			full_distance = partial_distance;
		}
		else
		{
			real maximum_partial_distance = perception_factor * maximum_vision_distance;
			real peripheral_partial_distance = perception_factor * perception_properties->peripheral_distance;
			real maximum_full_distance = 0.7f * maximum_partial_distance;
			real peripheral_full_distance = 0.7f * peripheral_partial_distance;

			peripheral_full_distance = MIN(peripheral_full_distance, 3.5f);

			if (horizontal_angle > perception_properties->maximum_vision_angle)
			{
				partial_distance = peripheral_partial_distance;
				full_distance = peripheral_full_distance;
			}
			else
			{
				real central_partial_angle = perception_properties->central_vision_angle;
				real central_full_angle = central_partial_angle * 0.8f;

				if (horizontal_angle < central_partial_angle)
				{
					partial_distance = maximum_partial_distance;
				}
				else
				{
					real angle_delta = perception_properties->maximum_vision_angle - central_partial_angle;

					if (angle_delta <= 0.0f)
					{
						partial_distance = peripheral_partial_distance;
					}
					else
					{
						real cone_falloff_amount = (horizontal_angle - central_partial_angle) / angle_delta;
						partial_distance = maximum_partial_distance * (1.0f - cone_falloff_amount) + peripheral_partial_distance * cone_falloff_amount;
					}
				}

				if (horizontal_angle < central_full_angle)
				{
					full_distance = maximum_full_distance;
				}
				else
				{
					real angle_delta = perception_properties->maximum_vision_angle - central_full_angle;

					if (angle_delta <= 0.0f)
					{
						full_distance = peripheral_full_distance;
					}
					else
					{
						real cone_falloff_amount = (horizontal_angle - central_full_angle) / angle_delta;
						full_distance = maximum_full_distance * (1.0f - cone_falloff_amount) + peripheral_full_distance * cone_falloff_amount;
					}
				}
			}
		}
	}

	*partial_distance_reference = partial_distance;
	*full_distance_reference = full_distance;
}

void actor_perception_find_target_data(long object_index, actor_position_data *target_data)
{
	object_datum *object = object_get(object_index);
	long parent_object_index = object_get_ultimate_parent(object_index);
	object_datum *parent_object = object_get(parent_object_index);

	object_get_origin(object_index, &target_data->body_position);
	target_data->velocity = parent_object->object.translational_velocity;
	target_data->body_location = parent_object->object.location;

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_get_head_position(object_index, &target_data->head_position);
	}
	else if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_get_head_position(object_index, &target_data->head_position);
	}
	else
	{
		target_data->head_position = target_data->body_position;
	}
}

bool actor_perception_find_sense_position(long actor_index, real_point3d const *position, actor_position_data *sense_position)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;

	if (actor->meta.swarm && actor->meta.swarm_index != NONE)
	{
		success = swarm_perception_find_sense_position(actor->meta.swarm_index, position, sense_position);
	}
	else
	{
		*sense_position = actor->input.position;
		success = true;
	}

	return success;
}

void force_prop_position_refresh(long actor_index, long pref_index)
{
	actor_position_data sense_position;

	if (actor_perception_find_sense_position(actor_index, &prop_state_get(pref_index)->body_position, &sense_position))
	{
		actor_prop_state_refresh(actor_index, pref_index, &sense_position, NULL, true);
	}
}

void actor_prop_state_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data, bool forced_position_update);

void actor_perception_forget_recent_damage(long actor_index)
{
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;

	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_view *view = prop_view_get(iterator.index);

		if (view != NULL)
		{
			view->currently_damaging_me = false;
			view->ticks_since_damage = NONE;
		}
	}
}

void actor_perception_unreachable(long actor_index, long pref_index, bool unreachable)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_view *view = prop_view_get(pref);

	if (view != NULL)
	{
		if (unreachable)
		{
			view->last_unreachable_time = game_time_get();
		}
		else
		{
			view->last_unreachable_time = NONE;
		}

		view->target_weight = actor_compute_prop_target_weight(actor_index, pref_index);
	}
}

void actor_compute_prop_target_weight_all(long actor_index)
{
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;

	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_view *view = prop_view_get(pref);

		if (view != NULL)
		{
			view->target_weight = actor_compute_prop_target_weight(actor_index, iterator.index);
		}
	}
}

real actor_compute_prop_target_weight(long actor_index, long pref_index);

void set_awareness(prop_ref_datum *pref, prop_view *view)
{
	match_assert(THIS_FILE, 3394, view != NULL);

	if (view->awareness_of_me > 1.0f)
	{
		view->awareness_of_me = 1.0f;
	}

	real target_awareness;

	if (view->currently_damaging_me)
	{
		target_awareness = k_prop_awareness_extreme;
	}
	else if (pref->visibility >= _actor_perception_full)
	{
		if (view->quantized_facing == _prop_facing_behind)
		{
			target_awareness = k_prop_awareness_none;
		}
		else if (view->quantized_facing == _prop_facing_peripheral)
		{
			target_awareness = k_prop_awareness_low;
		}
		else if (view->quantized_facing == _prop_facing_central)
		{
			target_awareness = k_prop_awareness_moderate;
		}
		else
		{
			target_awareness = k_prop_awareness_high;
		}
	}
	else
	{
		target_awareness = k_prop_awareness_none;
	}

	if (target_awareness >= view->awareness_of_me)
	{
		view->awareness_of_me = target_awareness;
	}
	else
	{
		view->awareness_of_me = 0.995f * view->awareness_of_me + (1.0f - 0.995f) * target_awareness;
	}
}

real actor_get_inherent_scariness(long object_index);

bool actor_prop_has_scary_weapon(long pref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	bool result = false;

	if (TEST_BIT(_object_mask_unit, object_get_type(pref->object_index)))
	{
		result = unit_has_scary_weapon(pref->object_index);
	}

	return result;
}

bool actor_has_scary_weapon(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->meta.unit_index != NONE)
	{
		result = unit_has_scary_weapon(actor->meta.unit_index);
	}

	return result;
}

void set_scariness(long actor_index, prop_ref_datum const *pref, prop_datum const *cprop, prop_view *view)
{
	actor_datum *actor = actor_get(actor_index);
	real target_scariness = 0.0f;

	match_assert(THIS_FILE, 3619, view!= NULL);
	match_assert(THIS_FILE, 3620, cprop != NULL);

	if (cprop->actor_index != NONE)
	{
		actor_datum *other_actor = actor_get(cprop->actor_index);
		target_scariness = other_actor->input.scariness;
	}
	else
	{
		target_scariness = actor_get_inherent_scariness(pref->object_index);
	}

	view->scariness = MAX(0.0f, target_scariness - actor->input.scariness);
}

void actor_perception_set_target(long actor_index, long best_target_prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	long old_target_prop_index = actor->target.target_prop_index;
	actor->target.target_prop_index = best_target_prop_index;

	if (old_target_prop_index != NONE)
	{
		prop_ref_datum *old_pref = PROP_REF_GET(old_target_prop_index);
		prop_view *old_view = prop_view_get(old_pref);

		if (old_view != NULL)
		{
			old_view->target_weight = actor_compute_prop_target_weight(actor_index, old_target_prop_index);
		}
	}

	if (best_target_prop_index != NONE)
	{
		prop_ref_datum *new_pref = PROP_REF_GET(best_target_prop_index);
		prop_view *new_view = prop_view_get(new_pref);

		if (new_view != NULL)
		{
			new_view->target_weight = actor_compute_prop_target_weight(actor_index, actor->target.target_prop_index);
		}
	}
}

real get_awareness_delta(long actor_index, long prop_index, short perception)
{
	real awareness_delta = 0.0f;
	character_perception_properties *perception_properties = actor_perception_properties_get(actor_index);

	if (perception_properties != NULL)
	{
		prop_ref_datum *pref = PROP_REF_GET(prop_index);
		short acknowledgement_speed;

		switch (pref->type)
		{
		case _prop_type_friend:
		case _prop_type_danger_zone:
		case _prop_type_vehicle:
		case _prop_type_interesting_object:
			awareness_delta = 1.0f;
			break;

		case _prop_type_enemy:
			{
				prop_state *state = prop_state_get(pref);

				if (state->vehicle_index != NONE)
				{
					awareness_delta = 1.0f;
					break;
				}
			}
			// fall through

		case _prop_type_neutral_body:
		case _prop_type_enemy_body:
		case _prop_type_friend_body:
			{
				short knowledge_type = actor_get_perception_knowledge(actor_index, prop_index);

				match_assert(THIS_FILE, 4177, (knowledge_type >= 0) && (knowledge_type < NUMBER_OF_ACTOR_KNOWLEDGE_TYPES));
				match_assert(THIS_FILE, 4179, (perception >= 0) && (perception < NUMBER_OF_ACTOR_PERCEPTION_TYPES));

				acknowledgement_speed = global_awareness_delta_table[knowledge_type][perception];

				switch (acknowledgement_speed)
				{
				case _actor_acknowledgement_never:
					awareness_delta = 0.0f;
					break;

				case _actor_acknowledgement_slow:
					if (perception_properties->awareness_time_slow > 0.0f)
					{
						awareness_delta = game_tick_length() / perception_properties->awareness_time_slow;
					}
					else
					{
						awareness_delta = 1.0f;
					}
					break;

				case _actor_acknowledgement_default:
					if (perception_properties->awareness_time_default > 0.0f)
					{
						awareness_delta = game_tick_length() / perception_properties->awareness_time_default;
					}
					else
					{
						awareness_delta = 1.0f;
					}
					break;

				case _actor_acknowledgement_fast:
					if (perception_properties->awareness_time_fast > 0.0f)
					{
						awareness_delta = game_tick_length() / perception_properties->awareness_time_fast;
					}
					else
					{
						awareness_delta = 1.0f;
					}
					break;

				case _actor_acknowledgement_instant:
					awareness_delta = 1.0f;
					break;

				default:
					match_unreachable(THIS_FILE, 4226);
					break;
				}
			}
		}
	}

	return awareness_delta;
}

short target_get_prop_class(actor_datum *actor)
{
	long target_index = actor->target.target_prop_index;

	if (target_index != NONE)
	{
		prop_view *view = prop_view_get(target_index);

		if (view != NULL)
		{
			return view->prop_class;
		}
	}

	return _prop_class_none;
}
