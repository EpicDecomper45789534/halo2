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
void weapon_magazine_set_state(long weapon_index, short magazine_index, short magazine_state);

/* ---------- globals */

static profile_section weapon_update_section = { "weapon_update", NONE, true };

/* ---------- code */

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
