#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_structures.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_player.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_misc.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/joint_behavior.h"
#include "ai/path.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/swarms.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "data_mining/data_mining.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectiles.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior.cpp"
#define BEHAVIOR_AVOID_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_avoid.inl"
#define BEHAVIOR_CHARGE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_charge.inl"
#define BEHAVIOR_COVER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_cover.inl"
#define BEHAVIOR_COWER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_cower.inl"
#define BEHAVIOR_CURE_ISOLATION_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_cure_isolation.inl"
#define BEHAVIOR_DEPLOY_TURRET_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_deploy_turret.inl"
#define BEHAVIOR_DESTROY_COVER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_destroy_cover.inl"
#define BEHAVIOR_EMERGE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_emerge.inl"
#define BEHAVIOR_ENGAGE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_engage.inl"
#define BEHAVIOR_FIGHT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_fight.inl"
#define BEHAVIOR_FLEE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_flee.inl"
#define BEHAVIOR_FOLLOW_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_follow.inl"
#define BEHAVIOR_FORMATION_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_formation.inl"
#define BEHAVIOR_GRAPPLE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_grapple.inl"
#define BEHAVIOR_GUARD_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_guard.inl"
#define BEHAVIOR_INVESTIGATE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_investigate.inl"
#define BEHAVIOR_OBEY_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_obey.inl"
#define BEHAVIOR_PERCH_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_perch.inl"
#define BEHAVIOR_POSTCOMBAT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_postcombat.inl"
#define BEHAVIOR_PRESEARCH_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_presearch.inl"
#define BEHAVIOR_PURSUIT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_pursuit.inl"
#define BEHAVIOR_READY_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_ready.inl"
#define BEHAVIOR_RETREAT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_retreat.inl"
#define BEHAVIOR_SEARCH_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_search.inl"
#define BEHAVIOR_SELF_PRESERVE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_self_preserve.inl"
#define BEHAVIOR_STALK_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_stalk.inl"
#define BEHAVIOR_STUNNED_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_stunned.inl"
#define BEHAVIOR_SUPPRESS_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_suppress.inl"
#define BEHAVIOR_SURPRISE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_surprise.inl"
#define BEHAVIOR_UNCOVER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_uncover.inl"
#define BEHAVIOR_VEHICLE_BOARD_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_board.inl"
#define BEHAVIOR_VEHICLE_CHARGE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_charge.inl"
#define BEHAVIOR_VEHICLE_COVER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_cover.inl"
#define BEHAVIOR_VEHICLE_EXIT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_exit.inl"
#define BEHAVIOR_VEHICLE_FIGHT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_fight.inl"
#define BEHAVIOR_VEHICLE_FLIP_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_flip.inl"
#define BEHAVIOR_VEHICLE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle.inl"
#define BEHAVIOR_VEHICLE_PICKUP_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_pickup.inl"

enum
{
	k_behavior_condition_flag_count = 13,
	k_maximum_available_firing_positions = 512,
	k_maximum_dynamic_cover_objects = 20,
	k_maximum_vehicle_seat_sources = 64,
	k_max_child_entries = 50,
	k_max_precomputed_child_entries = 2200,
	k_max_behavior_log_entries = 40,
	k_behavior_log_string_length = 100
};

enum
{
	_object_mask_cover = FLAG(_object_type_biped) | FLAG(_object_type_vehicle) | FLAG(_object_type_scenery) | FLAG(_object_type_machine) | FLAG(_object_type_crate)
};

/* ---------- macros */

#define action_valid(index) ((index) >= 0 && (index) < NUMBER_OF_BEHAVIORS)
#define zone_area_ref_equals(ref1, ref2) (*(long *)&(ref1) == *(long *)&(ref2))
#define pathfinding_get_sector(pf, index) TAG_BLOCK_GET_ELEMENT(&match_assert_return(BEHAVIOR_CURE_ISOLATION_INL, 84, pf)->sectors, (index), struct sector)
/* the text of the assertion shows the sector expanded, so there was a macro around it; its name is ours */
#define sector_test_flag(sector, flag) TEST_BIT(match_assert_return(BEHAVIOR_CURE_ISOLATION_INL, 84, sector)->flags, flag)

#define IMPULSE_HEADER(header) ((header)->type == _behavior_type_impulse)
#define MUTEX_HEADER(header) ((header)->type == _behavior_type_mutex)
#define PRIMITIVE_HEADER(header) ((header)->type == _behavior_type_primitive)

#define behavior_allowed(header, behavior_index) \
	((header)->disallowed != g_action_selection_nonce && \
	 ((header)->condition_flags & global_condition_flags) == global_condition_flags && \
	 global_style_vector.test(behavior_index))

#define BEHAVIOR_TIMER_EXPIRED(actor, index, cooldown) \
	((index) >= 0 && (index) < NUMBER_OF_BEHAVIOR_CHECK_TIMERS && \
	((actor)->state.behavior_check_timer[index] == NONE || game_ticks_to_seconds((real)(game_time_get() - (actor)->state.behavior_check_timer[index])) > (cooldown)))
#define BEHAVIOR_TIMER_SET(actor, index) \
	if ((index) >= 0 && (index) < NUMBER_OF_BEHAVIOR_CHECK_TIMERS) \
	{ \
		(actor)->state.behavior_check_timer[index] = game_time_get(); \
	}

/* ---------- types */

struct precomputed_child_list
{
	short start_index;
	char count;
};

struct behavior_log_entry
{
	char message[k_behavior_log_string_length];
	long behavior_index;
};

struct seat_entry_info
{
	real_point3d entry_point;
	real_vector3d entry_facing;
	real score;
	bool within_range;
	bool correct_facing;
	bool could_fake;
};

struct dive_animation_possibility
{
	long animation_impulse;
	short animation_direction;
	real weight;
};

/* ---------- prototypes */

void clear_stimulus_children(child_entry **children, short num_children);
bool attach_stimulus_children(short parent_index, child_entry **children, short count);
static void stimulus_attach_sibling(child_entry *base, child_entry *sibling, short type);
void verify_behavior_hierarchy(void);
#ifdef DEBUG
void behavior_log_enter(char *message, short index, bool is_error);
#else
#define behavior_log_enter(type, index, is_error) ((void)0)
#endif
#ifdef DEBUG
void behavior_log_display(void);
#else
#define behavior_log_display() ((void)0)
#endif
#ifdef DEBUG
void behavior_log_reset(void);
#else
#define behavior_log_reset() ((void)0)
#endif
bool patrol_choose_next_area(long actor_index, patrol_state_data *data);
bool unit_seat_disallowed(long actor_index, long vehicle_index, short seat_index, bool scripted);
bool unit_seat_allowed(long actor_index, long vehicle_index, short seat_index, bool scripted);
short vehicle_get_driver_seat(long vehicle_index, long *vehicle_index_ref);

void guard_setup(behavior_state *data, short guard_location_type, short firing_position_prefs, bool exit_on_arrival);

/* ---------- globals */

static real const k_postcombat_approach_distance = 1.5f;
static real const k_prop_awareness_high = 0.8f;
static short k_behavior_return_none = NONE;
static short k_behavior_return_continue = -2;
static short k_behavior_return_finished = -3;

static profile_section profile_section_ai_action_selection_child_list = { "ai_action_selection_child_list", NONE, true };
static profile_section profile_section_ai_action_selection_decision = { "ai_action_selection_decision", NONE, true };
static profile_section profile_section_ai_action_selection_performance = { "ai_action_selection_performance", NONE, true };
static profile_section profile_section_ai_general_action_selection = { "ai_general_action_selection", NONE, true };
static profile_section profile_section_ai_action_selection_deactivate_behavior = { "ai_action_selection_deactivate_behavior", NONE, true };
static profile_section profile_section_ai_action_selection_activate_behavior = { "ai_action_selection_activate_behavior", NONE, true };

behavior_log_entry behavior_log[k_max_behavior_log_entries];
short current_log_entry;
long global_condition_flags;
custom_child_entry global_stimulus_behavior_children[MAXIMUM_BEHAVIOR_STIMULI][NUMBER_OF_BEHAVIORS];
byte global_stimulus_behavior_num_children[NUMBER_OF_BEHAVIORS];
unsigned long global_stimulus_behavior_valid_flags[5];
child_entry *g_precomputed_child_entries[k_max_precomputed_child_entries];
precomputed_child_list g_precomputed_child_list_indices[NUMBER_OF_BEHAVIORS][k_actor_type_count];
c_static_flags<k_behavior_names_count> global_style_vector;

long g_action_selection_nonce = NONE;
long g_current_actions_nonce = NONE;

real k_max_linear_point_distance = 25.0f;

static real const k_vehicle_squad_adoption_distance = 3.0f;
static real const k_player_interested_time = 2.0f;

char const *behavior_names[k_behavior_names_count] =
{
	"------GENERAL------",
	"root",
	"null",
	"null_discrete",
	"obey",
	"guard",
	"follow behavior",
	"ready",
	"smash_obstacle",
	"destroy_obstacle",
	"perch",
	"cover_friend",
	"blind_panic",
	"------ENGAGE------",
	"engage",
	"fight",
	"melee_charge",
	"melee_leaping_charge",
	"surprise",
	"grenade_impulse",
	"anti_vehicle_grenade",
	"stalk",
	"berserk_wander_impulse",
	"------BERSERK------",
	"last_man_berserk",
	"stuck_with_grenade_berserk",
	"------PRESEARCH------",
	"presearch",
	"presearch uncover",
	"destroy_cover",
	"suppressing fire",
	"grenade_uncover",
	"leap_on_cover",
	"------SEARCH------",
	"search",
	"uncover",
	"investigate",
	"pursuit_sync",
	"pursuit",
	"postsearch",
	"coverme_investigate",
	"------SELF-DEFENSE------",
	"self_preservation",
	"cover",
	"cover peek",
	"avoid",
	"evasion_impulse",
	"dive_impulse",
	"danger cover impulse",
	"danger crouch impulse",
	"proximity_melee",
	"proximity_self_preservation",
	"unreachable_enemy_cover",
	"scary_target_cover",
	"group_emerge",
	"------RETREAT------",
	"retreat",
	"retreat_grenade",
	"flee",
	"cower",
	"low_shield_retreat",
	"scary_target_retreat",
	"leader_dead_retreat",
	"peer_dead_retreat",
	"danger_retreat",
	"proximity_retreat",
	"charge when cornered",
	"surprise_retreat",
	"overheated_weapon_retreat",
	"------AMBUSH------",
	"ambush",
	"coordinated_ambush",
	"proximity_ambush",
	"vulnerable_enemy_ambush",
	"nowhere_to_run_ambush",
	"------VEHICLE------",
	"vehicle",
	"enter_friendly_vehicle",
	"re-enter_flipped_vehicle",
	"vehicle_entry_engage_impulse",
	"vehicle_board",
	"vehicle_fight",
	"vehicle_charge",
	"vehicle_ram_behavior",
	"vehicle_cover",
	"damage_vehicle_cover",
	"exposed_rear_cover_impulse",
	"player_endagered_cover_impulse",
	"vehicle_avoid",
	"vehicle_pickup",
	"vehicle_player_pickup",
	"vehicle_exit_impulse",
	"danger_vehicle_exit_impulse",
	"vehicle_flip",
	"vehicle_turtle",
	"vehicle_engage_patrol_impulse",
	"vehicle_engage_wander_impulse",
	"------POSTCOMBAT------",
	"postcombat",
	"post_postcombat",
	"check_friend",
	"shoot_corpse",
	"postcombat_approach",
	"------ALERT------",
	"alert",
	"------IDLE------",
	"idle",
	"wander behavior",
	"flight_wander",
	"patrol",
	"fall_sleep",
	"------BUGGERS------",
	"bugger_ground_uncover",
	"------SWARMS------",
	"swarm_root",
	"swarm_attack",
	"support_attack",
	"infect",
	"scatter",
	"eject parasite",
	"flood_self_preservation",
	"juggernaut flurry",
	"------SENTINELS------",
	"enforcer weapon control",
	"grapple",
	"------SPECIAL------",
	"formation",
	"grunt scared by elite",
	"stunned",
	"cure_isolation",
	"deploy_turret",
	"", "", "", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", "", ""
};

char const *condition_flag_names[k_behavior_condition_flag_count] =
{
	"asleep",
	"idle",
	"alert",
	"active",
	"uninspected orphan",
	"definite orphan",
	"certain orphan",
	"visible enemy",
	"clear los enemy",
	"dangerous enemy",
	"no vehicle",
	"vehicle driver",
	"vehicle passenger"
};

/* ---------- code */

void clear_stimulus_children(child_entry **children, short num_children)
{
	for (short i = 0; i < num_children; i++)
	{
		children[i]->next = NULL;
	}
}

bool attach_stimulus_children(short parent_index, child_entry **children, short count)
{
	bool result = false;
	match_assert(THIS_FILE, 0x2f2, action_valid(parent_index));

	if (BIT_VECTOR_TEST_FLAG(global_stimulus_behavior_valid_flags, parent_index))
	{
		result = true;
		clear_stimulus_children(children, count);

		for (long i = 0; i < global_stimulus_behavior_num_children[parent_index]; i++)
		{
			custom_child_entry *custom_entry = &global_stimulus_behavior_children[i][parent_index];
			if (custom_entry->type == _custom_entry_type_pre)
			{
				stimulus_attach_sibling(children[0], &custom_entry->entry, _child_entry_pre);
			}
			else if (custom_entry->type == _custom_entry_type_post)
			{
				stimulus_attach_sibling(children[count - 1], &custom_entry->entry, _child_entry_post);
			}
			else
			{
				for (short j = 0; j < count; j++)
				{
					child_entry *child = children[j];
					if (child->behavior_index == custom_entry->behavior_index)
					{
						if (custom_entry->type == _custom_entry_type_before)
						{
							stimulus_attach_sibling(child, &custom_entry->entry, _child_entry_pre);
						}
						else if (custom_entry->type == _custom_entry_type_replace)
						{
							stimulus_attach_sibling(child, &custom_entry->entry, _child_entry_replace);
						}
						else if (custom_entry->type == _custom_entry_type_after)
						{
							stimulus_attach_sibling(child, &custom_entry->entry, _child_entry_post);
						}
						break;
					}
				}
			}
		}
	}

	return result;
}

static void stimulus_attach_sibling(child_entry *base, child_entry *sibling, short type)
{
	if (type == _child_entry_pre || base->next == NULL)
	{
		sibling->next = base->next;
		base->next = sibling;
	}
	else
	{
		child_entry *curr = base;
		while (curr != NULL)
		{
			if (curr->next == NULL || type <= curr->next->type)
			{
				sibling->next = curr->next;
				curr->next = sibling;
				break;
			}
			curr = curr->next;
		}
	}
	sibling->type = type;
}

Behavior_header::Behavior_header(short index, short type, long condition_flags)
{
	this->index = index;
	this->type = type;
	this->condition_flags = condition_flags;
	this->disallowed = -2;
}

void verify_behavior_hierarchy(void)
{
	for (short c = 0; c < NUMBER_OF_BEHAVIORS; c++)
	{
		Behavior_header *header = global_behavior_list[c];
		match_assert(THIS_FILE, 2052, header->index == c);
	}
}

#ifdef DEBUG
void behavior_log_enter(char *message, short index, bool is_error)
{
	if (current_log_entry >= k_max_behavior_log_entries)
	{
		match_vwarn(THIS_FILE, 2066, false, "AI WARNING: Ran out of behavior log space: this is almost certainly an action selection error");
	}
	csstrnzcpy(behavior_log[current_log_entry].message, message, k_behavior_log_string_length);
	behavior_log[current_log_entry].behavior_index = index;
	current_log_entry++;
}
#endif

#ifdef DEBUG
void behavior_log_display(void)
{
	for (long c = 0; c < current_log_entry; c++)
	{
		if (behavior_log[c].behavior_index != NONE)
		{
			error(_error_silent, "%s: %s", behavior_log[c].message, behavior_names[behavior_log[c].behavior_index]);
		}
		else
		{
			error(_error_silent, "%s: <none>", behavior_log[c].message);
		}
	}
}

#endif

/* ---------- behavior_avoid */

static dive_animation_possibility const k_dive_possibilities[] =
{
	{ _string_id_dive_left, _actor_evade_left, 1.5f },
	{ _string_id_evade_left, _actor_evade_left, 0.0f },
	{ _string_id_dive_right, _actor_evade_right, 1.5f },
	{ _string_id_evade_right, _actor_evade_right, 0.0f },
	{ _string_id_dive_front, _actor_evade_forward, 1.5f },
	{ _string_id_dive_back, _actor_evade_back, 1.5f },
	{ NONE, NONE, 0.0f }
};

/* ---------- behavior_vehicle_avoid */

bool behavior_vehicle_avoid_activate(long actor_index, behavior_state *data)
{
	data->avoid.ticks = 0;
	actor_say(_dialogue_avoid, actor_index, NONE, NONE, NULL);
	return true;
}

/* ---------- behavior_charge */

static real const k_chance_of_skipping_berserk_animation_when_stuck_with_a_grenade = 0.5f;

static real leaping_range = 0.5f;

/* ---------- behavior_cover */

static real const k_dynamic_cover_search_radius = 4.0f;

bool behavior_cover_peek_perform(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	switch (unit_action_get_current_posture(actor->meta.unit_index))
	{
	case _unit_posture_wall_lean_open:
		result = true;
		break;

	case _unit_posture_wall_lean:
		result = unit_action_submit(actor->meta.unit_index, _unit_action_wall_lean_open);
		break;
	}
	return result;
}

void behavior_cover_peek_update(long actor_index, behavior_state *state)
{
	cover_state_data *data = &state->cover;
	if (data->cover_ticks > 0)
	{
		data->cover_ticks--;
	}
}

/* ---------- behavior_coordinated_ambush */

long behavior_coordinated_ambush_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	long jindex = NONE;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _coordinated_ambush_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (joint_accept(actor_index, iterator.invitation_index, data))
		{
			jindex = invitation->jindex;
			break;
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
	}
	if (!result && jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

void joint_deactivate(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	if (data->joint.initiator)
	{
		jdata->coordinated_ambush.finished = true;
	}
}

short behavior_coordinated_ambush_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *info)
{
	short result = 0;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other;
		while ((other = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other && invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
			{
				result++;
			}
		}
	}
	return result;
}

/* ---------- behavior_flee */

static real const k_follow_range_default = 16.0f;
static real const k_follow_range_vehicle = 100.0f;
static real const k_investigate_distance = 2.0f;

bool behavior_flee_setup(flee_state_data *flee_data, long actor_index, long flee_from_actor_index, long ticks)
{
	flee_data->initialized = true;
	flee_data->flee_actor_index = flee_from_actor_index;
	flee_data->forced_flee_ticks = (short)ticks;
	return true;
}

void behavior_flee_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	flee_state_data *data = &state->flee;
	data->flee_ticks++;
	if (data->forced_flee_ticks > 0)
	{
		data->forced_flee_ticks -= 1;
	}
	if (!unit_is_speaking(actor->meta.unit_index))
	{
		if (data->vocalization_ticks > 0)
		{
			data->vocalization_ticks--;
		}
		else
		{
			unit_scream(actor->meta.unit_index, _vocalization_scream_flee, NONE, NULL);
			data->vocalization_ticks = (short)game_seconds_to_ticks_round(_real_random_range(get_random_seed_address(), "flee-vocalization", BEHAVIOR_FLEE_INL, 0xcb, 0.5f, 1.5f));
		}
	}
}

/* ---------- behavior_formation */

bool formation_get_position(
	long lead_actor_index,
	short formation_type,
	short position_index,
	real_point2d const *anchor,
	real_vector2d const *facing,
	real_vector2d const *left_vector,
	real_point2d *position)
{
	bool result = true;
	match_assert(BEHAVIOR_FORMATION_INL, 0x96, position);
	switch (formation_type)
	{
	case _formation_type_1x_column:
		point_from_line2d(anchor, facing, position_index * 0.45f, position);
		break;
	case _formation_type_wedge:
		{
			short row_index = (position_index + 1) / 2;
			point_from_line2d(anchor, facing, row_index * -0.225f, position);
			point_from_line2d(position, left_vector, (real)((row_index * 0.45f * 2.0f) * (position_index % 2 - 0.5)), position);
		}
		break;
	}
	return result;
}

void behavior_formation_setup(
	long actor_index,
	short type,
	long ai_index,
	long point_ref,
	long point_ref_destination,
	formation_data *formation)
{
	formation->type = type;
	formation->valid = true;
	formation->ai_index = ai_index;
	formation->point_ref = point_ref;
	formation->point_ref_destination = point_ref_destination;
}

short behavior_formation_get_desire(long actor_index)
{
	long desire = _desire_none;
	joint_invitation_iterator invitation_iterator;
	joint_invitation_iterator_new(actor_index, _formation_behavior, &invitation_iterator);
	if (joint_invitation_iterator_next(&invitation_iterator) != NULL)
	{
		desire = _desire_important;
	}
	return desire;
}

long behavior_formation_activate(long actor_index, behavior_state *data)
{
	long jindex = NONE;
	bool result = false;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _formation_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (joint_accept(actor_index, iterator.invitation_index, data))
		{
			jindex = invitation->jindex;
			data->joint.formation.position_index = NONE;
			result = true;
			break;
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
		if (jindex != NONE)
		{
			joint_state_datum *jdata = joint_state_get(jindex);
			data->joint.formation.position_index = 0;
			if (data->joint.formation.valid)
			{
				jdata->formation.formation_type = data->joint.formation.type;
				jdata->formation.point_ref = data->joint.formation.point_ref;
				jdata->formation.point_ref_destination = data->joint.formation.point_ref_destination;
			}
			else
			{
				data->joint.formation.ai_index = NONE;
				jdata->formation.formation_type = _formation_type_wedge;
				jdata->formation.point_ref = NONE;
			}
			jdata->formation.started = false;
			result = true;
		}
	}
	if (!result && jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

short behavior_formation_select_actors(
	long actor_index,
	long jindex,
	behavior_state *data,
	ai_information_data *info)
{
	short actor_count = 0;
	actor_datum *actor = actor_get(actor_index);
	if (data->joint.formation.ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(data->joint.formation.ai_index, &iterator);
		actor_datum *other_actor;
		while ((other_actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			if (other_actor != actor && actor->meta.type == other_actor->meta.type)
			{
				if (invite_actor(actor_index, iterator.actor_index, jindex, _desire_important, 1.0f))
				{
					actor_count++;
				}
			}
		}
	}
	else if (actor->meta.squad_index != NONE)
	{
		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, actor->meta.squad_index);
		actor_datum *other_actor;
		while ((other_actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			if (other_actor != actor && actor->meta.type == other_actor->meta.type)
			{
				if (invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
				{
					actor_count++;
				}
			}
		}
	}
	return actor_count;
}

/* ---------- behavior_guard */

static real const k_patrol_min_score = -FLT_MAX;

void guard_setup(behavior_state *data, short guard_location_type, short firing_position_prefs, bool exit_on_arrival)
{
	data->guard.guard_location_type = guard_location_type;
	data->guard.firing_position_prefs = firing_position_prefs;
	data->guard.pre_initialized = true;
	data->guard.exit_on_arrival = exit_on_arrival;
	if (exit_on_arrival)
	{
		data->guard.find_new_guard_position = true;
	}
}

void behavior_guard_flush_firing_position_indices(long actor_index, behavior_state *data, bool dynamic_only)
{
	if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(data->guard.cached_guard_position))
	{
		data->guard.cached_guard_position = FP_REF_NONE;
	}
}

/* ---------- behavior_patrol */

bool behavior_patrol_activate(long actor_index, behavior_state *data)
{
	data->patrol.visited_areas = 0;
	bool result = patrol_choose_next_area(actor_index, &data->patrol);
	return result;
}

/* ---------- behavior_postcombat */

static real const k_postcombat_timeout = 15.0f;
static real const k_postcombat_phase1_min = 10.0f;
static real const k_postcombat_phase1_max = 15.0f;
static real const k_check_body_distance = 3.5f;

short behavior_check_friend_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->type == _prop_type_friend_body && pref->distance < k_check_body_distance)
		{
			prop_state *state = prop_state_get(pref);
			if (state->last_update_time != NONE)
			{
				object_datum *object = object_get(pref->object_index);
				if (!object->object.ai_flags.test(_object_ai_investigated_bit))
				{
					result = _desire_important;
					break;
				}
			}
		}
	}
	return result;
}

short behavior_index_by_name(char *name)
{
	short result = NONE;
	for (short c = 0; c < NUMBER_OF_BEHAVIORS; c++)
	{
		if (csstricmp(behavior_names[c], name) == 0)
		{
			result = c;
			break;
		}
	}
	return result;
}

/* ---------- behavior_presearch */

short behavior_presearch_select_actors(long actor_index, long jindex, behavior_state *state, ai_information_data *info)
{
	actor_datum *actor = actor_get(actor_index);
	short invite_count = 0;
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other;
		while ((other = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other && invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
			{
				invite_count++;
			}
		}
	}
	return invite_count;
}

void behavior_presearch_flush_prop(long actor_index, behavior_state *data, long pref_index)
{
	if (data->joint.presearch.cached_target_prop_index == pref_index)
	{
		data->joint.presearch.cached_target_prop_index = NONE;
	}
	if (data->joint.jindex != NONE)
	{
		joint_state_datum *jstate = joint_state_get(data->joint.jindex);
		if (jstate->presearch.pref_index == pref_index)
		{
			jstate->presearch.pref_index = NONE;
		}
	}
}

/* ---------- behavior_pursuit */

void behavior_pursuit_sync_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->pursuit_sync.object_index == deleted_object_index)
	{
		jdata->pursuit_sync.object_index = NONE;
	}
}

void behavior_pursuit_sync_flush_structure_indices(long actor_index, behavior_state *data)
{
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->pursuit_sync.pursuit_location.type == _pursuit_location_position)
	{
		jdata->pursuit_sync.object_index = NONE;
	}
}

/* ---------- behavior_self_preservation */

static real const k_player_vitality_hud_beeps = 0.25f;

/* ---------- behavior_suppress */

void behavior_suppress_update(long actor_index, behavior_state *state)
{
	suppressing_data *data = &state->suppressing;
	if (data->vocalization_ticks > 0)
	{
		data->vocalization_ticks--;
		if (data->vocalization_ticks == 0)
		{
			actor_say(_dialogue_suppressing_fire, actor_index, NONE, NONE, NULL);
		}
	}
}

/* ---------- behavior_surprise */

short behavior_surprise_select_actors(long actor_index, long jindex, behavior_state *state, ai_information_data *info)
{
	short invite_count = 0;
	actor_datum *actor = actor_get(actor_index);
	info->pref_index = state->joint.surprise.pref_index;
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other_actor;
		while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other_actor && invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
			{
				invite_count++;
			}
		}
	}
	return invite_count;
}

void behavior_surprise_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->surprise.target_object_index == deleted_object_index)
	{
		jdata->surprise.target_object_index = NONE;
	}
}

/* ---------- behavior_vehicle */

long vehicle_get_ultimate_parent(long vehicle_index)
{
	long result_vehicle_index = NONE;
	while (vehicle_index != NONE)
	{
		object_datum *object = object_get(vehicle_index);
		if (object->object.object_identifier.get_type() == _object_type_vehicle)
		{
			result_vehicle_index = vehicle_index;
			vehicle_index = object->object.parent_object_index;
		}
		else
		{
			break;
		}
	}
	return result_vehicle_index;
}

bool unit_seat_allowed(long actor_index, long vehicle_index, short seat_index, bool scripted)
{
	bool allowed = false;
	if (!unit_seat_filled(vehicle_index, seat_index) && !unit_seat_disallowed(actor_index, vehicle_index, seat_index, scripted))
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->meta.unit_index != NONE && unit_has_animation_to_enter_seat(actor->meta.unit_index, vehicle_index, seat_index))
		{
			allowed = true;
		}
	}
	return allowed;
}

long vehicle_player_occupant(long vehicle_index, long *player_unit_index)
{
	long player_index = NONE;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	if (player_unit_index != NULL)
	{
		*player_unit_index = NONE;
	}
	long child_object_index = vehicle->object.first_child_object_index;
	while (child_object_index != NONE)
	{
		object_datum *object = object_get(child_object_index);
		if (object->object.object_identifier.get_type() == _object_type_biped)
		{
			unit_datum *unit = (unit_datum *)object;
			if (unit->unit.player_index != NONE)
			{
				player_index = unit->unit.player_index;
				if (player_unit_index != NULL)
				{
					*player_unit_index = child_object_index;
				}
				break;
			}
		}
		child_object_index = object->object.next_object_index;
	}
	return player_index;
}

void behavior_vehicle_setup_impromptu(long vehicle_index, real attempt_distance, real continue_distance, vehicle_state_data *data)
{
	data->seat_index = NONE;
	data->attempt_distance = attempt_distance;
	data->continue_distance = continue_distance;
	data->vehicle_index = vehicle_index;
	SET_BIT(data->flags, _vehicle_state_impromptu_bit, true);
	SET_BIT(data->flags, _vehicle_state_initialized_bit, true);
	SET_BIT(data->flags, _vehicle_state_find_new_seat_bit, true);
}

void behavior_vehicle_setup_specific(long vehicle_index, short seat_index, real attempt_distance, real continue_distance, vehicle_state_data *data)
{
	data->seat_index = seat_index;
	data->attempt_distance = attempt_distance;
	data->continue_distance = continue_distance;
	data->vehicle_index = vehicle_index;
	SET_BIT(data->flags, _vehicle_state_impromptu_bit, false);
	SET_BIT(data->flags, _vehicle_state_initialized_bit, true);
	SET_BIT(data->flags, _vehicle_state_find_new_seat_bit, true);
}

void behavior_vehicle_setup_scripted(long vehicle_index, short seat_index, vehicle_state_data *data)
{
	data->seat_index = seat_index;
	data->attempt_distance = k_real_max;
	data->continue_distance = k_real_max;
	data->vehicle_index = vehicle_index;
	SET_BIT(data->flags, _vehicle_state_impromptu_bit, false);
	SET_BIT(data->flags, _vehicle_state_initialized_bit, true);
	SET_BIT(data->flags, _vehicle_state_find_new_seat_bit, false);
	SET_BIT(data->flags, _vehicle_state_scripted_bit, true);
}

void vehicle_flush_object(long actor_index, behavior_state *state, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(state->joint.jindex);
	if (state->joint.vehicle.vehicle_index == deleted_object_index || jdata->vehicle.vehicle_index == deleted_object_index)
	{
		state->joint.vehicle.vehicle_index = NONE;
		jdata->vehicle.vehicle_index = NONE;
	}
}

short vehicle_get_driver_seat(long vehicle_index, long *vehicle_index_ref)
{
	short found_index = NONE;
	long found_vehicle_index = NONE;
	short num_seats = 0;
	unit_seat_source seat_array[k_maximum_vehicle_seat_sources];

	vehicle_index = vehicle_get_ultimate_parent(vehicle_index);
	num_seats = unit_get_all_seats(vehicle_index, seat_array, NUMBEROF(seat_array));
	for (short seat_index = 0; seat_index < num_seats; seat_index++)
	{
		unit_seat const *seat = seat_array[seat_index].seat;
		if (seat->flags.test(_unit_seat_driver_bit))
		{
			found_index = seat_index;
			found_vehicle_index = seat_array[seat_index].unit_index;
			break;
		}
	}
	if (vehicle_index_ref != NULL)
	{
		*vehicle_index_ref = found_vehicle_index;
	}
	return found_index;
}

/* ---------- behavior_vehicle_pickup */

long pickup_select_actor(long actor_index, long exclude_actor_index);

bool behavior_vehicle_pickup_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	if (!data->vehicle_pickup.initialized)
	{
		data->vehicle_pickup.select_new_actor = true;
		data->vehicle_pickup.pickup_distance = 0.0f;
		data->vehicle_pickup.pickup_actor_index = pickup_select_actor(actor_index, NONE);
		data->vehicle_pickup.find_passenger = true;
		data->vehicle_pickup.initialized = true;
		result = data->vehicle_pickup.pickup_actor_index != NONE;
	}
	data->vehicle_pickup.moving_to_actor = false;
	return result;
}

/* ---------- behavior_perch */

static real const k_perch_force_time_max = 0.5f;
static real const k_perch_force_time_min = 0.0f;
static real const k_perch_time_max = 5.0f;
static real const k_perch_time_min = 3.0f;

void behavior_perch_flush_firing_position_indices(long actor_index, behavior_state *data, bool dynamic_only)
{
	if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(data->perch.perch_position))
	{
		data->perch.perch_position = FP_REF_NONE;
	}
}

/* ---------- behavior_stalk */

static real const k_stalk_distance = 2.5f;

/* ---------- behavior_flee and behavior_postcombat */

void flee_flush_firing_position_indices(long actor_index, behavior_state *data, bool dynamic_only)
{
	if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(data->flee.flee_firing_position_index))
	{
		data->flee.flee_firing_position_index = FP_REF_NONE;
	}
}

/* ---------- behavior_presearch and behavior_vehicle */

void behavior_vehicle_deactivate(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	if (state->joint.vehicle.vehicle_index != NONE && state->joint.vehicle.seat_index != NONE)
	{
		vehicle_ai_reserve_seat(state->joint.vehicle.vehicle_index, state->joint.vehicle.seat_index, false);
	}
	if (jdata->vehicle.vehicle_index != NONE && jdata->num_members == 1)
	{
		unit_seat_source seats[k_maximum_vehicle_seat_sources];
		short seat_count = unit_get_all_seats(jdata->vehicle.vehicle_index, seats, k_maximum_vehicle_seat_sources);
		for (short i = 0; i < seat_count; i++)
		{
			if (object_get_type(seats[i].unit_index) == _object_type_vehicle)
			{
				vehicle_ai_reserve_seat(seats[i].unit_index, seats[i].seat_index, false);
			}
		}
	}
}

/* ---------- behavior_pickup_player */

bool behavior_pickup_player_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor->meta.team_index == _campaign_team_player || !game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
	{
		actor_path_clear(actor_index);
		result = true;
	}
	return result;
}

/* ---------- behavior_wander and behavior_flight_wander */

bool behavior_flight_wander_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	unit_action_submit(actor->meta.unit_index, _unit_action_takeoff);
	data->flight_wander.position_index = 0;
	actor_path_clear(actor_index);
	return true;
}

/* ---------- behavior_cure_isolation */

static short k_cure_isolation_desire = _desire_important;

/* ---------- behavior_leap_on_cover */

bool leap_on_cover_object_get_target_point(long actor_index, long object_index, real_point3d *target_point)
{
	actor_datum *actor = actor_get(actor_index);
	object_datum *object = object_get(object_index);
	bool result = false;
	real pathfinding_radius = 0.2f;
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	if (movement_properties != NULL)
	{
		pathfinding_radius = movement_properties->pathfinding_radius;
	}
	object_marker mount_marker;
	if (ai_hint_find_mount_marker(actor_index, object_index, pathfinding_radius, &mount_marker, target_point))
	{
		result = true;
	}
	else
	{
		*target_point = object->object.bounding_sphere_center;
		target_point->z += object->object.bounding_sphere_radius;
		result = true;
	}
	return result;
}

static real const k_maximum_leap_on_cover_distance = 4.0f;

/* ---------- behavior_emerge */

static real const k_group_emerge_friend_distance = 4.0f;
static real const k_group_emerge_friend_time = 4.0f;

long behavior_emerge_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = NONE;
	joint_state_datum *jdata;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _emerge_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (jindex == NONE)
		{
			if (joint_accept(actor_index, iterator.invitation_index, data))
			{
				jindex = invitation->jindex;
			}
		}
		else
		{
			joint_decline(actor_index, iterator.invitation_index);
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
	}
	if (jindex != NONE)
	{
		jdata = joint_state_get(jindex);
		/* the empty condition is needed for the match */
		if (jdata->num_members > 1)
		{
		}
		result = true;
	}
	if (result)
	{
		match_assert(BEHAVIOR_EMERGE_INL, 0x72, jindex != NONE);
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

/* ---------- behavior_deploy_turret */

bool deploy_turret_find_destination(
	long actor_index,
	long *excluded_points,
	short excluded_count,
	ai_point3d *point_ref,
	long *sector_index_ref,
	long *out_point_ref);

void behavior_deploy_turret_setup(behavior_state *state, long cs_index)
{
	if (valid_point_ref(cs_index))
	{
		state->deploy_turret.scripted_cs_index_valid = true;
		state->deploy_turret.scripted_cs_index = cs_index;
	}
}

bool behavior_deploy_turret_activate(long actor_index, behavior_state *state)
{
	bool result = true;
	deploy_turret_data *state_data = &state->deploy_turret;
	actor_path_clear(actor_index);
	state_data->turret_deployed = false;
	state_data->deployed_vehicle_index = NONE;
	state_data->excluded_point_count = 0;
	state_data->alignment_valid = false;
	return result;
}

bool behavior_deploy_turret_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.pathfinding_timeslice && !actor_path_executing(actor_index) && !actor_path_finished(actor_index))
	{
		deploy_turret_data *turret_data = &data->deploy_turret;
		long sector_index = NONE;
		long point_ref = NONE;
		ai_point3d destination;
		if (turret_data->scripted_cs_index_valid)
		{
			struct cs_point const *cs_point = cs_point_get(turret_data->scripted_cs_index);
			point_ref = turret_data->scripted_cs_index;
			match_assert(BEHAVIOR_DEPLOY_TURRET_INL, 0x132, cs_point);
			destination = cs_point->position;
			sector_index = cs_point->sector_index;
		}
		else
		{
			deploy_turret_find_destination(
				actor_index,
				turret_data->excluded_point_refs,
				turret_data->excluded_point_count,
				&destination,
				&sector_index,
				&point_ref);
		}
		if (point_ref != NONE)
		{
			if (actor_move_to_point(actor_index, &destination, sector_index, NONE, false))
			{
				cs_point const *point = cs_point_get(point_ref);
				result = true;
				turret_data->alignment_vector.i = cosine(point->facing.yaw);
				turret_data->alignment_vector.j = sine(point->facing.yaw);
				turret_data->alignment_vector.k = 0.0f;
				turret_data->alignment_valid = true;
			}
			else if (turret_data->excluded_point_count < k_maximum_excluded_turret_points)
			{
				turret_data->excluded_point_refs[turret_data->excluded_point_count] = point_ref;
				turret_data->excluded_point_count++;
			}
			else
			{
				result = false;
			}
		}
		else
		{
			result = false;
		}
	}
	return result;
}

/* ---------- behavior_vehicle_flip */

bool try_direction(
	long actor_index,
	long vehicle_index,
	ai_point3d *point,
	long sector_index,
	real_vector3d *direction,
	short position_index,
	bool check_sides,
	ai_point3d *out_point,
	long *out_sector_index)
{
	bool result = false;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
	real_vector3d local_direction;
	ai_reference_frame_inverse_transform_vector(point->reference_frame, direction, &local_direction);
	match_assert(BEHAVIOR_VEHICLE_FLIP_INL, 0x44, (position_index >= 0) && (position_index < 3));
	if (vehicle_properties != NULL)
	{
		real dist = 0.8f * vehicle_properties->ai_pathfinding_radius;
		path_collision_result hits[3];
		if (!pathfinding_test_ray2d(
			global_pathfinding_data_get(),
			&point->point,
			sector_index,
			NONE,
			&local_direction,
			dist,
			&hits[0]))
		{
			if (check_sides)
			{
				real_vector3d forward;
				ai_reference_frame_inverse_transform_vector(
					point->reference_frame,
					&vehicle->object.forward,
					&forward);
				forward.k = 0.0f;
				if (normalize3d(&forward) != 0.0f)
				{
					if (!pathfinding_test_ray2d(
						global_pathfinding_data_get(),
						&hits[0].point,
						hits[0].sector_index,
						NONE,
						&forward,
						0.5f,
						&hits[1]))
					{
						scale_vector3d(&forward, -1.0f, &forward);
						result = !pathfinding_test_ray2d(
							global_pathfinding_data_get(),
							&hits[0].point,
							hits[0].sector_index,
							NONE,
							&forward,
							0.5f,
							&hits[2]);
					}
				}
			}
			else
			{
				result = true;
			}
			if (result)
			{
				if (out_point != NULL)
				{
					out_point->point = hits[position_index].point;
					out_point->reference_frame = point->reference_frame;
				}
				if (out_sector_index != NULL)
				{
					*out_sector_index = hits[position_index].sector_index;
				}
			}
		}
	}
	return result;
}

bool vehicle_flip_find_target(long actor_index, vehicle_flip_data *flip, joint_vehicle_flip_data *joint_flip)
{
	bool result = false;
	vehicle_datum *vehicle = vehicle_get(flip->vehicle_index);
	long pref_index = prop_ref_get_by_object_index(actor_index, flip->vehicle_index, false);
	if (pref_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(pref_index);
		prop_state *state = prop_state_get(pref);
		prop_find_pathfinding_location(pref_index);
		if (state->pathfinding_sector_index != NONE)
		{
			real_vector3d base_direction = vehicle->object.up;
			base_direction.k = 0.0f;
			if (normalize3d(&base_direction) == 0.0f)
			{
				cross_product3d(
					&vehicle->object.up,
					&vehicle->object.forward,
					&base_direction);
			}
			ai_reference_frame_inverse_transform_vector(state->pathfinding_point.reference_frame, &base_direction, &base_direction);
			ai_point3d position;
			long target_sector_index;
			result = try_direction(
				actor_index,
				flip->vehicle_index,
				&state->pathfinding_point,
				state->pathfinding_sector_index,
				&base_direction,
				flip->position_index,
				joint_flip->num_required > 1,
				&position,
				&target_sector_index);
			if (!result)
			{
				scale_vector3d(&base_direction, -1.0f, &base_direction);
				result = try_direction(
					actor_index,
					flip->vehicle_index,
					&state->pathfinding_point,
					state->pathfinding_sector_index,
					&base_direction,
					flip->position_index,
					joint_flip->num_required > 1,
					&position,
					&target_sector_index);
			}
			if (result)
			{
				flip->target_point = position;
				flip->target_sector_index = target_sector_index;
				scale_vector3d(&base_direction, -1.0f, &joint_flip->target_direction);
			}
		}
	}
	SET_BIT(flip->flags, _vehicle_flip_target_valid_bit, result);
	return result;
}

void behavior_vehicle_flip_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if ((TEST_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_has_vehicle_bit) && data->joint.vehicle_flip.vehicle_index == deleted_object_index) ||
		jdata->vehicle_flip.vehicle_index == deleted_object_index)
	{
		SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_has_vehicle_bit, false);
		data->joint.vehicle_flip.vehicle_index = NONE;
		SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_target_valid_bit, false);
		jdata->vehicle_flip.vehicle_index = NONE;
	}
}

short behavior_vehicle_flip_get_desire(long actor_index)
{
	short result = _desire_none;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _vehicle_flip_behavior, &iterator);
	if (joint_invitation_iterator_next(&iterator) != NULL)
	{
		result = _desire_important;
	}
	return result;
}
