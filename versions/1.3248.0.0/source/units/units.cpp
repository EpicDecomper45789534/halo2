#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h" /* only for the number of its declarations: it decides the registers in some functions */
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "devices/device_machines.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "effects/player_effects.h"
#include "game/aim_assist.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/player_control.h"
#include "game/player_training.h"
#include "game/players.h"
#include "items/equipment.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_constants.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "test/web_functions.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/lipsync_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/unit_internal.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\units.cpp"

static real const k_fire_timer_length = 0.3f;
static real const k_unit_dead_garbage_time = 10.0f;
static real const k_maximum_tossed_item_speed = 4.0f;
static real const k_melee_suppression_time = 0.5f;
static real const k_active_camo_frequency_modulator = 0.0f;
static real const k_active_camo_frequency_modulator_bias = 0.25f;

/* In the order of the player information of the game globals. */
enum
{
	_active_camouflage_sound_on = 0,
	_active_camouflage_sound_off,
	_active_camouflage_sound_error,
	_active_camouflage_sound_ready,
	_active_camouflage_sound_flashlight_on,
	_active_camouflage_sound_flashlight_off,
	_active_camouflage_sound_ice_cream,
	k_number_of_active_camouflage_sounds
};

enum
{
	k_unit_vehicle_enter_animation_count = 5
};

enum
{
	k_maximum_seats_per_unit = 64
};

/* unit_update_driver_and_gunner first looks for those who sit in a seat, then for those who are boarding one. */
enum
{
	_control_pass_seated = 0,
	_control_pass_boarding,
	k_control_pass_count
};

/* The melee attack of a player tests a grid of vectors, this many to each side of the center. */
#define PLAYER_MELEE_VECTORS_PER_SIDE 2

#define MAXIMUM_RUN_BLINDLY_ANGLE (45.0f * k_degrees_to_radians)
#define MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY (360.0f * k_degrees_to_radians)
#define MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY / 10.0f)
#define RUN_BLINDLY_BOUNDS_FRACTION 0.3f

/* Kills that are further apart than this, in seconds, do not belong to the same spree. */
#define MAXIMUM_KILLING_SPREE_INTERVAL 4.0f

/* Damage that accelerates at least this much throws the dead through the air. */
#define MINIMUM_FLYING_DEATH_ACCELERATION 10.0f

/* What damage leaves of an active camouflage that is still switched on. */
#define MINIMUM_ACTIVE_CAMOUFLAGE 0.05f

/* ---------- macros */

/* the control flags from the trigger of the primary weapon up */
#define k_unit_control_weapon_flags ((FLAG_64(k_unit_control_flags_count) - 1) & ~(FLAG_64(_unit_control_primary_weapon_primary_trigger_bit) - 1))

#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- types */

struct euler_axis_plan;
struct starting_weapon_info;

struct euler_axis_plan
{
	bool stopped;
	real initial_p;
	real initial_v;
	real accel_a;
	real accel_t;
	real coast_t;
	real decel_a;
	real decel_t;
};

/* ---------- prototypes */

bool unit_vectors_are_valid(long unit_index);
short unit_arbiter_active_camouflage_duration(void);
void unit_update_vision_mode(long unit_index);
void unit_arbiter_set_active_camouflage(long unit_index, bool active);
void unit_arbiter_active_camouflage_play_sound(long unit_index, short sound_index);
void unit_consider_nearby_seats(long unit_index, long parent_unit_index, long *best_unit_index, short *best_seat_index, short *best_seat_type, real *best_seat_distance, bool *best_seat_driver);
static bool units_debug_can_select_unit(long unit_index);
void unit_delete_all_weapons_internal(long unit_index);
long unit_get_weapon(unit_datum *unit, short inventory_index);
void unit_inventory_set_weapon_index(long unit_index, short inventory_index, long weapon_index, e_unit_drop_type drop_type);
void unit_update_predicted_vehicle(long unit_index);
void unit_update_predicted_controller(long unit_index);

/* ---------- globals */

bool debug_objects_unit_camera = false;
bool debug_objects_unit_acceleration = false;
bool debug_objects_unit_emotion = false;
bool debug_objects_unit_lipsync_verbose = false;
bool debug_objects_unit_lipsync = false;
bool debug_objects_unit_state = false;
bool debug_objects_unit_firing = false;
bool debug_objects_unit_mouth_apeture = false;
bool debug_objects_unit_seats = false;
bool debug_objects_unit_vectors = false;
bool debug_boarding_force_enemy = false;
bool debug_player_melee_attack = false;
bool debug_damage_taken = false;
bool debug_unit_illumination = false;
bool debug_unit_animations = false;
bool debug_unit_all_animations = false;
real debug_unit_active_camo_frequency_modulator = k_active_camo_frequency_modulator;
real debug_unit_active_camo_frequency_modulator_bias = k_active_camo_frequency_modulator_bias;

static string_id unit_vehicle_enter_animation_names[k_unit_vehicle_enter_animation_count] =
{
	_string_id_enter,
	_string_id_enter_a,
	_string_id_enter_b,
	_string_id_enter_c,
	_string_id_enter_d
};

static profile_section unit_fix_position_section = { "unit_fix_position", NONE, true };
static profile_section unit_update_section = { "unit_update", NONE, true };

static profile_section unit_damage_aftermath = { "unit_damage_aftermath", NONE, true };

static profile_section profile_section_unit_died = { "unit_died", NONE, true };
static profile_section profile_section_unit_detach_from_parent = { "unit_detach_from_parent", NONE, true };

/* ---------- code */

#ifdef DEBUG
void unit_verify_vectors(long unit_index, char const *debugstring)
{
	if (!unit_vectors_are_valid(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);

		error(_error_silent, "**** unit_verify_vectors: problems with %s at location %s", object_describe(unit_index), debugstring);
		error(_error_silent, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f",
			unit->object.relative_position.x, unit->object.relative_position.y, unit->object.relative_position.z,
			unit->object.forward.i, unit->object.forward.j, unit->object.forward.k,
			unit->object.up.i, unit->object.up.j, unit->object.up.k);
		error(_error_silent, "  desired facing %f %f %f, aiming %f %f %f, looking %f %f %f",
			unit->unit.desired_facing_vector.i, unit->unit.desired_facing_vector.j, unit->unit.desired_facing_vector.k,
			unit->unit.desired_aiming_vector.i, unit->unit.desired_aiming_vector.j, unit->unit.desired_aiming_vector.k,
			unit->unit.desired_looking_vector.i, unit->unit.desired_looking_vector.j, unit->unit.desired_looking_vector.k);
		error(_error_silent, "  aiming vector %f %f %f velocity %f %f %f",
			unit->unit.aiming_vector.i, unit->unit.aiming_vector.j, unit->unit.aiming_vector.k,
			unit->unit.aiming_velocity.i, unit->unit.aiming_velocity.j, unit->unit.aiming_velocity.k);
		error(_error_silent, "  looking vector %f %f %f velocity %f %f %f",
			unit->unit.looking_vector.i, unit->unit.looking_vector.j, unit->unit.looking_vector.k,
			unit->unit.looking_velocity.i, unit->unit.looking_velocity.j, unit->unit.looking_velocity.k);
		error(_error_silent, "  warning, hex dump follows...");
		error(_error_silent, "  object: pos %08X %08X %08X, fwd %08X %08X %08X, up %08X %08X %08X",
			*(long *)&unit->object.relative_position.x, *(long *)&unit->object.relative_position.y, *(long *)&unit->object.relative_position.z,
			*(long *)&unit->object.forward.i, *(long *)&unit->object.forward.j, *(long *)&unit->object.forward.k,
			*(long *)&unit->object.up.i, *(long *)&unit->object.up.j, *(long *)&unit->object.up.k);
		error(_error_silent, "  desired facing %08X %08X %08X, aiming %08X %08X %08X, looking %08X %08X %08X",
			*(long *)&unit->unit.desired_facing_vector.i, *(long *)&unit->unit.desired_facing_vector.j, *(long *)&unit->unit.desired_facing_vector.k,
			*(long *)&unit->unit.desired_aiming_vector.i, *(long *)&unit->unit.desired_aiming_vector.j, *(long *)&unit->unit.desired_aiming_vector.k,
			*(long *)&unit->unit.desired_looking_vector.i, *(long *)&unit->unit.desired_looking_vector.j, *(long *)&unit->unit.desired_looking_vector.k);
		error(_error_silent, "  aiming vector %08X %08X %08X velocity %08X %08X %08X",
			*(long *)&unit->unit.aiming_vector.i, *(long *)&unit->unit.aiming_vector.j, *(long *)&unit->unit.aiming_vector.k,
			*(long *)&unit->unit.aiming_velocity.i, *(long *)&unit->unit.aiming_velocity.j, *(long *)&unit->unit.aiming_velocity.k);
		error(_error_silent, "  looking vector %08X %08X %08X velocity %08X %08X %08X",
			*(long *)&unit->unit.looking_vector.i, *(long *)&unit->unit.looking_vector.j, *(long *)&unit->unit.looking_vector.k,
			*(long *)&unit->unit.looking_velocity.i, *(long *)&unit->unit.looking_velocity.j, *(long *)&unit->unit.looking_velocity.k);

		match_vassert(THIS_FILE, 642, unit_vectors_are_valid(unit_index), "unit_verify_vectors FAILURE, see above for details");
	}
}
#endif

__declspec(noinline) bool unit_vectors_are_valid(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool valid = true;

	valid = valid && valid_real_normal3d(&unit->unit.desired_facing_vector);
	valid = valid && valid_real_normal3d(&unit->unit.desired_aiming_vector);
	valid = valid && valid_real_normal3d(&unit->unit.desired_looking_vector);
	valid = valid && valid_real_vector3d_axes2(&unit->object.forward, &unit->object.up);
	valid = valid && valid_real_normal3d(&unit->unit.aiming_vector);
	valid = valid && valid_real_normal3d(&unit->unit.looking_vector);

	return valid;
}

short unit_arbiter_active_camouflage_duration(void)
{
	real scale = 1.0f;

	switch (game_difficulty_level_get())
	{
	case _campaign_difficulty_level_hard:
		scale = 0.75f;
		break;
	case _campaign_difficulty_level_impossible:
		scale = 0.5f;
		break;
	}

	return (short)game_seconds_to_ticks_round(scale * 8.0f);
}

real unit_arbiter_active_camouflage_meter(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	switch (unit->unit.arbiter_active_camouflage_state)
	{
	case _arbiter_active_camouflage_active:
		return 1.0f - (real)unit->unit.arbiter_active_camouflage_timer / unit_arbiter_active_camouflage_duration();
	case _arbiter_active_camouflage_recharging:
		return (real)unit->unit.arbiter_active_camouflage_timer / game_seconds_to_ticks_round(10.0f);
	}

	return 0.0f;
}

bool unit_post_update(long unit_index, unit_animation_control_data const *control_data)
{
	bool awake = false;

	awake |= unit_action_update(unit_index);
	awake |= unit_animation_update(unit_index, control_data);

	return awake;
}

long unit_get_ultimate_weapon_control_unit_index(long unit_index)
{
	long weapon_control_unit_index = NONE;
	unit_datum *unit = NULL;

	match_assert(THIS_FILE, 2571, unit_index != NONE);

	unit = unit_get(unit_index);
	while (unit->unit.weapon_control_unit_index != NONE)
	{
		weapon_control_unit_index = unit->unit.weapon_control_unit_index;
		unit = unit_get(unit->unit.weapon_control_unit_index);
	}

	return weapon_control_unit_index;
}

long unit_get_ultimate_motion_control_unit_index(long unit_index)
{
	long motion_control_unit_index = NONE;
	unit_datum *unit = NULL;

	match_assert(THIS_FILE, 2590, unit_index != NONE);

	unit = unit_get(unit_index);
	/* The original tests the unit that controls the weapon here. */
	while (unit->unit.weapon_control_unit_index != NONE)
	{
		motion_control_unit_index = unit->unit.motion_control_unit_index;
		unit = unit_get(unit->unit.motion_control_unit_index);
	}

	return motion_control_unit_index;
}

short unit_get_zoom_level(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.current_zoom_level;
}

long unit_seat_get_occupant(long unit_index, short seat_index)
{
	long result = NONE;
	unit_datum const *parent_unit = unit_get(unit_index);
	long child_object_index = parent_unit->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_datum const *child_object = object_get(child_object_index);

		if (TEST_MASK(FLAG(child_object->object.object_identifier.get_type()), _object_mask_unit))
		{
			unit_datum const *child_unit = (unit_datum const *)child_object;

			if (child_unit->unit.parent_seat_index == seat_index)
			{
				result = child_object_index;
				break;
			}
		}

		child_object_index = child_object->object.next_object_index;
	}

	return child_object_index;
}

bool unit_set_seat(long unit_index, string_id name)
{
	bool result = false;

	if (unit_animation_set_seat_and_state(unit_index, name, _string_id_current, 0.0f, FLAG(_allow_default_state_bit)))
	{
		result = true;
	}

	return result;
}

void unit_get_head_position(long unit_index, real_point3d *head_position)
{
	object_marker head_marker;

	object_get_markers_by_string_id(unit_index, _string_id_head, &head_marker, 1);
	*head_position = head_marker.matrix.position;
}

void unit_get_aiming_vector(long unit_index, real_vector3d *aiming_vector)
{
	*aiming_vector = unit_get(unit_index)->unit.aiming_vector;
}

void unit_get_looking_vector(long unit_index, real_vector3d *looking_vector)
{
	*looking_vector = unit_get(unit_index)->unit.looking_vector;
}

long unit_get_current_backpack_weapon(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	long backpack_weapon_index = NONE;
	long weapon_num;

	for (weapon_num = 0; weapon_num < k_maximum_weapons_per_unit; weapon_num++)
	{
		if (weapon_num != unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] &&
			weapon_num != unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] &&
			unit->unit.weapon_object_indices[weapon_num] != NONE)
		{
			backpack_weapon_index = unit->unit.weapon_object_indices[weapon_num];
			break;
		}
	}

	return backpack_weapon_index;
}

static bool units_debug_can_select_unit(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool can_select = false;

	if (unit->unit.player_index == NONE &&
		!unit->object.damage_flags.test(_object_dead_bit) &&
		!unit->object.flags.test(_object_created_with_parent_bit))
	{
		can_select = true;
	}

	return can_select;
}

bool unit_can_see_point(long unit_index, real_point3d const *point, real theta)
{
	bool visible = false;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		real_point3d head_position;
		real_vector3d unit_to_point;

		unit_get_head_position(unit_index, &head_position);
		vector_from_points3d(&head_position, point, &unit_to_point);
		normalize3d(&unit_to_point);

		if (dot_product3d(&unit_to_point, &unit->unit.looking_vector) > cosine(theta))
		{
			visible = true;
		}
	}

	return visible;
}

bool unit_driven_by_ai(long unit_index)
{
	unit_datum *driver_unit = unit_get(unit_index);

	if (driver_unit->unit.motion_control_unit_index != NONE)
	{
		driver_unit = unit_get(driver_unit->unit.motion_control_unit_index);
	}

	return driver_unit->unit.actor_index != NONE;
}

bool unit_gunned_by_ai(long unit_index)
{
	unit_datum *gunner_unit = unit_get(unit_index);

	if (gunner_unit->unit.weapon_control_unit_index != NONE)
	{
		gunner_unit = unit_get(gunner_unit->unit.weapon_control_unit_index);
	}

	return gunner_unit->unit.actor_index != NONE;
}

bool unit_is_hard_pinging(long unit_index)
{
	bool is_hard_pinging = false;

	if (unit_animation_get_state(unit_index) == _string_id_h_ping)
	{
		is_hard_pinging = true;
	}

	return is_hard_pinging;
}

bool unit_is_dying(long unit_index)
{
	string_id unit_state = unit_animation_get_state(unit_index);

	return unit_state == _string_id_airborne_dead || unit_state == _string_id_landing_dead;
}

bool unit_seat_filled(long parent_object_index, short seat_index)
{
	return unit_seat_get_occupant(parent_object_index, seat_index) != NONE;
}

long unit_get_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.equipment_object_index;
}

void unit_set_desired_grenade_type(long unit_index, short grenade_type)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7197, (grenade_type >= 0) && (grenade_type < k_unit_grenade_types_count));

	unit->unit.desired_grenade_index = (char)grenade_type;
	unit->unit.current_grenade_index = (char)grenade_type;
}

short unit_add_grenade_type_to_inventory(long unit_index, short grenade_type, short grenade_count)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7210, grenade_count>=0);
	match_assert(THIS_FILE, 7211, (grenade_type >= 0) && (grenade_type < k_unit_grenade_types_count));

	unit->unit.grenade_counts[grenade_type] += grenade_count;
	unit_set_desired_grenade_type(unit_index, grenade_type);

	return unit->unit.grenade_counts[grenade_type];
}

void unit_delete_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.equipment_object_index != NONE)
	{
		object_delete(unit->unit.equipment_object_index);
		unit->unit.equipment_object_index = NONE;
	}
}

bool unit_has_weapon_definition_index(long unit_index, long weapon_definition_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (weapon_index != NONE && weapon_get(weapon_index)->definition_index == weapon_definition_index)
		{
			success = true;
			break;
		}
	}

	return success;
}

bool unit_is_dual_wielding(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool dual_fisting = false;

	if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE
		&& unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] != NONE)
	{
		dual_fisting = true;
	}

	return dual_fisting;
}

short unit_get_grenade_count(long unit_index, short grenade_type)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 8315, grenade_type==NONE || (grenade_type>=0 && grenade_type<k_unit_grenade_types_count));

	if (grenade_type != NONE)
	{
		return unit->unit.grenade_counts[grenade_type];
	}
	else
	{
		return 0;
	}
}

short unit_get_current_grenade_type(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 8332, unit->unit.current_grenade_index==NONE || (unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<k_unit_grenade_types_count));

	return unit->unit.current_grenade_index;
}

void unit_prepare_to_change_seats(long unit_index)
{
	unit_action_interrupted(unit_index, _unit_action_primary_weapon_switch);
	unit_action_interrupted(unit_index, _unit_action_secondary_weapon_switch);
	unit_action_interrupted(unit_index, _unit_action_primary_weapon_primary_reload);
	unit_action_interrupted(unit_index, _unit_action_secondary_weapon_primary_reload);
	unit_action_interrupted(unit_index, _unit_action_melee_player);
	unit_action_submit(unit_index, _unit_action_secondary_weapon_drop);
	unit_animation_stop_parallel_impulses(unit_index);
}

__declspec(noinline) long unit_get_weapon(unit_datum *unit, short inventory_index)
{
	long weapon_index = NONE;

	if (inventory_index != NONE)
	{
		match_assert(THIS_FILE, 8555, inventory_index>=0 && inventory_index<k_maximum_weapons_per_unit);
		weapon_index = unit->unit.weapon_object_indices[inventory_index];
	}

	return weapon_index;
}

void unit_inventory_cycle_weapon_set_identifier(long unit_index)
{
	if (!game_is_predicted())
	{
		unit_datum *unit = unit_get(unit_index);
		word new_identifier = (word)((unit->unit.current_weapon_set.set_identifier + 1) & 0xF);

		if (new_identifier == (word)NONE)
		{
			new_identifier = 0;
		}

		unit->unit.current_weapon_set.set_identifier = new_identifier;
		unit->unit.desired_weapon_set.set_identifier = new_identifier;
		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_desired_weapon_bit));
	}
}

void unit_handle_deleted_player(long unit_index, long deleted_player_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.predicted_player_index == deleted_player_index)
	{
		unit->unit.predicted_player_index = NONE;
	}
}

short unit_get_team_index(long unit_index)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	short team_index = NONE;

	if (unit)
	{
		team_index = unit->unit.team_index;
	}

	return team_index;
}

void unit_set_mouth_aperture(long unit_index, real aperture)
{
	interpolate_scalar(&unit_get(unit_index)->unit.mouth_aperture, aperture, 0.3f);
}

short unit_inventory_get_must_be_readied_weapon(long unit_index)
{
	short result = NONE;
	unit_datum *unit = unit_get(unit_index);

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (weapon_index != NONE && weapon_must_be_readied(weapon_index))
		{
			result = (short)inventory_index;
			break;
		}
	}

	return result;
}

bool unit_is_flying_through_air(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool flying_through_air = false;

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		flying_through_air = biped_in_airborne_state(unit_index);
	}

	return flying_through_air;
}

void unit_passenger_iterator_new(long unit_index, unit_passenger_iterator *iterator)
{
	unit_datum *unit = unit_get(unit_index);

	iterator->unit_index = unit_index;
	iterator->passenger_unit_index = NONE;
	iterator->passenger_seat_index = NONE;
	iterator->next_child_index = unit->object.first_child_object_index;
}

unit_datum *unit_passenger_iterator_next(unit_passenger_iterator *iterator)
{
	unit_datum *result = NULL;

	while (iterator->next_child_index != NONE)
	{
		long child_object_index = iterator->next_child_index;
		object_datum *child_object = object_get(child_object_index);

		iterator->next_child_index = child_object->object.next_object_index;

		if (FLAG(child_object->object.object_identifier.get_type()) & _object_mask_unit)
		{
			result = (unit_datum *)child_object;
			iterator->passenger_unit_index = child_object_index;
			iterator->passenger_seat_index = result->unit.parent_seat_index;
			break;
		}
	}

	return result;
}

void unit_set_aiming_vector(long unit_index, real_vector3d const *aiming_vector)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.desired_aiming_vector = *aiming_vector;
	unit->unit.desired_looking_vector = *aiming_vector;
}

void unit_set_desired_weapon_set(long unit_index, s_unit_weapon_set const *weapon_set)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 10439, game_is_distributed());
	match_assert(THIS_FILE, 10440, game_is_predicted());
	match_assert(THIS_FILE, 10443, weapon_set);
	match_assert(THIS_FILE, 10444, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 10445, weapon_set->weapon_indices[_unit_weapon_set_secondary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 10446, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]!=weapon_set->weapon_indices[_unit_weapon_set_secondary]));

	unit->unit.desired_weapon_set = *weapon_set;
	unit->unit.current_weapon_set.set_identifier = unit->unit.desired_weapon_set.set_identifier;
}

void unit_detach_simulation_entity(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.predicted_vehicle_index = NONE;
	unit->unit.predicted_seat_index = NONE;
	unit->unit.predicted_player_index = NONE;
	unit->unit.predicted_simulation_actor_index = NONE;
}

void unit_set_grenade_counts(long unit_index, char const *grenade_counts)
{
	unit_datum *unit = unit_get(unit_index);

	for (long grenade_index = 0; grenade_index < k_unit_grenade_types_count; grenade_index++)
	{
		unit->unit.grenade_counts[grenade_index] = grenade_counts[grenade_index];
	}
}

void unit_update_predicted_vehicle(long unit_index)
{
	if (game_is_predicted())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE &&
			unit->unit.parent_seat_index != NONE &&
			(unit->object.parent_object_index != unit->unit.predicted_vehicle_index ||
				unit->unit.parent_seat_index != unit->unit.predicted_seat_index))
		{
			if (unit_action_executing(unit_index, _unit_action_vehicle_board) && unit->unit.predicted_vehicle_index == NONE)
			{
				unit_action_interrupted(unit_index, _unit_action_vehicle_board);
			}

			if (!unit_action_executing(unit_index, _unit_action_vehicle_exit) &&
				!unit_action_executing(unit_index, _unit_action_vehicle_exit_immediate) &&
				!unit_action_executing(unit_index, _unit_action_vehicle_ejection))
			{
				unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
			}
		}

		if (unit->object.parent_object_index == NONE && unit->unit.predicted_vehicle_index != NONE)
		{
			unit_action_request request;

			match_assert(THIS_FILE, 10753, unit->unit.predicted_seat_index!=NONE);

			request.type = _unit_action_vehicle_enter;
			request.vehicle_enter.vehicle_index = unit->unit.predicted_vehicle_index;
			request.vehicle_enter.seat_index = unit->unit.predicted_seat_index;

			if (unit_action_executing(unit_index, _unit_action_vehicle_board))
			{
				request.vehicle_enter.immediate = true;
			}
			else
			{
				request.vehicle_enter.immediate = false;
			}

			request.vehicle_enter.force_entry = true;
			unit_action_submit(unit_index, &request);
		}
	}
}

void unit_update_predicted_controller(long unit_index)
{
	if (game_is_predicted())
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.player_index != unit->unit.predicted_player_index)
		{
			if (unit->unit.player_index != NONE)
			{
				simulation_request_player_detach(unit_index);
			}

			if (unit->unit.predicted_player_index != NONE && player_try_and_get(unit->unit.predicted_player_index))
			{
				simulation_request_player_attach(unit_index, unit->unit.predicted_player_index);
			}
		}

		if (unit->unit.simulation_actor_index != unit->unit.predicted_simulation_actor_index)
		{
			if (unit->unit.simulation_actor_index != NONE)
			{
				simulation_request_actor_delete(unit_index);
			}

			if (unit->unit.predicted_simulation_actor_index != NONE)
			{
				simulation_request_actor_create(unit_index, unit->unit.predicted_simulation_actor_index);
			}
		}
	}
}

real unit_compute_boost_fraction(long unit_index);

bool unit_is_boosting(long unit_index)
{
	bool is_boosting = false;
	real boost_fraction = unit_compute_boost_fraction(unit_index);

	if (boost_fraction > 0.0f)
	{
		is_boosting = true;
	}

	return is_boosting;
}

/* new in 2007, the name is made up: true when one of the lines from a biped to an item is not blocked by the structure */

void unit_kill(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->object.damage_flags.set(_object_die_act_of_god_bit, true);
		object_wake(unit_index);
	}
}

void unit_kill_silent(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->object.damage_flags.set(_object_die_act_of_god_silent_bit, true);
		object_wake(unit_index);
	}
}

void unit_kill_no_statistics(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit->object.damage_flags.set(_object_die_act_of_god_no_statistics_bit, true);
	object_wake(unit_index);
}

bool unit_is_sprinting(long unit_index)
{
	bool is_sprinting = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_datum *biped = (biped_datum *)unit;

		is_sprinting = biped->biped.flags.test(_biped_sprinting_bit);
	}

	return is_sprinting;
}

void unit_get_all_seats_internal(long unit_index, unit_seat_source *seat_array, short *seat_count, short max_number_of_seats);

short unit_get_all_seats(long unit_index, unit_seat_source *seat_array, short max_number_of_seats)
{
	short index = 0;

	unit_get_all_seats_internal(unit_index, seat_array, &index, max_number_of_seats);

	return index;
}

void unit_resurrect(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation;

	object_resurrect(unit_index);

	unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 5734, unit)->unit.animation_storage);
	unit_animation->flags.set(_unit_animation_ignore_translation_bit, false);

	if (TEST_BIT(_object_mask_biped, unit->object.object_identifier.get_type()))
	{
		biped_resurrect(unit_index);
	}
}

void unit_get_camera_position(long unit_index, real_point3d *camera_position);

long unit_inventory_get_weapon(long unit_index, short inventory_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit_get_weapon(unit, inventory_index);
}

bool unit_controllable(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.flags.test(_unit_controllable_bit);
}

void unit_set_controllable(long unit_index, bool controllable)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.flags.set(_unit_controllable_bit, controllable);
}

void unit_set_possessed(long unit_index, bool possessed)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.flags.set(_unit_possessed_by_recording_bit, possessed);
}

bool unit_is_overcharging_weapon(long unit_index)
{
	long weapon_set_index;
	bool overcharged = false;

	for (weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			overcharged = overcharged || weapon_overcharged(weapon_index);
		}
	}

	return overcharged;
}

long units_debug_get_next_unit(long unit_index)
{
	long next_unit_index = NONE;

	if (unit_index != NONE)
	{
		c_object_iterator<unit_datum> iterator;

		iterator.begin(_object_mask_unit, 0);
		while (iterator.next())
		{
			if (iterator.get_index() == unit_index)
			{
				break;
			}
		}

		while (iterator.next())
		{
			if (units_debug_can_select_unit(iterator.get_index()))
			{
				next_unit_index = iterator.get_index();
				break;
			}
		}
	}

	if (next_unit_index == NONE)
	{
		c_object_iterator<unit_datum> iterator;

		iterator.begin(_object_mask_unit, 0);
		while (iterator.next())
		{
			if (units_debug_can_select_unit(iterator.get_index()))
			{
				next_unit_index = iterator.get_index();
				break;
			}
		}
	}

	return next_unit_index;
}

long units_debug_get_closest_unit(long unit_index)
{
	long next_unit_index = NONE;
	real next_unit_distance = k_real_max;
	c_object_iterator<unit_datum> iterator;

	iterator.begin(_object_mask_unit, 0);
	while (iterator.next())
	{
		if (iterator.get_index() != unit_index && units_debug_can_select_unit(iterator.get_index()))
		{
			real_point3d current_origin;
			real_point3d other_origin;
			real distance;

			if (unit_index != NONE)
			{
				object_get_origin(unit_index, &current_origin);
				object_get_origin(iterator.get_index(), &other_origin);
				distance = distance3d(&current_origin, &other_origin);
			}
			else
			{
				distance = 0.0f;
			}

			if (distance < next_unit_distance)
			{
				next_unit_index = iterator.get_index();
				next_unit_distance = distance;
			}
		}
	}

	return next_unit_index;
}

/* new in 2007; the name is made up after the flag */

void unit_update_driver_and_gunner(long parent_object_index);

/* this and the next one are new in 2007, their names are made up */
bool unit_is_in_vehicle(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_datum *parent_unit = unit->object.parent_object_index != NONE ? unit_get(unit->object.parent_object_index) : NULL;

	if (parent_unit && parent_unit->object.object_identifier.get_type() == _object_type_vehicle)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool unit_can_use_weapon_in_seat(long unit_index, long desired_seat, long weapon_index);

__declspec(noinline) short unit_weapon_next_index(long unit_index, long desired_seat, short current_index, short delta)
{
	unit_datum *unit = unit_get(unit_index);
	short selected_weapon_index = NONE;
	bool selected_weapon_must_be_readied = false;
	long selected_weapon_last_used_at_game_time = 0;
	short inventory_index;

	if (current_index == NONE)
	{
		current_index = 0;
	}
	else
	{
		match_assert(THIS_FILE, 8236, current_index>=0 && current_index<k_maximum_weapons_per_unit);
		current_index = (current_index + delta + k_maximum_weapons_per_unit) % k_maximum_weapons_per_unit;
	}

	inventory_index = current_index;
	do
	{
		match_vassert(THIS_FILE, 8243, inventory_index >= 0 && inventory_index < NUMBEROF(unit->unit.weapon_object_indices), "inventory_index >= 0 && inventory_index < _countof(unit->unit.weapon_object_indices)");

		if (unit->unit.weapon_object_indices[inventory_index] != NONE
			&& unit_can_use_weapon_in_seat(unit_index, desired_seat, unit->unit.weapon_object_indices[inventory_index])
			&& inventory_index != unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary])
		{
			long current_weapon_last_used_at_game_time = unit->unit.weapon_last_used_at_game_time[inventory_index];
			bool current_weapon_must_be_readied = weapon_must_be_readied(unit->unit.weapon_object_indices[inventory_index]);
			bool select_weapon = false;

			if (selected_weapon_index == NONE)
			{
				select_weapon = true;
			}
			else if (selected_weapon_must_be_readied)
			{
			}
			else if (current_weapon_must_be_readied)
			{
				select_weapon = true;
			}
			else if (delta == 0)
			{
				select_weapon = current_weapon_last_used_at_game_time > selected_weapon_last_used_at_game_time;
			}

			if (select_weapon)
			{
				selected_weapon_index = inventory_index;
				selected_weapon_last_used_at_game_time = current_weapon_last_used_at_game_time;
				selected_weapon_must_be_readied = current_weapon_must_be_readied;
			}
		}

		if (delta < 0)
		{
			inventory_index = (inventory_index + k_maximum_weapons_per_unit - 1) % k_maximum_weapons_per_unit;
		}
		else
		{
			inventory_index = (inventory_index + 1) % k_maximum_weapons_per_unit;
		}
	}
	while (inventory_index != current_index);

	return selected_weapon_index;
}

/* it is empty in the tools */

void unit_stop_running_blindly(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	unit->unit.flags.set(_unit_running_blindly_bit, false);
}

void unit_set_prefer_tight_camera_track(long unit_index, bool setting)
{
	unit_datum *unit = unit_try_and_get(unit_index);

	if (unit)
	{
		unit->unit.flags.set(_unit_desires_tight_camera_track_bit, setting);
	}
}

bool unit_desires_tight_camera_track(long unit_index)
{
	bool result = false;
	unit_datum *unit = unit_try_and_get(unit_index);

	if (unit)
	{
		result = unit->unit.flags.test(_unit_desires_tight_camera_track_bit);
	}

	return result;
}

void c_multi_unit_passenger_iterator::begin(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool continue_iterating;

	/* start at the unit that the others were created with */
	do
	{
		continue_iterating = false;

		if (unit->object.parent_object_index != NONE && unit->object.flags.test(_object_created_with_parent_bit))
		{
			object_datum *object = object_get(unit->object.parent_object_index);

			if (FLAG(object->object.object_identifier.get_type()) & _object_mask_unit)
			{
				unit_index = unit->object.parent_object_index;
				unit = unit_get(unit_index);
				continue_iterating = true;
			}
		}
	}
	while (continue_iterating);

	m_primary_unit_index = unit_index;
	m_current_unit_index = m_primary_unit_index;
	m_next_child_index = unit->object.first_child_object_index;
}

bool c_multi_unit_passenger_iterator::next()
{
	bool result = false;

	if (m_primary_unit_index == m_current_unit_index)
	{
		while (m_next_child_index != NONE)
		{
			long child_object_index = m_next_child_index;
			object_datum *child_object = object_get(child_object_index);

			m_next_child_index = child_object->object.next_object_index;

			if (FLAG(child_object->object.object_identifier.get_type()) & _object_mask_unit)
			{
				unit_datum *child_unit = (unit_datum *)child_object;

				result = true;
				m_passenger_unit_index = child_object_index;
				m_passenger_seat_index = child_unit->unit.parent_seat_index;
				m_passenger_parent_unit_index = child_object->object.parent_object_index;
				break;
			}
		}

		if (!result)
		{
			unit_datum *unit = unit_get(m_primary_unit_index);
			long child_unit_index = unit->object.first_child_object_index;

			while (child_unit_index != NONE)
			{
				object_datum *object = object_get(child_unit_index);

				if ((FLAG(object->object.object_identifier.get_type()) & _object_mask_unit) &&
					object->object.flags.test(_object_created_with_parent_bit))
				{
					break;
				}

				child_unit_index = object->object.next_object_index;
			}

			m_current_unit_index = child_unit_index;

			if (m_current_unit_index != NONE)
			{
				unit_datum *current_unit = unit_get(m_current_unit_index);

				m_next_child_index = current_unit->object.first_child_object_index;
			}
		}
	}

	if (m_primary_unit_index != m_current_unit_index)
	{
		while (m_current_unit_index != NONE)
		{
			while (m_next_child_index != NONE)
			{
				long child_object_index = m_next_child_index;
				object_datum *child_object = object_get(child_object_index);

				m_next_child_index = child_object->object.next_object_index;

				if (FLAG(child_object->object.object_identifier.get_type()) & _object_mask_unit)
				{
					unit_datum *child_unit = (unit_datum *)child_object;

					result = true;
					m_passenger_unit_index = child_object_index;
					m_passenger_seat_index = child_unit->unit.parent_seat_index;
					m_passenger_parent_unit_index = child_object->object.parent_object_index;
					break;
				}
			}

			if (!result)
			{
				unit_datum *current_unit = unit_get(m_current_unit_index);
				long child_unit_index = current_unit->object.next_object_index;

				while (child_unit_index != NONE)
				{
					object_datum *object = object_get(child_unit_index);

					if ((FLAG(object->object.object_identifier.get_type()) & _object_mask_unit) &&
						object->object.flags.test(_object_created_with_parent_bit))
					{
						break;
					}

					child_unit_index = object->object.next_object_index;
				}

				m_current_unit_index = child_unit_index;

				if (m_current_unit_index != NONE)
				{
					current_unit = unit_get(m_current_unit_index);
					m_next_child_index = current_unit->object.first_child_object_index;
				}
			}
			else
			{
				break;
			}
		}
	}

	return result;
}

void unit_set_predicted_controller(long unit_index, long player_index, long simulation_actor_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 10504, game_is_predicted());
	match_assert(THIS_FILE, 10505, simulation_query_object_is_predicted(unit_index));
	match_assert(THIS_FILE, 10506, player_index==NONE || simulation_actor_index==NONE);

	unit->unit.predicted_player_index = player_index;
	unit->unit.predicted_simulation_actor_index = simulation_actor_index;
	unit_update_predicted_controller(unit_index);
}

void unit_active_camouflage_ding(long unit_index, real ding_amount, real transition_time)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.arbiter_active_camouflage_state != _arbiter_active_camouflage_ready)
	{
		unit_arbiter_set_active_camouflage(unit_index, false);
	}
	else
	{
		if (transition_time == 0.0f)
		{
			transition_time = 0.25f;
		}

		unit->unit.active_camouflage_regrowth = MIN(transition_time, unit->unit.active_camouflage_regrowth);
		unit->unit.active_camouflage = unit->unit.active_camouflage - ding_amount;

		if (unit->unit.flags.test(_unit_active_camouflaged_bit) && unit->unit.active_camouflage < MINIMUM_ACTIVE_CAMOUFLAGE)
		{
			unit->unit.active_camouflage = MINIMUM_ACTIVE_CAMOUFLAGE;
		}

		simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_active_camouflage_bit));

	}
}

/* The result is always false, whether an occupant was evicted or not. */

bool unit_acceleration_prevent_action(long unit_index)
{
	unit_datum *unit;

	match_assert(THIS_FILE, 11048, unit_index!=NONE);

	unit = unit_get(unit_index);

	return unit->unit.flags.test(_unit_acceleration_prevent_actions_bit);
}

real unit_get_weapon_dual_error_theta(long unit_index, long weapon_index)
{
	real theta = 1.0f;

	if (unit_index != NONE && weapon_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit_get_current_primary_weapon(unit_index) == weapon_index)
		{
			if (unit->unit.secondary_fire_timer > 0)
			{
				real secondary_fire_time = game_ticks_to_seconds(unit->unit.secondary_fire_timer);

				theta = secondary_fire_time / k_fire_timer_length;
				theta = PIN(theta, 0.0f, 1.0f);
			}
			else
			{
				theta = 0.0f;
			}
		}
		else
		{
			if (unit->unit.primary_fire_timer > 0)
			{
				real primary_fire_time = game_ticks_to_seconds(unit->unit.primary_fire_timer);

				theta = primary_fire_time / k_fire_timer_length;
				theta = PIN(theta, 0.0f, 1.0f);
			}
			else
			{
				theta = 0.0f;
			}
		}
	}

	return theta;
}

void unit_update_vision_mode(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.player_index != NONE && game_is_campaign())
	{
		player_datum *player = player_get(unit->unit.player_index);

		if (player->configuration.appearance.player_character_type == _player_character_type_dervish || ice_cream_flavor_available(_ice_cream_flavor_envy))
		{
			if (TEST_BIT_64(unit->unit.control_flags, _unit_control_vision_mode_bit))
			{
				if (unit->unit.arbiter_active_camouflage_state != _arbiter_active_camouflage_active)
				{
					unit_arbiter_set_active_camouflage(unit_index, true);
				}
				unit->unit.flags.toggle(_unit_vision_mode_on_bit);
			}

			if (unit->unit.arbiter_active_camouflage_timer > 0)
			{
				unit->unit.arbiter_active_camouflage_timer -= 1;
				if (unit->unit.arbiter_active_camouflage_timer == 0)
				{
					switch (unit->unit.arbiter_active_camouflage_state)
					{
					case _arbiter_active_camouflage_active:
						unit_arbiter_set_active_camouflage(unit_index, false);
						break;
					case _arbiter_active_camouflage_recharging:
						unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_ready);
						unit->unit.arbiter_active_camouflage_state = _arbiter_active_camouflage_ready;
						break;
					}
				}
			}
		}
		else
		{
			if (TEST_BIT_64(unit->unit.control_flags, _unit_control_vision_mode_bit))
			{
				if (unit->unit.flags.test(_unit_integrated_light_on_bit))
				{
					unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_flashlight_on);
					unit->unit.flags.set(_unit_integrated_light_on_bit, false);
				}
				else
				{
					unit_arbiter_active_camouflage_play_sound(unit_index, _active_camouflage_sound_flashlight_off);
					unit->unit.flags.set(_unit_integrated_light_on_bit, true);
					unit->unit.integrated_light_battery = 4.0f;
				}
			}

			if (unit->unit.flags.test(_unit_integrated_light_on_bit))
			{
				if (unit->unit.integrated_light_battery > 0.0f)
				{
					unit->unit.integrated_light_battery -= game_tick_length();
					if (unit->unit.integrated_light_battery <= 0.0f)
					{
						unit->unit.integrated_light_battery = 0.0f;
					}
				}

				if (unit->object.parent_object_index != NONE || unit->object.damage_flags.test(_object_dead_bit)
					|| (!game_can_use_flashlights() && unit->unit.integrated_light_battery == 0.0f))
				{
					unit->unit.flags.set(_unit_integrated_light_on_bit, false);
				}

				if (unit->unit.integrated_light_power != 1.0f)
				{
					unit->unit.integrated_light_power += 1.0f / game_seconds_to_ticks_round(0.2f);
					if (unit->unit.integrated_light_power > 1.0f)
					{
						unit->unit.integrated_light_power = 1.0f;
					}
				}
			}
			else if (unit->unit.integrated_light_power != 0.0f)
			{
				if ((unit->unit.integrated_light_power -= 1.0f / game_seconds_to_ticks_round(0.8f)) < 0.0f)
				{
					unit->unit.integrated_light_power = 0.0f;
				}
			}
		}
	}
}

void unit_adjust_projectile_ray(
	long unit_index,
	real_point3d *origin,
	real_vector3d *forward,
	real_vector3d *inherited_velocity,
	real_point3d *first_person_weapon_offset,
	bool offset_origin,
	bool offset_aim,
	bool verify_origin)
{
	unit_datum *unit = unit_get(unit_index);
	real_point3d camera_position;

	if (offset_origin || verify_origin)
	{
		unit_get_camera_position(unit_index, &camera_position);
	}

	if (offset_aim)
	{
		*forward = unit->unit.aiming_vector;
	}

	if (offset_origin)
	{
		real_vector3d camera_to_origin;

		vector_from_points3d(&camera_position, origin, &camera_to_origin);
		point_from_line3d(&camera_position, forward, (dot_product3d(&camera_to_origin, forward)), origin);
	}

	if (first_person_weapon_offset)
	{
		real_vector3d up;
		real_vector3d left;

		cross_product3d(global_up3d, forward, &left);
		if (normalize3d(&left) == 0.0f)
		{
			left = *global_left3d;
		}
		cross_product3d(forward, &left, &up);
		normalize3d(&up);

		point_from_line3d(origin, forward, first_person_weapon_offset->x, origin);
		point_from_line3d(origin, &left, first_person_weapon_offset->y, origin);
		point_from_line3d(origin, &up, first_person_weapon_offset->z, origin);
	}

	if (verify_origin)
	{
		real_point3d good_point;

		if (collision_find_good_projectile_point(&camera_position, origin, &good_point, object_get_root_object(unit_index), NONE))
		{
			*origin = good_point;
		}
	}

	object_get_velocities(object_get_ultimate_parent(unit_index), inherited_velocity, NULL);
}

bool unit_can_zoom(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool can_zoom = true;

	if (unit->object.parent_object_index != NONE)
	{
		can_zoom = false;
	}
	else if (unit_action_executing(unit_index, _unit_action_melee_ai) || unit_action_executing(unit_index, _unit_action_melee_player))
	{
		can_zoom = false;
	}
	else if (unit_action_executing(unit_index, _unit_action_grenade))
	{
		can_zoom = false;
	}
	else if (unit_action_executing(unit_index, _unit_action_primary_weapon_switch) || unit_action_executing(unit_index, _unit_action_secondary_weapon_switch))
	{
		can_zoom = false;
	}
	else if (unit_action_executing(unit_index, _unit_action_primary_weapon_primary_reload)
		|| unit_action_executing(unit_index, _unit_action_primary_weapon_secondary_reload)
		|| unit_action_executing(unit_index, _unit_action_secondary_weapon_primary_reload)
		|| unit_action_executing(unit_index, _unit_action_secondary_weapon_secondary_reload))
	{
		can_zoom = false;
	}

	if (can_zoom)
	{
		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

			if (weapon_index != NONE && weapon_reloading(weapon_index, NONE))
			{
				can_zoom = false;
				break;
			}
		}
	}

	return can_zoom;
}

void unit_handle_weapon_state_change(long unit_index, long weapon_index, long new_weapon_state)
{
	long action_index = _unit_action_none;

	if (new_weapon_state != _weapon_state_idle)
	{
		bool primary_weapon = weapon_index == unit_get_current_primary_weapon(unit_index);
		bool secondary_weapon = weapon_index == unit_get_current_secondary_weapon(unit_index);

		if (primary_weapon)
		{
			switch (new_weapon_state)
			{
			case _weapon_state_primary_chamber:
				action_index = _unit_action_primary_weapon_primary_chamber;
				break;
			case _weapon_state_secondary_chamber:
				action_index = _unit_action_primary_weapon_secondary_chamber;
				break;
			case _weapon_state_primary_recoil:
				action_index = _unit_action_primary_weapon_primary_recoil;
				break;
			case _weapon_state_secondary_recoil:
				action_index = _unit_action_primary_weapon_secondary_recoil;
				break;
			case _weapon_state_primary_charged:
				action_index = _unit_action_primary_weapon_primary_charged;
				break;
			case _weapon_state_secondary_charged:
				action_index = _unit_action_primary_weapon_secondary_charged;
				break;
			}
		}
		else if (secondary_weapon)
		{
			switch (new_weapon_state)
			{
			case _weapon_state_primary_chamber:
				action_index = _unit_action_secondary_weapon_primary_chamber;
				break;
			case _weapon_state_secondary_chamber:
				action_index = _unit_action_secondary_weapon_secondary_chamber;
				break;
			case _weapon_state_primary_recoil:
				action_index = _unit_action_secondary_weapon_primary_recoil;
				break;
			case _weapon_state_secondary_recoil:
				action_index = _unit_action_secondary_weapon_secondary_recoil;
				break;
			case _weapon_state_primary_charged:
				action_index = _unit_action_secondary_weapon_primary_charged;
				break;
			case _weapon_state_secondary_charged:
				action_index = _unit_action_secondary_weapon_secondary_charged;
				break;
			}
		}
	}

	if (action_index != _unit_action_none)
	{
		unit_action_submit(unit_index, action_index);

		unit_datum const *unit = unit_get(unit_index);

		if (unit->unit.weapon_control_unit_index != NONE)
		{
			unit_action_submit(unit->unit.weapon_control_unit_index, action_index);
		}
	}
}

bool unit_get_gun_position(long unit_index, bool primary_trigger, real_point3d *gun_position)
{
	long weapon_index = unit_get_current_primary_weapon(unit_index);
	bool success = false;

	if (weapon_index != NONE)
	{
		success = weapon_get_trigger_position(weapon_index, !primary_trigger, gun_position);
	}

	return success;
}

void unit_estimate_position(long unit_index, short estimate_mode, real_point3d const *body_position, real_vector3d const *desired_facing, real_vector3d const *desired_gun_offset, real_point3d *estimated_position)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 5941, body_position && estimated_position);
	match_assert(THIS_FILE, 5942, (estimate_mode >= 0) && (estimate_mode < k_unit_estimate_position_modes_count));

	if (unit->object.parent_object_index == NONE &&
		!unit->object.damage_flags.test(_object_dead_bit) &&
		unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_get_sight_position(unit_index, estimate_mode, body_position, desired_facing, desired_gun_offset, estimated_position);
	}
	else
	{
		real_point3d current_body_position;
		real_vector3d offset_vector;
		bool found_position = false;

		if (unit->object.object_identifier.get_type() == _object_type_biped && unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (parent_object->object.object_identifier.get_type() == _object_type_vehicle)
			{
				long surface_index;

				vehicle_find_pathfinding_location(unit->object.parent_object_index, &surface_index, NULL, &current_body_position, NULL, NULL);
				if (surface_index != NONE)
				{
					found_position = true;
				}
			}
		}

		if (!found_position)
		{
			object_get_origin(unit_index, &current_body_position);
			found_position = true;
		}

		switch (estimate_mode)
		{
			case _unit_estimate_gun_position:
				if (unit_get_gun_position(unit_index, true, estimated_position))
				{
					break;
				}
				else
				{
					/* the head will do when there is no gun; the empty loop is in the original, probably a __fallthrough of the code analysis */
					do {} while (0);
				}

			case _unit_estimate_head_standing:
			case _unit_estimate_head_crouching:
				unit_get_head_position(unit_index, estimated_position);
				break;

			case _unit_estimate_none:
			default:
				unit_get_camera_position(unit_index, estimated_position);
				break;
		}

		vector_from_points3d(&current_body_position, body_position, &offset_vector);
		point_from_line3d(estimated_position, &offset_vector, 1.0f, estimated_position);
	}
}

short unit_inventory_next_weapon(long unit_index, short current_index, short delta)
{
	return unit_weapon_next_index(unit_index, NONE, current_index, delta);
}

void unit_set_actively_controlled(long unit_index, bool actively_controlled)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.actor_index != NONE || unit->unit.simulation_actor_index != NONE || unit->unit.player_index != NONE)
	{
		actively_controlled = true;
	}

	if (unit->object.damage_flags.test(_object_dead_bit))
	{
		actively_controlled = false;
	}

	unit->unit.flags.set(_unit_actively_controlled_bit, actively_controlled);
	unit->unit.flags.set(_unit_controllable_bit, actively_controlled);

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE)
		{
			item_update_player_inventory(unit->unit.weapon_object_indices[inventory_index]);
		}
	}

	unit_update_driver_and_gunner(unit_index);
}

bool unit_can_use_weapon(long unit_index, long weapon_index)
{
	return unit_can_use_weapon_in_seat(unit_index, NONE, weapon_index);
}

void unit_handle_deleted_object(long unit_index, long deleted_object_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.motion_control_unit_index == deleted_object_index)
	{
		unit->unit.motion_control_unit_index = NONE;
	}

	if (unit->unit.weapon_control_unit_index == deleted_object_index)
	{
		unit->unit.weapon_control_unit_index = NONE;
	}

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] == deleted_object_index)
		{
			if (inventory_index == unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary])
			{
				unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
			}

			if (inventory_index == unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary])
			{
				unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
			}

			unit_inventory_set_weapon_index(unit_index, (short)inventory_index, NONE, _unit_drop_type_response_to_deletion);
		}
	}

	if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] == NONE)
	{
		unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)unit_weapon_next_index(unit_index, NONE, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary], 0);
	}

	if (unit->unit.equipment_object_index == deleted_object_index)
	{
		unit->unit.equipment_object_index = NONE;
	}

	if (unit->unit.predicted_vehicle_index == deleted_object_index)
	{
		unit->unit.predicted_vehicle_index = NONE;
		unit->unit.predicted_seat_index = NONE;
	}

	unit_action_handle_deleted_object(unit_index, deleted_object_index);
}

/* unit_action is the string id of the melee animation, not an e_unit_action */

short unit_find_nearby_seat(long unit_index, long parent_unit_index, long *found_unit_index, short *found_seat_index)
{
	short return_seat_type = _unit_nearby_seat_result_none;
	long return_unit_index = NONE;
	short return_seat_index = NONE;
	real best_seat_distance = k_real_max;
	bool best_seat_driver = false;

	unit_consider_nearby_seats(unit_index, parent_unit_index, &return_unit_index, &return_seat_index, &return_seat_type, &best_seat_distance, &best_seat_driver);

	match_assert(THIS_FILE, 4216, found_unit_index!=NULL);
	match_assert(THIS_FILE, 4217, found_seat_index!=NULL);

	*found_unit_index = return_unit_index;
	*found_seat_index = return_seat_index;

	return return_seat_type;
}

void unit_delete_all_weapons_internal(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7415, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]==NONE);
	match_assert(THIS_FILE, 7416, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]==NONE);

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE)
		{
			unit_inventory_set_weapon_index(unit_index, (short)inventory_index, NONE, _unit_drop_type_delete);
		}
	}
}

void unit_delete(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_object_iterator<item_datum> iterator;

	match_assert(THIS_FILE, 552, unit->unit.player_index==NONE);
	match_assert(THIS_FILE, 553, unit->unit.actor_index==NONE);
	match_assert(THIS_FILE, 554, unit->unit.simulation_actor_index==NONE);

	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	unit_delete_all_weapons_internal(unit_index);
	unit_delete_current_equipment(unit_index);

#ifdef DEBUG
	iterator.begin(_object_mask_item, 0);
	while (iterator.next())
	{
		match_vassert(THIS_FILE, 577, iterator.get_datum()->item.inventory_unit_index != unit_index, "unit deleted but is still holding an item");
	}
#endif
}
