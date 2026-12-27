#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_dialogue_queue.h"
#include "ai/ai_flocks.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_orders.h"
#include "ai/ai_player.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/gravemind.h"
#include "ai/joint_behavior.h"
#include "ai/path.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_memory.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "shell/shell.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai.cpp"

enum
{
	k_maximum_line_of_fire_pills = 32,
	k_maximum_releasable_squads = 256,
	k_maximum_ai_scratch_buffers = 2
};

#ifdef TAG_BUILD
/* zone_definition.flags */
enum
{
	_zone_manual_bsp_index_bit = 0
};
#endif

/* ---------- types */

struct potentially_releasable_squad
{
	bool squadless_actor;
	long index;
	long deactivation_time;
};

struct potentially_releasable_storage
{
	short count;
	short released_count;
	potentially_releasable_squad squads[k_maximum_releasable_squads];
};

struct line_of_fire_pill
{
#ifdef DEBUG
	bool hit;
#endif
	bool sphere;
	real_point3d point;
	real_vector3d axis;
	long prop_ref_index;
	long object_index;
	real radius;
};

struct s_ai_scratch_buffer
{
	bool in_use;
	void *buffer;
	unsigned int size;
};

/* ---------- prototypes */

static void ai_globals_initialize(void);
static void ai_globals_initialize_for_new_map(void);
void ai_player_state_update(void);
void ai_player_state_handle_deleted_object(long deleted_object_index);
static void ai_globals_update(void);
static bool compare_releasable_inactive_squads(void const *p1, void const *p2, void const *compare_data);
static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills);
static void ai_generate_line_of_fire_pill(long unit_index, long prop_index, line_of_fire_pill *pill);
void ai_handle_squad_editing(void);

#ifdef TAG_BUILD
void ai_scenario_attach_structure_bsp(scenario *scenario, short structure_bsp_index, structure_bsp *structure_bsp);
bool pathfinding_attach_firing_position(pathfinding_data *pf_data, short zone_index, short firing_position_index);
void user_hint_well_classify_point(user_hint_well *well, short point_index);
#endif

static long actor_endangering_player(bool must_be_attacking);
static void ai_flush_spatial_effects(void);

/* ---------- globals */

#ifdef TAG_BUILD
bool g_suppress_pathfinding_generation = false;
#else
extern bool const g_suppress_pathfinding_generation = false;
#endif
extern bool const g_xbox_enable_pathfinding_generation = true;

static s_ai_scratch_buffer g_ai_scratch_buffers[k_maximum_ai_scratch_buffers];
ai_player_state *g_ai_players;
ai_globals_type *ai_globals;
static bool g_havok_memory_was_initialized;
static bool g_ai_scratch_buffers_initialized;

static profile_section profile_section_ai_update = { "ai_update", NONE, true };
static profile_section profile_section_line_of_sight_primary_expand_target = { "game_ai_line_of_sight_primary_expand_target", NONE, true };
static profile_section profile_section_line_of_sight_primary_expand_source = { "game_ai_line_of_sight_primary_expand_source", NONE, true };
static profile_section profile_section_line_of_sight_primary = { "game_ai_line_of_sight_primary", NONE, true };
static profile_section profile_section_line_of_sight_early_out = { "game_ai_line_of_sight_early_out", NONE, true };
static profile_section profile_section_line_of_sight = { "game_ai_line_of_sight", NONE, true };
static profile_section profile_section_ai_handle_death = { "ai_handle_death", NONE, true };
static profile_section profile_section_ai_handle_damage = { "ai_handle_damage", NONE, true };
static profile_section profile_section_game_ai_unit_effects = { "game_ai_unit_effects", NONE, true };

/* ---------- code */

void ai_dispose_from_old_map(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		ai_script_dispose_from_old_map();
		squads_dispose_from_old_map();
		clumps_dispose_from_old_map();
		joint_behavior_dispose_from_old_map();
		cs_dispose_from_old_map();
		dynamic_firing_sets_dispose_from_old_map();
		props_dispose_from_old_map();
		actors_dispose_from_old_map();
		swarms_dispose_from_old_map();
		paths_dispose_from_old_map();
		ai_profile_dispose_from_old_map();
		ai_debug_dispose_from_old_map();
		ai_dialogue_dispose_from_old_map();
		flocks_dispose_from_old_map();

		ai_globals->ai_initialized_for_map = false;
	}
}

void ai_players_reset(void)
{
	for (short player_index = 0; player_index < NUMBER_OF_AI_PLAYERS; player_index++)
	{
		ai_player_state *ai_player = &g_ai_players[player_index];
		ai_player->player_index = NONE;
		ai_player->recent_vehicle_index = NONE;
		ai_player->recent_vehicle_ticks = 0;
	}
}

short ai_player_index_get(long player_index)
{
	short result = NONE;
	long player_state_index;
	for (player_state_index = 0; player_state_index < NUMBER_OF_AI_PLAYERS; player_state_index++)
	{
		if (g_ai_players[player_state_index].player_index == player_index)
		{
			result = player_state_index;
			break;
		}
	}

	return result;
}

void ai_place(long game_mode)
{
	if (game_is_predicted())
	{
		return;
	}

	if (game_mode == _game_mode_campaign || game_mode == _game_mode_multiplayer)
	{
		squads_create_for_new_map();
		clumps_create_for_new_map();
		flocks_create_for_new_map();
	}
}

void ai_erase(long squad_index, bool immediate)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (squad_index != NONE)
		{
			squad_actor_iterator iterator;
			actor_datum *actor;
			squad_actor_iterator_new(&iterator, squad_index);
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				actor_erase(iterator.index, immediate);
			}
		}
		else
		{
			actor_iterator iterator;
			actor_datum *actor;
			actor_iterator_new(&iterator, false);
			while ((actor = actor_iterator_next(&iterator)) != NULL)
			{
				actor_erase(iterator.index, immediate);
			}
		}
	}
}

bool ai_test_line_of_fire(long actor_index, long ignore_unit_index, real_point3d const *origin, real_vector3d const *vector, long *prop_index_reference)
{
	line_of_fire_pill pills[k_maximum_line_of_fire_pills];
	bool clear_line_of_fire = true;
	long intersected_prop = NONE;

	ai_profile.meters[_ai_meter_line_of_fire].current_count += 1;

	short pill_count = ai_find_line_of_fire_friend_pills(actor_index, k_maximum_line_of_fire_pills, pills);
	short pill_index;
	for (pill_index = 0; pill_index < pill_count; pill_index++)
	{
		bool intersected = false;
		if (pills[pill_index].object_index == ignore_unit_index)
		{
			continue;
		}

		if (pills[pill_index].sphere)
		{
			/* the cast and its parentheses are needed for the match */
			intersected = fast_vector_intersects_sphere(origin, vector, &pills[pill_index].point, (real)(pills[pill_index].radius));
		}
		else
		{
			intersected = vector_intersects_pill3d(origin, vector, &pills[pill_index].point, &pills[pill_index].axis, pills[pill_index].radius);
		}

		if (intersected)
		{
			clear_line_of_fire = false;
			intersected_prop = pills[pill_index].prop_ref_index;
#ifdef DEBUG
			pills[pill_index].hit = true;
#endif
			break;
		}
	}

#ifdef DEBUG
	if (ai_debug.render_lineoffire)
	{
		ai_debug_lineoffire_new((real_point3d *)origin, (real_vector3d *)vector);
		for (pill_index = 0; pill_index < pill_count; pill_index++)
		{
			ai_debug_lineoffire_addpill(&pills[pill_index].point, &pills[pill_index].axis, pills[pill_index].radius, pills[pill_index].hit);
		}
		ai_debug_lineoffire_success(clear_line_of_fire);
	}
#endif

	if (prop_index_reference != NULL)
	{
		*prop_index_reference = intersected_prop;
	}

	return clear_line_of_fire;
}

static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills)
{
	actor_datum *actor = actor_get(actor_index);
	short pill_count = 0;

	if (actor->meta.clump_index != NONE)
	{
		clump_actor_iterator iterator;
		actor_datum *friend_actor;
		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		while ((friend_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (iterator.index != actor_index &&
				pill_count < max_pill_count &&
				friend_actor->meta.unit_index != NONE &&
				friend_actor->input.root_vehicle_index == NONE &&
				object_get_type(friend_actor->meta.unit_index) == _object_type_biped)
			{
				ai_generate_line_of_fire_pill(friend_actor->meta.unit_index, NONE, &pills[pill_count++]);
			}
		}
	}

	{
		actor_prop_ref_iterator prop_iterator;
		prop_ref_datum *pref;
		actor_prop_ref_iterator_new(&prop_iterator, actor_index);
		while ((pref = actor_prop_ref_iterator_next(&prop_iterator)) != NULL)
		{
			prop_state *state = prop_state_get(pref);
			if (!prop_get(pref->prop_index)->enemy &&
				!state->dead &&
				pref->status == _prop_status_acknowledged &&
				state->vehicle_index == NONE)
			{
				object_datum *object = object_get(pref->object_index);
				if ((FLAG(object->object.object_identifier.get_type()) & _object_mask_biped) != 0 &&
					pill_count < max_pill_count)
				{
					ai_generate_line_of_fire_pill(pref->object_index, prop_iterator.index, &pills[pill_count++]);
				}
			}
		}
	}

	if (!game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
	{
		c_data_iterator<player_datum> iterator;
		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();
			if (player->unit_index != NONE && object_get_type(player->unit_index) == _object_type_biped)
			{
				unit_datum *player_unit = unit_get(player->unit_index);
				if (player_unit->object.parent_object_index != NONE &&
					ai_get_root_vehicle(player_unit->object.parent_object_index) == actor->input.root_vehicle_index)
				{
				}
				else
				{
					long pref_index = prop_ref_get_by_object_index(actor_index, player->unit_index, false);
					ai_generate_line_of_fire_pill(player->unit_index, pref_index, &pills[pill_count++]);
				}
			}
		}
	}

	return pill_count;
}

static void ai_generate_line_of_fire_pill(long unit_index, long prop_index, line_of_fire_pill *pill)
{
	real biped_height;
	real biped_width;
	biped_get_physics_pill(unit_index, &pill->point, &biped_height, &biped_width);
	pill->sphere = (biped_height == 0.0f);
	set_real_vector3d(&pill->axis, 0.0f, 0.0f, biped_height);
	pill->radius = biped_width + 0.15f;
	pill->prop_ref_index = prop_index;
	pill->object_index = unit_index;
#ifdef DEBUG
	pill->hit = false;
#endif
}

long ai_get_unit_responsible_for_damage(long damage_owner_object_index, bool responsible_for_weapon_fire)
{
	long responsible_unit_index = NONE;

	if (damage_owner_object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(damage_owner_object_index);
		if (unit != NULL)
		{
			if (responsible_for_weapon_fire && unit->unit.weapon_control_unit_index != NONE)
			{
				responsible_unit_index = unit->unit.weapon_control_unit_index;
			}
			else if (unit->unit.motion_control_unit_index != NONE)
			{
				responsible_unit_index = unit->unit.motion_control_unit_index;
			}
			else
			{
				responsible_unit_index = damage_owner_object_index;
			}
		}

		if (responsible_unit_index != NONE && ai_behavior_modification_allowed() && ai_debug.ignore_player)
		{
			unit_datum *responsible_unit = unit_get(responsible_unit_index);
			if (responsible_unit->unit.player_index != NONE)
			{
				responsible_unit_index = NONE;
			}
		}
	}

	return responsible_unit_index;
}

bool ai_handle_killing_spree(long unit_index, short killing_spree_count)
{
	bool communicated = false;

	if (ai_globals->ai_initialized_for_map)
	{
		unit_datum *unit = unit_get(unit_index);
		short threshold = unit->unit.player_index != NONE ? 5 : 3;

#ifdef DEBUG
		if (ai_debug.print_killing_sprees)
		{
			char unitbuf[512];
			if (unit->unit.player_index == NONE)
			{
				ai_describe_actor(unit->unit.actor_index, unit_index, true, unitbuf, sizeof(unitbuf));
			}
			else
			{
				csnzprintf(unitbuf, sizeof(unitbuf), "player%d", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index));
			}
			console_printf("%s killing spree: %d", unitbuf, killing_spree_count);
		}
#endif

		if (killing_spree_count >= threshold)
		{
			communicated = true;
		}
	}

	return communicated;
}

/* these two functions are not optimized in the release version either */
#pragma optimize("", off)

void ai_handle_projectile_impact(long projectile_index, long hit_object_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_handle_projectile_impact(projectile_index, hit_object_index);
	}
}

#pragma optimize("", on)

char *ai_describe_actor(long actor_index, long unit_index, bool include_squad, char *buffer, long bufsize)
{
	char squadbuf[256];
	char const *model_name;
	char objectnamebuf[256];

	csstrnzcpy(squadbuf, "", sizeof(squadbuf));

	if (actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		if (unit_index == NONE)
		{
			unit_index = actor->meta.unit_index;
		}
		if (include_squad)
		{
			if (actor->meta.squad_index == NONE)
			{
				csstrnzcpy(squadbuf, "squadless ", sizeof(squadbuf));
			}
			else
			{
				squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_definition);
				csnzprintf(squadbuf, sizeof(squadbuf), "%s ", squad->name);
			}
		}
	}

	model_name = "";
	csstrnzcpy(objectnamebuf, "", sizeof(objectnamebuf));

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		if (unit_definition->object.model.index != NONE)
		{
			model_name = tag_name_strip_path(tag_get_name(unit_definition->object.model.index));
		}
		if (unit->object.name_index != NONE)
		{
			scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3418, global_scenario_get())->object_names, unit->object.name_index, scenario_object_name);
			csnzprintf(objectnamebuf, sizeof(objectnamebuf), " (%s)", object_name->name);
		}
	}

	csnzprintf(buffer, bufsize, "%s%s%s", squadbuf, model_name, objectnamebuf);
	return buffer;
}

long ai_get_root_vehicle(long vehicle_index)
{
	long root_object_index = object_get_root_object(vehicle_index);
	if (object_get_type(root_object_index) == _object_type_vehicle)
	{
		vehicle_index = root_object_index;
	}
	return vehicle_index;
}
