#include "mcc/vista.h"

#define TRANSFORM_COMPARISON_WITH_LOCALS /* see physics/havok_math.h */

/* ---------- headers */

#define TRANSFORM_COMPARISON_WITH_LOCALS /* see physics/havok_math.h */
#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/character_definitions.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_statborg.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/player_training.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/new_hud.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\damage.cpp"

/* global_damage_control_flags */
enum
{
	_damage_control_ai_damage_adjust_bit = 0,
	_damage_control_game_engine_damage_adjust_bit,
	_damage_control_campaign_damage_adjust_bit,
	_damage_control_vehicle_damage_passengers_bit,
	_damage_control_kill_unsuspecting_bit,
	_damage_control_damage_shield_bit,
	_damage_control_damage_body_bit,
	_damage_control_damage_sections_bit,
	k_number_of_damage_control_flags
};

enum
{
	NUMBER_OF_AREA_OF_EFFECT_CORE_RAYS = 4,
	k_black_eye_shield_stun_ticks = 10
};

static real const k_current_damage_decay_delay_default = 0.0f;
static real const k_current_damage_decay_time_default = 2.0f;
static real const k_recent_damage_decay_delay_default = 2.0f;
static real const k_recent_damage_decay_time_default = 2.0f;
static real const k_over_charge_time = 2.0f;
static real const k_over_charge_deplete_time = 90.0f;
static real const k_shield_overcharge_amount = 2.0f;

enum
{
	MAXIMUM_MODEL_TARGETS_PER_MODEL = 32,
	MAXIMUM_OBJECTS_DAMAGED_AT_ONCE = 16
};

/* ---------- types */

struct s_damage_response_data
{
	s_model_material const *model_material;
	s_model_damage_info const *damage_info;
	short body_part;
	long region_index;
	long node_index;
	real_vector3d const *object_normal;
	real total_damage;
	real available_damage;
	real shield_damage;
	real section_damage;
	real body_damage;
	word destroyed_constraints;
	word loosened_constraints;
	unsigned long being_damaged_flags;
};

struct s_global_debug_damage_radius_data
{
	real_point3d center;
	real radius;
	long ticks_remaining;
};

/* ---------- prototypes */

s_model_damage_info const *object_get_damage_info(long object_index);
void object_destroy_notify_children(long object_index);
static void object_set_damage_taking_internal(long object_list_index, bool can_take_damage);
bool object_damage_update_decay(character_vitality_properties const *ai_vitality_properties, bool depleted, real *current_damage, real *recent_damage, char *decay_timer);
static void damage_effect_new_on_object(long effect_definition_index, long object_index, s_damage_owner const *damage_owner);
bool object_is_vehicle_occupied_by_object_or_player(long object_index, bool players_only, bool include_boarding_units);
long object_find_constraint_connected_regions(long object_index, long region_index);
long object_find_constraint_search_initial_region(long object_index);

/* ---------- globals */

bool debug_damage_radius = false;
bool debug_damage_this_event = false;
bool debug_damage_verbose = false;
bool debug_player_damage = false;
bool debug_damage = false;
char const *global_damage_control_name_table[k_number_of_damage_control_flags] =
{
	"damage_adjust_ai",
	"damage_adjust_game_engine",
	"damage_adjust_campaign",
	"damage_apply_vehicle_passengers",
	"kill_unsuspecting",
	"damage_shield",
	"damage_body",
	"damage_sections"
};

long global_damage_control_flags = NONE;
static s_global_debug_damage_radius_data global_debug_damage_radius_data;
static long global_debug_damage_object_index;

static profile_section profile_section_object_cause_damage = { "object_cause_damage", NONE, true };

static profile_section object_compute_damage_aftermath_section = { "object_compute_damage_aftermath", NONE, true };
static profile_section object_apply_damage_aftermath_section = { "object_apply_damage_aftermath", NONE, true };

/* ---------- code */

void object_initialize_vitality(long object_index, real *custom_body_vitality, real *custom_shield_vitality)
{
	object_datum *object = object_get(object_index);
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);
	real maximum_body_vitality = 0.0f;
	real maximum_shield_vitality = 0.0f;

	if (damage_info)
	{
		maximum_body_vitality = damage_info->maximum_body_vitality;
		maximum_shield_vitality = damage_info->maximum_shield_vitality;
	}

	if (custom_body_vitality)
	{
		maximum_body_vitality = *custom_body_vitality;
	}

	if (custom_shield_vitality)
	{
		maximum_shield_vitality = *custom_shield_vitality;
	}

	object->object.maximum_body_vitality = maximum_body_vitality;
	object->object.maximum_shield_vitality = maximum_shield_vitality;
	object->object.body_vitality = maximum_body_vitality > 0.0f ? 1.0f : 0.0f;
	object->object.shield_vitality = maximum_shield_vitality > 0.0f ? 1.0f : 0.0f;
}

real object_get_actual_body_vitality(long object_index, bool ignore_difficulty)
{
	object_datum *object = object_get(object_index);
	real vitality = object->object.body_vitality;

	vitality *= object_get_maximum_body_vitality(object_index, ignore_difficulty);

	return vitality;
}

real object_get_actual_shield_vitality(long object_index, bool ignore_difficulty)
{
	object_datum *object = object_get(object_index);
	real vitality = object->object.shield_vitality;

	vitality *= object_get_maximum_shield_vitality(object_index, ignore_difficulty);

	return vitality;
}

real object_get_maximum_body_vitality(long object_index, bool ignore_difficulty)
{
	object_datum *object = object_get(object_index);
	real vitality = object->object.maximum_body_vitality;

	if (!ignore_difficulty && TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		short team_index = ((unit_datum *)object)->unit.team_index;

		vitality *= game_difficulty_get_team_value(_game_difficulty_enemy_vitality_scale, team_index);
	}

	return vitality;
}

real object_get_maximum_shield_vitality(long object_index, bool ignore_difficulty)
{
	object_datum *object = object_get(object_index);
	real vitality = object->object.maximum_shield_vitality;

	if (!ignore_difficulty && TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		short team_index = ((unit_datum *)object)->unit.team_index;

		vitality *= game_difficulty_get_team_value(_game_difficulty_enemy_shield_scale, team_index);
	}

	return vitality;
}

bool object_restore_body(long object_index)
{
	object_datum *object = object_get(object_index);
	bool health_restored = false;

	if (!object->object.damage_flags.test(_object_dead_bit) && object->object.body_vitality < 1.0f)
	{
		object->object.body_vitality = 1.0f;
		simulation_action_object_update(object_index, FLAG(_simulation_object_update_body_vitality_bit));
		health_restored = true;
	}

	return health_restored;
}

void object_deplete_shield(long object_index)
{
	object_datum *object = object_get(object_index);

	if (!object->object.damage_flags.test(_object_shield_depleted_bit))
	{
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);

		if (damage_info && object->object.maximum_shield_vitality > 0.0f)
		{
			damage_effect_new_on_object(damage_info->shield_depleted_effect.index, object_index, global_damage_owner_unknown);
		}

		object->object.current_shield_damage = 0.0f;
		object->object.damage_flags.set(_object_shield_depleted_bit, true);
		object_set_model_state_property(object_index, NONE, _model_state_property_shield_inactive_bit, true);
	}
}

void object_destroy_notify_children(long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		long next_object_index = child_object->object.next_object_index;

		if (object_type_handle_parent_destroyed(child_object_index))
		{
		}
		else
		{
			object_destroy_notify_children(child_object_index);
		}

		child_object_index = next_object_index;
	}
}

void damage_effect_new_on_object(long object_index, long damage_effect_definition_index)
{
}

void object_cause_damage_simple(s_damage_data *damage_data, long object_index)
{
	match_assert(THIS_FILE, 1930, !game_is_predicted());
	object_cause_damage(damage_data, object_index, NONE, NONE, NONE, NULL);
}

void object_cause_damage(s_damage_data *damage_data, long object_index, short node_index, short region_index, short material_index, real_vector3d const *object_normal);

static void object_set_damage_taking_internal(long object_list_index, bool can_take_damage)
{
	if (object_list_index != NONE)
	{
		long reference_index;
		for (long object_index = object_list_get_first(object_list_index, &reference_index);
			object_index != NONE;
			object_index = object_list_get_next(object_list_index, &reference_index))
		{
			object_datum *object = object_get(object_index);
			object->object.damage_flags.set(_object_cannot_take_damage_bit, !can_take_damage);

			long child_object_index = object->object.first_child_object_index;
			while (child_object_index != NONE)
			{
				object_datum *child_object = object_get(child_object_index);
				if (child_object->object.flags.test(_object_created_with_parent_bit))
				{
					child_object->object.damage_flags.set(_object_cannot_take_damage_bit, !can_take_damage);
				}
				child_object_index = child_object->object.next_object_index;
			}
		}
	}
}

void object_can_take_damage(long object_list_index)
{
	object_set_damage_taking_internal(object_list_index, true);
}

void object_cannot_take_damage(long object_list_index)
{
	object_set_damage_taking_internal(object_list_index, false);
}

void object_set_ranged_attack_inhibited(long object_index, bool inhibited)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object->object.inhibited_flags.set(_object_ranged_attack_inhibited_bit, inhibited);
	}
}

void object_set_melee_attack_inhibited(long object_index, bool inhibited)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object->object.inhibited_flags.set(_object_melee_attack_inhibited_bit, inhibited);
	}
}

short object_model_targets_destroyed(long object_index, string_id model_target_name_id);

bool object_model_target_destroyed(long object_index, string_id model_target_name_id)
{
	return object_model_targets_destroyed(object_index, model_target_name_id) > 0;
}

bool object_damage_update_decay(character_vitality_properties const *ai_vitality_properties, bool depleted, real *current_damage, real *recent_damage, char *decay_timer)
{
	bool awake = false;

	match_assert(THIS_FILE, 2885, current_damage);
	match_assert(THIS_FILE, 2886, recent_damage);
	match_assert(THIS_FILE, 2887, decay_timer);
	match_assert(THIS_FILE, 2889, *decay_timer==NONE || *decay_timer>=0);
	match_assert(THIS_FILE, 2890, *current_damage>=0.0f);
	match_assert(THIS_FILE, 2891, *recent_damage>=0.0f);

	if (*decay_timer != NONE)
	{
		real current_delay_time = k_current_damage_decay_delay_default;
		real current_decay_time = k_current_damage_decay_time_default;
		real recent_delay_time = k_recent_damage_decay_delay_default;
		real recent_decay_time = k_recent_damage_decay_time_default;

		if (ai_vitality_properties)
		{
			current_delay_time = ai_vitality_properties->current_damage_decay_delay;
			current_decay_time = ai_vitality_properties->current_damage_decay_time;
			recent_delay_time = ai_vitality_properties->recent_damage_decay_delay;
			recent_decay_time = ai_vitality_properties->recent_damage_decay_time;
		}

		*decay_timer = MIN(*decay_timer + 1, CHAR_MAX);

		if (*current_damage > 0.0f && *decay_timer >= game_seconds_to_ticks_round(current_delay_time))
		{
			if (current_decay_time > _real_epsilon)
			{
				*current_damage -= 1.0f / (game_tick_rate() * current_decay_time);
				*current_damage = MAX(0.0f, *current_damage);
			}
			else
			{
				*current_damage = 0.0f;
			}
		}

		if (*recent_damage > 0.0f && *decay_timer >= game_seconds_to_ticks_round(recent_delay_time))
		{
			if (recent_decay_time > _real_epsilon)
			{
				*recent_damage -= 1.0f / (game_tick_rate() * recent_decay_time);
				*recent_damage = MAX(0.0f, *recent_damage);
			}
			else
			{
				*recent_damage = 0.0f;
			}
		}

		if (depleted)
		{
			*current_damage = 0.0f;
		}

		if (*current_damage == 0.0f && *recent_damage == 0.0f)
		{
			*decay_timer = NONE;
		}

		awake = true;
	}

	return awake;
}

static void damage_effect_new_on_object(long effect_definition_index, long object_index, s_damage_owner const *damage_owner)
{
	effect_new_from_object(effect_definition_index, damage_owner, object_index, 0.0f, 0.0f, NULL, NULL);
}

void damage_control_get(char const *name)
{
	for (long flag_index = 0; flag_index < k_number_of_damage_control_flags; flag_index++)
	{
		if (strstr(global_damage_control_name_table[flag_index], name) || 0 == strcmp(name, "all"))
		{
			console_printf(" %s: %s\n", global_damage_control_name_table[flag_index], TEST_BIT(global_damage_control_flags, flag_index) ? "true" : "false");
		}
	}
}

void damage_control_set(char const *name, bool value)
{
	for (long flag_index = 0; flag_index < k_number_of_damage_control_flags; flag_index++)
	{
		if (strstr(global_damage_control_name_table[flag_index], name) || 0 == strcmp(name, "all"))
		{
			SET_BIT(global_damage_control_flags, flag_index, value);
			console_printf(" %s: %s\n", global_damage_control_name_table[flag_index], TEST_BIT(global_damage_control_flags, flag_index) ? "true" : "false");
		}
	}
}

bool object_is_vehicle_occupied_by_object_or_player(long object_index, bool players_only, bool include_boarding_units)
{
	object_datum *object = object_get(object_index);
	bool is_occupied_vehicle = false;

	if (TEST_BIT(_object_mask_vehicle, object_get_type(object_index)))
	{
		c_multi_unit_passenger_iterator passenger_iterator;

		passenger_iterator.begin(object_index);

		while (passenger_iterator.next())
		{
			if (passenger_iterator.m_passenger_seat_index != NONE && (!players_only || player_index_from_unit_index(passenger_iterator.m_passenger_unit_index) != NONE))
			{
				is_occupied_vehicle = true;
				break;
			}
		}
	}

	if (object->object.first_child_object_index != NONE)
	{
		is_occupied_vehicle = is_occupied_vehicle || object_is_vehicle_occupied_by_object_or_player(object->object.first_child_object_index, players_only, true);
	}

	if (object->object.next_object_index != NONE && include_boarding_units)
	{
		is_occupied_vehicle = is_occupied_vehicle || object_is_vehicle_occupied_by_object_or_player(object->object.next_object_index, players_only, true);
	}

	return is_occupied_vehicle;
}

void damage_handle_vehicle_exit(long unit_index, long parent_unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (!unit->object.damage_flags.test(_object_dead_bit))
	{
		c_multi_unit_passenger_iterator passenger_iterator;
		bool unoccupied = true;

		passenger_iterator.begin(parent_unit_index);

		while (passenger_iterator.next())
		{
			unit_datum *passenger = unit_get(passenger_iterator.m_passenger_unit_index);

			if (TEST_BIT(_object_mask_biped, passenger->object.object_identifier.get_type()))
			{
				unoccupied = false;
			}
		}

		if (unoccupied)
		{
			unit_datum *vehicle = unit_get(parent_unit_index);
			real const k_minimum_body_vitality = 0.25f;

			vehicle->object.damage_flags.set(_object_hanging_on_to_life_bit, false);

			if (vehicle->object.body_vitality < k_minimum_body_vitality)
			{
				vehicle->object.body_vitality = k_minimum_body_vitality;
			}

			object_damage_section *damage_sections;
			long damage_section_count;

			damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 5286, (struct object_datum *)unit)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

			for (long damage_section_index = 0; damage_section_index < damage_section_count; damage_section_index++)
			{
				if (damage_sections[damage_section_index].current_damage > 0)
				{
					damage_sections[damage_section_index].current_damage = 0;
					damage_sections[damage_section_index].damage_section_recharge_ticks = 0;
				}
			}
		}
	}
}

long object_find_constraint_connected_regions(long object_index, long region_index);

long object_find_constraint_search_initial_region(long object_index);

void object_scripting_cannot_die(long object_index, bool cannot_die)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		object->object.damage_flags.set(_object_cannot_die_from_damage_bit, cannot_die);
	}
}

bool object_scripting_vitality_pinned(long object_index)
{
	bool result = false;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);

		if (object->object.damage_flags.test(_object_cannot_die_from_damage_bit) || (damage_info && TEST_BIT(damage_info->flags, _damage_info_cannot_die_from_damage_bit)))
		{
			if (object->object.body_vitality <= 0.0002f)
			{
				result = true;
			}
		}
	}

	return result;
}
