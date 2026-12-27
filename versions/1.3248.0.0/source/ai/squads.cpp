#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_script.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/swarms.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <math.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\squads.cpp"

#define k_maximum_squads 335
#define k_maximum_squad_groups 100
#define k_maximum_starting_locations 32

static real const k_maximum_squad_adoption_distance = 15.0f;

/* ---------- macros */

#define SQUAD_GET(squad_index) (DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum))
#define SQUAD_GROUP_GET(squad_group_index) (DATUM_GET_ABSOLUTE(squad_group_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index), squad_group_datum))
#define squad_definition_get(squad_index) (TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition))
#define squad_group_definition_get(squad_group_index) (TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squad_groups, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index), struct squad_group_definition))

/* ---------- types */

#ifdef TAG_BUILD

struct actor_starting_location_definition_v1
{
	real_point3d position;
	real facing;
	short pad10[4];
	short character_palette_index;
	short weapon_palette_index;
	unsigned long unused1C[3];
	tag_reference weapon;
	unsigned long unused38[3];
	short grenade_type;
	short pad46;
};

struct actor_starting_location_definition_v2
{
	c_old_string_id name;
	real_point3d position;
	real facing;
	short pad14[2];
	unsigned long unused18;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused24[2];
	short grenade_type;
	short pad2E;
	unsigned long unused30;
};

struct actor_starting_location_definition_v3
{
	c_old_string_id name;
	real_point3d position;
	real facing;
	short pad14[2];
	unsigned long flags;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused24[2];
	short grenade_type;
	short pad2E;
};

struct actor_starting_location_definition_v4
{
	c_old_string_id name;
	real_point3d position;
	short reference_frame;
	short pad12;
	real facing;
	unsigned long flags;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused24[2];
	short grenade_type;
	short swarm_count;
	string_id variant_name;
	string_id vehicle_variant_name;
};

struct actor_starting_location_definition_v5
{
	c_old_string_id name;
	real_point3d position;
	short reference_frame;
	short pad12;
	real_euler_angles2d facing_angles;
	unsigned long flags;
	short character_palette_index;
	short weapon_palette_index;
	short vehicle_type_index;
	short seat_preference;
	unsigned long unused28[2];
	short grenade_type;
	short swarm_count;
	string_id variant_name;
	string_id vehicle_variant_name;
	real initial_movement_distance;
	short emitter_index;
	short pad42;
};

struct move_position_definition
{
	real_point3d position;
	real facing;
	real weight;
	real time_lower_bound;
	real time_upper_bound;
	short animation_index;
	char sequence_id;
	byte pad1F;
	unsigned long unused20[11];
	long surface_index;
};

struct squad_definition_v1
{
	char name[32];
	unsigned long unused20[2];
	unsigned long flags;
	short pad2C;
	short team_index;
	unsigned long unused30[7];
	short parent_index;
	short maneuver_to_squad_index;
	real squad_delay_time;
	unsigned long unused54[10];
	short normal_diff_count;
	short insane_diff_count;
	short major_upgrade;
	short pad82[3];
	short character_palette_index;
	short initial_zone_index;
	short weapon_palette_index;
	short pad8E;
	tag_reference weapon;
	unsigned long unusedA0[2];
	short grenade_type;
	short initial_orders_index;
	unsigned long unusedAC[6];
	tag_block move_positions;                     /* move_position_definition */
	tag_block starting_locations;                 /* actor_starting_location_definition */
	tag_block unusedDC;
};

struct squad_definition_v2
{
	char name[32];
	unsigned long flags;
	short team_index;
	short parent_index;
	unsigned long unused28[3];
	real squad_delay_time;
	unsigned long unused38[3];
	short normal_diff_count;
	short insane_diff_count;
	short major_upgrade;
	short pad4A;
	unsigned long unused4C[3];
	short vehicle_type_index;
	short character_palette_index;
	short initial_zone_index;
	short weapon_palette_index;
	short grenade_type;
	short initial_orders_index;
	string_id vehicle_variant_name;
	unsigned long unused68[2];
	tag_block starting_locations;                 /* actor_starting_location_definition */
	unsigned long unused7C[3];
};

#endif

struct squad_group_iterator
{
	c_data_iterator<squad_group_datum> iterator;
	long index;
};

/* ---------- prototypes */

void squads_build_hierarchy(void);
void squad_new(squad_definition *squad_definition);
void squad_group_new(squad_group_definition *squad_group_definition);
static void ai_handle_squad_group_placement(long squad_group_index, c_static_flags<k_maximum_squad_groups> *groups_visited);
static long emitter_index_get_runtime_object_index(short emitter_index);
static bool starting_location_emitter_is_usable(long squad_index, short starting_location_index);
static bool emitter_is_usable(long vehicle_index);
static void mark_unusable_starting_locations(long squad_index, c_static_flags<k_maximum_starting_locations> *disallowed_locations);
void squad_add_vehicle(long squad_index, long vehicle_index);
static void squad_run_placement_script(long actor_index, long squad_index, short starting_location_index);
void squads_test_activation(void);
static bool squad_test_activation_cluster_bit_vector(long squad_index, long bit_vector_size, unsigned long const *bit_vector);
void squad_groups_test_activation(void);
void squad_group_test_activation(long squad_group_index);
void squad_groups_update_status(void);
void squad_group_update_status(long squad_group_index);
void squads_update_orders(void);
void squad_group_update_orders(long squad_group_index, long forced_order_index);
void squad_update_orders(long squad_index, long forced_order_index);
void squad_group_change_order(long squad_group_index, short order_index, bool locked);
void hierarchical_set_orders_helper(long squad_group_index, short order_index, bool root);
bool squad_group_valid_orders(squad_group_datum *squad_group);
orders_definition *squad_group_get_orders(squad_group_datum *squad_group);
static long squad_place_actor(short squad_index, short starting_location_index, long emitter_object_index, bool run_garbage_collection);
static short squad_get_actor_starting_location(long squad_index, c_static_flags<k_maximum_starting_locations> *available_flags, c_static_flags<k_maximum_starting_locations> *unusable_flags);
static short starting_location_get_priority(actor_starting_location_definition *starting_location);
static void squad_reset_starting_locations(short squad_index, c_static_flags<k_maximum_starting_locations> *available_flags);
static bool squad_activate(long squad_index);
static void squad_deactivate(long squad_index);
static void squad_group_activate(long squad_group_index);
void calculate_dynamic_areas(long squad_index, long order_index);
void squad_group_iterator_new(squad_group_iterator *iterator);
squad_group_datum *squad_group_iterator_next(squad_group_iterator *iterator);
void squad_group_add_group_child(long parent_index, long child_index);
void squad_group_add_leaf_child(long parent_index, long child_index);
#ifdef DEBUG
void debug_print_orders(char *name, long old_order_index, long new_order_index);
#else
#define debug_print_orders(name, old_order_index, new_order_index) ((void)0)
#endif

/* ---------- globals */

s_data_array *squad_data;
s_data_array *squad_group_data;
c_static_flags<k_behavior_names_count> style_all;

#ifdef DEBUG
static bool force_active_in_editor = true;
#endif

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern enum_definition global_ai_grenade_type_enum;
extern tag_block_definition ai_animation_reference_block;
extern tag_block_definition character_palette_block;
extern tag_block_definition g_null_block;
extern tag_block_definition orders_block;
extern tag_block_definition scenario_vehicle_block;
extern tag_block_definition scenario_vehicle_palette_block;
extern tag_block_definition scenario_weapon_palette_block;
extern tag_block_definition squads_block;
extern tag_block_definition zone_block;

static tag_field actor_starting_location_fields_v2[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	FIELD_PAD(2),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static tag_field actor_starting_location_fields_v3[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_angle, "facing:degrees" },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	{ _field_long_flags, "flags", &actor_starting_location_flags },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field actor_starting_location_fields_v4[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_angle, "facing:degrees" },
	{ _field_long_flags, "flags", &actor_starting_location_flags },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_integer, "swarm count#number of cretures in swarm if a swarm is spawned at this location" },
	{ _field_string_id, "actor variant name" },
	{ _field_string_id, "vehicle variant name" },
	FIELD_TERMINATOR
};

static tag_field actor_starting_location_fields_v5[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_euler_angles2d, "facing (yaw, pitch):degrees" },
	{ _field_long_flags, "flags", &actor_starting_location_flags },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	FIELD_PAD(8),
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_integer, "swarm count#number of cretures in swarm if a swarm is spawned at this location" },
	{ _field_string_id, "actor variant name" },
	{ _field_string_id, "vehicle variant name" },
	{ _field_real, "initial movement distance#before doing anything else, the actor will travel the given distance in its forward direction" },
	{ _field_short_block_index, "emitter vehicle", &scenario_vehicle_block },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field actor_starting_location_fields_v6[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_real_point3d, "position" },
	{ _field_short_integer, "reference frame*" },
	FIELD_PAD(2),
	{ _field_real_euler_angles2d, "facing (yaw, pitch):degrees" },
	{ _field_long_flags, "flags", &actor_starting_location_flags },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "initial secondary weapon", &scenario_weapon_palette_block },
	FIELD_PAD(2),
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_enum, "seat type", &actor_seat_type_enum },
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_integer, "swarm count#number of cretures in swarm if a swarm is spawned at this location" },
	{ _field_string_id, "actor variant name" },
	{ _field_string_id, "vehicle variant name" },
	{ _field_real, "initial movement distance#before doing anything else, the actor will travel the given distance in its forward direction" },
	{ _field_short_block_index, "emitter vehicle", &scenario_vehicle_block },
	{ _field_enum, "initial movement mode", &actor_initial_movement_mode_enum },
	{ _field_string, "Placement script", NULL, 'hsbl' },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set actor_starting_locations_field_sets[] =
{
	TAG_FIELD_SET(actor_starting_location_fields_v1, 0, translate_starting_locations_v1_v2, sizeof(actor_starting_location_definition_v1)),
	TAG_FIELD_SET(actor_starting_location_fields_v2, 0, translate_starting_locations_v2_v3, sizeof(actor_starting_location_definition_v2)),
	TAG_FIELD_SET(actor_starting_location_fields_v3, 0, translate_starting_locations_v3_v4, sizeof(actor_starting_location_definition_v3)),
	TAG_FIELD_SET(actor_starting_location_fields_v4, 0, translate_starting_locations_v4_v5, sizeof(actor_starting_location_definition_v4)),
	TAG_FIELD_SET(actor_starting_location_fields_v5, 0, translate_starting_locations_v5_v6, sizeof(actor_starting_location_definition_v5)),
	TAG_FIELD_SET(actor_starting_location_fields_v5, 0, translate_starting_locations_v6_v7, sizeof(actor_starting_location_definition_v5)),
	TAG_FIELD_SET(actor_starting_location_fields_v6, 0, NULL, sizeof(struct actor_starting_location_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(actor_starting_locations_block, "actor_starting_locations_block", 32, actor_starting_locations_field_sets, NULL, NULL, NULL, NULL);

static tag_field squads_v2[] =
{
	{ _field_custom, NULL, (void *)0xffffffff, 'filt' },
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &squad_flags },
	{ _field_enum, "team", &squad_team_enum },
	{ _field_short_block_index, "parent", &squad_groups_block, 'sqdt' },
	FIELD_PAD(12),
	{ _field_real, "squad delay time:seconds" },
	FIELD_PAD(12),
	{ _field_short_integer, "normal diff count#initial number of actors on normal difficulty" },
	{ _field_short_integer, "insane diff count#initial number of actors on insane difficulty (hard difficulty is midway between normal and insane)" },
	{ _field_enum, "major upgrade", &squad_major_upgrade_enum },
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_EXPLANATION("Actor defaults", "The following default values are used for spawned actors"),
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial zone", &zone_block },
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_block_index, "initial order", &orders_block },
	{ _field_string_id, "vehicle variant" },
	FIELD_PAD(8),
	{ _field_block, "starting locations", &actor_starting_locations_block },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

static tag_field squads_v3[] =
{
	{ _field_custom, NULL, (void *)0xffffffff, 'filt' },
	{ _field_string, "name^" },
	{ _field_long_flags, "flags", &squad_flags },
	{ _field_enum, "team", &squad_team_enum },
	{ _field_short_block_index, "parent", &squad_groups_block, 'sqdt' },
	{ _field_real, "squad delay time:seconds" },
	{ _field_short_integer, "normal diff count#initial number of actors on normal difficulty" },
	{ _field_short_integer, "insane diff count#initial number of actors on insane difficulty (hard difficulty is midway between normal and insane)" },
	{ _field_enum, "major upgrade", &squad_major_upgrade_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("Actor defaults", "The following default values are used for spawned actors"),
	{ _field_short_block_index, "vehicle type", &scenario_vehicle_palette_block },
	{ _field_short_block_index, "character type", &character_palette_block },
	{ _field_short_block_index, "initial zone", &zone_block },
	FIELD_PAD(2),
	{ _field_short_block_index, "initial weapon", &scenario_weapon_palette_block },
	{ _field_short_block_index, "initial secondary weapon", &scenario_weapon_palette_block },
	{ _field_enum, "grenade type", &global_ai_grenade_type_enum },
	{ _field_short_block_index, "initial order", &orders_block },
	{ _field_string_id, "vehicle variant" },
	FIELD_USELESS_PAD(8),
	{ _field_block, "starting locations", &actor_starting_locations_block },
	{ _field_string, "Placement script", NULL, 'hsbl' },
	FIELD_SKIP(2),
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field_set squads_field_sets[] =
{
	TAG_FIELD_SET(squads_v1, 0, translate_squads_v1_v2, sizeof(squad_definition_v1)),
	TAG_FIELD_SET(squads_v2, 0, translate_squads_v2_v3, sizeof(struct squad_definition_v2)),
	TAG_FIELD_SET(squads_v3, 0, NULL, sizeof(struct squad_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(squads_block, "squads_block", 335, squads_field_sets, NULL, NULL, NULL, NULL);

#endif

/* ---------- code */

short squad_placement_find_seat(long vehicle_index, short seat_type, long *vehicle_index_ref, short *num_filled)
{
	short result = NONE;
	unit_seat_source seat_array[64];
	short num_seats = 0;

	num_seats = unit_get_all_seats(vehicle_index, seat_array, NUMBEROF(seat_array));
	for (short seat_array_index = 0; seat_array_index < num_seats; seat_array_index++)
	{
		unit_seat_source *seat = &seat_array[seat_array_index];
		if (unit_seat_filled(seat->unit_index, seat->seat_index))
		{
			if (num_filled != NULL)
			{
				*num_filled += 1;
			}
		}
		else if (result == NONE)
		{
			unit_seat const *seat_definition = seat->seat;
			bool compatible = false;

			if (seat_definition->ai_seat_type != _unit_ai_seat_none)
			{
				switch (seat_type)
				{
				case _ai_placement_seat_preference_default_bit:
					if (seat_definition->ai_seat_type != _unit_ai_seat_small_cargo &&
						seat_definition->ai_seat_type != _unit_ai_seat_large_cargo)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_passenger_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_passenger)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_gunner_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_gunner)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_driver_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_driver)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_small_cargo_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_small_cargo)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_large_cargo_bit:
					if (seat_definition->ai_seat_type == _unit_ai_seat_large_cargo)
					{
						compatible = true;
					}
					break;
				case _ai_placement_seat_preference_no_driver_bit:
				case _ai_placement_seat_preference_no_vehicle_bit:
					match_assert(THIS_FILE, 1481, false);
					break;
				}
			}

			if (compatible)
			{
				result = seat->seat_index;
				if (vehicle_index_ref != NULL)
				{
					*vehicle_index_ref = seat->unit_index;
				}
				if (num_filled == NULL)
				{
					break;
				}
			}
		}
	}

	return result;
}

static long emitter_index_get_runtime_object_index(short emitter_index)
{
	long result = NONE;
	c_object_iterator<vehicle_datum> vehicle_iterator;
	vehicle_iterator.begin(_object_mask_vehicle, 0);

	while (vehicle_iterator.next())
	{
		vehicle_datum *vehicle = vehicle_iterator.get_datum();
		long scenario_object_index;
		if (vehicle->object.object_identifier.find_scenario_object(&scenario_object_index) != NULL && scenario_object_index == emitter_index)
		{
			result = vehicle_iterator.get_index();
			break;
		}
	}

	return result;
}

void squad_group_change_order(long squad_group_index, short order_index, bool locked)
{
	squad_group_datum *squad_group = SQUAD_GROUP_GET(squad_group_index);
	squad_group->orders_index = order_index;
	squad_group->orders_locked = locked;
	squad_group->orders_start_time = game_time_get();
	squad_group->next_order_index = NONE;
	squad_group->next_order_timer = NONE;

	if (order_index != NONE)
	{
		run_entry_script(DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_group_index) | (_ai_index_squad_group << 30), order_index);
	}
}

void major_upgrade_chance(long character_definition_index, short upgrade_type, bool *force_major, bool *is_random, real *random_chance)
{
	character_placement_properties *placement_properties = character_definition_placement_properties_get(character_definition_index);
	if (placement_properties != NULL)
	{
		short difficulty = game_difficulty_level_get();

		match_assert(THIS_FILE, 3391, force_major && is_random && random_chance);
		match_assert(THIS_FILE, 3392, (difficulty >= 0) && (difficulty < k_campaign_difficulty_levels_count));

		switch (upgrade_type)
		{
		case _squad_major_upgrade_none:
			*is_random = false;
			*force_major = false;
			break;
		case _squad_major_upgrade_all:
			if (placement_properties->many_upgrade_chance[difficulty] > 0.0f)
			{
				*is_random = false;
				*force_major = true;
			}
			else
			{
				*is_random = true;
				*random_chance = 0.0f;
			}
			break;
		case _squad_major_upgrade_few:
			*is_random = true;
			*random_chance = placement_properties->few_upgrade_chance[difficulty];
			break;
		case _squad_major_upgrade_many:
			*is_random = true;
			*random_chance = placement_properties->many_upgrade_chance[difficulty];
			break;
		default:
			*is_random = true;
			*random_chance = placement_properties->normal_upgrade_chance[difficulty];
			break;
		}
	}
	else
	{
		*is_random = false;
		*force_major = false;
	}

	if (ice_cream_flavor_available(_ice_cream_flavor_thunderstorm))
	{
		*is_random = false;
		*force_major = true;
	}
}

bool squad_force_activate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->remain_active_timer = (short)game_seconds_to_ticks_round(5.0f);
	return squad_activate(squad_index);
}

static bool squad_activate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);

	if (squad_get_runtime_structure_bsp_reference_index(squad_index) == global_structure_bsp_index)
	{
		if (!TEST_FLAG(squad->flags, _squad_runtime_active_bit))
		{
			squad_actor_iterator iterator;
			squad_actor_iterator_new(&iterator, squad_index);
			actor_datum *actor;
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				if (!actor_set_active(iterator.index, true))
				{
					actor->meta.target_squad_index = squad_index;
					squad_detach_actor(iterator.index, false);
					squadless_attach_actor(iterator.index);
				}
			}
		}

		squad->last_active_time = game_time_get();
		SET_FLAG(squad->flags, _squad_runtime_active_bit, true);
	}
	else
	{
		error(_error_silent, "WARNING: Trying to activate a squad in the wrong BSP!");
	}

	return TEST_FLAG(squad->flags, _squad_runtime_active_bit);
}

void squad_force_deactivate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->remain_active_timer = 0;
	squad_deactivate(squad_index);
}

static void squad_deactivate(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	SET_FLAG(squad->flags, _squad_runtime_active_bit, false);

	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);
	actor_datum *actor;
	while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.active)
		{
			actor_set_active(iterator.index, false);
		}
	}
}

void squad_attach_actor(long actor_index, short squad_index, bool has_previous_team)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		squad_datum *squad = SQUAD_GET(squad_index);

		match_assert(THIS_FILE, 3811, actor->meta.squad_index==NONE);

		if (actor_runtime_within_structure_bsp(actor_index))
		{
			if (squad_get_runtime_structure_bsp_reference_index(squad_index) != global_structure_bsp_index_get())
			{
				squad_actor_iterator iterator;
				squad_actor_iterator_new(&iterator, squad_index);
				actor_datum *existing_actor;
				while ((existing_actor = squad_actor_iterator_next(&iterator)) != NULL)
				{
					existing_actor->meta.target_squad_index = squad_index;
					squad_detach_actor(iterator.index, false);
					squadless_attach_actor(iterator.index);
				}
				squad_set_runtime_structure_bsp_reference_index(squad_index, global_structure_bsp_index);
			}

			if (actor->meta.active && !TEST_FLAG(squad->flags, _squad_runtime_active_bit))
			{
				squad_activate(squad_index);
			}
		}

		actor->meta.target_squad_index = NONE;
		actor->meta.next_actor_index = squad->first_actor_index;
		squad->first_actor_index = actor_index;
		actor->meta.squad_index = squad_index;
		actor_set_active(actor_index, TEST_FLAG(squad->flags, _squad_runtime_active_bit));

		if (actor->meta.team_index != squad->team_index)
		{
			if (has_previous_team)
			{
				/* it keeps the team it had */
			}
			else
			{
				actor_set_team(actor_index, squad->team_index);
			}
		}

		squad->original_count = squad->original_count + 1;
		SET_FLAG(squad->flags, _squad_runtime_status_dirty_bit, true);
	}
}

void squad_detach_actor(long actor_index, bool died)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		long squad_index = actor->meta.squad_index;

		if (squad_index != NONE)
		{
			squad_datum *squad = SQUAD_GET(squad_index);
			long *actor_index_reference;

			for (actor_index_reference = &squad->first_actor_index;
				*actor_index_reference != actor_index;
				actor_index_reference = &(DATUM_GET(actor_data, *actor_index_reference, actor_datum))->meta.next_actor_index)
			{
				match_assert(THIS_FILE, 3894, *actor_index_reference!=NONE);
			}

			*actor_index_reference = actor->meta.next_actor_index;

			if (!died)
			{
				match_assert(THIS_FILE, 3904, squad->original_count > 0);
				squad->original_count = squad->original_count - 1;
			}

			actor->meta.next_actor_index = NONE;
			actor->meta.squad_index = NONE;
			SET_FLAG(squad->flags, _squad_runtime_status_dirty_bit, true);
		}
	}
}

void squadless_attach_actor(long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		match_assert(THIS_FILE, 3927, actor->meta.squad_index==NONE);
		match_assert(THIS_FILE, 3928, !actor->meta.squadless);

		actor->meta.next_actor_index = ai_globals->first_squadless_actor_index;
		ai_globals->first_squadless_actor_index = actor_index;
		actor->meta.squadless = true;
		actor->meta.last_in_pvs_time = game_time_get();
		actor_flush_position_indices(actor_index, false);
	}
}

void squadless_detach_actor(long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		match_assert(THIS_FILE, 3952, actor->meta.squadless);
		match_assert(THIS_FILE, 3953, actor->meta.squad_index == NONE);

		long *actor_index_reference;
		for (actor_index_reference = &ai_globals->first_squadless_actor_index;
			*actor_index_reference != actor_index;
			actor_index_reference = &(DATUM_GET(actor_data, *actor_index_reference, actor_datum))->meta.next_actor_index)
		{
			match_assert(THIS_FILE, 3964, *actor_index_reference!=NONE);
		}

		*actor_index_reference = actor->meta.next_actor_index;
		actor->meta.squadless = false;
		actor->meta.next_actor_index = NONE;
		actor->meta.force_active = false;
	}
}

short squad_get_runtime_structure_bsp_reference_index(long squad_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	return squad->runtime_structure_bsp_reference_index;
}

bool squad_runtime_within_structure_bsp(long squad_index)
{
	bool found = false;
	squad_actor_iterator iterator;
	squad_actor_iterator_new(&iterator, squad_index);

	while (squad_actor_iterator_next(&iterator) != NULL)
	{
		if (actor_runtime_within_structure_bsp(iterator.index))
		{
			found = true;
			break;
		}
	}

	if (!found)
	{
		long actor_index = ai_globals->first_squadless_actor_index;
		while (actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			match_assert(THIS_FILE, 4139, actor->meta.squadless);
			if (actor->meta.target_squad_index == squad_index && actor_runtime_within_structure_bsp(actor_index))
			{
				found = true;
				break;
			}
			actor_index = actor->meta.next_actor_index;
		}
	}

	return found;
}

void squad_set_runtime_structure_bsp_reference_index(long squad_index, short bsp_index)
{
	squad_datum *squad = SQUAD_GET(squad_index);
	squad->runtime_structure_bsp_reference_index = bsp_index;
}

void squad_actor_iterator_new(squad_actor_iterator *iterator, long squad_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->squad_index = squad_index;
		iterator->index = NONE;
		if (squad_index == NONE)
		{
			iterator->next_index = ai_globals->first_squadless_actor_index;
		}
		else
		{
			squad_datum *squad = SQUAD_GET(squad_index);
			iterator->next_index = squad->first_actor_index;
		}
	}
}

actor_datum *squad_actor_iterator_next(squad_actor_iterator *iterator)
{
	actor_datum *actor = NULL;
	if (ai_globals->ai_initialized_for_map && iterator->next_index != NONE)
	{
		actor = DATUM_GET(actor_data, iterator->next_index, actor_datum);
		iterator->index = iterator->next_index;
		iterator->next_index = actor->meta.next_actor_index;
	}
	return actor;
}

void squad_group_add_group_child(long parent_index, long child_index)
{
	squad_group_datum *parent = SQUAD_GROUP_GET(parent_index);

	if (parent->first_group_child_index == NONE)
	{
		parent->first_group_child_index = child_index;
	}
	else
	{
		long prev_index = parent->first_group_child_index;
		squad_group_datum *prev = NULL;

		while (prev_index != NONE)
		{
			prev = SQUAD_GROUP_GET(prev_index);
			match_assert(THIS_FILE, 4932, prev);
			prev_index = prev->next_sibling_index;
		}

		if (prev != NULL)
		{
			prev->next_sibling_index = child_index;
		}
	}
}

void squad_group_add_leaf_child(long parent_index, long child_index)
{
	squad_group_datum *parent = SQUAD_GROUP_GET(parent_index);

	if (parent->first_leaf_child_index == NONE)
	{
		parent->first_leaf_child_index = child_index;
	}
	else
	{
		long prev_index = parent->first_leaf_child_index;
		squad_datum *prev;

		while (prev_index != NONE)
		{
			prev = SQUAD_GET(prev_index);
			match_assert(THIS_FILE, 4959, prev);
			prev_index = prev->next_sibling_index;
		}

		prev->next_sibling_index = (short)child_index;
	}
}

#ifdef DEBUG

#endif

#ifdef DEBUG
#endif
