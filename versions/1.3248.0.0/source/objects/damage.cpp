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
#include "saved_games/game_variant.h"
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

long damage_group_bsearch_proc(void const *inA, void const *inB, void const *compare_data);
long armor_modifier_bsearch_proc(void const *inA, void const *inB, void const *compare_data);
s_model_damage_info const *object_get_damage_info(long object_index);
void object_destroy_notify_children(long object_index);
static void object_set_damage_taking_internal(long object_list_index, bool can_take_damage);
bool object_damage_update_decay(character_vitality_properties const *ai_vitality_properties, bool depleted, real *current_damage, real *recent_damage, char *decay_timer);
static void damage_effect_new_on_object(long effect_definition_index, long object_index, s_damage_owner const *damage_owner);
bool damage_section_response_is_valid(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index);
bool object_is_vehicle_occupied_by_object_or_player(long object_index, bool players_only, bool include_boarding_units);
long object_find_constraint_connected_regions(long object_index, long region_index);
long object_find_constraint_search_initial_region(long object_index);

/* MCC helpers/prototypes not yet in shared Vista headers */
extern void *get_achievement_manager_singleton(void);
extern "C" void achievement_manager_record_event(void *mgr, void const *event_data, long player_index);
extern bool ice_cream_flavor_available(long flavor);
extern bool cinematic_in_progress(void);
extern s_game_variant const *current_game_variant(void);
extern void unit_damage_aftermath_compute(long object_index, unsigned long being_damaged_flags, s_damage_data const *damage_data, s_damage_aftermath_result_data *result_data);
extern void creature_damage_aftermath_compute(long object_index, unsigned long being_damaged_flags, s_damage_data const *damage_data, s_damage_aftermath_result_data *result_data);
extern void breakable_surface_damage_area_of_effect(s_damage_data const *damage_data);
extern long effect_new_unattached_from_markers_ex(long definition_index, s_damage_owner const *damage_owner, string_id marker_name, real_vector3d const *velocity, long vector_count, s_effect_vector const *vectors, real scale, real primary_scale, real_rgb_color const *color, effect_vector_field const *vector_field, e_effect_deterministic deterministic);
extern void object_deplete_body(long object_index, s_damage_owner const *depleter, bool can_euthanize_parents, bool special_death, bool report_event, long unknown_index);
extern bool game_incidents_report_damage_kill(long killer_object_index, long killer_player_index, long victim_object_index, byte report_event, long unknown_index);
extern bool ice_cream_flavor_check_object_destroy(long object_index, long *out_flavor);
extern void ice_cream_flavor_handle_object_destroy(long object_index, long flavor);
extern void object_destroy(long object_index);
extern void area_of_effect_cause_damage_to_object(s_damage_data *damage_data, long object_index, bool damage_next_object);
extern void damage_section_response_fire(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index, s_damage_response_data *response_data, bool unknown);
extern void damage_section_respond_to_damage(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, real section_relative_damage, s_damage_response_data *response_data, bool unknown);
extern void damage_section_deplete(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, s_damage_response_data *response_data);
extern void object_apply_damage_aftermath(long object_index, s_damage_aftermath_result_data const *result_data);
extern void object_damage_constraints(long object_index, word broken_constraints, word loosened_constraints);
#undef profile_enter
#undef profile_exit
#undef memset
extern void profile_enter(wchar_t const *name);
extern void profile_exit(void);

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

void damage_initialize_for_new_map(void)
{
	debug_damage_this_event = false;
	global_debug_damage_object_index = NONE;
}

s_model_damage_info const *object_get_damage_info(long object_index)
{
	s_model_damage_info const *damage_info = NULL;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 293, object_definition);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

			if (model_definition->damage_info.count > 0)
			{
				damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info const);
			}
		}
	}

	return damage_info;
}

long damage_group_bsearch_proc(void const *inA, void const *inB, void const *compare_data)
{
	return *(long const *)inA - *(long const *)inB;
}

long armor_modifier_bsearch_proc(void const *inA, void const *inB, void const *compare_data)
{
	return *(long const *)inA - *(long const *)inB;
}

real damage_armor_table_lookup(string_id default_damage_type, string_id specific_damage_type, string_id default_armor_type, string_id specific_armor_type)
{
	real damage_scale = 1.0f;
	s_damage_globals_definition const *global_damage_table = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->damage_table, 0, s_damage_globals_definition const);
	string_id damage_type_list[2] = { default_damage_type, specific_damage_type };
	string_id armor_type_list[2] = { default_armor_type, specific_armor_type };
	long damage_type_index;

	for (damage_type_index = 0; damage_type_index < NUMBEROF(damage_type_list); damage_type_index++)
	{
		string_id damage_type = damage_type_list[damage_type_index];
		long damage_group_index = bsearch_elements(&damage_type, TAG_BLOCK_GET_ELEMENT(&global_damage_table->damage_groups, 0, s_damage_group_definition), global_damage_table->damage_groups.count, sizeof(s_damage_group_definition), damage_group_bsearch_proc, NULL);

		if (damage_group_index != NONE)
		{
			s_damage_group_definition *damage_group = TAG_BLOCK_GET_ELEMENT(&global_damage_table->damage_groups, damage_group_index, s_damage_group_definition);
			long armor_type_index;

			for (armor_type_index = 0; armor_type_index < NUMBEROF(armor_type_list); armor_type_index++)
			{
				string_id armor_type = armor_type_list[armor_type_index];
				long armor_modifier_index = bsearch_elements(&armor_type, TAG_BLOCK_GET_ELEMENT(&damage_group->armor_modifiers, 0, s_armor_modifier_definition), damage_group->armor_modifiers.count, sizeof(s_armor_modifier_definition), armor_modifier_bsearch_proc, NULL);

				if (armor_modifier_index != NONE)
				{
					s_armor_modifier_definition *armor_modifier = TAG_BLOCK_GET_ELEMENT(&damage_group->armor_modifiers, armor_modifier_index, s_armor_modifier_definition);
					match_assert(THIS_FILE, 401, armor_modifier);

					damage_scale *= armor_modifier->adjustment;
				}
			}
		}
	}

	return damage_scale;
}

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

void damage_data_new(s_damage_data *damage_data, long definition_index)
{
	memset(&damage_data->flags, 0, sizeof(s_damage_data) - sizeof(damage_data->definition_index));
	damage_data->definition_index = definition_index;
	damage_data->global_material_type = k_global_material_type_invalid;
	damage_data->damage_owner.damage_owner_object_index = NONE;
	damage_data->damage_owner.damage_owner_player_index = NONE;
	damage_data->damage_owner.damage_owner_team_index = NONE;
	damage_data->collision_damage_object_index = NONE;
	scenario_location_clear(&damage_data->location);
	damage_data->damage_creating_object_index = NONE;
	damage_data->scale = 1.0f;
	damage_data->shake_scale = 1.0f;
	damage_data->multiplier = 1.0f;
	damage_data->shot_id = NONE;
	damage_data->damage_reporting_info = _damage_reporting_type_unknown;
}

void damage_compute_damage_owner_from_object_index(long object_index, s_damage_owner *damage_owner)
{
	if (object_index != NONE)
	{
		match_vassert(THIS_FILE, 969, object_try_and_get_and_verify_type(object_index, _object_mask_all), "DAMAGE WARNING: tried to compute a damage owner from an invalid object index");

		object_datum *object = object_get(object_index);
		bool object_controller_found = false;

		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum *unit = (unit_datum *)object;

			if (unit->unit.motion_control_unit_index != NONE)
			{
				object_controller_found = true;
				damage_compute_damage_owner_from_object_index(unit->unit.motion_control_unit_index, damage_owner);
			}
			else if (unit->unit.actor_index != NONE || unit->unit.player_index != NONE)
			{
				object_controller_found = true;
				damage_owner->damage_owner_object_index = object_index;
				damage_owner->damage_owner_player_index = unit->unit.player_index;
				damage_owner->damage_owner_team_index = unit->unit.team_index;
			}
		}

		if (!object_controller_found)
		{
			object_get_damage_owner(object_index, damage_owner);
		}
	}
	else
	{
		*damage_owner = *global_damage_owner_unknown;
	}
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

void object_deplete_body(long object_index, s_damage_owner const *depleter, bool can_euthanize_parents, bool special_death, bool report_event, long unknown_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1039, depleter);

	if (!object->object.damage_flags.test(_object_dead_bit))
	{
		object->object.damage_flags.set(_object_dead_bit, true);

		if (game_is_campaign() && report_event)
		{
			game_incidents_report_damage_kill(depleter->damage_owner_player_index, depleter->damage_owner_object_index, object_index, report_event, unknown_index);
		}

		object_update_collision_culling(object_index);
		s_damage_response_data response_data = { 0 };
		response_data.being_damaged_flags = special_death ? FLAG(_object_being_damaged_special_death_bit) : 0;
		simulation_action_object_update(object_index, FLAG(_simulation_object_update_dead_bit));

		if (game_is_campaign())
		{
			struct
			{
				long event_type;
				long object_index;
			} event_data = { 0x1a, object_index };

			achievement_manager_record_event(get_achievement_manager_singleton(), &event_data, NONE);
		}

		if (!game_is_predicted())
		{
			s_model_damage_info const *damage_info = object_get_damage_info(object_index);

			if (damage_info)
			{
				for (long damage_section_index = 0; damage_section_index < damage_info->damage_sections.count; damage_section_index++)
				{
					s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

					if (TEST_BIT(damage_section->flags, _damage_section_takes_full_damage_when_parent_dies_bit))
					{
						damage_section_deplete(damage_info, object_index, depleter, damage_section_index, &response_data);
					}
				}
			}
		}

		if (!game_is_predicted() && object->object.object_identifier.get_type() == _object_type_vehicle)
		{
			long child_object_index = object->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				object_datum *child_object = object_get(child_object_index);

				if (child_object->object.object_identifier.get_type() == _object_type_biped)
				{
					unit_datum *child_unit = (unit_datum *)child_object;

					if (child_unit->unit.parent_seat_index != NONE)
					{
						object_kill_instantly(child_object_index, false, false, false, depleter);
					}
				}

				child_object_index = child_object->object.next_object_index;
			}
		}

		object_deplete_shield(object_index);

		if (!game_is_predicted() && object->object.parent_object_index != NONE && can_euthanize_parents)
		{
			object_datum *parent_object = object_get(object->object.parent_object_index);

			if (parent_object->object.damage_flags.test(_object_hanging_on_to_life_bit)
				&& TEST_BIT(_object_mask_vehicle, parent_object->object.object_identifier.get_type()))
			{
				c_multi_unit_passenger_iterator passenger_iterator;
				bool last_passenger = true;

				passenger_iterator.begin(object->object.parent_object_index);

				while (passenger_iterator.next())
				{
					if (passenger_iterator.m_passenger_seat_index != NONE && passenger_iterator.m_passenger_unit_index != object_index)
					{
						last_passenger = false;
					}
				}

				if (last_passenger)
				{
					parent_object->object.damage_flags.set(_object_die_from_no_riders_bit, true);
					object_wake(object->object.parent_object_index);
				}
			}
		}

		if (response_data.destroyed_constraints != 0 || response_data.loosened_constraints != 0)
		{
			object_damage_constraints(object_index, response_data.destroyed_constraints, response_data.loosened_constraints);
		}

		if (TEST_BIT(response_data.being_damaged_flags, _object_being_damaged_body_destroyed_bit) && !game_is_predicted())
		{
			object_delete(object_index);
		}
	}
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

bool object_double_charge_shield(long object_index)
{
	object_datum *object = object_get(object_index);
	bool charged = object->object.shield_vitality <= 1.0f;

	if (charged)
	{
		object->object.damage_flags.set(_object_shield_over_charging_bit, true);

		if (object->object.shield_vitality == 0.0f)
		{
			object->object.shield_vitality = 0.01f;
		}

		object->object.shield_stun_ticks = 0;
		simulation_action_object_update(object_index, FLAG(_simulation_object_update_shield_vitality_bit));
	}

	return charged;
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

long area_of_effect_cause_damage(s_damage_data *damage_data, long ignore_object_index)
{
	s_damage_effect_definition *damage_effect_definition = (s_damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	match_assert(THIS_FILE, 1312, damage_effect_definition);
	long const k_aoe_object_count = 64;
	long object_indices[k_aoe_object_count];
	real radius = MAX(damage_effect_definition->cutoff_radius, MAX(damage_effect_definition->ai_stun_radius, damage_effect_definition->emp_radius));

	if (ice_cream_flavor_available(0x10) && !cinematic_in_progress())
	{
		radius += radius;
	}

	unsigned long type_flags = TEST_BIT(damage_effect_definition->flags, _damage_effect_area_damage_only_affects_players_bit) ? _object_mask_unit : 0;
	long object_count = objects_in_sphere(0, type_flags, &damage_data->location, &damage_data->origin, radius, object_indices, NUMBEROF(object_indices));
	long result_object_index = NONE;
	long result_unit_index = NONE;

	if (debug_damage_radius)
	{
		global_debug_damage_radius_data.ticks_remaining = game_seconds_integer_to_ticks(2);
		global_debug_damage_radius_data.center = damage_data->origin;
		global_debug_damage_radius_data.radius = radius;
	}

	SET_BIT(damage_data->flags, _damage_area_of_effect_bit, true);

	if (damage_effect_definition->shake_radius > radius)
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player->unit_index != NONE)
			{
				long top_level_object_index = object_get_ultimate_parent(player->unit_index);
				object_datum *top_level_object = object_get(top_level_object_index);

				if (object_count < k_aoe_object_count
					&& !point_in_sphere(&damage_data->origin, &top_level_object->object.bounding_sphere_center, top_level_object->object.bounding_sphere_radius + radius)
					&& point_in_sphere(&damage_data->origin, &top_level_object->object.bounding_sphere_center, (damage_effect_definition->shake_radius) + top_level_object->object.bounding_sphere_radius))
				{
					object_indices[object_count] = player->unit_index;
					object_count++;
				}
			}
		}
	}

	for (long index = 0; index < object_count; index++)
	{
		long object_index = object_indices[index];

		if (TEST_BIT(damage_effect_definition->flags, _damage_effect_area_damage_only_affects_players_bit) && player_index_from_unit_index(object_index) == NONE)
		{
			/* only players are affected */
		}
		else if (object_index == ignore_object_index)
		{
			/* the ignored object is not damaged */
		}
		else
		{
			unit_datum *unit = unit_try_and_get(object_index);
			s_damage_data local_damage_data = *damage_data;

			area_of_effect_cause_damage_to_object(&local_damage_data, object_index, false);
			result_object_index = object_index;

			if (unit && (result_unit_index == NONE || player_index_from_unit_index(object_index) != NONE))
			{
				result_unit_index = object_index;
			}
		}
	}

	if (!game_is_predicted())
	{
		breakable_surface_damage_area_of_effect(damage_data);
	}

	if (result_unit_index != NONE)
	{
		result_object_index = result_unit_index;
	}

	return result_object_index;
}

bool area_effect_infection_form_damage(long object_index, s_damage_data *damage_data, bool *damage_object)
{
	s_damage_effect_definition const *damage_effect_definition;
	object_datum *object = object_get(object_index);
	bool infection_form_damage = false;

	match_assert(THIS_FILE, 1562, damage_data);
	match_assert(THIS_FILE, 1563, damage_object);

	damage_effect_definition = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);

	if (*damage_object && TEST_BIT(match_assert_return(THIS_FILE, 1568, damage_effect_definition)->damage.flags, _damage_infection_form_pop_bit))
	{
		*damage_object = false;

		if (TEST_BIT(_object_mask_creature, object->object.object_identifier.get_type()))
		{
			creature_definition *creature_definition = (::creature_definition *)tag_get(CREATURE_DEFINITION_TAG, object->definition_index);

			if (creature_definition->creature.flags.test(_creature_definition_headcrab_bit)
				&& object_index != damage_data->damage_owner.damage_owner_object_index)
			{
				real toughness = game_difficulty_get_value(_game_difficulty_infection_form_toughness);

				*damage_object = true;

				if (TEST_BIT(damage_effect_definition->damage.flags, _damage_does_not_hurt_infection_forms_bit)
					&& TEST_BIT(damage_data->flags, _damage_damaged_one_object_bit))
				{
					*damage_object = false;
				}

				if (toughness > 0.0f && _real_random(get_random_seed_address(), "infection-form-chainreact", THIS_FILE, 1595) < toughness / 2.0f)
				{
					*damage_object = false;
				}

				if (*damage_object)
				{
					infection_form_damage = true;
				}
			}
		}
	}

	return infection_form_damage;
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

short object_model_targets_destroyed(long object_index, string_id model_target_name_id)
{
	short destroyed_count = 0;
	long current_object_index = object_index;
	bool found = false;

	while (current_object_index != NONE)
	{
		object_datum *object = (object_datum *)object_try_and_get_and_verify_type(current_object_index, _object_mask_all);
		if (object && (object_index == current_object_index || object->object.flags.test(_object_created_with_parent_bit)))
		{
			object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			match_assert(THIS_FILE, 2716, definition);
			if (definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
				long target_count = model_definition->targets.count;
				long target_index;

				for (target_index = 0; target_index < target_count; target_index++)
				{
					s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, target_index, s_model_target);
					if (target->marker_name == model_target_name_id)
					{
						object_marker marker;
						long found_marker_count = object_get_markers_by_string_id(current_object_index, target->marker_name, &marker, 1);

						found = true;
						if (found_marker_count == 0)
						{
							destroyed_count++;
						}
					}
				}
			}
		}

		if (current_object_index == NONE)
		{
		}
		else if (current_object_index == object_index)
		{
			match_assert(THIS_FILE, 2749, object);
			current_object_index = object->object.first_child_object_index;
		}
		else
		{
			match_assert(THIS_FILE, 2754, object);
			current_object_index = object->object.next_object_index;
		}
	}

	if (!found)
	{
		error(_error_silent, "object_model_target_destroyed: could not find model target [%s]!", string_id_get_string_const(model_target_name_id));
	}

	return destroyed_count;
}

bool object_model_target_destroyed(long object_index, string_id model_target_name_id)
{
	return object_model_targets_destroyed(object_index, model_target_name_id) > 0;
}

void object_damage_damage_section(long object_index, string_id damage_section_string_id, real damage)
{
	if (object_index != NONE)
	{
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);
		if (damage_info)
		{
			if (damage_section_string_id != _string_id_empty_string && damage_section_string_id != _string_id_invalid)
			{
				long damage_section_index;
				for (damage_section_index = 0; damage_section_index < damage_info->damage_sections.count; damage_section_index++)
				{
					s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
					if (damage_section->name == damage_section_string_id)
					{
						break;
					}
				}

				if (damage_section_index != damage_info->damage_sections.count)
				{
					s_damage_response_data response_data;

					csmemset(&response_data, 0, sizeof(response_data));
					damage_section_respond_to_damage(damage_info, object_index, global_damage_owner_unknown, damage_section_index, damage, &response_data, false);
					if (response_data.destroyed_constraints || response_data.loosened_constraints)
					{
						object_damage_constraints(object_index, response_data.destroyed_constraints, response_data.loosened_constraints);
					}
					if (TEST_BIT(response_data.being_damaged_flags, _object_being_damaged_body_destroyed_bit))
					{
						object_destroy(object_index);
					}
				}
				else
				{
					error(_error_silent, "object_damage_damage_section: damage section name %s not found", string_id_get_string_const(damage_section_string_id));
				}
			}
			else
			{
				error(_error_silent, "object_damage_damage_section: damage section name %s invalid", string_id_get_string_const(damage_section_string_id));
			}
		}
		else
		{
			error(_error_silent, "object_damage_damage_section: object [%s] has no damage info!", object_describe(object_index));
		}
	}
	else
	{
		error(_error_silent, "object_damage_damage_section: object not found!");
	}
}

void object_destroy(long object_index)
{
	object_datum *object = object_get(object_index);

	if (game_is_authoritative())
	{
		long flavor = 1;

		if (ice_cream_flavor_check_object_destroy(object_index, &flavor))
		{
			ice_cream_flavor_handle_object_destroy(object_index, flavor);
		}
	}

	object_deplete_body(object_index, global_damage_owner_unknown, true, false, false, NONE);

	{
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);
		s_damage_response_data response_data = { 0 };

		if (damage_info)
		{
			for (long damage_section_index = 0; damage_section_index < damage_info->damage_sections.count; damage_section_index++)
			{
				s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

				if (TEST_BIT(damage_section->flags, _damage_section_takes_full_damage_when_parent_destroyed_bit))
				{
					damage_section_deplete(damage_info, object_index, global_damage_owner_unknown, damage_section_index, &response_data);
				}
			}
		}
	}

	if (object->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_spawn_death_children(object_index);
	}

	object_destroy_notify_children(object_index);
	object_delete(object_index);
}

c_global_material_type object_get_material(long object_index, long collision_material_index)
{
	c_global_material_type global_material_type = k_global_material_type_invalid;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 2860, object_definition);
		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			s_model_material *material = TAG_BLOCK_GET_ELEMENT(&model_definition->materials, collision_material_index, s_model_material);
			global_material_type = material->runtime_material_type;
		}
	}

	return global_material_type;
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

void object_compute_damage_aftermath(long object_index, s_damage_data const *damage_data, s_damage_response_data const *response_data, s_damage_aftermath_result_data *result_data)
{
	object_datum const *object = object_get(object_index);

	profile_enter(L"object_compute_damage_aftermath");

	result_data->flags = 0;
	result_data->damage_definition_index = damage_data->definition_index;
	result_data->body_damage = response_data->body_damage;
	result_data->shield_damage = response_data->shield_damage;
	result_data->epicenter = damage_data->epicenter;
	result_data->damage_owner = damage_data->damage_owner;
	result_data->scale = damage_data->scale * damage_data->multiplier;
	result_data->shake_scale = damage_data->shake_scale;
	result_data->body_part = response_data->body_part;
	result_data->node_index = (short)response_data->node_index;
	result_data->area_of_effect_distance = damage_data->area_of_effect_distance;
	result_data->ping_type = _unit_ping_none;

	if (TEST_BIT(damage_data->flags, _damage_area_of_effect_bit))
	{
		result_data->direction = damage_data->aoe_force_direction;
	}
	else
	{
		result_data->direction = damage_data->direction;
	}

	result_data->damage_reporting_info = damage_data->damage_reporting_info;

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_body_depleted_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_body_depleted_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_body_destroyed_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_object_destroyed_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_shield_depleted_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_shield_depleted_bit, true);
	}

	if (TEST_BIT(damage_data->flags, _damage_no_statistics_bit))
	{
		SET_BIT(result_data->flags, 12, true);
	}

	if (TEST_BIT(damage_data->flags, _damage_area_of_effect_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_area_of_effect_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_by_friendly_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_damaged_by_friendly_bit, true);
	}

	if (TEST_BIT(damage_data->flags, _damage_silent_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_silent_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_killed_instantly_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_killed_instantly_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_headshot_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_headshot_bit, true);
	}

	if (TEST_BIT(damage_data->flags, _damage_outside_aoe_damage_range_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_outside_aoe_damage_range_bit, true);
	}

	if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_primary_recipient_bit))
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_primary_recipient_bit, true);
	}

	if (response_data->total_damage > 0.0f)
	{
		SET_BIT(result_data->flags, _object_damage_aftermath_any_damage_dealt_bit, true);
	}

	if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit))
	{
		unit_damage_aftermath_compute(object_index, response_data->being_damaged_flags, damage_data, result_data);
	}
	else if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_creature))
	{
		creature_damage_aftermath_compute(object_index, response_data->being_damaged_flags, damage_data, result_data);
	}

	profile_exit();
}

static long get_player_index_from_object_or_parents(long object_index)
{
	long current_object_index;
	long player_index = NONE;

	for (current_object_index = object_index; current_object_index != NONE; current_object_index = object_get(current_object_index)->object.parent_object_index)
	{
		long unit_index = current_object_index;
		unit_datum const *unit = unit_try_and_get(current_object_index);

		if (unit)
		{
			player_index = player_index_from_unit_index(unit_index);
			break;
		}
	}

	return player_index;
}

real compute_total_damage(s_damage_data *damage_data, s_damage_effect_definition *damage_effect_definition, damage_definition *damage_definition, long object_index, bool *damage_adjusted_for_difficulty)
{
	real damage_maximum;
	real total_damage;

	if (damage_definition->damage_lower_bound == damage_definition->damage_upper_bound)
	{
		damage_maximum = damage_definition->damage_lower_bound;
	}
	else
	{
		damage_maximum = _real_random_range(get_random_seed_address(), "damage-amount", THIS_FILE, 3862, damage_definition->damage_lower_bound, damage_definition->damage_upper_bound);
	}

	total_damage = (1.0f - damage_data->scale) * damage_definition->damage_minimum + damage_data->scale * damage_maximum;
	total_damage *= damage_data->multiplier;

	if (debug_damage_this_event && debug_damage_verbose)
	{
		error(_error_silent, "damage min %.1f max (%.1f-%.1f, random=%.1f) scale %.3f mult %.3f= %.1f",
			damage_definition->damage_minimum,
			damage_definition->damage_lower_bound,
			damage_definition->damage_upper_bound,
			damage_maximum,
			damage_data->scale,
			damage_data->multiplier,
			total_damage);
	}

	if (damage_data->damage_owner.damage_owner_object_index != NONE)
	{
		long owner_unit_index = damage_data->damage_owner.damage_owner_object_index;
		unit_datum const *owner_unit = unit_try_and_get(owner_unit_index);

		if (owner_unit)
		{
			if (owner_unit->unit.weapon_control_unit_index != NONE)
			{
				owner_unit_index = owner_unit->unit.weapon_control_unit_index;
				owner_unit = unit_get(owner_unit_index);
			}

			long owner_actor_index = owner_unit->unit.actor_index;

			if (owner_actor_index != NONE && TEST_BIT(global_damage_control_flags, _damage_control_ai_damage_adjust_bit))
			{
#ifndef TAG_BUILD
				ai_adjust_damage(owner_actor_index, damage_data, &total_damage);

#endif
				if (debug_damage_this_event && debug_damage_verbose)
				{
					error(_error_silent, "ai adjusted damage to %.1f", total_damage);
				}
			}

			if (game_is_campaign())
			{
				object_datum const *object = object_get(object_index);

				if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
				{
					unit_datum const *unit = unit_get(object_index);

					if (unit->unit.flags.test(_unit_only_takes_damage_from_players_team_bit))
					{
						if (owner_unit->unit.team_index == _campaign_team_player)
						{
						}
						else
						{
							total_damage = 0.0f;
						}
					}
				}
			}
		}
	}

	if (game_engine_running() && TEST_BIT(global_damage_control_flags, _damage_control_game_engine_damage_adjust_bit))
	{
		real multiplier = game_engine_get_damage_multiplier(damage_data->damage_owner.damage_owner_player_index, get_player_index_from_object_or_parents(object_index));

		total_damage *= multiplier;

		if (multiplier == 0.0f)
		{
			damage_data->area_of_effect_emp = false;
		}

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "multiplayer game engine multiplier= %.3f, adjusted damage %.1f", multiplier, total_damage);
		}
	}
	else if (damage_data->damage_owner.damage_owner_team_index != NONE
		&& game_is_campaign()
		&& game_team_is_enemy(damage_data->damage_owner.damage_owner_team_index, _campaign_team_player)
		&& TEST_BIT(global_damage_control_flags, _damage_control_campaign_damage_adjust_bit))
	{
		real multiplier = game_difficulty_get_value(_game_difficulty_enemy_damage_scale);

		total_damage *= multiplier;
		*damage_adjusted_for_difficulty = true;

		if (debug_damage_this_event && debug_damage_verbose)
		{
			error(_error_silent, "difficulty multiplier= %.3f, adjusted damage %.1f", multiplier, total_damage);
		}
	}

	if ((cheat.chevy || (game_is_multiplayer() && ((c_flags_no_init<e_game_engine_flags, unsigned long, 16> const *)&current_game_variant()->game_engine_flags)->test((e_game_engine_flags)15)))
		&& TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_vehicle))
	{
		total_damage = 0.0f;
	}

	if (cheat.deathless_player && object_is_or_contains_player(object_index))
	{
		total_damage = 0.0f;
	}

	return total_damage;
}

void damage_spawn_effect_from_marker_name(long definition_index, long object_index, s_damage_owner const *damage_owner, string_id marker_name, bool unattached)
{
	object_marker marker;
	long found_marker_count = object_get_markers_by_string_id(object_index, marker_name, &marker, 1);

	if (marker_name != _string_id_invalid && marker_name != _string_id_empty_string && found_marker_count == 0)
	{
		error(_error_silent, "### damage effect error: marker <%s> not found", string_id_get_string_const(marker_name));
	}

	if (!unattached)
	{
		effect_new_attached_from_marker_name(definition_index, damage_owner, object_index, NONE, marker_name, 1.0f, 1.0f, NULL, NULL);
	}
	else
	{
		object_marker marker2;
		real_vector3d translational_velocity;
		s_effect_vector effect_vectors[3];

		if (marker_name == _string_id_empty_string)
		{
			marker_name = _string_id_root;
		}

		object_get_markers_by_string_id(object_index, marker_name, &marker2, 1);
		object_get_velocities(object_index, &translational_velocity, NULL);
		build_gravity_effect_vectors(&marker2.matrix.position, effect_vectors);
		effect_vectors[2].name = marker_name;
		effect_vectors[2].position = marker2.matrix.position;
		effect_vectors[2].forward = marker2.matrix.forward;
		effect_new_unattached_from_markers_ex(definition_index, damage_owner, marker_name, &translational_velocity, NUMBEROF(effect_vectors), effect_vectors, 1.0f, 1.0f, NULL, NULL, _effect_deterministic);
	}
}

static void damage_effect_new_on_object(long effect_definition_index, long object_index, s_damage_owner const *damage_owner)
{
	effect_new_from_object(effect_definition_index, damage_owner, object_index, 0.0f, 0.0f, NULL, NULL);
}

bool damage_section_response_is_valid(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, long response_index)
{
	s_model_damage_section const *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
	s_instantaneous_damage_response const *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);
	bool valid = true;

	match_assert(THIS_FILE, 4130, !game_is_predicted());

	{
		long region_count;
		char *region_permutation_indices;
		char *region_render_permutation_indices;
		object_region_information *region_information;

		object_get_region_information(object_index, &region_count, &region_permutation_indices, &region_render_permutation_indices, &region_information);

		if (response->transition_region_swap.runtime_region_index >= 0
			&& response->transition_region_swap.runtime_region_index < region_count
			&& region_information[response->transition_region_swap.runtime_region_index].region_state >= response->transition_region_swap.new_state)
		{
			valid = false;
		}
	}

	return valid;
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

void render_debug_object_damage(void)
{
	if (debug_damage_radius)
	{
		global_debug_damage_radius_data.ticks_remaining = MAX(global_debug_damage_radius_data.ticks_remaining - 1, 0);

		if (global_debug_damage_radius_data.ticks_remaining > 0)
		{
			render_debug_sphere(true, &global_debug_damage_radius_data.center, global_debug_damage_radius_data.radius, global_real_argb_red);
		}
	}

	if (debug_damage)
	{
		rectangle2d bounds = render.camera.window_bounds;
		char textstring[2048];

		bounds.x0 += 320;

		if (global_debug_damage_object_index == NONE)
		{
			csnzprintf(textstring, sizeof(textstring), "no object to debug|n(point and press space)");
		}
		else
		{
			object_datum *object = (object_datum *)object_try_and_get_and_verify_type(global_debug_damage_object_index, _object_mask_all);

			if (object)
			{
				csnzprintf(textstring, sizeof(textstring), "%s|nbody %0.3f|n  current %0.3f|n  recent %0.3f|nshield %0.3f|n  current %0.3f|n  recent %0.3f|n",
					strrchr(tag_get_name(object->definition_index), '\\'),
					object->object.body_vitality,
					object->object.current_body_damage,
					object->object.recent_body_damage,
					object->object.shield_vitality,
					object->object.current_shield_damage,
					object->object.recent_shield_damage);

				s_model_damage_info const *damage_info = object_get_damage_info(global_debug_damage_object_index);

				if (damage_info && damage_info->damage_sections.count > 0)
				{
					object_damage_section *object_damage_sections;
					long damage_section_count;

					object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(global_debug_damage_object_index, object, &match_assert_return(THIS_FILE, 4952, object)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

					damage_section_count = MIN(damage_section_count, damage_info->damage_sections.count);
					csnzappendf(textstring, sizeof(textstring), "damage sections|n");

					for (long damage_section_index = 0; damage_section_index < damage_section_count; damage_section_index++)
					{
						s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);

						csnzappendf(textstring, sizeof(textstring), "  %s %0.3f|n", string_id_get_string_const(damage_section->name), 1.0f - object_damage_sections[damage_section_index].current_damage / 255.0f);
					}
				}
			}
			else
			{
				global_debug_damage_object_index = NONE;
			}
		}

		draw_string_set_font(_terminal_font);
		draw_string_set_format(_text_style_plain, _text_justification_left, 0);
		draw_string_set_color(global_real_argb_white);
		draw_string_set_shadow_color(global_real_argb_black);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, textstring);

		if (input_key_frames_down(_key_space) > 0)
		{
			long ignore_object_index = USER_GET_UNIT_INDEX(render.user_index);
			collision_result collision;
			real_vector3d v;

			scale_vector3d(&render.camera.forward, 50.0f, &v);

			if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_objects_bit), &render.camera.position, &v, ignore_object_index, NONE, &collision))
			{
				match_assert(THIS_FILE, 5236, collision.type==_collision_result_object);

				global_debug_damage_object_index = collision.object_index;
			}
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

bool object_constraint_is_broken(long object_index, e_physics_model_constraint_type constraint_type, long constraint_index)
{
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);
	object_datum *object = object_get(object_index);
	bool broken = false;

	if (damage_info)
	{
		for (long damage_constraint_index = 0; damage_constraint_index < damage_info->damage_constraint_infos.count; damage_constraint_index++)
		{
			s_damage_constraint_info *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, damage_constraint_index, s_damage_constraint_info);

			if (constraint_info->runtime_constraint_index == constraint_index && constraint_info->runtime_constraint_type == constraint_type)
			{
				broken = TEST_BIT(object->object.destroyed_constraints, damage_constraint_index);
				break;
			}
		}
	}

	return broken;
}

bool object_constraint_is_loosened(long object_index, e_physics_model_constraint_type constraint_type, long constraint_index)
{
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);
	object_datum *object = object_get(object_index);
	bool loosend = false;

	if (damage_info)
	{
		for (long damage_constraint_index = 0; damage_constraint_index < damage_info->damage_constraint_infos.count; damage_constraint_index++)
		{
			s_damage_constraint_info *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, damage_constraint_index, s_damage_constraint_info);

			if (constraint_info->runtime_constraint_index == constraint_index && constraint_info->runtime_constraint_type == constraint_type)
			{
				loosend = TEST_BIT(object->object.loosened_constraints, damage_constraint_index);
				break;
			}
		}
	}

	return loosend;
}

void object_damage_handle_resurrection(long object_index)
{
	if (!game_is_predicted())
	{
		object_datum *object = object_get(object_index);
		s_model_damage_info const *damage_info = object_get_damage_info(object_index);

		object->object.damage_flags.set_unsafe(0);

		if (damage_info)
		{
			object_damage_section *object_damage_sections;
			long damage_section_count;

			object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 5206, object)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);
			long section_index;

			for (section_index = 0; section_index < damage_info->damage_sections.count; section_index++)
			{
				s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, section_index, s_model_damage_section);

				if (TEST_BIT(damage_section->flags, _damage_section_restored_on_resurrection_bit))
				{
					if (!object_damage_sections)
					{
						break;
					}

					object_damage_sections[section_index].response_flags = 0;

					if (damage_section->runtime_resurrection_restored_region_index != NONE)
					{
						object_set_model_state(object_index, damage_section->runtime_resurrection_restored_region_index, _model_state_default, true);
					}
				}
			}
		}
	}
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

void damage_section_damage_all_constraints(s_model_damage_info const *damage_info, s_instantaneous_damage_response const *response, word object_constraint_damage_flags, word *damage_response_constraint_damage_flags)
{
	match_assert(THIS_FILE, 4666, damage_info!=NULL);
	match_assert(THIS_FILE, 4667, response!=NULL);
	match_assert(THIS_FILE, 4668, damage_response_constraint_damage_flags!=NULL);

	for (long constraint_index = 0; constraint_index < damage_info->damage_constraint_infos.count; constraint_index++)
	{
		s_damage_constraint_info const *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, constraint_index, s_damage_constraint_info);

		if (constraint_info->constraint_group_name == response->constraint_name_or_group_name
			&& !TEST_BIT(object_constraint_damage_flags, constraint_index))
		{
			SET_BIT(*damage_response_constraint_damage_flags, constraint_index, true);
		}
	}
}

void damage_section_deplete(s_model_damage_info const *damage_info, long object_index, s_damage_owner const *damage_owner, long damage_section_index, s_damage_response_data *response_data)
{
	object_datum *object = object_get(object_index);
	s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
	object_damage_section *object_damage_section;
	long response_index;

	match_assert(THIS_FILE, 4936, !game_is_predicted());

	{
		::object_damage_section *object_damage_sections;
		long damage_section_count;

		object_damage_sections = (::object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 4943, object)->object.damage_sections, sizeof(::object_damage_section), &damage_section_count);

		match_assert(THIS_FILE, 4945, damage_section_index>=0 && damage_section_index<damage_section_count);

		object_damage_section = &object_damage_sections[damage_section_index];
	}

	for (response_index = 0; response_index < damage_section->instantaneous_health_responses.count; response_index++)
	{
		if (!TEST_BIT(object_damage_section->response_flags, response_index))
		{
			s_instantaneous_damage_response *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);
			real section_relative_damage = 1.0f;

			if (response->damage_threshold == 0.0f)
			{
				if (response->skip_fraction != 0.0f && _real_random(get_random_seed_address(), "damage response skip fraction", THIS_FILE, 4964) < response->skip_fraction)
				{
					/* skipped at random */
				}
				else if (section_relative_damage > response->total_damage_threshold && TEST_BIT(response->response_flags, _damage_response_fire_only_under_threshold_bit))
				{
					/* the section is above the threshold */
				}
				else if (section_relative_damage < response->total_damage_threshold && !TEST_BIT(response->response_flags, _damage_response_fire_only_under_threshold_bit))
				{
					/* the section is below the threshold */
				}
				else if (TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_special_death_bit) && TEST_BIT(response->response_flags, _damage_response_fires_on_non_special_death_bit))
				{
					/* only for normal deaths */
				}
				else if (!TEST_BIT(response_data->being_damaged_flags, _object_being_damaged_special_death_bit) && TEST_BIT(response->response_flags, _damage_response_fires_on_special_death_bit))
				{
					/* only for special deaths */
				}
				else if (response->response_delay_seconds > 0.0f)
				{
					if (object_damage_section->timed_response_timer != 0 && object_damage_section->timed_response_index != response_index)
					{
						damage_section_response_fire(damage_info, object_index, damage_owner, damage_section_index, object_damage_section->timed_response_index, response_data, false);
					}

					object_damage_section->timed_response_index = response_index;
					object_damage_section->timed_response_timer = game_seconds_to_ticks_round(response->response_delay_seconds);

					if (response->response_delay_effect.index != NONE)
					{
						damage_spawn_effect_from_marker_name(response->response_delay_effect.index, object_index, damage_owner, response->response_delay_effect_effect_marker_name, TEST_BIT(response->response_flags, _damage_response_force_unattached_effects_bit));
						simulation_action_damage_section_response(object_index, damage_section_index, response_index, _damage_section_response_effect_only);
					}
				}
				else
				{
					damage_section_response_fire(damage_info, object_index, damage_owner, damage_section_index, response_index, response_data, false);
				}
			}
		}
	}

	object_damage_section->current_damage = UNSIGNED_CHAR_MAX;
}

void damage_section_response_fire_from_simulation_event(long object_index, long damage_section_index, long response_index, e_damage_section_response_type response_type)
{
	s_model_damage_info const *damage_info = object_get_damage_info(object_index);

	match_assert(THIS_FILE, 5564, game_is_predicted());
	match_assert(THIS_FILE, 5565, object_index != NONE);
	match_assert(THIS_FILE, 5566, damage_section_index != NONE);
	match_assert(THIS_FILE, 5567, response_index != NONE);

	if (damage_info)
	{
		s_damage_owner damage_owner = { 0 };

		damage_owner.damage_owner_object_index = NONE;
		damage_owner.damage_owner_player_index = NONE;
		damage_owner.damage_owner_team_index = NONE;

		if (response_type == _damage_section_response_effect_only)
		{
			s_model_damage_section *damage_section = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_sections, damage_section_index, s_model_damage_section);
			s_instantaneous_damage_response *response = TAG_BLOCK_GET_ELEMENT(&damage_section->instantaneous_health_responses, response_index, s_instantaneous_damage_response);

			match_assert(THIS_FILE, 5583, response->response_delay_effect.index != NONE);

			damage_spawn_effect_from_marker_name(response->response_delay_effect.index, object_index, &damage_owner, response->response_delay_effect_effect_marker_name, TEST_BIT(response->response_flags, _damage_response_force_unattached_effects_bit));
		}
		else if (response_type == _damage_section_response_fire)
		{
			s_damage_response_data damage_response_data = { 0 };

			damage_section_response_fire(damage_info, object_index, &damage_owner, damage_section_index, response_index, &damage_response_data, false);
		}
		else
		{
			match_unreachable(THIS_FILE, 5610);
		}
	}
}

void object_kill_instantly(long object_index, bool silent, bool no_statistics, bool bypass_cheats, s_damage_owner const *damage_owner)
{
	object_datum *object = object_get(object_index);

	if (!object->object.damage_flags.test(_object_dead_bit))
	{
		s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

		if (falling_damage->falling_damage.index != NONE)
		{
			s_damage_data damage_data;

			memset(&damage_data, 0, sizeof(s_damage_data));
			damage_data.definition_index = falling_damage->falling_damage.index;
			damage_data.global_material_type = k_global_material_type_invalid;
			damage_data.damage_owner.damage_owner_object_index = NONE;
			damage_data.damage_owner.damage_owner_player_index = NONE;
			damage_data.damage_owner.damage_owner_team_index = NONE;
			damage_data.collision_damage_object_index = NONE;
			scenario_location_clear(&damage_data.location);
			damage_data.damage_creating_object_index = NONE;
			damage_data.scale = 1.0f;
			damage_data.shake_scale = 1.0f;
			damage_data.multiplier = 1.0f;
			damage_data.shot_id = NONE;
			damage_data.damage_reporting_info = _damage_reporting_type_unknown;
			damage_data.scale = 1.0f;

			if (damage_owner)
			{
				damage_data.damage_owner = *damage_owner;
			}

			SET_BIT(damage_data.flags, _damage_kill_instantly_bit, true);
			SET_BIT(damage_data.flags, _damage_silent_bit, silent);
			SET_BIT(damage_data.flags, _damage_no_statistics_bit, no_statistics);
			SET_BIT(damage_data.flags, _damage_bypass_cheats_bit, bypass_cheats);

			if (game_is_campaign())
			{
				game_incidents_report_damage_kill(NONE, NONE, object_index, 0xff, NONE);
			}

			object_cause_damage_simple(&damage_data, object_index);
		}
	}
}

void object_cause_fatal_damage_aftermath(long object_index)
{
	object_datum *object = object_get(object_index);

	if (!object->object.damage_flags.test(_object_dead_bit))
	{
		s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

		match_assert(THIS_FILE, 5935, falling_damage);

		if (falling_damage->falling_damage.index != NONE)
		{
			bool object_is_unit = TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit);
			bool unit_is_already_dying = object_is_unit ? unit_is_dying(object_index) : false;

			if (TEST_BIT(_object_mask_biped, object->object.object_identifier.get_type()))
			{
				biped_datum *biped = biped_get(object_index);
				real falling_velocity;
				real_vector3d translational_velocity;

				object_get_velocities(object_index, &translational_velocity, NULL);
				falling_velocity = -translational_velocity.k;

				if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground &&
					falling_velocity > falling_damage->runtime_maximum_falling_velocity &&
					biped->unit.player_index != NONE)
				{
					director_set_quick_death_camera(object_index);
				}
			}

			object_deplete_shield(object_index);
			object->object.body_vitality = 0.0f;
			object_deplete_body(object_index, global_damage_owner_unknown, true, false, false, NONE);

			{
				s_damage_data damage_data;
				s_damage_response_data response_data;
				s_damage_aftermath_result_data result_data;
				unsigned long being_damaged_flags;

				memset(&damage_data, 0, sizeof(s_damage_data));
				damage_data.definition_index = falling_damage->falling_damage.index;
				damage_data.global_material_type = k_global_material_type_invalid;
				damage_data.damage_owner.damage_owner_object_index = NONE;
				damage_data.damage_owner.damage_owner_player_index = NONE;
				damage_data.damage_owner.damage_owner_team_index = NONE;
				damage_data.collision_damage_object_index = NONE;
				scenario_location_clear(&damage_data.location);
				damage_data.damage_creating_object_index = NONE;
				damage_data.scale = 1.0f;
				damage_data.shake_scale = 1.0f;
				damage_data.multiplier = 1.0f;
				damage_data.shot_id = NONE;
				damage_data.damage_reporting_info = _damage_reporting_type_unknown;
				damage_data.scale = 1.0f;
				SET_BIT(damage_data.flags, _damage_kill_instantly_bit, true);

				being_damaged_flags = 0;
				SET_BIT(being_damaged_flags, _object_being_damaged_body_depleted_bit, true);
				SET_BIT(being_damaged_flags, _object_being_damaged_shield_depleted_bit, true);
				SET_BIT(being_damaged_flags, _object_being_damaged_killed_instantly_bit, true);

				memset(&response_data, 0, sizeof(response_data));
				response_data.shield_damage = 1.0f;
				response_data.body_damage = 1.0f;
				response_data.being_damaged_flags = being_damaged_flags;
				response_data.body_part = NONE;
				response_data.total_damage = k_real_max;

				object_compute_damage_aftermath(object_index, &damage_data, &response_data, &result_data);

				if (unit_is_already_dying)
				{
					result_data.ping_type = _unit_ping_none;
				}

				object_apply_damage_aftermath(object_index, &result_data);
			}
		}
	}
}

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




bool area_effect_damage_test_obstruction(long object_index, real_point3d const *closest_point, s_damage_data const *damage_data)
{
	object_datum *object = object_get(object_index);
	s_damage_effect_definition const *damage_effect_definition = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_data->definition_index);
	bool obstructed = true;

	collision_log_begin_user(THIS_FILE, 1420, _collision_user_area_damage);

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type())
		&& match_assert_return(THIS_FILE, 1423, damage_effect_definition)->damage.area_of_effect_core_radius > _real_epsilon)
	{
		real_vector3d x_axis;
		real_vector3d y_axis;

		obstructed = true;

		{
			real_vector3d axis;

			vector_from_points3d(&damage_data->epicenter, closest_point, &axis);
			normalize3d(perpendicular3d(&axis, &x_axis));
			normalize3d(cross_product3d(&axis, &x_axis, &y_axis));
		}

		for (long core_index = 0; core_index < NUMBER_OF_AREA_OF_EFFECT_CORE_RAYS; core_index++)
		{
			collision_result collision;
			real_vector3d offset;
			real_point3d offset_point;

			switch (core_index)
			{
			case 0:
				scale_vector3d(&x_axis, damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 1:
				scale_vector3d(&x_axis, -damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 2:
				scale_vector3d(&y_axis, damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 3:
				scale_vector3d(&y_axis, -damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			}

			collision_test_vector(_collision_test_for_damage_flags, &damage_data->epicenter, &offset, object_get_ultimate_parent(object_index), damage_data->damage_creating_object_index, &collision);
			offset_point = collision.point;
			obstructed = collision_test_line(_collision_test_for_damage_obstruction_flags, &offset_point, closest_point, object_get_ultimate_parent(object_index), damage_data->damage_creating_object_index, &collision);

			if (!obstructed)
			{
				break;
			}
		}
	}
	else
	{
		collision_result collision;

		obstructed = collision_test_line(_collision_test_for_damage_obstruction_flags, &damage_data->epicenter, closest_point, object_get_ultimate_parent(object_index), damage_data->damage_creating_object_index, &collision);
	}

	collision_log_end_user(THIS_FILE, 1494);

	return obstructed;
}

void damage_section_damage_one_constraint(s_model_damage_info const *damage_info, s_instantaneous_damage_response const *response, word object_constraint_damage_flags, word *damage_response_constraint_damage_flags)
{
	real total_scale = 0.0f;

	match_assert(THIS_FILE, 4619, damage_info!=NULL);
	match_assert(THIS_FILE, 4620, response!=NULL);
	match_assert(THIS_FILE, 4621, damage_response_constraint_damage_flags!=NULL);

	for (long constraint_index = 0; constraint_index < damage_info->damage_constraint_infos.count; constraint_index++)
	{
		s_damage_constraint_info const *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, constraint_index, s_damage_constraint_info);

		if (!TEST_BIT(object_constraint_damage_flags, constraint_index)
			&& constraint_info->constraint_group_name == response->constraint_name_or_group_name)
		{
			total_scale += constraint_info->group_probability_scale;
		}
	}

	real cutoff = (_real_random_range(get_random_seed_address(), "constraint breakage", THIS_FILE, 4635, 0.0f, total_scale));
	real running_total = 0.0f;

	for (long constraint_index = 0; constraint_index < damage_info->damage_constraint_infos.count; constraint_index++)
	{
		s_damage_constraint_info const *constraint_info = TAG_BLOCK_GET_ELEMENT(&damage_info->damage_constraint_infos, constraint_index, s_damage_constraint_info);

		if (!TEST_BIT(object_constraint_damage_flags, constraint_index)
			&& constraint_info->constraint_group_name == response->constraint_name_or_group_name)
		{
			running_total += constraint_info->group_probability_scale;

			if (running_total >= cutoff)
			{
				SET_BIT(*damage_response_constraint_damage_flags, constraint_index, true);
				break;
			}
		}
	}
}
