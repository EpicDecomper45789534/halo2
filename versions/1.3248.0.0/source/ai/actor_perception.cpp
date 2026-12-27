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
bool unit_has_scary_weapon(long unit_index);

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
