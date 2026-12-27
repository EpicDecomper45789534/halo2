#include "mcc/vista.h"

/* ---------- headers */

#include "animations/animation_definitions.h"
#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/ai.h"
#include "ai/event_handling.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/equipment.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapon_scenario_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\items\\weapons.cpp"

enum
{
	/* everything but the user's busy flag */
	k_weapon_control_waking_flags = MASK(k_weapon_control_flags_count) & ~FLAG(_weapon_control_user_busy_bit)
};

static real const k_weapon_locking_time = 0.5f;

/* ---------- prototypes */

bool weapon_owner_submit_reload_action(long weapon_index, short magazine_index);
string_id weapon_barrel_get_marker_name(long weapon_index, long barrel_index);
#ifdef DEBUG
weapon_barrel *weapon_barrel_get(weapon_datum *weapon, short barrel_index);
weapon_trigger *weapon_trigger_get(weapon_datum *weapon, short trigger_index);
weapon_magazine *weapon_magazine_get(weapon_datum *weapon, short magazine_index);
#else
#define weapon_barrel_get(w, barrel_index) (&(w)->weapon.barrels[barrel_index])
#define weapon_trigger_get(w, trigger_index) (&(w)->weapon.triggers[trigger_index])
#define weapon_magazine_get(w, magazine_index) (&(w)->weapon.magazines[magazine_index])
#endif
long weapon_get_effect_object_index(long weapon_index);
void weapon_magazine_finish_reload(long weapon_index, short magazine_index, bool interrupted);
void weapon_barrel_clear_empty_click_bit(long weapon_index, short barrel_index);
long weapon_effect_new(long weapon_index, long effect_index, long effect_definition_index, real effect_scale, real effect_error);
void weapon_trigger_recover(long weapon_index, short trigger_index, bool clear_firing_flags);
static void weapon_trigger_idle(long weapon_index, short trigger_index);
void weapon_trigger_begin_tracking(long weapon_index, short trigger_index);
void weapon_trigger_begin_safe_tracking(long weapon_index, short trigger_index);
void weapon_trigger_begin_locked(long weapon_index, short trigger_index);
void weapon_trigger_begin_locking(long weapon_index, short trigger_index);
static void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer);
void weapon_reset(long weapon_index);
bool weapon_set_state(long weapon_index, long new_state, bool immediate);
void weapon_magazine_set_state(long weapon_index, short magazine_index, short magazine_state);

/* ---------- globals */

static profile_section weapon_update_section = { "weapon_update", NONE, true };

/* ---------- code */

bool weapon_owner_submit_reload_action(long weapon_index, short magazine_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	bool reloading = false;

	if (owner_unit_index != NONE)
	{
		bool primary_weapon = weapon_index == unit_get_current_primary_weapon(owner_unit_index);
		bool secondary_weapon = weapon_index == unit_get_current_secondary_weapon(owner_unit_index);

		if (primary_weapon || secondary_weapon)
		{
			if (magazine_index == _weapon_magazine_primary)
			{
				reloading = unit_action_submit(owner_unit_index, primary_weapon ? _unit_action_primary_weapon_primary_reload : _unit_action_secondary_weapon_primary_reload);
			}
			else if (magazine_index == _weapon_magazine_secondary)
			{
				reloading = unit_action_submit(owner_unit_index, primary_weapon ? _unit_action_primary_weapon_secondary_reload : _unit_action_secondary_weapon_secondary_reload);
			}
		}
	}

	return reloading;
}

void weapon_unready(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	weapon->weapon.control_flags.clear();
	weapon_reset(weapon_index);
}

bool weapon_stop_put_away(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool stopped_put_away = false;

	if (weapon->weapon.state == _weapon_state_put_away)
	{
		weapon_set_state(weapon_index, _weapon_state_idle, true);
		stopped_put_away = true;
	}

	return stopped_put_away;
}

long weapon_get_rounds_loaded(long weapon_index, long magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);

	return magazine->rounds_loaded;
}

long weapon_get_rounds_inventory(long weapon_index, long magazine_index, bool this_weapon_only);

long weapon_get_rounds_total(long weapon_index, long magazine_index, bool this_weapon_only)
{
	return weapon_get_rounds_loaded(weapon_index, magazine_index) + weapon_get_rounds_inventory(weapon_index, magazine_index, this_weapon_only);
}

bool weapon_is_controlled_by_player(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool controlled_by_player = false;

	if (weapon->item.flags.test(_item_belongs_to_player_bit))
	{
		controlled_by_player = true;
	}
	else if (weapon->object.parent_object_index != NONE)
	{
		object_datum *parent = object_get(weapon->object.parent_object_index);

		if (parent->object.object_identifier.get_type() == _object_type_vehicle)
		{
			unit_datum *vehicle = (unit_datum *)parent;

			if (vehicle->unit.weapon_control_unit_index != NONE)
			{
				unit_datum *gunner = unit_get(vehicle->unit.weapon_control_unit_index);

				if (gunner->unit.player_index != NONE)
				{
					controlled_by_player = true;
				}
			}
		}
	}

	return controlled_by_player;
}

void weapon_set_power(long weapon_index, real power)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	if (power != weapon->weapon.desired_power)
	{
		weapon->weapon.flags.set(_weapon_power_changing_bit, false);
	}

	weapon->weapon.desired_power = power;
	object_wake(weapon_index);
}

bool weapon_useful(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool useful = true;

	if (weapon->weapon.age >= 1.0f)
	{
		useful = false;
	}

	return useful;
}

bool weapon_overcharged(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_state_charging
		|| weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_state_charged;
}

bool weapon_is_dual_wielded(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool dual_wielded = false;

	if (weapon->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(weapon->object.parent_object_index);

		if (FLAG(parent_object->object.object_identifier.get_type()) & _object_mask_unit)
		{
			dual_wielded = unit_is_dual_wielding(weapon->object.parent_object_index)
				&& (weapon_index == unit_get_current_primary_weapon(weapon->object.parent_object_index)
					|| weapon_index == unit_get_current_secondary_weapon(weapon->object.parent_object_index));
		}
	}

	return dual_wielded;
}

bool weapon_get_trigger_position(long weapon_index, short barrel_index, real_point3d *gun_position)
{
	bool result = false;
	long weapon_object_index = weapon_get_effect_object_index(weapon_index);
	object_marker markers[MAXIMUM_MARKERS_PER_OBJECT];
	short marker_count;
	string_id barrel_marker_name = weapon_barrel_get_marker_name(weapon_index, barrel_index);

	match_assert(THIS_FILE, 3751, (barrel_index >= 0) && (barrel_index < k_weapon_barrel_count));
	match_assert(THIS_FILE, 3752, gun_position);

	marker_count = object_get_markers_by_string_id(weapon_object_index, barrel_marker_name, markers, NUMBEROF(markers));

	if (marker_count > 0)
	{
		*gun_position = *global_origin3d;

		for (short index = 0; index < marker_count; index++)
		{
			add_vectors3d((real_vector3d const *)&markers[index].matrix.position, (real_vector3d const *)gun_position, (real_vector3d *)gun_position);
		}

		scale_vector3d((real_vector3d const *)gun_position, 1.0f / marker_count, (real_vector3d *)gun_position);
		result = true;
	}

	return result;
}

bool weapon_action_can_be_interrupted(long weapon_index)
{
	match_assert(THIS_FILE, 3779, weapon_index!=NONE);

	weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.state_timer <= 0;
}

bool weapon_is_busy(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool busy = false;

	if (weapon->weapon.control_flags.test(_weapon_control_user_busy_bit)
		|| weapon->weapon.state_timer > 0
		|| weapon->weapon.flags.test(_weapon_overheated_bit))
	{
		busy = true;
	}

	return busy;
}

long weapon_get_owner_unit_index(long weapon_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	long owner_unit_index = NONE;

	if (weapon->item.flags.test(_item_in_unit_inventory_bit))
	{
		owner_unit_index = weapon->item.inventory_unit_index;
	}

	return owner_unit_index;
}

long weapon_get_effect_object_index(long weapon_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
	long effect_object_index = weapon_index;

	if ((object_is_hidden_non_recursive(weapon_index) || match_assert_return(THIS_FILE, 3974, weapon_definition)->object.model.index == NONE)
		&& weapon->object.parent_object_index != NONE)
	{
		effect_object_index = weapon->object.parent_object_index;
	}

	return effect_object_index;
}

long weapon_get_owner_unit_inventory_index(long weapon_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long owner_unit_inventory_index = NONE;

	if (owner_unit_index != NONE)
	{
		unit_datum const *unit = unit_get(owner_unit_index);
		long test_inventory_index;

		for (test_inventory_index = 0; test_inventory_index < MAXIMUM_WEAPONS_PER_UNIT; test_inventory_index++)
		{
			if (unit->unit.weapon_object_indices[test_inventory_index] == weapon_index)
			{
				owner_unit_inventory_index = test_inventory_index;
				break;
			}
		}

		match_assert(THIS_FILE, 4018, owner_unit_inventory_index!=NONE);
	}

	return owner_unit_inventory_index;
}

bool weapon_magazine_starting_continuous_reload(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine const *magazine = weapon_magazine_get(weapon, magazine_index);

	return magazine->state == _magazine_reloading_continuous_starting;
}

void weapon_magazine_finish_reload(long weapon_index, short magazine_index, bool interrupted)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine const *magazine = weapon_magazine_get(weapon, magazine_index);

	if (!interrupted && magazine->state == _magazine_reloading_continuous_underway)
	{
		weapon_send_message_to_unit(weapon_index, _unit_message_weapon_reload_continuous_exit);
	}
	else if (interrupted || magazine->state != _magazine_reloading_continuous_ending)
	{
		weapon_send_message_to_unit(weapon_index, _unit_message_weapon_idle);
	}

	weapon_magazine_set_state(weapon_index, magazine_index, _magazine_unchambered);
}

static void weapon_trigger_idle(long weapon_index, short trigger_index)
{
	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_idle, 0);
}

void weapon_barrel_clear_empty_click_bit(long weapon_index, short barrel_index)
{
	if (barrel_index >= 0 && barrel_index < k_barrels_per_weapon_datum)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

		if (barrel->state != _barrel_state_firing)
		{
			SET_BIT(barrel->flags, _weapon_barrel_did_empty_click_bit, false);
		}
	}
}

long weapon_effect_new(long weapon_index, long effect_index, long effect_definition_index, real effect_scale, real effect_error)
{
	long result_index = NONE;

	if (effect_definition_index != NONE)
	{
		long effect_object_index = weapon_get_effect_object_index(weapon_index);
		long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

		switch (tag_get_group_tag(effect_definition_index))
		{
		case EFFECT_DEFINITION_TAG:
			result_index = effect_index;
			if (!effect_ping(effect_index, effect_definition_index))
			{
				result_index = effect_new_from_object(effect_definition_index, NULL, effect_object_index, effect_scale, effect_error, NULL, NULL);
			}
			break;

		case SOUND_DEFINITION_TAG:
			object_impulse_sound_new(owner_unit_index, effect_definition_index, NONE, global_origin3d, global_forward3d, effect_scale);
			break;

		default:
			match_halt(THIS_FILE, 5627);
		}
	}

	return result_index;
}

void weapon_trigger_recover(long weapon_index, short trigger_index, bool clear_firing_flags)
{
	weapon_trigger_idle(weapon_index, trigger_index);

	if (clear_firing_flags)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

		SET_BIT(trigger->flags, _weapon_trigger_did_primary_autofire_action_bit, false);
		SET_BIT(trigger->flags, _weapon_trigger_did_secondary_autofire_action_bit, false);
	}
}

void weapon_trigger_begin_tracking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_tracking, 0);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

void weapon_trigger_begin_safe_tracking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_safe_tracking, 0);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

void weapon_trigger_begin_locked(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long locked_ticks = game_tick_rate();

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_locked, (short)locked_ticks);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

void weapon_trigger_begin_locking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long locking_ticks = game_seconds_to_ticks_round(k_weapon_locking_time);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_locking, (short)locking_ticks);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

static void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 5988, trigger_index>=0 && trigger_index<k_triggers_per_weapon_datum);
	match_assert(THIS_FILE, 5321, new_state>=0 && new_state<k_trigger_state_count);

	weapon->weapon.triggers[trigger_index].state = (char)new_state;
	weapon->weapon.triggers[trigger_index].state_timer = new_state_timer;
}

void emulated_first_person_animation_callback(long user_param, real frame, s_animation_key_event const *key_event)
{
	match_assert(THIS_FILE, 7239, key_event);
	match_assert(THIS_FILE, 7240, user_param!= NONE);

	long weapon_index = user_param;

	if (key_event->type == _animation_event_sound_trigger && key_event->sound_or_effect_index != NONE)
	{
		object_marker marker;

		if (key_event->marker_name == _string_id_invalid ||
			key_event->marker_name == _string_id_unused ||
			object_get_markers_by_string_id(weapon_index, key_event->marker_name, &marker, 1) < 1)
		{
			marker.node_index = 0;
			marker.node_matrix.position = *global_origin3d;
			marker.node_matrix.forward = *global_forward3d;
		}

		object_impulse_sound_new(weapon_index, key_event->sound_or_effect_index, marker.node_index, &marker.node_matrix.position, &marker.node_matrix.forward, 1.0f);
	}
}

void weapon_send_message_to_unit(long weapon_index, e_unit_messages unit_message);
