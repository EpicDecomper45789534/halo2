/*
ACTORS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_files.h"
#include "units/bipeds.h"
#include "units/vehicles.h"
#include "game/players.h"
#include "game/game_allegiance.h"
#include "ai/ai.h"
#include "ai/ai_script.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/actor_combat.h"
#include "scenario/scenario.h"
#include "objects/objects.h"
#include "units/units.h"
#include "units/unit_control.h"
#include "game/game_time.h"
#include "ai/actions.h"
#include "ai/actors.h"
#include "ai/actor_definitions.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/path.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_perception.h"
#include "ai/actor_types.h"
#include "ai/actor_firing_position.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/encounters.h"
#include "ai/props.h"
#include "items/weapons.h"
#include "items/projectiles.h"
#include "ai/ai_information.h"
#include "bitmaps/bitmap_utilities.h"
#include "items/equipment_definitions.h"
#include "objects/damage.h"
#include "structures/structure_bsp_definitions.h"

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actors.c"

/* ---------- prototypes */

boolean action_charge_is_leaping(long actor_index);
void actor_conversation_control(long actor_index);

extern short global_movement_animation_states[];

#ifdef DEBUG
static void actor_verify_unit_activation(long unit_index, long actor_index, char const *string);
#endif
static void actor_swarm_component_refresh(long unit_index, long component_index);
#ifdef DEBUG
static void actor_debug_preupdate(long actor_index);
static void actor_debug_postupdate(void);
#endif
static boolean actor_get_timeslice(long actor_index);
static void actor_clear_output(long actor_index);
static void actor_clear_orders(long actor_index);
static void actor_decision_loop(long actor_index);
boolean actor_general_update(long actor_index);
void actor_input_update(long actor_index);
void actors_handle_unit_effect(
	long owner_unit_index,
	short effect_type,
	short volume)
{
	struct unit_datum *unit = unit_get(owner_unit_index);
	struct location *location = &unit->object.location;
	long actor_index = unit->unit.swarm_actor_index != NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;
	struct structure_bsp *structure_bsp;
	long audible_clusters[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	short cluster_index;
	real_point3d origin;
	struct actor_iterator iterator;
	struct actor_datum *actor;

	if (unit->object.parent_object_index != NONE)
	{
		long parent_index = object_get_ultimate_parent(owner_unit_index);

		location = &object_get(parent_index)->object.location;
	}

	structure_bsp = global_structure_bsp_get();
	csmemset(audible_clusters, 0, BIT_VECTOR_SIZE_IN_BYTES(structure_bsp->clusters.count));

	if (location->cluster_index != NONE)
	{
		for (cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
		{
			byte distance = structure_bsp_get_cluster_encoded_sound_distance(structure_bsp, location->cluster_index,
				cluster_index);

			if (!(distance & 0x80) && (distance & ~0x80) * 256.0f / 127.0f < 40.0f)
			{
				BIT_VECTOR_SET_FLAG(audible_clusters, cluster_index, TRUE);
			}
		}
	}

	object_get_origin(owner_unit_index, &origin);
	actor_iterator_new(&iterator, TRUE);

	while (actor = actor_iterator_next(&iterator))
	{
		if (iterator.index != actor_index &&
			actor->input.position.body_location.cluster_index != NONE &&
			BIT_VECTOR_TEST_FLAG(audible_clusters, actor->input.position.body_location.cluster_index))
		{
			struct actor_position_data sense_position;

			actor_perception_find_sense_position(iterator.index, &origin, NONE, &sense_position);

			if (actor_audibility_at_point(iterator.index, &sense_position, &origin, location, volume, 1.0f, 0) >= 2)
			{
				long prop_index = prop_get_base_by_unit_index(iterator.index, owner_unit_index, TRUE, TRUE);

				if (prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(prop_index);

					if (actor_audibility_at_point(iterator.index, &sense_position, &prop->body_position,
						&prop->body_location, volume, 1.0f, prop->line_of_sight) >= 2)
					{
						actor_handle_unit_effect(iterator.index, prop_index, effect_type);
					}
				}
			}
		}
	}

	return;
}

static void actor_unit_control(long actor_index);
static void actor_update(long actor_index);

/* ---------- globals */

struct data_array *actor_data;
struct data_array *swarm_data;
struct data_array *swarm_component_data;

#ifdef DEBUG
long global_updating_actor_index = NONE;
#endif

/* ---------- code */

void actors_initialize(
	void)
{
	actor_types_initialize();

	actor_data = game_state_data_new("actor", 256, sizeof(struct actor_datum));
	match_assert(THIS_FILE, 121, actor_data);

	swarm_data = game_state_data_new("swarm", 32, sizeof(struct swarm_datum));
	match_assert(THIS_FILE, 124, swarm_data);

	swarm_component_data = game_state_data_new("swarm component", 256, sizeof(struct swarm_component_datum));
	match_assert(THIS_FILE, 127, swarm_component_data);

	return;
}

void actors_dispose(
	void)
{
	return;
}

void actors_initialize_for_new_map(
	void)
{
	data_make_valid(actor_data);
	data_make_valid(swarm_data);
	data_make_valid(swarm_component_data);

	return;
}

void actors_dispose_from_old_map(
	void)
{
	data_make_invalid(actor_data);
	data_make_invalid(swarm_data);
	data_make_invalid(swarm_component_data);

	return;
}

void actor_set_team(
	long actor_index,
	short team_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_cache_index != NONE)
		{
			struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			short i;

			for (i = 0; i < swarm->unit_count; i++)
			{
				unit_get(swarm->unit_indices[i])->object.owner_team_index = team_index;
			}
		}
		else
		{
			long unit_index = actor->meta.swarm_unit_index;

			while (unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);

				unit->object.owner_team_index = team_index;
				unit_index = unit->unit.swarm_next_unit_index;
			}
		}
	}
	else if (actor->meta.unit_index != NONE)
	{
		unit_get(actor->meta.unit_index)->object.owner_team_index = team_index;
	}

	return;
}

real_argb_color const *actor_activation_debug_color(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.active)
	{
		if (actor->meta.dormant)
		{
			return global_real_argb_blue;
		}
		else if (actor->meta.dormant_desire)
		{
			if (actor->meta.become_dormant_timer > 0)
			{
				return global_real_argb_green;
			}

			return global_real_argb_yellow;
		}

		return global_real_argb_white;
	}

	if (actor->meta.encounter_index != NONE)
	{
		struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);

		if (encounter->runtime_structure_bsp_reference_index != NONE &&
			encounter->runtime_structure_bsp_reference_index != global_structure_bsp_index)
		{
			return global_real_argb_red;
		}
	}

	return global_real_argb_purple;
}

#ifdef DEBUG
static void actor_verify_unit_activation(
	long unit_index,
	long actor_index,
	char const *string)
{
	struct object_header_datum *header = DATUM_GET(object_header_data, unit_index, struct object_header_datum);
	struct unit_datum *unit = unit_get(unit_index);
	struct actor_datum *actor = actor_get(actor_index);

	if (unit->object.parent_object_index == NONE && unit->unit.last_vehicle_index + 30 < game_time_get() &&
		actor->meta.dormant != !TEST_FLAG(header->flags, 0))
	{
		error(_error_silent, "%s unit activation logic error", string);
	}

	return;
}

void actor_verify_activation(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (!actor->meta.active && !actor->meta.dormant)
	{
		error(_error_silent, "actor dormancy logic error");
	}

	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_cache_index != NONE)
		{
			struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			short i;

			for (i = 0; i < swarm->unit_count; i++)
			{
				actor_verify_unit_activation(swarm->unit_indices[i], actor_index, "active swarm");
			}
		}
		else
		{
			long unit_index = actor->meta.swarm_unit_index;

			while (unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);

				actor_verify_unit_activation(unit_index, actor_index, "inactive swarm");
				unit_index = unit->unit.swarm_next_unit_index;
			}
		}
	}
	else if (actor->meta.unit_index != NONE)
	{
		actor_verify_unit_activation(actor->meta.unit_index, actor_index, "individual");
	}

	return;
}
#endif

void actor_detach_from_unit(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(actor->meta.unit_index);

		object_set_automatic_deactivation(actor->meta.unit_index, TRUE);
		unit_set_actively_controlled(actor->meta.unit_index, FALSE);

		match_assert(THIS_FILE, 1374, unit->unit.actor_index == actor_index);
		unit->unit.actor_index = NONE;

		if (actor->meta.unique_leader && actor->meta.encounter_index != NONE)
		{
			struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);

			match_assert(THIS_FILE, 1381, encounter->unique_leader_count > 0);
			encounter->unique_leader_count--;
		}

		actor->meta.unit_index = NONE;
		actor->meta.unique_leader = FALSE;
	}

	return;
}

void actor_swarm_detach_from_unit(
	long actor_index,
	long unit_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.swarm_actor_index == actor_index)
	{
		match_assert(THIS_FILE, 1401, actor->meta.swarm_unit_count > 0);

		object_set_automatic_deactivation(unit_index, TRUE);
		unit_set_actively_controlled(unit_index, FALSE);

		if (actor->meta.swarm_cache_index != NONE)
		{
			struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			boolean found = FALSE;
			short i;

			match_assert(THIS_FILE, 1413, swarm->actor_index == actor_index);
			match_assert(THIS_FILE, 1414, swarm->unit_count == actor->meta.swarm_unit_count);

			for (i = 0; i < swarm->unit_count; i++)
			{
				if (swarm->unit_indices[i] == unit_index)
				{
					long component_index = swarm->component_indices[i];

					swarm->unit_count--;

					if (i < swarm->unit_count)
					{
						swarm->unit_indices[i] = swarm->unit_indices[swarm->unit_count];
						swarm->component_indices[i] = swarm->component_indices[swarm->unit_count];
					}

					datum_delete(swarm_component_data, component_index);
					found = TRUE;
					break;
				}
			}

			match_assert(THIS_FILE, 1436, found);
		}

		if (unit->unit.swarm_prev_unit_index != NONE)
		{
			unit_get(unit->unit.swarm_prev_unit_index)->unit.swarm_next_unit_index = unit->unit.swarm_next_unit_index;
		}
		else
		{
			actor->meta.swarm_unit_index = unit->unit.swarm_next_unit_index;
		}

		if (unit->unit.swarm_next_unit_index != NONE)
		{
			unit_get(unit->unit.swarm_next_unit_index)->unit.swarm_prev_unit_index = unit->unit.swarm_prev_unit_index;
		}

		unit->unit.swarm_actor_index = NONE;
		actor->meta.swarm_unit_count--;
	}

	return;
}

void actor_swarm_cache_delete(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.swarm_cache_index != NONE)
	{
		struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		short i;

		for (i = 0; i < swarm->unit_count; i++)
		{
			datum_delete(swarm_component_data, swarm->component_indices[i]);
		}

		datum_delete(swarm_data, actor->meta.swarm_cache_index);
		actor->meta.swarm_cache_index = NONE;
	}

	return;
}

static void actor_swarm_component_refresh(
	long unit_index,
	long component_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct swarm_component_datum *component = swarm_component_get(component_index);
	long surface_index = NONE;

	if (unit->object.type == 0)
	{
		surface_index = *(long *)((byte *)unit + 0x430);
	}

	object_get_origin(unit_index, &component->position);
	component->surface_index = surface_index;

	return;
}

boolean actor_is_noncombat(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	boolean result = actor->state.mode < 3;

	return result;
}

boolean actor_in_combat(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	boolean result = actor->state.mode == 3 && actor->state.combat_status > actor->state.artificial_combat_status;

	return result;
}

boolean actor_is_fighting(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = actor->state.combat_status >= 7;

	if (result && actor->state.action == _actor_action_flee && actor->state.action_data.flee.panic_type > 0)
	{
		result = FALSE;
	}

	return result;
}

boolean actor_attacking_target(
	long actor_index,
	real_vector3d *attack_vector)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 1688, attack_vector);

	if (actor->target.target_type > 8 && actor_action_class(actor_index) == 4)
	{
		if (actor->control.grenade_trying_to_throw)
		{
			*attack_vector = actor->input.aiming_vector;
			return TRUE;
		}
		if (actor->control.current_fire_target_type > 0)
		{
			*attack_vector = actor->control.current_fire_target_aim_vector;
			result = TRUE;
		}
	}

	return result;
}

boolean actor_is_leaping(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->state.action == _actor_action_charge)
	{
		result = action_charge_is_leaping(actor_index);
	}

	return result;
}

long actor_get_weapon(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	long weapon_index = NONE;

	if (actor->input.vehicle_gunner && actor->input.vehicle_index != NONE)
	{
		struct unit_datum *vehicle = unit_get(actor->input.vehicle_index);

		weapon_index = unit_inventory_get_weapon(actor->input.vehicle_index, vehicle->unit.current_weapon_index);
	}

	if (weapon_index == NONE && actor->meta.unit_index != NONE &&
		!TEST_FLAG(actor_variant_definition_get(actor->meta.variant_definition_index)->flags, 6))
	{
		struct unit_datum *unit = unit_get(actor->meta.unit_index);

		weapon_index = unit_inventory_get_weapon(actor->meta.unit_index, unit->unit.current_weapon_index);
	}

	return weapon_index;
}

boolean actor_has_ranged_weapon(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = actor_get_weapon(actor_index) != NONE;

	if (result && actor->meta.unit_index != NONE &&
		TEST_FLAG(unit_get(actor->meta.unit_index)->object.damage_flags, 8))
	{
		result = FALSE;
	}

	return result;
}

long actor_target_unit_index(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	long unit_index = NONE;

	if (actor->target.target_prop_index != NONE)
	{
		unit_index = prop_get(actor->target.target_prop_index)->unit_index;
	}

	return unit_index;
}

void actor_derive_target_information(
	long actor_index,
	long from_actor_index)
{
	struct actor_datum *from_actor = actor_get(from_actor_index);
	long prop_index = from_actor->target.target_prop_index;

	if (prop_index != NONE)
	{
		struct prop_datum *prop = prop_get(prop_index);

		actor_perception_create_orphan_from_friend(actor_index, prop->unit_index, from_actor_index, prop_index);
	}

	return;
}

void actor_switch_props(
	long actor_index,
	long prop_index,
	long replacement_prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->target.target_prop_index == prop_index)
	{
		actor->target.target_prop_index = replacement_prop_index;

		if (replacement_prop_index == NONE)
		{
			actor->target.target_type = 0;
		}
	}

	if (actor->control.current_fire_target_type == 1 && actor->control.current_fire_target_prop_index == prop_index)
	{
		actor->control.current_fire_target_prop_index = replacement_prop_index;

		if (replacement_prop_index == NONE)
		{
			actor->control.current_fire_target_type = 0;
		}
	}

	if (actor->control.grenade_current_prop_index == prop_index)
	{
		actor->control.grenade_current_prop_index = replacement_prop_index;
	}

	if (actor->stimuli.surprise_prop_index == prop_index)
	{
		actor->stimuli.surprise_prop_index = replacement_prop_index;
	}

	if (actor->stimuli.panic_prop_index == prop_index)
	{
		actor->stimuli.panic_prop_index = replacement_prop_index;
	}

	if (actor->stimuli.combat_transition_prop_index == prop_index)
	{
		actor->stimuli.combat_transition_prop_index = replacement_prop_index;
	}

	if (actor->emotions.unopposable_retreat_prop_index == prop_index)
	{
		if (replacement_prop_index == NONE)
		{
			actor->emotions.unopposable_retreat_timer = 0;
		}

		actor->emotions.unopposable_retreat_prop_index = replacement_prop_index;
	}

	if (actor->external_orders.pursuit_group_prop_index == prop_index)
	{
		actor->external_orders.pursuit_group_prop_index = replacement_prop_index;
	}

	if (actor->external_orders.postcombat_prop_index == prop_index)
	{
		actor->external_orders.postcombat_prop_index = replacement_prop_index;

		if (replacement_prop_index == NONE)
		{
			actor->external_orders.postcombat_type = 0;
		}
	}

	if (actor->control.path.destination_orders.destination_type == 5 && actor->control.path.destination_orders.prop.prop_index == prop_index)
	{
		if (replacement_prop_index == NONE)
		{
			actor->control.path.destination_orders.destination_type = 0;
			actor->control.path.destination_orders.ignore_target_object_index = NONE;
		}
		else
		{
			actor->control.path.destination_orders.prop.prop_index = replacement_prop_index;
		}
	}

	if (actor->control.secondary_look_direction.type == _direction_specification_prop &&
		actor->control.secondary_look_direction.prop_index == prop_index)
	{
		actor->control.secondary_look_direction.prop_index = replacement_prop_index;
	}

	if (actor->control.idle_major_direction.type == _direction_specification_prop &&
		actor->control.idle_major_direction.prop_index == prop_index)
	{
		actor->control.idle_major_direction.prop_index = replacement_prop_index;
	}

	if (actor->control.idle_minor_direction.type == _direction_specification_prop &&
		actor->control.idle_minor_direction.prop_index == prop_index)
	{
		actor->control.idle_minor_direction.prop_index = replacement_prop_index;
	}

	if (actor->meta.swarm && actor->meta.swarm_cache_index != NONE)
	{
		struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		short i;

		for (i = 0; i < swarm->unit_count; i++)
		{
			struct swarm_component_datum *component = swarm_component_get(swarm->component_indices[i]);

			if (component->combat_target_prop_index == prop_index)
			{
				component->combat_target_prop_index = replacement_prop_index;
			}
		}
	}

	actor_action_replace_prop(actor_index, prop_index, replacement_prop_index);

	return;
}

void actor_flush_position_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->firing_positions.current_position_index = NONE;

	if (actor->control.path.destination_orders.destination_type == 3 || actor->control.path.destination_orders.destination_type == 4)
	{
		actor->control.path.destination_orders.destination_type = 0;
		actor->control.path.destination_orders.ignore_target_object_index = NONE;
	}

	actor_action_flush_position_indices(actor_index);

	return;
}

void actor_flush_structure_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->input.position.body_location.cluster_index = NONE;
	actor->input.position.body_location.leaf_index = NONE;
	actor->input.pathfinding_surface_index = NONE;
	actor->stimuli.combat_transition_guard_point_surface_index = NONE;

	if (actor->orders.move.destination.destination_type == 2)
	{
		actor->orders.move.destination.raw.surface_index = NONE;
	}

	if (actor->control.path.destination_orders.destination_type == 2)
	{
		actor->control.path.destination_orders.raw.surface_index = NONE;
	}

	actor->control.path.destination.surface_index = NONE;

	if (actor->meta.swarm && actor->meta.swarm_cache_index != NONE)
	{
		struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		short i;

		for (i = 0; i < swarm->unit_count; i++)
		{
			swarm_component_get(swarm->component_indices[i])->surface_index = NONE;
		}
	}

	actor_action_flush_structure_indices(actor_index);

	return;
}

boolean actor_has_unlimited_grenades(
	long actor_index)
{
	return TRUE;
}

void actor_handle_damage(
	long actor_index,
	long shooter_unit_index,
	real fraction,
	real_vector3d const *damage_velocity)
{
	if (shooter_unit_index != NONE)
	{
		long prop_index = prop_get_base_by_unit_index(actor_index, shooter_unit_index, TRUE, TRUE);

		if (prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(prop_index);

			prop->damage_inflicted_on_me += fraction;
			prop->ticks_since_damage = 0;
			prop->currently_damaging_me = TRUE;

			match_assert(THIS_FILE, 2038, !prop_orphaned(prop));

			if (prop->parent_prop_index != NONE)
			{
				struct prop_datum *parent_prop = prop_get(prop->parent_prop_index);

				parent_prop->damage_inflicted_on_me += fraction;
				parent_prop->ticks_since_damage = 0;
				parent_prop->currently_damaging_me = TRUE;
			}

			if (!prop_acknowledged(prop))
			{
				prop_index = NONE;
			}
		}

		actor_stimulus_damage(actor_index, prop_index, fraction, damage_velocity);
	}

	return;
}

static void actor_freeze_unit(
	long actor_index,
	long unit_index)
{
	struct unit_control_data control;

	csmemset(&control, 0, sizeof(control));
	control.animation_state = 1;
	control.control_flags = 0;
	control.throttle = *global_zero_vector3d;
	control.aiming_speed = 1;
	control.weapon_index = NONE;
	control.grenade_index = NONE;
	control.zoom_level = NONE;

	unit_get_facing_vector(unit_index, &control.facing_vector);
	unit_get_aiming_vector(unit_index, &control.aiming_vector);
	unit_get_looking_vector(unit_index, &control.looking_vector);
	unit_control(unit_index, &control);
	unit_set_actively_controlled(unit_index, FALSE);

	return;
}

static void actor_freeze(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_cache_index != NONE)
		{
			struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			short i;

			for (i = 0; i < swarm->unit_count; i++)
			{
				actor_freeze_unit(actor_index, swarm->unit_indices[i]);
			}
		}
	}
	else
	{
		actor_freeze_unit(actor_index, actor->meta.unit_index);
	}

	actor->meta.frozen = TRUE;

	return;
}

void actors_freeze(
	void)
{
	struct actor_iterator iterator;

	actor_iterator_new(&iterator, TRUE);

	while (actor_iterator_next(&iterator))
	{
		actor_freeze(iterator.index);
	}

	return;
}

static void actor_randomly_control_unit(
	long actor_index,
	long unit_index)
{
	struct unit_control_data control;

	csmemset(&control, 0, sizeof(control));
	control.animation_state = 3;
	control.control_flags = 0;
	control.throttle = *global_forward3d;
	control.aiming_speed = 1;
	control.weapon_index = NONE;
	control.grenade_index = NONE;
	control.zoom_level = NONE;

	unit_get_facing_vector(unit_index, &control.facing_vector);
	rotate_vector_about_axis(&control.facing_vector, global_up3d, 0.5f, 0.8660254f);
	control.aiming_vector = control.facing_vector;
	control.looking_vector = control.facing_vector;

	if ((game_time_get() + unit_index) % 5 == 0)
	{
		control.control_flags |= 0x800;
		control.primary_trigger = 1.0f;
	}

	unit_control(unit_index, &control);
	unit_set_actively_controlled(unit_index, FALSE);

	return;
}

void actors_move_randomly(
	void)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;

	actor_iterator_new(&iterator, TRUE);

	while (actor = actor_iterator_next(&iterator))
	{
		if (actor->meta.swarm)
		{
			if (actor->meta.swarm_cache_index != NONE)
			{
				struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
				short i;

				for (i = 0; i < swarm->unit_count; i++)
				{
					actor_randomly_control_unit(iterator.index, swarm->unit_indices[i]);
				}
			}
		}
		else
		{
			actor_randomly_control_unit(iterator.index, actor->meta.unit_index);
		}
	}

	return;
}

void actor_change_encounter(
	long actor_index,
	long encounter_index,
	short squad_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor_flush_position_indices(actor_index);

	if (actor->meta.encounterless)
	{
		encounterless_detach_actor(actor_index);
	}
	else if (actor->meta.encounter_index != NONE)
	{
		encounter_detach_actor(actor_index, FALSE);
	}

	if (encounter_index == NONE)
	{
		encounterless_attach_actor(actor_index);
	}
	else
	{
		encounter_attach_actor(actor_index, encounter_index, squad_index, TRUE);
	}

	return;
}

#ifdef DEBUG
static void actor_debug_preupdate(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	global_updating_actor_index = actor_index;

#ifdef DEBUG
	if (ai_debug.enter_debugger && ai_debug.selected_actor_index == actor_index)
	{
		ai_debug.enter_debugger = FALSE;
	}
#endif

	return;
}

static void actor_debug_postupdate(
	void)
{
	global_updating_actor_index = NONE;

	return;
}
#endif

static boolean actor_get_timeslice(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;
	boolean important = FALSE;

	if (actor->state.action == _actor_action_charge)
	{
		short goal = actor->state.action_data.charge.goal;

		if (goal == 2 || goal == 3 || goal == 4 || goal == 5)
		{
			important = TRUE;
		}
	}

	actor->meta.service_timer += important ? 3 : 1;

	if (!ai_globals->time_given_this_frame &&
		actor->meta.service_timer > ai_globals->last_highest_service_timer &&
		actor->meta.service_timer > 15)
	{
		actor->meta.service_timer = 0;
		ai_globals->time_given_this_frame = TRUE;
		result = TRUE;
	}
	else if (actor->meta.service_timer > ai_globals->current_highest_service_timer)
	{
		ai_globals->current_highest_service_timer = actor->meta.service_timer;
	}

	actor->meta.timeslice = result;

	return result;
}

static void actor_clear_output(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->output.facing_vector = actor->input.facing_vector;
	actor->output.aiming_vector = actor->input.aiming_vector;
	actor->output.looking_vector = actor->input.looking_vector;
	actor->output.control_flags = 0;
	actor->output.analog_primary_trigger = 0.0f;
	actor->output.throttle = *global_zero_vector3d;
	actor->output.animation.impulse = NONE;

	return;
}

void actor_find_pathfinding_location(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);

	if (actor->input.pathfinding_surface_index == NONE)
	{
		actor->input.pathfinding_point = actor->input.position.body_position;

		if (!actor->state.flying)
		{
			if (actor->input.vehicle_index != NONE)
			{
				switch (actor->input.vehicle_driver_type)
				{
				case 2:
				case 3:
					actor->input.pathfinding_surface_index = vehicle_find_pathfinding_surface_index(actor->input.vehicle_index, &actor->input.pathfinding_point);
					break;
				}
			}
			else if (object_try_and_get_and_verify_type(actor->meta.unit_index, 1))
			{
				actor->input.pathfinding_surface_index = biped_find_pathfinding_surface_index(actor->meta.unit_index, &actor->input.pathfinding_point);
			}
		}
	}

	return;
}

real actor_destination_tolerance(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	real tolerance = 0.5f;

	if (actor->input.vehicle_index != NONE)
	{
		struct vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
		struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get('vehi', vehicle->definition_index);

		tolerance = vehicle_definition->vehicle.ai_destination_radius;
	}

	if (actor->state.action == _actor_action_obey && actor->state.action_data.obey.complex_control.destination_radius_valid)
	{
		tolerance = actor->state.action_data.obey.complex_control.destination_radius;
	}

	if (actor->state.action == _actor_action_vehicle)
	{
		tolerance = 0.7f;
	}

	return MAX(tolerance, 0.2f);
}

void actor_input_sample_position(
	long actor_index,
	long unit_index,
	struct actor_position_data *position)
{
	struct unit_datum *unit = unit_get(unit_index);

	object_get_origin(unit_index, &position->body_position);
	position->body_facing = unit->object.forward;
	unit_get_head_position(unit_index, &position->head_position);
	object_get_velocities(unit_index, &position->velocity, NULL);
	position->body_location = object_get(object_get_ultimate_parent(unit_index))->object.location;

	return;
}

static void actor_clear_orders(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	csmemset(&actor->orders, 0, sizeof(actor->orders));
	actor->orders.move.animation.impulse = NONE;
	actor->orders.move.override_movement_type = NONE;
	actor->orders.move.override_movement_facing = NONE;

	return;
}

static void actor_decision_loop(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean redecide = FALSE;
	long loop_count = 0;
#ifdef DEBUG
	long history_index = 0;
	short action_history[5];

	csmemset(action_history, NONE, sizeof(action_history));
#endif

	do
	{
#ifdef DEBUG
		action_history[history_index] = actor->state.action;
#endif
		loop_count++;
#ifdef DEBUG
		history_index = (history_index + 1) % 5;
#endif

		actor->state.action_changed = FALSE;
		actor_type_decide_action(actor_index);
		actor_stimulus_clear(actor_index);

		if ((redecide && !actor->state.action_changed) || loop_count >= 10)
		{
#ifdef DEBUG
			char message[1024];
			char encounter_name[256];

			if (actor->meta.encounter_index == NONE)
			{
				csstrcpy(encounter_name, "<no encounter>");
			}
			else
			{
				struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
					DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
				struct squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&encounter->squads, actor->meta.squad_index,
					struct squad_definition);

				sprintf(encounter_name, "%s/%s", encounter->name, squad->name);
			}

			if (loop_count >= 10)
			{
				long i;

				sprintf(message, "actor-type %s ", actor_type_get_name(actor->meta.type));
				i = history_index;

				do
				{
					if (action_history[i] != NONE)
					{
						csstrcat(message, actor_action_name(action_history[i]));
						csstrcat(message, "/");
					}

					i = (i + 1) % 5;
				}
				while (i != history_index);

				sprintf(temporary, " infinite decision loop (%s)", encounter_name);
				csstrcat(message, temporary);
			}
			else
			{
				sprintf(message, "actor-type %s %s internal logic error (%s)", actor_type_get_name(actor->meta.type),
					actor_action_name(actor->state.action), encounter_name);
			}

			match_vwarn(THIS_FILE, 3436, FALSE, message);
			error(_error_silent, "AI error condition detected, attempting to recover (please tell butcher)...");
#endif
			actor_action_change(actor_index, 0, NULL);
			break;
		}

		redecide = actor_action_perform(actor_index);
	}
	while (redecide || actor->state.action_changed);

	return;
}

void actors_handle_spatial_effect(
	long object_index,
	short effect_type,
	real_point3d const *position,
	short sound_volume,
	short count)
{
	struct location location;
	struct actor_iterator iterator;
	struct actor_datum *actor;

	scenario_location_from_point(&location, position);
	actor_iterator_new(&iterator, TRUE);

	while (actor = actor_iterator_next(&iterator))
	{
		if (actor->state.combat_status < 7)
		{
			struct actor_position_data sense_position;

			actor_perception_find_sense_position(iterator.index, position, NONE, &sense_position);

			if (actor_audibility_at_point(iterator.index, &sense_position, position, &location, sound_volume, 1.0f, 0) >= 2)
			{
				switch (effect_type)
				{
				case 2:
					actor_stimulus_weapon_detonation(iterator.index, object_index, position, count);
					break;

				case 1:
					actor_stimulus_weapon_impact(iterator.index, object_index, position, count);
					break;

				case 0:
					actor_stimulus_environmental_noise(iterator.index, object_index, position, count);
					break;

				default:
					match_halt(THIS_FILE, 3498);
					break;
				}
			}
		}
	}

	return;
}

void actor_handle_communication(
	long actor_index,
	long prop_index,
	struct ai_information_packet *information)
{
	if (information)
	{
		switch (information->information_type)
		{
		case 4:
			actor_stimulus_prop_fleeing(actor_index, prop_index);
			break;

		case 3:
		{
			struct prop_datum *prop = prop_get(prop_index);

			if (prop->actor_index != NONE)
			{
				struct prop_datum *friend_prop = datum_try_and_get(prop_data, information->information_data[0]);

				if (friend_prop)
				{
					actor_perception_create_orphan_from_friend(actor_index, friend_prop->unit_index, prop->actor_index,
						information->information_data[0]);
				}
			}
			break;
		}

		case 2:
			actor_stimulus_enter_combat_friend_in_combat(actor_index, prop_index);
			break;
		}
	}

	return;
}

void actor_unit_control_crouch(
	long actor_index,
	boolean crouch)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (crouch)
	{
		actor->output.control_flags |= 1;
	}
	else
	{
		actor->output.control_flags &= ~1;
	}

	return;
}

void actor_unit_control_jump(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->output.control_flags |= 2;

	return;
}

void actor_unit_control_primary_trigger(
	long actor_index,
	boolean trigger,
	real analog_value)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (trigger)
	{
		actor->output.control_flags |= 0x800;
		actor->output.analog_primary_trigger = analog_value;
	}
	else
	{
		actor->output.control_flags &= ~0x800;
		actor->output.analog_primary_trigger = analog_value;
	}

	return;
}

void actor_unit_control_secondary_trigger(
	long actor_index,
	boolean trigger)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (trigger)
	{
		actor->output.control_flags |= 0x1000;
	}
	else
	{
		actor->output.control_flags &= ~0x1000;
	}

	return;
}

void actor_unit_control_throw_grenade(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->output.control_flags |= 0x2000;

	return;
}

void actor_unit_control_exact_facing(
	long actor_index,
	boolean exact_facing)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (exact_facing)
	{
		actor->output.control_flags |= 0x20;
	}
	else
	{
		actor->output.control_flags &= ~0x20;
	}

	return;
}

void actor_unit_control_stop_animation_impulse(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->output.animation.impulse = NONE;

	return;
}

long actor_new(
	long character_definition_index)
{
	long actor_index = NONE;

	if (character_definition_index != NONE)
	{
		long definition_index = actor_variant_definition_get(character_definition_index)->actor_reference.index;

		if (definition_index != NONE)
		{
			struct actor_definition *actor_definition = actor_definition_get(definition_index);

			actor_index = datum_new(actor_data);

			if (actor_index != NONE)
			{
				struct actor_datum *actor = actor_get(actor_index);

				actor->meta.variant_definition_index = character_definition_index;
				actor->meta.swarm = TEST_FLAG(actor_definition->flags, _actor_definition_swarm_actor_bit);
				actor->meta.definition_index = definition_index;
				actor->meta.type = actor_definition->type;
				actor->meta.unit_index = NONE;
				actor->meta.unique_leader = FALSE;
				actor->meta.encounter_index = NONE;
				actor->meta.squad_index = NONE;
				actor->meta.platoon_index = NONE;
				actor->meta.encounterless = FALSE;
				actor->meta.disconnected_encounter_index = NONE;
				actor->meta.disconnected_squad_index = NONE;
				actor->meta.swarm_unit_count = 0;
				actor->meta.swarm_original_unit_count = 0;
				actor->meta.swarm_unit_index = NONE;
				actor->meta.swarm_cache_index = NONE;
				actor->meta.frozen = TRUE;
				actor->meta.active = FALSE;
				actor->meta.last_active_time = NONE;
				actor->meta.dormant = TRUE;
				actor->meta.dormant_desire = TRUE;
				actor->meta.service_timer = 0;
				actor->meta.first_prop_index = NONE;
				actor->meta.interesting_orphan_index = NONE;
				actor->firing_positions.current_position_index = NONE;
				actor->state.initial_state = NONE;
				actor->state.default_state = NONE;
				actor->state.last_default_state_time = NONE;
				actor->state.command_list_immediate = FALSE;
				actor->state.command_list_index = NONE;
				actor->state.last_command_list_time = NONE;
				actor->state.action = 0;
				actor->state.mode = 2;
				actor->state.combat_status = 0;
				actor->state.artificial_combat_status = 0;
				actor->state.suspicion_combat_status = 0;
				actor->state.uncertain_combat_timer = NONE;
				actor->state.searching = FALSE;
				actor->state.flying = TEST_FLAG(actor_definition->flags, _actor_definition_flying_bit);
				actor->input.pathfinding_surface_index = NONE;
				actor->input.vehicle_index = NONE;
				actor->external_orders.defending = FALSE;
				actor->external_orders.pursuit_is_coordinator = FALSE;
				actor->external_orders.pursuit_group_prop_index = NONE;
				actor->external_orders.desired_target_type = 0;
				actor->external_orders.conversation_index = NONE;
				csmemset(&actor->emotions, 0, sizeof(actor->emotions));
				actor->emotions.last_active_cover_seeking_time = NONE;
				actor->emotions.last_melee_check_time = NONE;
				actor->emotions.last_melee_attack_time = NONE;
				actor->emotions.last_defensive_cover_seeking_time = NONE;
				actor->emotions.last_vehicle_check_time = NONE;
				actor->emotions.last_vehicle_charge_time = NONE;
				actor->emotions.last_flee_failed_time = NONE;
				actor->emotions.corpse_ignore_time = NONE;
				actor->emotions.unopposable_friend_ignore_time = NONE;
				actor->emotions.unopposable_retreat_prop_index = NONE;
				actor->emotions.unopposable_retreat_start_time = NONE;
				actor->emotions.original_body_vitality = 1.0f;
				actor->emotions.vehicle_ignore_index = NONE;
				actor->emotions.vehicle_ignore_time = NONE;
				actor->emotions.flee_with_friends_disable_time = NONE;
				actor->emotions.ignorant_of_broken_surfaces = actor_definition->moving.glass_ignorance_chance > 0.0f &&
					real_seed_random(get_global_random_seed_address()) < actor_definition->moving.glass_ignorance_chance;
				actor->orders.look.primary_priority = 0;
				actor->orders.move.destination.destination_type = 0;
				actor->control.path.destination_orders.destination_type = 0;
				actor->control.path.destination_orders.ignore_target_object_index = NONE;
				actor->control.path.destination.surface_index = NONE;
				csmemset(&actor->control.path.path, 0, sizeof(actor->control.path.path));
				actor->control.moving = FALSE;
				actor->control.moving_forced_by_aiming = FALSE;
				actor->control.fire_state = 1;
				actor->control.fire_state_timer = 0;
				actor->control.burst_disable_timer = 0;
				actor->control.trigger_delay_timer = 0;
				actor->control.blocked_communication_timer = 0;
				actor->control.current_fire_target_timer = 0;
				actor->control.current_fire_target_prop_index = NONE;
				actor->control.grenade_last_check_time = NONE;
				actor->control.grenade_current_prop_index = NONE;
				csmemset(actor->control.vector_avoidance_clear_times, NONE, sizeof(actor->control.vector_avoidance_clear_times));
				actor->control.vector_avoidance_current_direction = NONE;
				actor->control.vector_avoidance_sharp_turn_timer = NONE;
				actor->control.secondary_look_type = 0;
				actor->control.secondary_look_timer = 0;
				actor->control.desired_aiming_vector = *global_forward3d;
				actor->control.desired_facing_vector = *global_forward3d;
				actor->control.desired_looking_vector = *global_forward3d;
				actor->control.idle_vocalization_combat = FALSE;
				actor->control.idle_vocalization_timer = 30;
				actor->target.target_type = 0;
				actor->target.target_prop_index = NONE;
				actor->target.target_last_visible_time = NONE;
				actor->target.since_any_target_visible_timer = NONE;
				actor_clear_discarded_firing_positions(actor_index, FALSE);
				actor->firing_positions.pursuit_prop_index = NONE;

#ifdef DEBUG
				{
					struct actor_debug_info *debug_info = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

					csmemset(debug_info, 0, sizeof(struct actor_debug_info));
					debug_info->last_path_refresh_time = NONE;
					debug_info->aim_last_time = NONE;
					debug_info->vehicle_avoidance_time = NONE;
					debug_info->last_melee_time = NONE;
					debug_info->grenade_eval_time = NONE;
					debug_info->danger_avoidance_time = NONE;
					debug_info->charge_last_time = NONE;
					debug_info->vector_avoidance_time = NONE;
					debug_info->vision_last_time = NONE;
					debug_info->unknown_6578 = NONE;
				}
#endif

				actor_type_initialize(actor_index);
			}
		}
	}

	return actor_index;
}

void actor_customize_unit(
	long actor_variant_definition_index,
	long unit_index)
{
	struct actor_variant_definition *variant = actor_variant_definition_get(actor_variant_definition_index);
	struct actor_definition *actor_definition = actor_definition_get(variant->actor_reference.index);
	struct unit_datum *unit = unit_get(unit_index);
	short i;

	if (variant->unit.maximum_body_vitality > 0.0f || variant->unit.maximum_shield_vitality > 0.0f)
	{
		object_initialize_vitality(unit_index, &variant->unit.maximum_body_vitality,
			&variant->unit.maximum_shield_vitality);
	}

	if (variant->unit.forced_shader_permutation_index)
	{
		unit->object.forced_shader_permutation_index = variant->unit.forced_shader_permutation_index;
	}

	for (i = 0; i < variant->change_colors.count; i++)
	{
		struct actor_variant_change_colors *change_colors = TAG_BLOCK_GET_ELEMENT(&variant->change_colors, i,
			struct actor_variant_change_colors);

		if (i < NUMBER_OF_OBJECT_CHANGE_COLORS)
		{
			rgb_colors_interpolate(&unit->object.base_change_colors[i], 1, &change_colors->color_lower_bound,
				&change_colors->color_upper_bound, real_seed_random(get_global_random_seed_address()));
			unit->object.outgoing_change_colors[i] = unit->object.base_change_colors[i];
		}
	}

	if (variant->ranged_combat.reference.index != NONE)
	{
		struct object_placement_data data;
		long weapon_index;

		object_placement_data_new(&data, variant->ranged_combat.reference.index, unit_index);
		weapon_index = object_new(&data);

		if (weapon_index != NONE && !unit_add_weapon_to_inventory(unit_index, weapon_index, 2))
		{
			object_delete(weapon_index);
		}
	}

	if (variant->grenade_combat.grenade_type != NONE)
	{
		unit_add_grenade_type_to_inventory(unit_index, variant->grenade_combat.grenade_type,
			seed_random_range(get_global_random_seed_address(), variant->items.grenades_lower_bound,
				variant->items.grenades_upper_bound + 1));
	}

	if (variant->items.equipment_reference.index != NONE)
	{
		struct equipment_definition *equipment = equipment_definition_get(variant->items.equipment_reference.index);

		if (equipment->equipment.powerup_type != 0 && equipment->equipment.powerup_type != 6)
		{
			struct object_placement_data data;
			long equipment_index;

			object_placement_data_new(&data, variant->items.equipment_reference.index, unit_index);
			equipment_index = object_new(&data);

			if (equipment_index != NONE && !unit_add_equipment_to_inventory(unit_index, equipment_index, 1))
			{
				object_delete(equipment_index);
			}
		}
		else
		{
			error(_error_silent, "cannot add grenades or non-powerups to an actor's inventory as equipment... try using the 'grenade' fields maybe?");
		}
	}

	if (TEST_FLAG(variant->flags, _actor_variant_definition_active_camouflage_bit) ||
		TEST_FLAG(variant->flags, _actor_variant_definition_super_active_camouflage_bit))
	{
		if (TEST_FLAG(variant->flags, _actor_variant_definition_super_active_camouflage_bit))
		{
			SET_FLAG(unit->unit.flags, _unit_super_camouflaged_bit, TRUE);
		}

		SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, TRUE);
		unit->unit.active_camouflage = 1.0f;
		unit->unit.active_camouflage_super_amount = TEST_FLAG(actor_definition->flags, 5) ? 1.0f : 0.0f;
	}

	return;
}

void actor_set_dormant(
	long actor_index,
	boolean dormant)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.active && actor->meta.dormant != dormant)
	{
		if (actor->meta.swarm)
		{
			if (actor->meta.swarm_cache_index != NONE)
			{
				struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
				short i;

				for (i = 0; i < swarm->unit_count; i++)
				{
					if (dormant)
					{
						object_deactivate(swarm->unit_indices[i]);
					}
					else
					{
						object_activate(swarm->unit_indices[i]);
					}
				}
			}
			else
			{
				long unit_index = actor->meta.swarm_unit_index;

				while (unit_index != NONE)
				{
					struct unit_datum *unit = unit_get(unit_index);

					if (dormant)
					{
						object_deactivate(unit_index);
					}
					else
					{
						object_activate(unit_index);
					}

					unit_index = unit->unit.swarm_next_unit_index;
				}
			}
		}
		else if (actor->meta.unit_index != NONE)
		{
			if (dormant)
			{
				object_deactivate(actor->meta.unit_index);
			}
			else
			{
				object_activate(actor->meta.unit_index);
			}
		}

		actor->meta.dormant = dormant;

		if (!dormant)
		{
			actor->meta.become_dormant_timer = 0;
		}
	}

	actor_verify_activation(actor_index);

	return;
}

static void actor_swarm_component_setup(
	long swarm_index,
	long component_index,
	long unit_index)
{
	struct swarm_datum *swarm = swarm_get(swarm_index);
	struct swarm_component_datum *component = swarm_component_get(component_index);

	component->combat_target_prop_index = NONE;

	match_assert(THIS_FILE, 1244, swarm->unit_count < MAXIMUM_NUMBER_OF_UNITS_PER_SWARM);
	swarm->unit_indices[swarm->unit_count] = unit_index;
	swarm->component_indices[swarm->unit_count] = component_index;
	swarm->unit_count++;

	actor_swarm_component_refresh(unit_index, component_index);

	return;
}

void actor_delete_props(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	while (actor->meta.first_prop_index != NONE)
	{
		actor_switch_props(actor_index, actor->meta.first_prop_index, NONE);
		prop_delete(actor_index, actor->meta.first_prop_index);
	}

	return;
}

void actor_delete(
	long actor_index,
	boolean died)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct data_iterator iterator;
	struct prop_datum *prop;

	match_assert(THIS_FILE, 1488, actor_index != global_updating_actor_index);

#ifdef DEBUG
	if (ai_debug.selected_actor_index == actor_index)
	{
		ai_debug.selected_actor_index = NONE;
	}
#endif

#ifdef DEBUG
	if (ai_debug.aiming_validity_actor_index == actor_index)
	{
		ai_debug.aiming_validity_actor_index = NONE;
	}
#endif

	if (actor->meta.encounterless)
	{
		encounterless_detach_actor(actor_index);
	}
	else
	{
		encounter_detach_actor(actor_index, died);
	}

	if (actor->meta.swarm)
	{
		actor_swarm_cache_delete(actor_index);

		while (actor->meta.swarm_unit_index != NONE)
		{
			actor_swarm_detach_from_unit(actor_index, actor->meta.swarm_unit_index);
		}
	}
	else
	{
		actor_detach_from_unit(actor_index);
	}

	actor_delete_props(actor_index);

	data_iterator_new(&iterator, prop_data);

	while (prop = data_iterator_next(&iterator))
	{
		if (prop->actor_index == actor_index)
		{
			prop->actor_index = NONE;
		}
	}

	ai_debug_actor_deleted(actor_index);
	ai_conversation_actor_deleted(actor_index);
	datum_delete(actor_data, actor_index);

	return;
}

long actor_swarm_cache_new(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.swarm_cache_index == NONE)
	{
		actor->meta.swarm_cache_index = datum_new(swarm_data);

		if (actor->meta.swarm_cache_index == NONE)
		{
#ifdef DEBUG
			error(_error_silent, "exceeded MAXIMUM_NUMBER_OF_ACTIVE_SWARMS (%d)", MAXIMUM_NUMBER_OF_ACTIVE_SWARMS);
#endif
		}
		else
		{
			struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			long unit_index = actor->meta.swarm_unit_index;

			match_assert(THIS_FILE, 1570, actor->meta.swarm_unit_count <= MAXIMUM_NUMBER_OF_UNITS_PER_SWARM);
			swarm->actor_index = actor_index;
			swarm->unit_count = 0;

			while (unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);
				long component_index = datum_new(swarm_component_data);

				if (component_index != NONE)
				{
					actor_swarm_component_setup(actor->meta.swarm_cache_index, component_index, unit_index);
				}
				else
				{
#ifdef DEBUG
					error(_error_silent, "unable to create any more swarm components (max %d)", MAXIMUM_NUMBER_OF_SWARM_COMPONENTS);
#endif
					break;
				}

				unit_index = unit->unit.swarm_next_unit_index;
			}
		}
	}

	return actor->meta.swarm_cache_index;
}

boolean actor_get_running_blind_vector(
	long actor_index,
	real_vector3d *run_vector)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 1966, run_vector);

	if (!actor->meta.swarm)
	{
		if (actor->control.moving)
		{
			*run_vector = actor->control.moving_towards_vector;
			result = TRUE;
		}
		else if (actor->control.path.path.valid)
		{
			vector_from_points3d(&actor->input.position.body_position, &actor->control.path.destination.point, run_vector);
			result = TRUE;
		}

		if (result && normalize3d(run_vector) == 0.0f)
		{
			result = FALSE;
		}
	}

	return result;
}

void actor_kill(
	long actor_index,
	boolean silent,
	boolean delayed)
{
	struct actor_datum *actor = actor_get(actor_index);
	long encounter_index = actor->meta.encounter_index;

	if (actor->meta.swarm)
	{
		long unit_index = actor->meta.swarm_unit_index;

		while (unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(unit_index);

			if (silent)
			{
				SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_silent_bit, TRUE);
			}
			else
			{
				SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit, TRUE);
			}

			if (!delayed)
			{
				actor_swarm_detach_from_unit(actor_index, unit_index);
			}

			unit_index = unit->unit.swarm_next_unit_index;
		}
	}
	else
	{
		struct unit_datum *unit = unit_get(actor->meta.unit_index);

		if (silent)
		{
			SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_silent_bit, TRUE);
		}
		else
		{
			SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit, TRUE);
		}

		if (!delayed)
		{
			actor_detach_from_unit(actor_index);
		}
	}

	if (!delayed)
	{
		actor_delete(actor_index, TRUE);

		if (encounter_index != NONE)
		{
			encounter_update_status(encounter_index);
		}
	}

	return;
}

void actor_died(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant = actor_variant_definition_get(actor->meta.variant_definition_index);
	long encounter_index = actor->meta.encounter_index;

	if (actor->state.mode == 3 && actor->state.combat_status >= 2)
	{
		struct unit_datum *unit = unit_get(actor->meta.unit_index);

		if (unit_controllable(actor->meta.unit_index) &&
			unit_inventory_get_weapon(actor->meta.unit_index,
				unit_get(actor->meta.unit_index)->unit.current_weapon_index) != NONE &&
			unit->unit.weapon_drop_delay_ticks > 0)
		{
			real chance = PIN(variant->ranged_combat.death_wildfire_chance, 0.1f, 0.6f);

			if (actor->emotions.berserk ||
				(actor->control.current_fire_target_type > 0 && actor->control.current_fire_target_distance < 3.0f))
			{
				real boosted_chance = MIN(chance * 4.0f, 0.6f);

				chance = MAX(chance, boosted_chance);
			}

			if (real_seed_random(get_global_random_seed_address()) < chance)
			{
				short ticks = (short)((variant->ranged_combat.death_wildfire_time == 0.0f ?
					real_random_range(0.8f, 1.3f) :
					PIN(variant->ranged_combat.death_wildfire_time, 0.8f, 1.3f)) * 30.0f);

				unit_persistent_control(actor->meta.unit_index, ticks, 0x800);
				unit->unit.weapon_drop_delay_ticks = (char)ticks;
			}
		}
	}

	{
		struct unit_datum *unit = unit_get(actor->meta.unit_index);
		real drop_random = real_seed_random(get_global_random_seed_address());
		long weapon_index = unit_inventory_get_weapon(actor->meta.unit_index,
			unit_get(actor->meta.unit_index)->unit.current_weapon_index);

		if (!ai_globals->grenades_enabled || drop_random < variant->items.dont_drop_grenades_chance)
		{
			csmemset(unit->unit.grenade_counts, 0, sizeof(unit->unit.grenade_counts));
		}

		if (weapon_index != NONE)
		{
			if (variant->items.weapon_loaded_lower_bound > 0.0f || variant->items.weapon_loaded_upper_bound > 0.0f)
			{
				real upper_bound = variant->items.weapon_loaded_upper_bound;
				real lower_bound = variant->items.weapon_loaded_lower_bound;
				real amount = real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);

				weapon_set_current_amount(weapon_index, amount);
			}

			if (variant->items.weapon_ammo_lower_bound > 0 || variant->items.weapon_ammo_upper_bound > 0)
			{
				short rounds[2];

				csmemset(rounds, 0, sizeof(rounds));

				{
					short upper = variant->items.weapon_ammo_upper_bound + 1;
					short lower = variant->items.weapon_ammo_lower_bound;

					rounds[0] = seed_random_range(get_global_random_seed_address(), lower, upper);
				}

				weapon_set_total_rounds(weapon_index, rounds);
			}
		}
	}

	actor_delete(actor_index, TRUE);

	if (encounter_index != NONE)
	{
		encounter_update_status(encounter_index);
	}

	return;
}

void actor_swarm_unit_died(
	long actor_index,
	long unit_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 2272, actor->meta.swarm);
	actor_swarm_detach_from_unit(actor_index, unit_index);

	if (actor->meta.swarm_unit_count == 0)
	{
		long encounter_index = actor->meta.encounter_index;

		match_assert(THIS_FILE, 2279, actor->meta.swarm_unit_index == NONE);
		actor_delete(actor_index, TRUE);

		if (encounter_index != NONE)
		{
			encounter_update_status(encounter_index);
		}
	}

	return;
}

void actor_braindead(
	long actor_index,
	boolean braindead)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (braindead)
	{
		actor->state.mode = 0;
		actor->state.action = 0;
		actor_delete_props(actor_index);
		actor_freeze(actor_index);
		actor_set_dormant(actor_index, FALSE);
	}
	else if (actor->state.mode == 0)
	{
		actor->state.mode = 2;
	}

	return;
}

void actor_handle_unit_effect(
	long actor_index,
	long prop_index,
	short effect_type)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_index);
	boolean deaf;

	if (actor->meta.encounter_index != NONE)
	{
		deaf = encounter_get(actor->meta.encounter_index)->deaf;
	}
	else
	{
		deaf = FALSE;
	}

#ifdef DEBUG
	if (game_connection() == 0 && ai_debug.deaf)
	{
		deaf = TRUE;
	}
#endif

	if (prop->unit_effect == NONE || prop->unit_effect <= effect_type)
	{
		prop->unit_effect = effect_type;
		prop->unit_effect_decay_ticks = effect_type == 3 ? 150 : 30;
	}

	switch (effect_type)
	{
	case 1:
		if (!deaf && !prop->ignore)
		{
			prop->shooting = TRUE;
			prop->audibility = 3;
			prop->perception = 3;
			prop->refresh_stimuli = TRUE;

			if (prop->player)
			{
				actor_set_dormant(actor_index, FALSE);
			}

			actor_stimulus_heard_shooting(actor_index, prop_index);
		}
		break;

	case 2:
		if (!deaf && !prop->ignore)
		{
			prop->dead = TRUE;
			prop->audibility = 3;
			prop->perception = 3;
			prop->refresh_stimuli = TRUE;
			actor_set_dormant(actor_index, FALSE);
			actor_stimulus_prop_just_killed(actor_index, prop_index);
		}
		break;

	case 0:
		if (!prop->ignore)
		{
			prop->ineffability = 3;
			prop->perception = 3;
			prop->refresh_stimuli = TRUE;
			actor_stimulus_bumped(actor_index, prop_index);
		}
		break;

	case 3:
		if (!prop->ignore)
		{
			prop->ineffability = 3;
			prop->perception = 3;
			prop->refresh_stimuli = TRUE;

			if (prop->player)
			{
				actor_set_dormant(actor_index, FALSE);
			}

			actor_perception_become_acknowledged(actor_index, prop_index, NULL);
		}
		break;
	}

	return;
}

boolean actor_set_active(
	long actor_index,
	boolean active)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = TRUE;

	actor_verify_activation(actor_index);

	if (actor->meta.active != active)
	{
		if (active)
		{
			if (actor->meta.swarm)
			{
				actor_swarm_cache_new(actor_index);

				if (actor->meta.swarm_cache_index == NONE)
				{
#ifdef DEBUG
					error(_error_silent, "swarm tried to become active but couldn't, erasing %d units",
						actor->meta.swarm_unit_count);
#endif
					actor->meta.erase_next_tick = TRUE;
					result = FALSE;
				}
			}
		}
		else
		{
			actor_delete_props(actor_index);
			actor_swarm_cache_delete(actor_index);
			actor_set_dormant(actor_index, TRUE);
			actor->meta.active = FALSE;
			actor->meta.last_active_time = game_time_get();
		}

		if (active && result)
		{
			actor->meta.active = TRUE;

			if (actor->state.mode == 0)
			{
				actor_set_dormant(actor_index, FALSE);
			}
		}
	}

	actor_verify_activation(actor_index);

	return result;
}

boolean actor_swarm_attach_unit(
	long actor_index,
	long unit_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = TRUE;

	if (unit->unit.swarm_actor_index != actor_index)
	{
		long component_index = NONE;

		if (actor->meta.swarm_cache_index != NONE)
		{
			component_index = datum_new(swarm_component_data);
			result = component_index != NONE;

			if (!result)
			{
#ifdef DEBUG
				error(_error_silent, "unable to create any more swarm components (max %d)", MAXIMUM_NUMBER_OF_SWARM_COMPONENTS);
#endif
			}
		}

		if (result)
		{
			if (unit->unit.swarm_actor_index != NONE)
			{
				actor_swarm_detach_from_unit(unit->unit.swarm_actor_index, unit_index);
			}

			if (unit->unit.actor_index != NONE)
			{
				actor_delete(unit->unit.actor_index, FALSE);
			}

			if (actor->meta.unit_index != NONE)
			{
				actor_detach_from_unit(actor_index);
			}

			match_assert(THIS_FILE, 1299, actor->meta.swarm);
			match_assert(THIS_FILE, 1300, actor->meta.unit_index == NONE);
			match_assert(THIS_FILE, 1301, unit->unit.actor_index == NONE);
			match_assert(THIS_FILE, 1302, unit->unit.swarm_actor_index == NONE);
			match_assert(THIS_FILE, 1305, actor->meta.swarm_unit_count < MAXIMUM_NUMBER_OF_UNITS_PER_SWARM);

			unit->unit.swarm_actor_index = actor_index;
			unit->unit.swarm_next_unit_index = actor->meta.swarm_unit_index;
			unit->unit.swarm_prev_unit_index = NONE;

			if (actor->meta.swarm_unit_index != NONE)
			{
				struct unit_datum *swarm_first_unit = unit_get(actor->meta.swarm_unit_index);

				match_assert(THIS_FILE, 1316, swarm_first_unit->unit.swarm_prev_unit_index == NONE);
				swarm_first_unit->unit.swarm_prev_unit_index = unit_index;
			}

			actor->meta.swarm_unit_index = unit_index;

			if (actor->meta.swarm_cache_index != NONE)
			{
				actor_swarm_component_setup(actor->meta.swarm_cache_index, component_index, unit_index);
			}

			actor->meta.swarm_unit_count++;
			actor->meta.swarm_original_unit_count++;

			if (actor->meta.encounter_index != NONE)
			{
				struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);

				encounter_attach_unit(actor->meta.encounter_index, unit_index);
				unit->object.owner_team_index = encounter->team_index;
				actor->meta.team_index = unit->object.owner_team_index;
			}

			object_set_automatic_deactivation(unit_index, FALSE);

			if (actor->meta.dormant)
			{
				object_deactivate(unit_index);
			}
			else
			{
				object_activate(unit_index);
			}

			unit_set_actively_controlled(unit_index, TRUE);
		}
	}

	return result;
}

void actor_erase(
	long actor_index,
	boolean delete_immediately)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.swarm)
	{
		while (actor->meta.swarm_unit_index != NONE)
		{
			long unit_index = actor->meta.swarm_unit_index;

			actor_swarm_detach_from_unit(actor_index, unit_index);

			if (delete_immediately)
			{
				object_delete_immediately(unit_index);
			}
			else
			{
				object_delete(unit_index);
			}
		}

		actor_delete(actor_index, TRUE);
	}
	else
	{
		long unit_index = actor->meta.unit_index;

		actor_died(actor_index);

		if (delete_immediately)
		{
			object_delete_immediately(unit_index);
		}
		else
		{
			object_delete(unit_index);
		}
	}

	return;
}

boolean actor_general_update(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = TRUE;
	struct encounter_datum *encounter;
	boolean force_active;

#ifdef DEBUG
	ai_profile.meters[_ai_meter_actor].current_count++;
	if (!actor->meta.dormant)
	{
		ai_profile.meters[_ai_meter_actor_active].current_count++;
	}

	if (actor->meta.swarm)
	{
		ai_profile.meters[_ai_meter_actor_unit].current_count += actor->meta.swarm_unit_count;
		if (!actor->meta.dormant)
		{
			ai_profile.meters[_ai_meter_actor_unit_active].current_count += actor->meta.swarm_unit_count;
		}
	}
	else
	{
		ai_profile.meters[_ai_meter_actor_unit].current_count++;
		if (!actor->meta.dormant)
		{
			ai_profile.meters[_ai_meter_actor_unit_active].current_count++;
		}
	}
#endif

	if (actor->meta.swarm && actor->meta.swarm_cache_index == NONE)
	{
		match_vwarn(THIS_FILE, 2733, FALSE, csprintf(temporary, "tried to update a swarm actor without a swarm cache, erasing %d units", actor->meta.swarm_unit_count));
		actor_erase(actor_index, FALSE);

		return FALSE;
	}

	actor->control.path.refreshed_this_tick = FALSE;

	if (actor->state.suspicion_timer > 0)
	{
		if (--actor->state.suspicion_timer == 0)
		{
			actor->state.suspicion_combat_status = 0;
		}
	}

	if (actor->state.command_list_delay_timer > 0)
	{
		actor->state.command_list_delay_timer--;
	}

	encounter = actor->meta.encounter_index != NONE ? encounter_get(actor->meta.encounter_index) : NULL;

	force_active = actor->meta.force_active;
	if (encounter)
	{
		force_active |= encounter->force_active;
	}

	if (actor->meta.dormant_desire && !force_active)
	{
		if (!actor->meta.dormant)
		{
			short action_class = actor_action_class(actor_index);

			if (action_class == 2)
			{
				return result;
			}

			if (actor->target.target_prop_index != NONE)
			{
				struct prop_datum *prop = prop_get(actor->target.target_prop_index);

				if (prop->player && prop->enemy && !prop->dead)
				{
					if (prop->state >= 2 && prop->state <= 3)
					{
						return result;
					}

					if (prop->state >= 4 && prop->state <= 5 && action_class == 3)
					{
						return result;
					}
				}
			}

			if (actor_path_has_path(actor_index))
			{
				switch (actor->control.path.destination_orders.destination_type)
				{
				case _destination_firing_position:
					if (actor->state.action == 6 && encounter->follow_target_type == 1)
					{
						return result;
					}
					break;

				case _destination_prop:
					if (prop_get(actor->control.path.destination_orders.prop.prop_index)->player)
					{
						return result;
					}
					break;
				}
			}

			if (++actor->meta.become_dormant_timer >= 60)
			{
				actor_set_dormant(actor_index, TRUE);
			}
		}
	}
	else
	{
		actor_set_dormant(actor_index, FALSE);
	}

	return result;
}

void actor_input_update(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);

	if (actor->meta.swarm)
	{
		struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		short unit_index;
		real_point3d *center = &swarm->swarm_center;

		*center = *global_origin3d;

		for (unit_index = 0; unit_index < swarm->unit_count; unit_index++)
		{
			struct swarm_component_datum *component = swarm_component_get(swarm->component_indices[unit_index]);
			long object_index = swarm->unit_indices[unit_index];
			struct object_datum *object = (struct object_datum *)object_get_and_verify_type(object_index, _object_mask_unit);
			struct swarm_component_datum *component_to_update = swarm_component_get(swarm->component_indices[unit_index]);
			long surface_index = NONE;

			if (object->object.type == _object_type_biped)
			{
				surface_index = ((struct biped_datum *)object)->biped.support_surface_index;
			}

			object_get_origin(object_index, &component_to_update->position);
			component_to_update->surface_index = surface_index;

			center->x += component->position.x;
			center->y += component->position.y;
			center->z += component->position.z;
		}

		if (swarm->unit_count > 0)
		{
			real scale = 1.0f / swarm->unit_count;

			center->x *= scale;
			center->y *= scale;
			center->z *= scale;
		}

		csmemset(&actor->input, 0, sizeof(actor->input));
		actor->input.vehicle_index = NONE;
		actor->input.pathfinding_surface_index = NONE;

		if (actor->meta.swarm_unit_index != NONE)
		{
			actor_input_sample_position(actor_index, actor->meta.swarm_unit_index, &actor->input.position);
		}
	}
	else
	{
		struct unit_datum *unit = (struct unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
		long parent_object_index = unit->object.parent_object_index;
		struct unit_datum *vehicle = parent_object_index != NONE ? (struct unit_datum *)object_get_and_verify_type(parent_object_index, NONE) : NULL;
		real_point3d center_of_mass;
		long child_object_index;

		actor_input_sample_position(actor_index, actor->meta.unit_index, &actor->input.position);
		unit_get_center_of_mass(actor->meta.unit_index, &center_of_mass);
		actor->input.underwater = scenario_location_underwater(&actor->input.position.body_location, &center_of_mass, NULL);
		actor->state.flying = TEST_FLAG(definition->flags, _actor_definition_flying_bit);

		if (vehicle && vehicle->object.type == _object_type_vehicle)
		{
			struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
			short fake_encounter_index;

			actor->input.vehicle_index = parent_object_index;
			actor->input.vehicle_gunner = FALSE;
			actor->input.vehicle_gunner_bombardment = FALSE;
			actor->input.vehicle_driver_type = 0;

			if (vehicle->unit.driver_object_index == actor->meta.unit_index)
			{
				actor->input.vehicle_driver_type = 1;

				if (TEST_FLAG(vehicle_definition->vehicle.flags, 11))
				{
					if (TEST_FLAG(vehicle_definition->vehicle.flags, 12))
					{
						actor->input.vehicle_driver_type = 4;
						actor->state.flying = TRUE;
					}
					else if (TEST_FLAG(vehicle_definition->vehicle.flags, 13))
					{
						actor->input.vehicle_driver_type = TEST_FLAG(vehicle_definition->vehicle.flags, 14) ? 2 : 3;
					}
				}
			}

			if (vehicle->unit.gunner_object_index == actor->meta.unit_index)
			{
				actor->input.vehicle_gunner = TRUE;
				actor->input.vehicle_gunner_bombardment = actor_combat_get_firing_variant_definition(actor_index)->ranged_combat.weapon_bombardment_range > 0.0f;
			}

			actor->input.vehicle_passenger = actor->input.vehicle_driver_type <= 1;
			fake_encounter_index = vehicle->unit.fake_encounter_index;

			if (fake_encounter_index != NONE)
			{
				boolean change_encounter = TRUE;

				if ((actor->meta.encounter_index & 0xFFFF) == fake_encounter_index)
				{
					short fake_squad_index = vehicle->unit.fake_squad_index;

					if (fake_squad_index == NONE || actor->meta.squad_index == fake_squad_index)
					{
						change_encounter = FALSE;
					}
					else
					{
						struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);

						if (encounter->follow_target_type > 0)
						{
							struct squad_datum *squad = encounter_get_squad(encounter, actor->meta.squad_index);
							struct squad_datum *fake_squad = encounter_get_squad(encounter, vehicle->unit.fake_squad_index);

							if (squad->automatic_migration_target && fake_squad->automatic_migration_target)
							{
								change_encounter = FALSE;
							}
						}
					}
				}

				if (change_encounter)
				{
					if (!actor->meta.stored_prevehicle_encounter)
					{
						actor->meta.prevehicle_encounter_index = actor->meta.encounter_index;
						actor->meta.prevehicle_squad_index = actor->meta.squad_index;
						actor->meta.stored_prevehicle_encounter = TRUE;

						if (actor->meta.encounter_index != NONE)
						{
							encounter_get(actor->meta.encounter_index)->is_prevehicle_encounter = TRUE;
						}
					}

					actor_change_encounter(actor_index, vehicle->unit.fake_encounter_index, vehicle->unit.fake_squad_index);
				}
			}
		}
		else
		{
			actor->input.vehicle_index = NONE;
			actor->input.vehicle_driver_type = 0;
			actor->input.vehicle_passenger = FALSE;
			actor->input.vehicle_gunner = FALSE;

			if (actor->meta.stored_prevehicle_encounter)
			{
				actor_change_encounter(actor_index, actor->meta.prevehicle_encounter_index, actor->meta.prevehicle_squad_index);
				actor->meta.stored_prevehicle_encounter = FALSE;
			}
		}

#ifdef DEBUG
		if (actor->meta.encounter_index != NONE)
		{
			struct actor_debug_info *debug_info = &actor_debug_array[actor_index & 0xFFFF];
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, actor->meta.encounter_index & 0xFFFF, struct encounter_definition);

			if (actor->state.flying && !TEST_FLAG(encounter_definition->flags, 5) ||
				!actor->state.flying && TEST_FLAG(encounter_definition->flags, 5))
			{
				if (debug_info->unknown_657a < 150)
				{
					debug_info->unknown_657a++;

					if (debug_info->unknown_657a == 150)
					{
						if (actor->state.flying)
						{
							error(_error_silent, "actor %s is flying but was placed in a non-3d-firing-position encounter (%s)", tag_get_name(actor->meta.definition_index), encounter_definition);
						}
						else
						{
							error(_error_silent, "actor %s is not flying but was placed in a 3d-firing-position encounter (%s)", tag_get_name(actor->meta.definition_index), encounter_definition);
						}
					}
				}
			}
			else
			{
				debug_info->unknown_657a = 0;
			}
		}
#endif

		actor->input.burning_to_death = unit->unit.flaming_death_delay > 0;
		actor->input.melee_attacker_attached = FALSE;
		actor->input.delayed_attached_projectile_index = NONE;

		for (child_object_index = unit->object.first_child_object_index; child_object_index != NONE; )
		{
			struct object_datum *child = (struct object_datum *)object_get_and_verify_type(child_object_index, NONE);

			if (child->object.type == _object_type_biped)
			{
				if (game_team_is_enemy(actor->meta.team_index, child->object.owner_team_index))
				{
					actor->input.melee_attacker_attached = TRUE;
				}
			}
			else if (child->object.type == _object_type_projectile)
			{
				struct projectile_datum *projectile = (struct projectile_datum *)child;

				if (TEST_FLAG(projectile->projectile.flags, 7) ||
					(actor->danger_zone.danger_type == 2 && child_object_index == actor->danger_zone.object_index))
				{
					actor->input.delayed_attached_projectile_index = child_object_index;
				}
			}

			child_object_index = child->object.next_object_index;
		}

		actor->input.in_midair = FALSE;
		actor->input.pathfinding_surface_index = NONE;

		if (unit->object.type == _object_type_biped && actor->input.vehicle_index == NONE)
		{
			struct biped_datum *biped = biped_get(actor->meta.unit_index);

			if (biped->biped.airborne_ticks >= 6)
			{
				actor->input.in_midair = TRUE;
			}

			actor->input.pathfinding_surface_index = biped->biped.pathfinding_surface_index;
			actor->input.pathfinding_point = biped->biped.pathfinding_point;
		}

		unit_get_facing_vector(actor->input.vehicle_driver_type > 0 ? actor->input.vehicle_index : actor->meta.unit_index, &actor->input.facing_vector);

		if (!actor->state.flying)
		{
			if (normalize2d((real_vector2d *)&actor->input.facing_vector) > 0.0f)
			{
				actor->input.facing_vector.k = 0.0f;
			}
			else
			{
				actor->input.facing_vector = *global_forward3d;
			}
		}

		if (actor->input.vehicle_gunner)
		{
			struct unit_datum *gunned_vehicle = (struct unit_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
			struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, gunned_vehicle->definition_index);

			if (!TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_weapon_cannot_rotate_bit))
			{
				unit_get_facing_vector(actor->meta.unit_index, &actor->input.aiming_vector);
			}
			else
			{
				actor->input.aiming_vector = gunned_vehicle->unit.aiming_vector;
			}
		}
		else
		{
			actor->input.aiming_vector = unit->unit.aiming_vector;
		}

		actor->input.looking_vector = unit->unit.looking_vector;
		cross_product3d(global_up3d, &actor->input.looking_vector, &actor->input.looking_left_vector);
		normalize3d(&actor->input.looking_left_vector);
		cross_product3d(&actor->input.looking_vector, &actor->input.looking_left_vector, &actor->input.looking_up_vector);

		match_assert_valid_real_normal3d(THIS_FILE, 3313, &actor->input.facing_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3314, &actor->input.aiming_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3315, &actor->input.looking_vector);

		if (!actor->state.flying)
		{
			match_assert_valid_real_normal2d(THIS_FILE, 3318, (real_vector2d *) &actor->input.facing_vector);
			match_assert(THIS_FILE, 3319, realcmp(actor->input.facing_vector.k, 0.0f));
		}

		actor->input.body_vitality = unit->object.body_vitality;
		actor->input.shield_vitality = unit->object.shield_vitality;
		actor->input.recent_body_damage = unit->object.recent_body_damage;
		actor->input.recent_shield_damage = unit->object.recent_shield_damage;
	}
}

static void actor_unit_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct unit_datum *unit = unit_get(actor->meta.unit_index);
	struct unit_control_data control_data;

	control_data.animation_state = (char)global_movement_animation_states[actor->output.movement_type];
	control_data.control_flags = (word)actor->output.control_flags;
	control_data.primary_trigger = actor->output.analog_primary_trigger;
	control_data.throttle = actor->output.throttle;
	control_data.aiming_speed = (char)actor->output.aiming_speed;
	control_data.facing_vector = actor->output.facing_vector;
	control_data.aiming_vector = actor->output.aiming_vector;
	control_data.looking_vector = actor->output.looking_vector;
	control_data.weapon_index = NONE;
	control_data.grenade_index = NONE;
	control_data.zoom_level = NONE;

	if (!actor->state.flying)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 3846, (real_vector2d *) &control_data.facing_vector);
	}

	match_assert_valid_real_normal3d(THIS_FILE, 3848, &control_data.facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 3849, &control_data.aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 3850, &control_data.looking_vector);
	match_assert(THIS_FILE, 3851, (fabs(control_data.throttle.i) <= 1.0f) && (fabs(control_data.throttle.j) <= 1.0f) && (fabs(control_data.throttle.k) <= 1.0f));

	if (unit->unit.player_index == NONE || player_input_enabled())
	{
		if (actor->meta.frozen)
		{
			unit_set_actively_controlled(actor->meta.unit_index, TRUE);
			actor->meta.frozen = FALSE;
		}

		unit_control(actor->meta.unit_index, &control_data);

		if (actor->output.animation.impulse != NONE)
		{
			unit_start_animation_impulse(actor->meta.unit_index, actor->output.animation.impulse, &actor->output.animation.alignment_vector);
		}

		if (actor->output.persistent_control_ticks > 0)
		{
			unit_persistent_control(actor->meta.unit_index, actor->output.persistent_control_ticks, actor->output.persistent_control_flags);
		}
	}

	return;
}

void actor_attach_unit(
	long actor_index,
	long unit_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.actor_index != actor_index)
	{
		if (unit->unit.swarm_actor_index != NONE)
		{
			actor_swarm_detach_from_unit(unit->unit.swarm_actor_index, unit_index);
		}

		if (unit->unit.actor_index != NONE)
		{
			actor_delete(unit->unit.actor_index, FALSE);
		}

		if (actor->meta.unit_index != NONE)
		{
			actor_detach_from_unit(actor_index);
		}

		match_assert(THIS_FILE, 868, !actor->meta.swarm);
		match_assert(THIS_FILE, 869, actor->meta.unit_index == NONE);
		match_assert(THIS_FILE, 870, unit->unit.actor_index == NONE);
		match_assert(THIS_FILE, 871, unit->unit.swarm_actor_index == NONE);

		actor->meta.unit_index = unit_index;
		unit->unit.actor_index = actor_index;

		if (actor->meta.encounter_index != NONE)
		{
			struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);

			encounter_attach_unit(actor->meta.encounter_index, unit_index);
			unit->object.owner_team_index = encounter->team_index;
			actor->meta.team_index = unit->object.owner_team_index;
		}

		if (unit->object.variant_number >= 100)
		{
			actor->meta.unique_leader = TRUE;

			if (actor->meta.encounter_index != NONE)
			{
				encounter_get(actor->meta.encounter_index)->unique_leader_count++;
			}
		}

		actor_input_update(actor_index);
		object_set_automatic_deactivation(unit_index, FALSE);

		if (actor->meta.dormant)
		{
			object_deactivate(unit_index);
		}
		else
		{
			object_activate(unit_index);
		}

		unit_set_actively_controlled(unit_index, TRUE);
		actor_verify_activation(actor_index);
	}

	return;
}

static void actor_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

#ifdef DEBUG
	actor_debug_preupdate(actor_index);
#endif

	if (actor_general_update(actor_index))
	{
		actor_get_timeslice(actor_index);
		actor_input_update(actor_index);
		actor_perception_update(actor_index);
		actor_situation_update(actor_index);
		actor_emotion_update(actor_index);
		actor_clear_orders(actor_index);
		actor_decision_loop(actor_index);
		actor_action_update(actor_index);

		if (!actor->meta.dormant)
		{
			if (actor->meta.swarm)
			{
				actor_type_swarm_control(actor_index);
			}
			else
			{
				actor_clear_output(actor_index);
				actor_action_control(actor_index);
				actor_communication_update(actor_index);
				actor_conversation_control(actor_index);
				actor_destination_update(actor_index);
				actor_look_affect_movement(actor_index);
				actor_move_update(actor_index);
				actor_look_update(actor_index);
				actor_combat_update(actor_index);
				actor_unit_control(actor_index);
			}
		}
	}

#ifdef DEBUG
	actor_debug_postupdate();
#endif

	return;
}

long actor_create_for_unit(
	boolean swarm,
	long unit_index,
	long actor_variant_definition_index,
	long encounter_index,
	short squad_index,
	boolean allow_addition_to_other_squads,
	long disallow_actor_index,
	boolean initially_braindead,
	short initial_state,
	short default_state,
	short initial_command_list_index,
	short noncombat_sequence_id)
{
	long actor_index = NONE;

	if (unit_index != NONE && actor_variant_definition_index != NONE)
	{
		if (swarm)
		{
			struct encounter_actor_iterator iterator;
			struct actor_datum *actor;

			encounter_actor_iterator_new(&iterator, encounter_index);

			while (actor = encounter_actor_iterator_next(&iterator))
			{
				if (actor->meta.swarm && iterator.index != disallow_actor_index && actor->meta.swarm_unit_count < 16 &&
					actor->meta.variant_definition_index == actor_variant_definition_index &&
					(allow_addition_to_other_squads || actor->meta.squad_index == squad_index))
				{
					actor_index = iterator.index;
					break;
				}
			}
		}
		else
		{
			struct unit_datum *unit = unit_try_and_get(unit_index);

			if (unit && TEST_FLAG(unit->object.damage_flags, 2))
			{
				return NONE;
			}
		}

		if (actor_index == NONE)
		{
			actor_index = actor_new(actor_variant_definition_index);

			if (actor_index != NONE)
			{
				struct actor_datum *actor = actor_get(actor_index);

				if (encounter_index == NONE)
				{
					encounterless_attach_actor(actor_index);
				}
				else
				{
					struct encounter_datum *encounter = encounter_get(encounter_index);

					if (!(encounter_index & 0xffff0000))
					{
						encounter_index = BUILD_DATUM_INDEX(encounter->identifier, encounter_index & 0xffff);
					}

					encounter_attach_actor(actor_index, encounter_index, squad_index, FALSE);
				}

				if (initially_braindead)
				{
					actor->state.mode = 0;

					if (actor->meta.active)
					{
						actor_set_dormant(actor_index, FALSE);
					}
				}
				else
				{
					actor->state.mode = 2;
				}

				actor->state.initial_state = initial_state;
				actor->state.default_state = default_state;

				if (default_state == NONE || default_state == 0)
				{
					actor->state.default_state = actor_action_get_default_state(initial_state);
				}

				actor->state.command_list_immediate = FALSE;
				actor->state.command_list_delay_timer = 2;
				actor->state.command_list_index = initial_command_list_index;
				actor->state.noncombat_sequence_id = noncombat_sequence_id;

				if (actor->meta.swarm != actor_type_get_swarm(actor->meta.type))
				{
#ifdef DEBUG
					error(_error_silent, "%s actor variant %s cannot have type %s (swarm flag does not match)",
						actor->meta.swarm ? "swarm" : "individual",
						tag_name_strip_path(tag_get_name(actor_variant_definition_index)),
						actor_type_get_name(actor->meta.type));
#endif
					actor_delete(actor_index, FALSE);

					return NONE;
				}
			}
			else
			{
				return NONE;
			}
		}

		if (swarm)
		{
			if (!actor_swarm_attach_unit(actor_index, unit_index))
			{
				if (actor_get(actor_index)->meta.swarm_unit_count == 0)
				{
					actor_delete(actor_index, FALSE);
					actor_index = NONE;
				}
			}
		}
		else
		{
			actor_attach_unit(actor_index, unit_index);
		}

		actor_verify_activation(actor_index);
	}

	return actor_index;
}

long actor_place(
	long actor_variant_definition_index,
	long encounter_index,
	long squad_index,
	struct actor_starting_location_definition *starting_location,
	boolean use_major_upgrade,
	short team_index)
{
	struct actor_variant_definition *variant;
	struct actor_definition *actor_definition;
	struct object_placement_data data;
	long unit_index;
	long actor_index = NONE;

	match_assert(THIS_FILE, 603, starting_location);
	objects_garbage_collection();
	variant = actor_variant_definition_get(actor_variant_definition_index);

	if (use_major_upgrade)
	{
		actor_variant_definition_index = variant->major_upgrade_reference.index;
		match_assert(THIS_FILE, 613, actor_variant_definition_index != NONE);
		variant = actor_variant_definition_get(actor_variant_definition_index);
	}

	actor_definition = actor_definition_get(variant->actor_reference.index);

	object_placement_data_new(&data, variant->unit_reference.index, NONE);
	data.position = starting_location->position;
	vector3d_from_angle(&data.forward, starting_location->facing);
	data.variant_number = team_index;
	unit_index = object_new(&data);

	if (unit_index == NONE)
	{
#ifdef DEBUG
		char buffer[256];

		if (encounter_index == NONE)
		{
			csstrcpy(buffer, "<encounterless>");
		}
		else
		{
			ai_index_to_string(AI_INDEX_NEW(_ai_index_squad, squad_index, encounter_index), global_scenario_get(), buffer,
				sizeof(buffer));
		}

		error(_error_silent, "WARNING: cannot create unit for actor %s %s",
			tag_name_strip_path(tag_get_name(actor_variant_definition_index)), buffer);
#endif
	}
	else
	{
		struct encounter_definition *encounter = NULL;
		struct squad_definition *squad = NULL;
		boolean swarm;
		boolean initially_braindead;
		short initial_state;
		short default_state;

		if (encounter_index != NONE)
		{
			encounter = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
				DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);

			if (encounter)
			{
				squad = TAG_BLOCK_GET_ELEMENT(&encounter->squads, squad_index, struct squad_definition);
			}
		}

		swarm = TEST_FLAG(actor_definition->flags, _actor_definition_swarm_actor_bit);
		initially_braindead = FALSE;
		initial_state = 0;
		default_state = 0;
		actor_customize_unit(actor_variant_definition_index, unit_index);

		if (encounter_index != NONE)
		{
			encounter = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
				DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
			squad = TAG_BLOCK_GET_ELEMENT(&encounter->squads, squad_index, struct squad_definition);
			initially_braindead = TEST_FLAG(encounter->flags, 4);
			initial_state = squad->initial_state;
			default_state = squad->default_state;
		}

		if (starting_location->initial_state > 0)
		{
			initial_state = starting_location->initial_state;
		}

		if (starting_location->default_state > 0)
		{
			default_state = starting_location->default_state;
		}

		actor_index = actor_create_for_unit(swarm, unit_index, actor_variant_definition_index, encounter_index,
			(short)squad_index, FALSE, NONE, initially_braindead, initial_state, default_state,
			starting_location->command_list_index, starting_location->sequence_id);

		if (actor_index == NONE)
		{
#ifdef DEBUG
			char buffer[256];

			if (encounter_index == NONE)
			{
				csstrcpy(buffer, "<encounterless>");
			}
			else
			{
				ai_index_to_string(AI_INDEX_NEW(_ai_index_squad, squad_index, encounter_index), global_scenario_get(),
					buffer, sizeof(buffer));
			}

			error(_error_silent, "WARNING: cannot create actor %s %s",
				tag_name_strip_path(tag_get_name(actor_variant_definition_index)), buffer);
#endif
			object_delete(unit_index);
		}
		else
		{
			actor_verify_activation(actor_index);
		}
	}

	return actor_index;
}

short actors_spawn_from_unit(
	long unit_index,
	long character_definition_index,
	short count,
	real velocity)
{
	short spawned_count = 0;

	if (character_definition_index != NONE && count > 0)
	{
		struct unit_datum *unit = unit_get(unit_index);
		long actor_index = unit->unit.swarm_actor_index != NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;
		short encounter_index;
		short squad_index;

		if (actor_index != NONE)
		{
			struct actor_datum *actor = actor_get(unit->unit.actor_index);

			encounter_index = (short)actor->meta.encounter_index;
			squad_index = actor->meta.squad_index;
		}
		else
		{
			encounter_index = unit->unit.fake_encounter_index;
			squad_index = unit->unit.fake_squad_index;
		}

		if (encounter_index != NONE && squad_index != NONE)
		{
			struct actor_variant_definition *variant = actor_variant_definition_get(character_definition_index);
			struct actor_definition *actor_definition = actor_definition_get(variant->actor_reference.index);
			short i;

			for (i = 0; i < count; i++)
			{
				real angle = real_seed_random_range(get_global_random_seed_address(), 0.0f, 2.0f * _pi);
				struct object_placement_data data;
				real_point3d position;
				long new_unit_index;

				object_placement_data_new(&data, variant->unit_reference.index, NONE);
				vector3d_from_angle(&data.forward, angle);
				object_get_origin(unit_index, &data.position);
				data.position.z += 0.3f;
				point_from_line3d(&data.position, &data.forward, 0.3f, &data.position);
				new_unit_index = object_new(&data);

				if (new_unit_index != NONE)
				{
					struct unit_datum *new_unit = unit_get(new_unit_index);
					long new_actor_index;

					if (new_unit->object.type == 0)
					{
						biped_fix_position(new_unit_index, NONE, &data.position, NULL, 1.0f, TRUE, FALSE, FALSE);
					}

					actor_customize_unit(character_definition_index, new_unit_index);
					new_actor_index = actor_create_for_unit(
						TEST_FLAG(actor_definition->flags, _actor_definition_swarm_actor_bit), new_unit_index,
						character_definition_index, encounter_index, squad_index, FALSE, NONE, FALSE, 2, 0, NONE, 0);

					if (new_actor_index == NONE)
					{
#ifdef DEBUG
						error(_error_silent, "WARNING: cannot create actor to be spawned from unit");
#endif
						object_delete(new_unit_index);
					}
					else
					{
						actor_verify_activation(new_actor_index);

						if (velocity > 0.0f)
						{
							real horizontal_scale = real_seed_random_range(get_global_random_seed_address(), 0.5f, 1.0f);
							real vertical_scale = real_seed_random_range(get_global_random_seed_address(), 0.8f, 1.5f);
							real_vector3d acceleration;

							acceleration.i = data.forward.i * horizontal_scale;
							acceleration.j = data.forward.j * horizontal_scale;
							acceleration.k = vertical_scale;
							scale_vector3d(&acceleration, velocity, &acceleration);

							if (new_unit->object.type == 0)
							{
								biped_accelerate(new_unit_index, &acceleration);
							}
						}

						spawned_count++;
					}
				}
			}
		}
	}

	return spawned_count;
}

void actors_update(
	void)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;

	ai_globals->last_highest_service_timer = ai_globals->current_highest_service_timer;
	ai_globals->current_highest_service_timer = 0;
	ai_globals->time_given_this_frame = FALSE;

	actor_iterator_new(&iterator, TRUE);

	while (actor = actor_iterator_next(&iterator))
	{
		if (actor->meta.erase_next_tick)
		{
			actor_erase(iterator.index, FALSE);
		}
		else if (actor->state.mode > 0)
		{
			actor_update(iterator.index);
		}
	}

	return;
}
