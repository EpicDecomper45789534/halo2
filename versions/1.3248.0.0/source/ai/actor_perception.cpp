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

short prop_update_salience(prop_ref_datum *pref);
void actor_acknowledged_props_update(long actor_index);
static int __cdecl perception_qsort_compare_tracks(void const *p1, void const *p2);
void update_prop_timers(prop_ref_datum *pref);
void actor_visibility_test_frustum(long actor_index, real_vector3d *relative_position, real_vector3d *forward, real_vector3d *left, real_vector3d *up, real vision_distance, real perception_factor, real *full_vision_distance, real *partial_vision_distance);
static short facing_category(real_vector3d *actor_to_prop, real_vector3d *facing_vector, real distance);
static void actor_perception_player_state_refresh(long actor_index, long pref_index);
void prop_status_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data);
static void actor_perception_assess_projectile_danger(long actor_index, long pref_index);
static bool actor_perception_assess_vehicle_danger(long actor_index, long pref_index);
static bool destroyed_vehicle_is_dangerous(long object_index, short *ticks);
static bool actor_perception_assess_suicide_danger(long actor_index, long pref_index);
static void actor_perception_refresh_danger_zone(long actor_index);
long actor_perception_find_killer_prop_index(long actor_index, long killed_unit_index, bool skip_friendlies);
long actor_perception_find_recent_damaging_prop_ref_index(long actor_index, bool skip_friendlies);
void actor_situation_combat_status_update(long actor_index);
static void actor_target_update(long actor_index);
short set_prop_class(prop_ref_datum *pref);
void set_awareness(prop_ref_datum *pref, prop_view *view);
static bool unit_has_scary_weapon(long unit_index);
void set_scariness(long actor_index, prop_ref_datum const *pref, prop_datum const *cprop, prop_view *view);
bool actor_situation_try_new_target(long actor_index, long new_pref_index);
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

real actor_compute_prop_target_weight(long actor_index, long pref_index)
{
	real weight;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_datum *cprop = PROP_GET(pref->prop_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);

	profile_enter(ai_prop_target_weight);

	if ((cprop->ignore
		|| !cprop->enemy
		|| pref->status <= _prop_status_unacknowledged
		|| (state->dead && game_ticks_to_seconds((real)state->dead_ticks) >= 5.0f)
		|| object_get(pref->object_index)->object.object_identifier.get_type() == 15 /* no object has this type */)
		|| (pref->type != _prop_type_enemy && pref->type != _prop_type_enemy_body))
	{
		weight = 0.0f;
	}
	else
	{
		short status = 0;
		short distance_weight = 0;
		real current_target_weight = 0.0f;
		short preferred_target_bonus = 0;
		real scariness_weight = 0.0f;
		real distance_bonus = 0.0f;
		real occupant_weight = 0.0f;

		if (actor->meta.swarm)
		{
			distance_weight = 0;
		}
		else if (pref_unreachable(pref_index))
		{
			distance_weight = 0;
		}
		else if (actor->input.boarding)
		{
			if (actor->input.root_vehicle_index == state->vehicle_index)
			{
				distance_weight = 10;
			}
			else
			{
				distance_weight = 0;
			}
		}
		else if (!actor_has_ranged_weapon(actor_index))
		{
			real melee_range = 0.0f;
			character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);

			if (charge_properties != NULL)
			{
				melee_range = charge_properties->melee_consider_range;
			}

			if (pref->distance < 1.0f && !(pref->status == _prop_status_orphan && view != NULL && view->orphan_inspected))
			{
				distance_weight = 10;
			}
			else if (state->vehicle_index != NONE)
			{
				distance_weight = 0;
			}
			else if (state->underwater != actor->input.underwater)
			{
				distance_weight = 10;
			}
			else if (pref->distance < melee_range)
			{
				distance_weight = 10;
			}
		}
		else
		{
			character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);

			if (pref->distance < 1.0f && !(pref->status == _prop_status_orphan && view != NULL && view->orphan_inspected))
			{
				distance_weight = 7;
			}
			else if (weapon_properties != NULL)
			{
				real range = weapon_properties->normal_combat_range_upper_bound;
				style_definition *style = actor_get_style(actor_index);

				if (style != NULL)
				{
					short attitude = style_get_weapon_attitude(style);

					switch (attitude)
					{
					case _style_attitude_timid:
						range = weapon_properties->timid_combat_range_upper_bound;
						break;

					case _style_attitude_aggressive:
						range = weapon_properties->aggressive_combat_range_upper_bound;
						break;
					}
				}

				if (pref->distance < range)
				{
					distance_weight = 5;
				}
				else if (pref->distance < weapon_properties->maximum_firing_range)
				{
					distance_weight = 3;
				}
			}
		}

		if (state->dead)
		{
			status = 1;
		}
		else if (view != NULL && !actor->meta.swarm && view->currently_damaging_me)
		{
			status = 6;
		}
		else if (pref->status >= _prop_status_acknowledged)
		{
			if (actor->meta.swarm)
			{
				status = 2;
			}
			else if (view != NULL && (view->line_of_sight == _ai_line_of_sight_clear || view->line_of_sight == _ai_line_of_sight_occluded))
			{
				if (state->shooting && view->quantized_facing <= _prop_facing_nearby)
				{
					status = 5;
				}
				else
				{
					status = 4;
				}
			}
			else if (pref->status >= _prop_status_orphan)
			{
				if (view != NULL && !view->orphan_inspected)
				{
					status = 2;
				}
				else
				{
					status = 1;
				}
			}
			else
			{
				status = 3;
			}
		}

		if (pref_index == actor->target.target_prop_index && actor->state.combat_status >= _actor_combat_status_definite && !state->dead)
		{
			if (actor->target.loose_target_selection)
			{
				current_target_weight = 0.2f;
			}
			else
			{
				current_target_weight = 2.0f;
			}
		}

		if (state->preferred_target)
		{
			preferred_target_bonus = 10;
		}

		if (view != NULL)
		{
			scariness_weight = (real)(view->scariness * 0.3);
			scariness_weight = PIN(scariness_weight, 0.0f, 3.0f);
		}

		distance_bonus += 5.0f / (0.1f * pref->distance + 1.0f);

		if (actor->input.root_vehicle_index != NONE && !game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
		{
			long occupant_index;
			long vehicle_seat = vehicle_player_occupant(actor->input.root_vehicle_index, &occupant_index);

			if (occupant_index != NONE)
			{
				unit_datum *occupant = unit_get(occupant_index);
				real_vector3d direction;

				if (view != NULL)
				{
					direction = view->actor_to_prop;
				}
				else
				{
					vector_from_points3d(&actor->input.position.body_position, &state->body_position, &direction);
				}

				occupant_weight = MAX(0.0f, dot_product3d(&occupant->unit.desired_facing_vector, &direction) * 6.0f);
			}
		}

		weight = (real)(distance_weight + status) + current_target_weight + (real)preferred_target_bonus + distance_bonus + scariness_weight + occupant_weight;
	}

	profile_exit(ai_prop_target_weight);

	return weight;
}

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

static bool unit_has_scary_weapon(long unit_index)
{
	long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);
	bool result = false;

	if (weapon_index != NONE)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		if (game_globals->ai_globals.count > 0)
		{
			s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
			match_assert(THIS_FILE, 3571, weapon_definition);
			result = weapon_definition->weapon.scariness >= sglobals->scary_weapon_threshold;
		}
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
