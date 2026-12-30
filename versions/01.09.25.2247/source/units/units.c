/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "game/game_time.h"
#include "game/game_allegiance.h"
#include "physics/physics_definitions.h"
#include "ai/ai.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "memory/data.h"
#include "game/cheats.h"
#include "items/projectiles.h"
#include "ai/actor_combat.h"
#include "ai/ai_debug.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "items/equipment.h"
#include "items/equipment_definitions.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_lights.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/breakable_surfaces.h"
#include "devices/device_machines.h"
#include "units/vehicles.h"
#include "physics/collisions.h"
#include "bitmaps/bitmap_utilities.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "render/render.h"
#include "render/render_debug.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\units\\units.c"

#define local_player_index_from_unit_index(unit_index) (player_index_from_unit_index(unit_index) == NONE ? NONE : player_get(player_index_from_unit_index(unit_index))->local_player_index)

#define MAXIMUM_RUN_BLINDLY_ANGLE (0.25f * _pi)
#define MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY (_pi / 15.0f)
#define MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION (_pi / 150.0f)
#define RUN_BLINDLY_BOUNDS_FRACTION 0.3f

/* damage directions of a unit's ping and death animations */
enum
{
	_damage_direction_front = 0,
	_damage_direction_left,
	_damage_direction_right,
	_damage_direction_back
};

enum
{
	_damage_part_head = 2
};

/* vehicle_scripting_find_available_seats seat_desire_type */
enum
{
	_vehicle_seat_desire_any_non_driver = 0,
	_vehicle_seat_desire_gunner,
	_vehicle_seat_desire_passenger,
	_vehicle_seat_desire_driver,
	NUMBER_OF_VEHICLE_SEAT_DESIRE_TYPES = 5
};

/* base_seat_labels */
enum
{
	_unit_base_seat_asleep = 0,
	_unit_base_seat_alert,
	_unit_base_seat_stand,
	_unit_base_seat_crouch,
	_unit_base_seat_flee,
	_unit_base_seat_flaming
};

enum
{
	NUMBER_OF_UNIT_BASE_SEATS = 6,
	NUMBER_OF_UNIT_BASE_WEAPONS = 1,
	_unit_seat_animation_enter = 7
};

/* unit animation impulses */
enum
{
	_unit_animation_impulse_berserk,
	_unit_animation_impulse_signal_move,
	_unit_animation_impulse_signal_attack,
	_unit_animation_impulse_signal_warn,
	_unit_animation_impulse_surprise_front,
	_unit_animation_impulse_surprise_back,
	_unit_animation_impulse_evade_left,
	_unit_animation_impulse_evade_right,
	_unit_animation_impulse_dive_front,
	_unit_animation_impulse_dive_back,
	_unit_animation_impulse_dive_left,
	_unit_animation_impulse_dive_right,
	_unit_animation_impulse_vehicle_celebrate,
	_unit_animation_impulse_vehicle_panic,
	NUMBER_OF_UNIT_ANIMATION_IMPULSES
};

/* unit_animation.overlay_action */
enum
{
	_unit_overlay_action_none = 0,
	_unit_overlay_action_weapon_fire_primary,
	_unit_overlay_action_weapon_fire_secondary,
	_unit_overlay_action_weapon_primary_charged,
	_unit_overlay_action_weapon_secondary_charged,
	_unit_overlay_action_weapon_primary_chamber,
	_unit_overlay_action_weapon_secondary_chamber,
	_unit_overlay_action_user_animation,
	NUMBER_OF_UNIT_OVERLAY_ACTIONS
};

/* animation_graph_weapon_class.animations */
enum
{
	_unit_weapon_class_animation_idle = 0,
	_unit_weapon_class_animation_gesture,
	_unit_weapon_class_animation_turning_left,
	_unit_weapon_class_animation_turning_right,
	_unit_weapon_class_animation_diving_front,
	_unit_weapon_class_animation_diving_back,
	_unit_weapon_class_animation_diving_left,
	_unit_weapon_class_animation_diving_right,
	_unit_weapon_class_animation_moving_front,
	_unit_weapon_class_animation_moving_back,
	_unit_weapon_class_animation_moving_left,
	_unit_weapon_class_animation_moving_right,
	_unit_weapon_class_animation_sliding_front,
	_unit_weapon_class_animation_sliding_back,
	_unit_weapon_class_animation_sliding_left,
	_unit_weapon_class_animation_sliding_right,
	_unit_weapon_class_animation_airborne,
	_unit_weapon_class_animation_land_soft,
	_unit_weapon_class_animation_land_hard,
	_unit_weapon_class_animation_land_mine,
	_unit_weapon_class_animation_throw_grenade,
	_unit_weapon_class_animation_disarm,
	_unit_weapon_class_animation_drop,
	_unit_weapon_class_animation_ready,
	_unit_weapon_class_animation_put_away,
	_unit_weapon_class_animation_aiming_still,
	_unit_weapon_class_animation_aiming_moving,
	_unit_weapon_class_animation_surprise_front,
	_unit_weapon_class_animation_surprise_back,
	_unit_weapon_class_animation_berserk,
	_unit_weapon_class_animation_evade_left,
	_unit_weapon_class_animation_evade_right,
	_unit_weapon_class_animation_signal_move,
	_unit_weapon_class_animation_signal_attack,
	_unit_weapon_class_animation_signal_warn,
	_unit_weapon_class_animation_moving_wounded_front,
	_unit_weapon_class_animation_moving_wounded_back,
	_unit_weapon_class_animation_moving_wounded_left,
	_unit_weapon_class_animation_moving_wounded_right,
	_unit_weapon_class_animation_melee_attack,
	_unit_weapon_class_animation_celebrate,
	_unit_weapon_class_animation_panic,
	_unit_weapon_class_animation_melee_airborne,
	_unit_weapon_class_animation_flaming,
	_unit_weapon_class_animation_resurrect_front,
	_unit_weapon_class_animation_resurrect_back,
	_unit_weapon_class_animation_melee_continuous,
	_unit_weapon_class_animation_feeding,
	_unit_weapon_class_animation_leap_start,
	_unit_weapon_class_animation_leap_airborne,
	_unit_weapon_class_animation_leap_melee,
	_unit_weapon_class_animation_zapping,
	_unit_weapon_class_animation_unused11,
	_unit_weapon_class_animation_unused12,
	_unit_weapon_class_animation_unused13,
	NUMBER_OF_UNIT_WEAPON_CLASS_ANIMATIONS
};

/* animation_graph_weapon_type.animations */
enum
{
	_unit_weapon_type_animation_primary_reload = 0,
	_unit_weapon_type_animation_secondary_reload,
	_unit_weapon_type_animation_primary_chamber,
	_unit_weapon_type_animation_secondary_chamber,
	_unit_weapon_type_animation_primary_recoil,
	_unit_weapon_type_animation_secondary_recoil,
	_unit_weapon_type_animation_primary_charged,
	_unit_weapon_type_animation_secondary_charged,
	_unit_weapon_type_animation_melee,
	_unit_weapon_type_animation_overheat,
	NUMBER_OF_UNIT_WEAPON_TYPE_ANIMATIONS
};

/* animation_graph_unit_seat.animations */
enum
{
	_unit_seat_animation_airborne_dead = 0,
	_unit_seat_animation_landing_dead,
	_unit_seat_animation_acceleration_front_back,
	_unit_seat_animation_acceleration_left_right,
	_unit_seat_animation_acceleration_up_down,
	_unit_seat_animation_push_impact,
	_unit_seat_animation_twist_impact,
	_unit_seat_animation_seat_enter,
	_unit_seat_animation_seat_exit,
	_unit_seat_animation_looking,
	_unit_seat_animation_mouth_aperture,
	_unit_seat_animation_emotions,
	_unit_seat_animation_unused3,
	_unit_seat_animation_user0,
	_unit_seat_animation_user1,
	_unit_seat_animation_user2,
	_unit_seat_animation_user3,
	_unit_seat_animation_user4,
	_unit_seat_animation_user5,
	_unit_seat_animation_user6,
	_unit_seat_animation_user7,
	_unit_seat_animation_user8,
	_unit_seat_animation_user9,
	_unit_seat_animation_flying_front,
	_unit_seat_animation_flying_back,
	_unit_seat_animation_flying_left,
	_unit_seat_animation_flying_right,
	_unit_seat_animation_opening,
	_unit_seat_animation_closing,
	_unit_seat_animation_hovering,
	NUMBER_OF_UNIT_SEAT_ANIMATIONS
};

struct euler_axis_plan
{
	boolean stopped;
	real initial_p;
	real initial_v;
	real accel_a;
	real accel_t;
	real coast_t;
	real decel_a;
	real decel_t;
};

/* ---------- prototypes */

static void unit_euler_axis_buildplan(real current_location, real current_velocity, real velocity_limit, real acceleration_limit, struct euler_axis_plan *plan);
static void unit_euler_axis_couple(struct euler_axis_plan *plan1, struct euler_axis_plan *plan2, real velocity_limit, real acceleration_limit);
static boolean unit_euler_axis_doplan(struct euler_axis_plan *plan, real delta_t, real current_location, real *out_location, real current_velocity, real *out_velocity);
static void unit_update_driver_and_gunner(long unit_index);
static void unit_drop_item(long unit_index, long item_index);
static long unit_get_weapon(struct unit_datum *unit, short index);
static short unit_weapon_next_index(long unit_index, short current_index, short delta);
static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector);
static void unit_add_initial_weapons(long unit_index);
static short unit_animation_update(long unit_index, long animation_graph_index, struct animation_state *state);
static boolean unit_animation_state_interruptable(struct unit_animation const *animation, short new_state);
static boolean unit_animation_state_loops(struct unit_animation const *animation);
static boolean unit_animation_overlay_action_loops(struct unit_animation const *animation);
static void unit_throw_grenade_move_to_hand(long unit_index);
static void unit_seat_update(long unit_index);
static void unit_refresh_illumination(long unit_index);
static void unit_cause_continuous_melee_damage(long unit_index);
static void unit_running_blind(long unit_index, real_vector3d *run_vector);
boolean unit_throw_grenade_begin(long unit_index, real_vector2d const *alignment_vector);
static void unit_drop_grenades(long unit_index);
static void unit_drop_inventory_weapons(long unit_index);
static char const *unit_get_current_weapon_label(long unit_index);
static void unit_ping_animation(long unit_index, boolean dead, boolean feign_death, boolean died_flying, boolean ignore_hard_pings, boolean force_hard_pings, real angle, short damage_part, real_vector2d const *alignment_vector);
static void unit_melee_sound(long unit_index, long damage_definition_index, short material_type);
static boolean unit_can_play_animation_impulse(long unit_index, short animation_impulse);
static boolean unit_animation_busy(struct unit_animation const *animation);
static short seat_label_to_base_seat_index(char const *seat_label);
static boolean unit_integrated_night_vision_is_active(long unit_index);
static char const *unit_get_seat_label(long unit_index);
static char const *base_seat_label_get(short base_seat_index);
static boolean unit_set_or_test_seat_and_weapon_label(long unit_index, char const *seat_label, char const *weapon_label, boolean set);
static void unit_set_animation(long unit_index, long animation_graph_index, short animation_index);
static void unit_ready_desired_weapon(long unit_index, boolean immediately);
static boolean unit_animation_set_state(long unit_index, short new_state);
static void unit_throw_grenade_release(long unit_index, boolean thrown);
void unit_animation_start_action(long unit_index, short action);
void unit_close(long unit_index);

/* ---------- globals */

static struct unit_globals *unit_globals;

extern boolean debug_unit_all_animations;
extern boolean debug_unit_animations;
extern boolean debug_damage_taken;
extern byte debug_objects_unit_vectors[];
extern byte debug_objects_unit_seats[];
extern byte debug_objects_unit_mouth_apeture[];
extern boolean stun_enable;
extern boolean debug_unit_illumination;

char const *base_seat_labels[NUMBER_OF_UNIT_BASE_SEATS] =
{
	"asleep",
	"alert",
	"stand",
	"crouch",
	"flee",
	"flaming"
};

short magic_base_animation_seat_index = NONE;

/* ---------- public code */

void units_initialize(void)
{
	unit_globals = (struct unit_globals *)game_state_malloc("unit globals", NULL, sizeof(struct unit_globals));
	match_assert(THIS_FILE, 264, unit_globals);
}

void units_initialize_for_new_map(void)
{
	csmemset(unit_globals, 0, 4);
}

void units_dispose_from_old_map(void)
{
}

void units_dispose(void)
{
}

void unit_kill(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit, TRUE);
}

void unit_kill_silent(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_silent_bit, TRUE);
}

void unit_kill_no_statistics(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_no_statistics_bit, TRUE);
}

void unit_place(long unit_index, struct scenario_unit_datum *scenario_unit)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (scenario_unit->body_vitality > 0.0f)
	{
		unit->object.body_vitality = scenario_unit->body_vitality;
	}

	if (TEST_FLAG(scenario_unit->flags, _scenario_unit_dead_bit))
	{
		unit_ping_animation(unit_index, TRUE, FALSE, FALSE, FALSE, FALSE, 0.0f, NONE, NULL);

		if (unit->unit.animation.state == _unit_state_dying)
		{
			struct animation_graph *animation_graph;
			struct animation *animation;

			unit_delete_all_weapons(unit_index);
			csmemset(unit->unit.grenade_counts, 0, sizeof(unit->unit.grenade_counts));

			if (unit->unit.equipment_object_index != NONE)
			{
				object_delete(unit->unit.equipment_object_index);
				unit->unit.equipment_object_index = NONE;
			}

			animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
			animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);
			unit->object.animation.frame_index = FLOOR(animation->frame_count - 4, 0);
			SET_FLAG(unit->unit.flags, _unit_placed_here_dead_bit, TRUE);
			SET_FLAG(unit->object.flags, _object_cannot_be_garbage_bit, TRUE);
			SET_FLAG(unit->object.damage_flags, _object_dead_bit, TRUE);
			unit->unit.time_of_death = game_time_get();
			unit->object.body_vitality = 0.0f;
			unit->object.shield_vitality = 0.0f;
			object_deplete_shield(unit_index);
			object_compute_node_matrices_recursive(unit_index);
		}
	}
}

boolean unit_new(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	boolean success = FALSE;

	if (unit_definition->object.animation_graph.index != NONE)
	{
		unit->unit.equipment_object_index = NONE;
		csmemset(unit->unit.weapon_object_indices, NONE, sizeof(unit->unit.weapon_object_indices));
		unit->unit.current_weapon_index = NONE;
		unit->unit.desired_weapon_index = NONE;
		unit->unit.current_grenade_index = NONE;
		unit->unit.desired_grenade_index = NONE;
		unit->unit.current_zoom_level = NONE;
		unit->unit.desired_zoom_level = NONE;
		unit->unit.player_index = NONE;
		unit->unit.actor_index = NONE;
		unit->unit.swarm_actor_index = NONE;
		unit->unit.swarm_next_unit_index = NONE;
		unit->unit.swarm_prev_unit_index = NONE;
		unit->unit.parent_seat_index = NONE;
		unit->unit.driver_object_index = NONE;
		unit->unit.gunner_object_index = NONE;
		unit->unit.animation.flags = 0;
		unit->unit.animation.seat_index = NONE;
		unit->unit.animation.weapon_index = NONE;
		unit->unit.animation.weapon_type_index = NONE;
		unit->unit.animation.state = NONE;
		unit->unit.animation.action = 0;
		unit->unit.animation.overlay_action = 0;
		unit->unit.animation.aiming_screen_index = NONE;
		unit->unit.animation.looking_screen_index = NONE;
		unit->unit.animation.action_animation.index = NONE;
		unit->unit.animation.overlay_action_animation.index = NONE;
		unit->unit.animation.soft_ping_animation.index = NONE;
		unit->unit.animation.base_seat_index = _unit_base_seat_stand;
		unit->unit.animation.last_ping_animation_index = NONE;
		unit->unit.animation.emotion_index = NONE;
		unit->unit.override_emotion_animation_index = NONE;
		unit->unit.magic_seat_index = NONE;
		unit->unit.animation.aiming_with_euler_screen = FALSE;
		csmemset(&unit->unit.animation.aiming_screen_bounds, 0, sizeof(unit->unit.animation.aiming_screen_bounds));
		unit->unit.animation.looking_with_euler_screen = FALSE;
		csmemset(&unit->unit.animation.looking_screen_bounds, 0, sizeof(unit->unit.animation.looking_screen_bounds));
		match_assert_valid_real_normal3d(THIS_FILE, 393, &unit->object.forward);
		unit->unit.looking_vector = unit->object.forward;
		unit->unit.desired_looking_vector = unit->object.forward;
		unit->unit.aiming_vector = unit->object.forward;
		unit->unit.desired_aiming_vector = unit->object.forward;
		unit->unit.desired_facing_vector = unit->object.forward;
		unit->unit.persistent_control_timer = 0;
		unit->unit.dialogue_index = NONE;
		SET_FLAG(unit->unit.flags, _unit_must_set_up_dialogue_bit, TRUE);
		csmemset(&unit->unit.speech, 0, sizeof(unit->unit.speech));
		unit->unit.speech.last_speech_finished_time = NONE;
		unit_dialogue_determine_variant(unit_index);
		csmemset(unit->unit.attackers, NONE, sizeof(unit->unit.attackers));
		unit->unit.last_damage_category = 0;
		unit->unit.delayed_damage_timer = 0;
		unit->unit.delayed_damage_peak = 0.0f;
		unit->unit.delayed_damage_attacker_object_index = NONE;
		unit->unit.time_of_death = NONE;
		unit->unit.fake_encounter_index = NONE;
		unit->unit.fake_squad_index = NONE;
		unit->unit.integrated_light_battery = 1.0f;
		unit->unit.flaming_death_delay = 0;
		unit->unit.flaming_death_attacker_object_index = NONE;
		unit->unit.killing_spree_count = 0;
		unit->unit.killing_spree_last_time = NONE;

		if (unit_definition->unit.grenade_type >= 0 && unit_definition->unit.grenade_type < NUMBER_OF_UNIT_GRENADE_TYPES &&
			unit_definition->unit.grenade_count >= 0)
		{
			unit->unit.grenade_counts[unit_definition->unit.grenade_type] = (char)unit_definition->unit.grenade_count;
		}

		SET_FLAG(unit->object.flags, _object_dynamic_lighting_recompute_bit, TRUE);
		SET_FLAG(unit->object.flags, _object_static_lighting_recompute_bit, TRUE);

		if (unit_definition->unit.feign_death_threshold > 0.0f &&
			unit_definition->unit.feign_death_time > 0.0f &&
			unit_definition->unit.feign_death_chance > 0.0f)
		{
			SET_FLAG(unit->unit.flags, _unit_feign_death_allowed_bit,
				real_seed_random(get_global_random_seed_address()) < unit_definition->unit.feign_death_chance);
		}

		if (!game_engine_running() &&
			(unit->object.owner_team_index == 0 || unit->object.owner_team_index == NONE))
		{
			unit->object.owner_team_index = unit_definition->unit.default_team;
		}

		unit_set_or_test_seat_and_weapon_label(unit_index, base_seat_labels[_unit_base_seat_stand], NULL, TRUE);
		unit_add_initial_weapons(unit_index);

		{
			boolean has_built_in_actors = FALSE;
			short seat_index;

			for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
			{
				struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);

				if (seat->built_in_actor_reference.index != NONE)
				{
					has_built_in_actors = TRUE;
					break;
				}
			}

			if (has_built_in_actors)
			{
				ai_create_mounted_weapons_for_unit(unit_index);
			}
		}

		success = TRUE;
	}

	return success;
}

void unit_delete(long unit_index)
{
}

void units_update(void)
{
	unit_globals->next_timer = unit_globals->highest_timer;
	unit_globals->highest_timer = 0;
	unit_globals->used_time = FALSE;
}

void unit_export_function_values(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		short function_mode = unit_definition->unit.function_modes[function_index];

		if (function_mode != _unit_function_none)
		{
			real value = 0.0f;

			switch (function_mode)
			{
			case _unit_function_driver_seat_power:
				value = unit->unit.seat_power[_powered_seat_driver];
				break;
			case _unit_function_gunner_seat_power:
				value = unit->unit.seat_power[_powered_seat_gunner];
				break;
			case _unit_function_aiming_change:
				value = unit->unit.aiming_change * (1.0f / 255.0f);
				break;
			case _unit_function_mouth_aperture:
				value = unit->unit.mouth_aperture;
				break;
			case _unit_function_integrated_light_power:
				value = unit->unit.integrated_light_power;
				break;
			case _unit_function_can_blink:
				value = !TEST_FLAG(unit->object.damage_flags, _object_dead_bit) && !TEST_FLAG(unit->unit.flags, _unit_cannot_blink_bit) ? 1.0f : 0.0f;
				break;
			case _unit_function_shield_sapping:
				{
					struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit->object.animation.animation_graph_index);
					struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);

					if (unit->object.animation.animation_index >= animation->private_loop_frame_index)
					{
						value = 1.0f - unit->unit.shield_sap_timeout * (1.0f / 90.0f);
					}
					else
					{
						value = (real)unit->object.animation.animation_index / animation->private_loop_frame_index;
					}
				}
				break;
			}

			unit->object.incoming_function_values[function_index] = value;
		}
	}
}

void unit_persistent_control(long unit_index, long persistent_control_timer, unsigned long persistent_control_flags)
{
	struct unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 1541, VALID_FLAGS(persistent_control_flags, NUMBER_OF_UNIT_CONTROL_FLAGS));

	unit->unit.persistent_control_timer = persistent_control_timer;
	unit->unit.persistent_control_flags = persistent_control_flags;
}

static __forceinline short animation_graph_find_unit_seat(struct animation_graph const *animation_graph, char const *label)
{
	short seat_index;

	for (seat_index = 0; seat_index < animation_graph->unit_seats.count; seat_index++)
	{
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, seat_index, struct animation_graph_unit_seat);

		if (!_stricmp(seat->label, label))
		{
			return seat_index;
		}
	}

	return NONE;
}

boolean unit_get_seat_entrance_point(long unit_index, long parent_unit_index, short seat_index, real_point3d *entrance_point, real_point3d *seat_point, real_point3d *hint_point)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	struct model *model = (struct model *)tag_get('mode', unit_definition->object.model.index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
	struct unit_datum *parent_unit = unit_get(parent_unit_index);
	struct unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	struct unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, seat_index, struct unit_seat);
	boolean result = FALSE;
	short animation_seat_index = animation_graph_find_unit_seat(animation_graph, parent_seat->label);

	if (animation_seat_index != NONE)
	{
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, animation_seat_index, struct animation_graph_unit_seat);

		if (seat->animations.count > _unit_seat_animation_seat_enter)
		{
			short animation_index = ((short *)seat->animations.address)[_unit_seat_animation_seat_enter];

			if (animation_index != NONE)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);
				struct object_marker seat_marker;
				struct object_marker hint_marker;
				real_matrix4x3 root_matrix;
				real_matrix4x3 seat_matrix;
				char hint_name[256];

				object_get_marker_by_name(parent_unit_index, parent_seat->marker_name, &seat_marker, 1);
				animation_get_root_matrix(model, animation, 0, &root_matrix);
				matrix4x3_multiply(&seat_marker.matrix, &root_matrix, &seat_matrix);
				csstrcpy(hint_name, parent_seat->marker_name);
				csstrcat(hint_name, " enter-hint");
				object_get_marker_by_name(parent_unit_index, hint_name, &hint_marker, 1);

				if (seat_point)
				{
					*seat_point = seat_marker.matrix.position;
				}

				if (entrance_point)
				{
					*entrance_point = seat_matrix.position;
				}

				if (hint_point)
				{
					*hint_point = hint_marker.matrix.position;
				}

				result = TRUE;
			}
		}
	}

	return result;
}

boolean unit_get_melee_range_and_ticks(long unit_index, boolean airborne, short *start_tick_count, real *start_range, short *end_tick_count, real *end_range)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	struct model *model = (struct model *)tag_get('mode', unit_definition->object.model.index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
	struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);
	struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);
	long class_animation_index = airborne ? _unit_weapon_class_animation_melee_airborne : _unit_weapon_class_animation_melee_attack;
	short animation_index = (class_animation_index >= 0 && class_animation_index < weapon_class->animations.count) ? ((short *)weapon_class->animations.address)[class_animation_index] : NONE;
	boolean success = FALSE;

	if (animation_index != NONE)
	{
		struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

		animation_get_x_offsets(animation, start_range, end_range);

		if (start_tick_count)
		{
			*start_tick_count = animation->private_key_frame_index;
		}

		if (end_tick_count)
		{
			*end_tick_count = animation->frame_count;
		}

		success = TRUE;
	}

	return success;
}

short unit_get_animation_frames_remaining(long unit_index, short *animation_state)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit->object.animation.animation_graph_index);
	struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);

	match_assert(THIS_FILE, 1848, animation_state);

	*animation_state = (short)unit->unit.animation.state;

	return (short)(animation->frame_count - unit->object.animation.frame_index);
}

short unit_get_zoom_level(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	return unit->unit.current_zoom_level;
}

static boolean unit_animation_state_interruptable(struct unit_animation const *animation, short new_state)
{
	boolean result = TRUE;

	switch (animation->state)
	{
	case _unit_state_ai_impulse:
	case _unit_state_melee_attack:
	case _unit_state_melee_airborne:
	case _unit_state_throw_grenade:
	case _unit_state_resurrect_front:
	case _unit_state_resurrect_back:
	case _unit_state_leap_start:
	case _unit_state_leap_melee:
		if (new_state != _unit_state_hard_ping)
		{
			result = FALSE;
		}
		break;
	case _unit_state_dying_airborne:
	case _unit_state_dying:
		switch (new_state)
		{
		case _unit_state_dying_airborne:
		case _unit_state_dying:
			result = TRUE;
			break;
		default:
			result = FALSE;
			break;
		}
		break;
	case _unit_state_turn_left:
	case _unit_state_turn_right:
	case _unit_state_opening:
	case _unit_state_closing:
		if (new_state == _unit_state_idle)
		{
			result = FALSE;
		}
		break;
	case _unit_state_hard_ping:
	case _unit_state_entering_seat:
	case _unit_state_exiting_seat:
	case _unit_state_user_animation:
		result = FALSE;
		break;
	}

	return result;
}

static boolean unit_animation_busy(struct unit_animation const *animation)
{
	boolean result = FALSE;

	switch (animation->state)
	{
	case _unit_state_hard_ping:
	case _unit_state_dying_airborne:
	case _unit_state_dying:
	case _unit_state_entering_seat:
	case _unit_state_exiting_seat:
	case _unit_state_ai_impulse:
	case _unit_state_melee_attack:
	case _unit_state_melee_airborne:
	case _unit_state_melee_continuous:
	case _unit_state_throw_grenade:
	case _unit_state_resurrect_front:
	case _unit_state_resurrect_back:
	case _unit_state_leap_start:
	case _unit_state_leap_melee:
		result = TRUE;
		break;
	}

	return result;
}

static boolean unit_animation_overlay_action_loops(struct unit_animation const *animation)
{
	boolean result = FALSE;

	if (animation->state >= _unit_overlay_action_weapon_primary_charged && animation->state <= _unit_overlay_action_weapon_secondary_charged)
	{
		result = TRUE;
	}

	return result;
}

static boolean unit_animation_state_loops(struct unit_animation const *animation)
{
	boolean result = TRUE;

	switch (animation->state)
	{
	case _unit_state_gesture:
	case _unit_state_turn_left:
	case _unit_state_turn_right:
	case _unit_state_hard_ping:
	case _unit_state_entering_seat:
	case _unit_state_exiting_seat:
	case _unit_state_user_animation:
	case _unit_state_ai_impulse:
	case _unit_state_melee_attack:
	case _unit_state_melee_airborne:
	case _unit_state_throw_grenade:
	case _unit_state_resurrect_front:
	case _unit_state_resurrect_back:
	case _unit_state_leap_start:
	case _unit_state_leap_melee:
		result = FALSE;
		break;
	}

	return result;
}

static boolean unit_animation_weapon_ik(struct unit_animation const *animation)
{
	boolean result = animation->soft_ping_animation.index == NONE;

	if (animation->action != _unit_action_none)
	{
		result = FALSE;
	}

	switch (animation->state)
	{
	case _unit_state_flying_front:
	case _unit_state_flying_back:
	case _unit_state_flying_left:
	case _unit_state_flying_right:
	case _unit_state_hard_ping:
	case _unit_state_dying_airborne:
	case _unit_state_dying:
	case _unit_state_entering_seat:
	case _unit_state_exiting_seat:
	case _unit_state_user_animation:
	case _unit_state_ai_impulse:
	case _unit_state_melee_attack:
	case _unit_state_melee_airborne:
	case _unit_state_melee_continuous:
	case _unit_state_throw_grenade:
	case _unit_state_resurrect_front:
	case _unit_state_resurrect_back:
	case _unit_state_leap_start:
	case _unit_state_leap_airborne:
	case _unit_state_leap_melee:
		result = FALSE;
		break;
	}

	return result;
}

static boolean unit_animation_vehicle_ik(struct unit_animation const *animation)
{
	boolean result = TRUE;

	switch (animation->state)
	{
	case _unit_state_hard_ping:
	case _unit_state_dying_airborne:
	case _unit_state_dying:
	case _unit_state_entering_seat:
	case _unit_state_exiting_seat:
	case _unit_state_ai_impulse:
	case _unit_state_resurrect_front:
	case _unit_state_resurrect_back:
		result = FALSE;
		break;
	}

	return result;
}

static boolean unit_animation_aiming_screen(struct unit_animation const *animation)
{
	boolean result = animation->action == _unit_action_none;

	if (animation->state >= _unit_state_hard_ping && (animation->state <= _unit_state_resurrect_back || animation->state == _unit_state_leap_melee))
	{
		result = FALSE;
	}

	return result;
}

static short unit_animation_state_get_aiming_screen_index(short state)
{
	short aiming_screen_index = NONE;

	switch (state)
	{
	case _unit_state_idle:
	case _unit_state_turn_left:
	case _unit_state_turn_right:
	case _unit_state_flying_front:
	case _unit_state_flying_back:
	case _unit_state_flying_left:
	case _unit_state_flying_right:
	case _unit_state_airborne:
	case _unit_state_land_soft:
	case _unit_state_land_hard:
	case _unit_state_opening:
	case _unit_state_closing:
		aiming_screen_index = _unit_weapon_class_animation_aiming_still;
		break;
	case _unit_state_move_front:
	case _unit_state_move_back:
	case _unit_state_move_left:
	case _unit_state_move_right:
	case _unit_state_stunned_move_front:
	case _unit_state_stunned_move_back:
	case _unit_state_stunned_move_left:
	case _unit_state_stunned_move_right:
	case _unit_state_slide_front:
	case _unit_state_slide_back:
	case _unit_state_slide_left:
	case _unit_state_slide_right:
		aiming_screen_index = _unit_weapon_class_animation_aiming_moving;
		break;
	}

	return aiming_screen_index;
}

static boolean unit_animation_state_can_be_entered_without_animation(short state)
{
	boolean result = TRUE;

	switch (state)
	{
	case _unit_state_melee_attack:
	case _unit_state_melee_airborne:
	case _unit_state_melee_continuous:
	case _unit_state_throw_grenade:
	case _unit_state_leap_start:
	case _unit_state_leap_melee:
		result = FALSE;
		break;
	}

	return result;
}

static short unit_animation_compute_interpolation_frame_count(short state, short new_state)
{
	short frame_count = 6;

	if (new_state == _unit_state_idle || new_state == _unit_state_turn_left || new_state == _unit_state_turn_right)
	{
		if (state == _unit_state_idle || state == _unit_state_turn_left || state == _unit_state_turn_right)
		{
			frame_count = 1;
		}
	}

	if (new_state == _unit_state_land_hard || new_state == _unit_state_land_soft)
	{
		frame_count = 2;
	}

	return frame_count;
}

#define unit_animation_block_get(animations, index) \
	((index) < (animations)->count ? ((short *)(animations)->address)[index] : NONE)

void unit_animation_start_action(long unit_index, short action)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (action == _unit_action_none)
	{
		unit->unit.animation.action = _unit_action_none;
		unit->unit.animation.action_animation.index = NONE;
	}
	else
	{
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);
		struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);
		struct animation_graph_weapon_type *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, unit->unit.animation.weapon_type_index, struct animation_graph_weapon_type);
		short class_animation_index = NONE;
		long type_animation_index = NONE;
		short animation_index = NONE;
		short frame_count;

		switch (action)
		{
		case _unit_action_disarm_weapon:
			class_animation_index = _unit_weapon_class_animation_disarm;
			break;
		case _unit_action_drop_weapon:
			class_animation_index = _unit_weapon_class_animation_drop;
			break;
		case _unit_action_ready_weapon:
			class_animation_index = _unit_weapon_class_animation_ready;
			break;
		case _unit_action_put_away_weapon:
			class_animation_index = _unit_weapon_class_animation_put_away;
			break;
		case _unit_action_primary_reload_weapon:
			type_animation_index = _unit_weapon_type_animation_primary_reload;
			break;
		case _unit_action_secondary_reload_weapon:
			type_animation_index = _unit_weapon_type_animation_secondary_reload;
			break;
		case _unit_action_melee:
			type_animation_index = _unit_weapon_type_animation_melee;
			break;
		case _unit_action_throw_grenade:
			class_animation_index = _unit_weapon_class_animation_throw_grenade;
			break;
		case _unit_action_overheat:
			type_animation_index = _unit_weapon_type_animation_overheat;
			break;
		}

		if (class_animation_index != NONE)
		{
			animation_index = unit_animation_block_get(&weapon_class->animations, class_animation_index);
		}
		else if (type_animation_index != NONE)
		{
			animation_index = unit_animation_block_get(&weapon_type->animations, type_animation_index);
		}

		frame_count = (action == _unit_action_melee) ? 0 : 6;

		if (animation_index != NONE)
		{
			if (frame_count > 0)
			{
				object_start_interpolation(unit_index, frame_count);
			}

			unit->unit.animation.action_animation.index = animation_choose_random_permutation(unit_definition->object.animation_graph.index, animation_index);
			unit->unit.animation.action_animation.frame_index = 0;
			unit->unit.animation.action = (char)action;
		}
	}
}

static void unit_animation_start_overlay_action(long unit_index, short overlay_action)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (overlay_action >= unit->unit.animation.overlay_action && !unit_animation_busy(&unit->unit.animation))
	{
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);
		struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);
		struct animation_graph_weapon_type *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, unit->unit.animation.weapon_type_index, struct animation_graph_weapon_type);
		short animation_type = NONE;
		short animation_index;

		switch (overlay_action)
		{
		case _unit_overlay_action_weapon_fire_primary:
			animation_type = _unit_weapon_type_animation_primary_recoil;
			break;
		case _unit_overlay_action_weapon_fire_secondary:
			animation_type = _unit_weapon_type_animation_secondary_recoil;
			break;
		case _unit_overlay_action_weapon_primary_charged:
			animation_type = _unit_weapon_type_animation_primary_charged;
			break;
		case _unit_overlay_action_weapon_secondary_charged:
			animation_type = _unit_weapon_type_animation_secondary_charged;
			break;
		case _unit_overlay_action_weapon_primary_chamber:
			animation_type = _unit_weapon_type_animation_primary_chamber;
			break;
		case _unit_overlay_action_weapon_secondary_chamber:
			animation_type = _unit_weapon_type_animation_secondary_chamber;
			break;
		}

		animation_index = NONE;
		if (animation_type != NONE && animation_type < weapon_type->animations.count)
		{
			animation_index = ((short *)weapon_type->animations.address)[animation_type];
		}
		if (animation_index != NONE)
		{
			unit->unit.animation.overlay_action_animation.index = animation_choose_random_permutation(unit_definition->object.animation_graph.index, animation_index);
			unit->unit.animation.overlay_action_animation.frame_index = 0;
			unit->unit.animation.overlay_action = (char)overlay_action;
		}
		else if (debug_unit_animations && unit->object.type == _object_type_biped && unit->unit.animation.aiming_screen_index == NONE)
		{
#ifdef DEBUG
			console_warning("MISSING: %s '%s %s'", tag_name_strip_path(unit_definition->object.animation_graph.name), seat->label, weapon_class->label, weapon_type->label,
				animation_list_get_string(&weapon_type_animation_list, animation_type));
#endif
		}
	}
}

boolean unit_can_enter_seat(long unit_index, long parent_unit_index, short seat_index, long *occupant_unit_index_reference)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_datum *parent_unit = unit_get(parent_unit_index);
	long occupant_unit_index = NONE;
	boolean can_enter_seat = TRUE;
	long child_index;

	if (unit_index == parent_unit_index)
	{
		can_enter_seat = FALSE;
	}

	child_index = parent_unit->object.first_child_object_index;
	while (child_index != NONE)
	{
		struct unit_datum *child = (struct unit_datum *)object_get_and_verify_type(child_index, _object_mask_all);

		if (TEST_FLAG(_object_mask_unit, child->object.type))
		{
			if (unit_get(child_index)->unit.parent_seat_index == seat_index)
			{
				occupant_unit_index = child_index;
				can_enter_seat = FALSE;
			}
			else if (unit->unit.player_index != NONE && game_team_is_enemy(unit->object.owner_team_index, child->object.owner_team_index))
			{
				can_enter_seat = FALSE;
			}
		}

		child_index = child->object.next_object_index;
	}

	if (occupant_unit_index_reference)
	{
		*occupant_unit_index_reference = occupant_unit_index;
	}

	return can_enter_seat;
}

void unit_impulse(long unit_index, real_point3d const *origin, real_vector3d const *velocity, real mass)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit_definition->object.physics.index != NONE)
	{
		struct physics_definition *physics = physics_definition_get(unit_definition->object.physics.index);
		real scale = mass / physics->mass;

		unit->object.translational_velocity.i += scale * velocity->i;
		unit->object.translational_velocity.j += scale * velocity->j;
		unit->object.translational_velocity.k += scale * velocity->k;
	}
}

void unit_handle_weapon_state_change(long unit_index, short new_weapon_state)
{
	short action = _unit_action_none;
	short overlay_action = _unit_overlay_action_none;

	switch (new_weapon_state)
	{
	case 5:
		action = _unit_action_primary_reload_weapon;
		break;
	case 6:
		action = _unit_action_secondary_reload_weapon;
		break;
	case 3:
		overlay_action = _unit_overlay_action_weapon_primary_chamber;
		break;
	case 4:
		overlay_action = _unit_overlay_action_weapon_secondary_chamber;
		break;
	case 1:
		overlay_action = _unit_overlay_action_weapon_fire_primary;
		break;
	case 2:
		overlay_action = _unit_overlay_action_weapon_fire_secondary;
		break;
	case 7:
		overlay_action = _unit_overlay_action_weapon_primary_charged;
		break;
	case 8:
		overlay_action = _unit_overlay_action_weapon_secondary_charged;
		break;
	}

	if (action != _unit_action_none)
	{
		unit_animation_start_action(unit_index, action);
	}
	else if (overlay_action != _unit_overlay_action_none)
	{
		unit_animation_start_overlay_action(unit_index, overlay_action);
	}
}

void unit_record_damage(long unit_index, real damage, short damage_category, boolean died, long owner_player_index, short owner_team_index, long owner_object_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	short attacker_index;
	boolean attacker_exists = FALSE;
	long timestamp = game_time_get();

	for (attacker_index = 0; attacker_index < MAXIMUM_ATTACKERS_PER_UNIT; attacker_index++)
	{
		if ((owner_player_index != NONE && unit->unit.attackers[attacker_index].damage_owner_player_index == owner_player_index) ||
			unit->unit.attackers[attacker_index].damage_owner_object_index == owner_object_index)
		{
			unit->unit.attackers[attacker_index].damage_inflicted += damage;
			unit->unit.attackers[attacker_index].game_time_stamp = timestamp;
			attacker_exists = TRUE;
		}
	}

	if (!attacker_exists)
	{
		short best_new_attacker_index = NONE;

		for (attacker_index = 0; attacker_index < MAXIMUM_ATTACKERS_PER_UNIT; attacker_index++)
		{
			if (unit->unit.attackers[attacker_index].game_time_stamp == NONE)
			{
				best_new_attacker_index = attacker_index;
				break;
			}
		}

		if (best_new_attacker_index == NONE)
		{
			short most_important_attacker_index = 0;

			for (attacker_index = 1; attacker_index < MAXIMUM_ATTACKERS_PER_UNIT; attacker_index++)
			{
				if (unit->unit.attackers[attacker_index].damage_inflicted > unit->unit.attackers[most_important_attacker_index].damage_inflicted)
				{
					most_important_attacker_index = attacker_index;
				}
			}

			best_new_attacker_index = NONE;

			for (attacker_index = 0; attacker_index < MAXIMUM_ATTACKERS_PER_UNIT; attacker_index++)
			{
				if (attacker_index != most_important_attacker_index &&
					(best_new_attacker_index == NONE || unit->unit.attackers[attacker_index].game_time_stamp < unit->unit.attackers[best_new_attacker_index].game_time_stamp))
				{
					best_new_attacker_index = attacker_index;
				}
			}

			match_assert(THIS_FILE, 4972, best_new_attacker_index!=NONE);
		}

		unit->unit.attackers[best_new_attacker_index].damage_owner_object_index = owner_object_index;
		unit->unit.attackers[best_new_attacker_index].damage_owner_player_index = owner_player_index;
		unit->unit.attackers[best_new_attacker_index].damage_inflicted = damage;
		unit->unit.attackers[best_new_attacker_index].game_time_stamp = timestamp;
	}

	if (died && owner_team_index != NONE && game_team_is_enemy(unit->object.owner_team_index, owner_team_index))
	{
		struct unit_datum *enemy_unit = NULL;
		long enemy_unit_index = NONE;

		if (owner_player_index != NONE)
		{
			struct player_datum *player = player_get(owner_player_index);

			if (player->unit_index != NONE)
			{
				enemy_unit_index = player->unit_index;
				enemy_unit = unit_get(player->unit_index);
			}
		}

		if (!enemy_unit)
		{
			enemy_unit_index = owner_object_index;
			enemy_unit = unit_try_and_get(owner_object_index);
		}

		if (enemy_unit)
		{
			if (damage_category == _damage_category_vehicle)
			{
				if (enemy_unit->unit.driver_object_index != NONE)
				{
					enemy_unit_index = enemy_unit->unit.driver_object_index;
					enemy_unit = unit_get(enemy_unit->unit.driver_object_index);
				}
			}
			else if (enemy_unit->unit.gunner_object_index != NONE)
			{
				enemy_unit_index = enemy_unit->unit.gunner_object_index;
				enemy_unit = unit_get(enemy_unit->unit.gunner_object_index);
			}

			if (!TEST_FLAG(enemy_unit->object.damage_flags, _object_dead_bit))
			{
				long current_time = game_time_get();

				if (enemy_unit->unit.killing_spree_last_time == NONE || enemy_unit->unit.killing_spree_last_time + 120 < current_time)
				{
					enemy_unit->unit.killing_spree_count = 0;
				}

				enemy_unit->unit.killing_spree_count += 1;
				enemy_unit->unit.killing_spree_last_time = current_time;

				if (ai_handle_killing_spree(enemy_unit_index, enemy_unit->unit.killing_spree_count))
				{
					enemy_unit->unit.killing_spree_count = 0;
				}
			}
		}
	}
}

short unit_test_spawning(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	short spawn_count = 0;

	if (!TEST_FLAG(unit->unit.flags, _unit_spawned_actors_bit))
	{
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

		if (unit_definition->unit.spawned_actor_variant.index != NONE)
		{
			spawn_count = random_range(
				unit_definition->unit.spawn_actor_lower_bound, unit_definition->unit.spawn_actor_upper_bound + 1);

			if (spawn_count > 0)
			{
				spawn_count = actors_spawn_from_unit(unit_index, unit_definition->unit.spawned_actor_variant.index, spawn_count,
					unit_definition->unit.spawn_throw_velocity * (1.0f / 30.0f));
			}

			SET_FLAG(unit->unit.flags, _unit_spawned_actors_bit, TRUE);
		}
	}

	return spawn_count;
}

void unit_destroy(long unit_index)
{
	object_destroy(unit_index);
	unit_test_spawning(unit_index);
}

void unit_get_head_position(long unit_index, real_point3d *head_position)
{
	struct object_marker marker;

	object_get_marker_by_name(unit_index, "head", &marker, 1);
	*head_position = marker.matrix.position;
}

void unit_get_camera_position(long unit_index, real_point3d *camera_position)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->object.parent_object_index == NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit) && unit->object.type == _object_type_biped)
	{
		biped_get_sight_position(unit_index, _unit_estimate_none, NULL, NULL, NULL, camera_position);
	}
	else if (unit->object.parent_object_index == NONE)
	{
		if (unit->unit.gunner_object_index == NONE)
		{
			struct object_marker marker;

			object_get_marker_by_name(unit_index, "head", &marker, 1);
			*camera_position = marker.matrix.position;
		}
		else
		{
			struct unit_datum *gunner = unit_get(unit->unit.gunner_object_index);
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, gunner->unit.parent_seat_index, struct unit_seat);
			struct object_marker marker;

			object_get_marker_by_name(unit_index, seat->marker_name, &marker, 1);
			*camera_position = marker.matrix.position;
		}
	}
	else
	{
		struct unit_datum *parent = (struct unit_datum *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_all);

		*camera_position = parent->object.position;

		if (TEST_FLAG(_object_mask_unit, parent->object.type) && unit->unit.parent_seat_index != NONE)
		{
			struct unit_definition *parent_definition = unit_definition_get(parent->definition_index);
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

			if (parent->object.type != _object_type_vehicle || seat->camera.marker_name[0])
			{
				struct object_marker marker;

				object_get_marker_by_name(unit->object.parent_object_index, seat->camera.marker_name, &marker, 1);
				*camera_position = marker.matrix.position;
			}
		}
	}
}

void unit_estimate_position(long unit_index, short estimate_mode, real_point3d const *body_position, real_vector3d *desired_facing, real_vector3d *desired_gun_offset, real_point3d *estimated_position)
{
	struct unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 5297, body_position && estimated_position);
	match_assert(THIS_FILE, 5298, (estimate_mode >= 0) && (estimate_mode < NUMBER_OF_UNIT_ESTIMATE_POSITION_MODES));

	if (unit->object.parent_object_index == NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit) && unit->object.type == _object_type_biped)
	{
		biped_get_sight_position(unit_index, estimate_mode, body_position, desired_facing, desired_gun_offset, estimated_position);
	}
	else
	{
		real_point3d position;

		if (!(unit->object.type == _object_type_biped && unit->object.parent_object_index != NONE &&
			((struct unit_datum *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_all))->object.type == _object_type_vehicle &&
			vehicle_find_pathfinding_surface_index(unit->object.parent_object_index, &position) != NONE))
		{
			object_get_origin(unit_index, &position);
		}

		unit_get_camera_position(unit_index, estimated_position);
		{
			real_vector3d offset;

			vector_from_points3d(&position, body_position, &offset);
			estimated_position->x += offset.i;
			estimated_position->y += offset.j;
			estimated_position->z += offset.k;
		}
	}
}

void unit_get_center_of_mass(long unit_index, real_point3d *center_of_mass)
{
	struct object_marker marker;

	object_get_marker_by_name(unit_index, "body", &marker, 1);
	*center_of_mass = marker.matrix.position;
}

static short unit_animation_impulse_get_index(short animation_impulse, short *frame_count)
{
	short index = NONE;

	match_assert(THIS_FILE, 5364, animation_impulse>=0 && animation_impulse<NUMBER_OF_UNIT_ANIMATION_IMPULSES);

	switch (animation_impulse)
	{
	case _unit_animation_impulse_berserk:
		index = _unit_weapon_class_animation_berserk;
		break;
	case _unit_animation_impulse_signal_move:
		index = _unit_weapon_class_animation_signal_move;
		break;
	case _unit_animation_impulse_signal_attack:
		index = _unit_weapon_class_animation_signal_attack;
		break;
	case _unit_animation_impulse_signal_warn:
		index = _unit_weapon_class_animation_signal_warn;
		break;
	case _unit_animation_impulse_surprise_front:
		index = _unit_weapon_class_animation_surprise_front;
		break;
	case _unit_animation_impulse_surprise_back:
		index = _unit_weapon_class_animation_surprise_back;
		break;
	case _unit_animation_impulse_evade_left:
		index = _unit_weapon_class_animation_evade_left;
		break;
	case _unit_animation_impulse_evade_right:
		index = _unit_weapon_class_animation_evade_right;
		break;
	case _unit_animation_impulse_dive_front:
		index = _unit_weapon_class_animation_diving_front;
		break;
	case _unit_animation_impulse_dive_back:
		index = _unit_weapon_class_animation_diving_back;
		break;
	case _unit_animation_impulse_dive_left:
		index = _unit_weapon_class_animation_diving_left;
		break;
	case _unit_animation_impulse_dive_right:
		index = _unit_weapon_class_animation_diving_right;
		break;
	case _unit_animation_impulse_vehicle_celebrate:
		index = _unit_weapon_class_animation_celebrate;
		break;
	case _unit_animation_impulse_vehicle_panic:
		index = _unit_weapon_class_animation_panic;
		break;
	default:
		match_halt(THIS_FILE, 5383);
		break;
	}

	match_assert(THIS_FILE, 5385, index!=NONE);

	if (frame_count)
	{
		switch (animation_impulse)
		{
		case _unit_animation_impulse_surprise_front:
		case _unit_animation_impulse_surprise_back:
		case _unit_animation_impulse_dive_front:
		case _unit_animation_impulse_dive_back:
		case _unit_animation_impulse_dive_left:
		case _unit_animation_impulse_dive_right:
			*frame_count = 3;
			break;
		case _unit_animation_impulse_berserk:
		case _unit_animation_impulse_signal_move:
		case _unit_animation_impulse_signal_attack:
		case _unit_animation_impulse_signal_warn:
		case _unit_animation_impulse_evade_left:
		case _unit_animation_impulse_evade_right:
		case _unit_animation_impulse_vehicle_celebrate:
		case _unit_animation_impulse_vehicle_panic:
			*frame_count = 6;
			break;
		default:
			match_halt(THIS_FILE, 5412);
			break;
		}
	}

	return index;
}

static boolean unit_can_play_animation_impulse(long unit_index, short animation_impulse)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;

	if (unit_animation_busy(&unit->unit.animation))
	{
		result = FALSE;
	}
	else
	{
		if (unit->object.parent_object_index != NONE)
		{
			if (unit->unit.parent_seat_index != NONE)
			{
				struct unit_datum *parent_unit = unit_try_and_get(unit->object.parent_object_index);

				if (parent_unit)
				{
					struct unit_definition *parent_definition = unit_definition_get(parent_unit->definition_index);
					struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

					switch (animation_impulse)
					{
					case _unit_animation_impulse_vehicle_celebrate:
					case _unit_animation_impulse_vehicle_panic:
						result = TEST_FLAG(seat->flags, 8);
						break;
					}
				}
			}
		}
		else
		{
			switch (animation_impulse)
			{
			case _unit_animation_impulse_vehicle_celebrate:
			case _unit_animation_impulse_vehicle_panic:
				result = FALSE;
				break;
			default:
				result = TRUE;
				break;
			}
		}
	}

	return result;
}

boolean unit_test_animation_impulse(long unit_index, short animation_impulse)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;

	if (unit_can_play_animation_impulse(unit_index, animation_impulse))
	{
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);
		struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);
		short frame_count;
		short class_animation_index = unit_animation_impulse_get_index(animation_impulse, &frame_count);
		short animation_index = (class_animation_index >= 0 && class_animation_index < weapon_class->animations.count) ? ((short *)weapon_class->animations.address)[class_animation_index] : NONE;

		result = animation_index != NONE;
	}

	return result;
}

long unit_get_aiming_unit_index(long unit_index)
{
	long aiming_unit_index = unit_index;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			struct unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
			struct unit_definition *parent_definition = unit_definition_get(parent_unit->definition_index);
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

			if (TEST_FLAG(seat->flags, _unit_seat_is_invisible_bit) || TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit))
			{
				aiming_unit_index = unit->object.parent_object_index;
			}
		}
	}

	return aiming_unit_index;
}

void unit_get_aiming_vector(long unit_index, real_vector3d *aiming_vector)
{
	struct unit_datum *unit = unit_get(unit_index);

	*aiming_vector = unit->unit.aiming_vector;
}

void unit_get_looking_vector(long unit_index, real_vector3d *looking_vector)
{
	struct unit_datum *unit = unit_get(unit_index);

	*looking_vector = unit->unit.looking_vector;
}

void unit_get_facing_vector(long unit_index, real_vector3d *facing_vector)
{
	object_get_orientation(unit_index, facing_vector, NULL);
}

short unit_inventory_next_grenade(long unit_index, short current_index, short delta)
{
	struct unit_datum *unit = unit_get(unit_index);
	short result = NONE;
	short index;

	if (current_index == NONE)
	{
		current_index = 0;
	}
	else
	{
		match_assert(THIS_FILE, 5694, current_index>=0 && current_index<NUMBER_OF_UNIT_GRENADE_TYPES);
	}

	index = current_index;
	do
	{
		if (unit->unit.grenade_counts[index] > 0)
		{
			result = index;
			if (index != current_index || delta == 0)
			{
				break;
			}
		}

		if (delta < 0)
		{
			index = (index == 0) ? NUMBER_OF_UNIT_GRENADE_TYPES - 1 : index - 1;
		}
		else
		{
			index = (index == NUMBER_OF_UNIT_GRENADE_TYPES - 1) ? 0 : index + 1;
		}
	} while (index != current_index);

	return result;
}

static boolean unit_vectors_are_valid(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (valid_real_normal3d(&unit->unit.desired_facing_vector) &&
		valid_real_normal3d(&unit->unit.desired_aiming_vector) &&
		valid_real_normal3d(&unit->unit.desired_looking_vector) &&
		valid_real_vector3d_axes2(&unit->object.forward, &unit->object.up) &&
		valid_real_normal3d(&unit->unit.aiming_vector) &&
		valid_real_normal3d(&unit->unit.looking_vector))
	{
		return TRUE;
	}

	return FALSE;
}

#ifdef DEBUG
static void unit_verify_vectors(long unit_index, char const *debugstring)
{
	char actor_description[512];

	if (!unit_vectors_are_valid(unit_index))
	{
		struct unit_datum *unit = unit_get(unit_index);
		long actor_index = unit->unit.actor_index == NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;

		ai_debug_describe_actor(actor_index, unit_index, TRUE, actor_description, NUMBEROF(actor_description));
		error(_error_silent, "**** unit_verify_vectors: problems with %s at location %s", actor_description, debugstring);
		error(_error_silent, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f",
			unit->object.position.x, unit->object.position.y, unit->object.position.z,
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
			*(unsigned long *)&unit->object.position.x, *(unsigned long *)&unit->object.position.y, *(unsigned long *)&unit->object.position.z,
			*(unsigned long *)&unit->object.forward.i, *(unsigned long *)&unit->object.forward.j, *(unsigned long *)&unit->object.forward.k,
			*(unsigned long *)&unit->object.up.i, *(unsigned long *)&unit->object.up.j, *(unsigned long *)&unit->object.up.k);
		error(_error_silent, "  desired facing %08X %08X %08X, aiming %08X %08X %08X, looking %08X %08X %08X",
			*(unsigned long *)&unit->unit.desired_facing_vector.i, *(unsigned long *)&unit->unit.desired_facing_vector.j, *(unsigned long *)&unit->unit.desired_facing_vector.k,
			*(unsigned long *)&unit->unit.desired_aiming_vector.i, *(unsigned long *)&unit->unit.desired_aiming_vector.j, *(unsigned long *)&unit->unit.desired_aiming_vector.k,
			*(unsigned long *)&unit->unit.desired_looking_vector.i, *(unsigned long *)&unit->unit.desired_looking_vector.j, *(unsigned long *)&unit->unit.desired_looking_vector.k);
		error(_error_silent, "  aiming vector %08X %08X %08X velocity %08X %08X %08X",
			*(unsigned long *)&unit->unit.aiming_vector.i, *(unsigned long *)&unit->unit.aiming_vector.j, *(unsigned long *)&unit->unit.aiming_vector.k,
			*(unsigned long *)&unit->unit.aiming_velocity.i, *(unsigned long *)&unit->unit.aiming_velocity.j, *(unsigned long *)&unit->unit.aiming_velocity.k);
		error(_error_silent, "  looking vector %08X %08X %08X velocity %08X %08X %08X",
			*(unsigned long *)&unit->unit.looking_vector.i, *(unsigned long *)&unit->unit.looking_vector.j, *(unsigned long *)&unit->unit.looking_vector.k,
			*(unsigned long *)&unit->unit.looking_velocity.i, *(unsigned long *)&unit->unit.looking_velocity.j, *(unsigned long *)&unit->unit.looking_velocity.k);

		match_vassert(THIS_FILE, 594, unit_vectors_are_valid(unit_index), "unit_verify_vectors FAILURE, see above for details");
	}
}
#else
#define unit_verify_vectors(unit_index, debugstring)
#endif

void unit_control(long unit_index, struct unit_control_data *control_data)
{
	struct unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 1505, magnitude3d(&control_data->throttle)<=3.0f);
	match_assert(THIS_FILE, 1506, control_data->animation_state>=0 && control_data->animation_state<NUMBER_OF_UNIT_ANIMATION_STATES);
	match_assert(THIS_FILE, 1507, control_data->aiming_speed>=0 && control_data->aiming_speed<NUMBER_OF_UNIT_AIMING_SPEEDS);
	match_assert(THIS_FILE, 1508, VALID_FLAGS(control_data->control_flags, NUMBER_OF_UNIT_CONTROL_FLAGS));
	match_assert_valid_real_normal3d(THIS_FILE, 1509, &control_data->facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1510, &control_data->aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1511, &control_data->looking_vector);
	match_assert(THIS_FILE, 1512, control_data->weapon_index==NONE || (control_data->weapon_index>=0 && control_data->weapon_index<MAXIMUM_WEAPONS_PER_UNIT));
	match_assert(THIS_FILE, 1513, control_data->grenade_index==NONE || (control_data->grenade_index>=0 && control_data->grenade_index<NUMBER_OF_UNIT_GRENADE_TYPES));
	match_assert(THIS_FILE, 1514, control_data->zoom_level==NONE || (control_data->zoom_level>=0));
	match_assert_valid_real(THIS_FILE, 1515, control_data->primary_trigger);

	unit->unit.throttle = control_data->throttle;
	unit->unit.primary_trigger = control_data->primary_trigger;
	unit->unit.aiming_speed = control_data->aiming_speed;

	if (control_data->weapon_index != NONE)
	{
		unit->unit.desired_weapon_index = control_data->weapon_index;
	}

	if (control_data->grenade_index != NONE)
	{
		unit->unit.desired_grenade_index = (char)control_data->grenade_index;
	}

	unit->unit.desired_zoom_level = (char)control_data->zoom_level;
	unit->unit.control_flags = control_data->control_flags;
	unit->unit.desired_looking_vector = control_data->looking_vector;
	unit->unit.desired_aiming_vector = control_data->aiming_vector;
	unit->unit.desired_facing_vector = control_data->facing_vector;
	unit->unit.animation.desired_state = control_data->animation_state;

	unit_verify_vectors(unit_index, "unit-control");
}

#define unit_damage_animation_get(animation_graph, index) \
	(((index) >= 0 && (index) < (animation_graph)->unit_damage_animations.count) ? \
		((short *)(animation_graph)->unit_damage_animations.address)[index] : NONE)

static void unit_ping_animation(long unit_index, boolean dead, boolean feign_death, boolean died_flying, boolean ignore_hard_pings, boolean force_hard_pings, real angle, short damage_part, real_vector2d const *alignment_vector)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	boolean soft;
	boolean hard;
	short damage_direction;

	if (dead)
	{
		feign_death = FALSE;
		soft = TRUE;
		hard = unit_definition->unit.hard_death_threshold > 0.0f && unit->object.current_body_damage > unit_definition->unit.hard_death_threshold;
	}
	else if (feign_death)
	{
		dead = TRUE;
		soft = TRUE;
		hard = FALSE;
	}
	else
	{
		soft = unit->object.current_body_damage > unit_definition->unit.soft_ping_threshold || unit->object.current_shield_damage > unit_definition->unit.soft_ping_threshold;
		hard = unit->object.current_body_damage > unit_definition->unit.hard_ping_threshold && !ignore_hard_pings && !TEST_FLAG(unit->unit.flags, _unit_ignore_hard_pings_bit);
	}

	if (force_hard_pings)
	{
		hard = TRUE;
		soft = TRUE;
	}

	if (damage_part == NONE)
	{
		damage_part = 0;
	}

	if (fabs(angle) < _pi / 4.0f)
	{
		damage_direction = _damage_direction_back;
	}
	else if (fabs(angle) > _pi * 0.6875f)
	{
		damage_direction = _damage_direction_front;
	}
	else if (angle > 0.0f)
	{
		damage_direction = _damage_direction_left;
	}
	else
	{
		damage_direction = _damage_direction_right;
	}

	if (game_engine_running() && damage_part == _damage_part_head && hard && dead)
	{
		damage_direction = _damage_direction_left;
	}

	if (soft || dead)
	{
		struct unit_definition *definition = unit_definition_get(unit->definition_index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->object.animation_graph.index);

		if (!hard && !dead)
		{
			if (unit->unit.animation.soft_ping_animation.index == NONE ||
				unit->unit.animation.soft_ping_animation.frame_index > definition->unit.runtime_soft_ping_minimum_interrupt_ticks)
			{
				short index = build_damage_animation_index(0, damage_direction, damage_part);
				short animation_index = animation_choose_random_permutation(definition->object.animation_graph.index, unit_damage_animation_get(animation_graph, index));

				if (animation_index != NONE)
				{
					unit->unit.animation.soft_ping_animation.index = animation_index;
					unit->unit.animation.soft_ping_animation.frame_index = 0;
				}
			}
		}
		else
		{
			short state = dead ? _unit_state_dying : _unit_state_hard_ping;
			short damage_type = dead ? (hard ? 3 : 2) : 1;
			boolean interrupt = FALSE;

			if (dead ||
				unit_animation_state_interruptable(&unit->unit.animation, state) ||
				(unit->unit.animation.state == _unit_state_hard_ping && unit->object.animation.frame_index > definition->unit.runtime_hard_ping_minimum_interrupt_ticks))
			{
				interrupt = TRUE;
			}

			if (!dead && (TEST_FLAG(unit->object.damage_flags, _object_dead_bit) || unit->object.parent_object_index != NONE))
			{
				interrupt = FALSE;
			}

			if (interrupt)
			{
				if (dead)
				{
					unit_set_or_test_seat_and_weapon_label(unit_index, base_seat_labels[_unit_base_seat_stand], unit_get_current_weapon_label(unit_index), TRUE);
				}

				if (state == _unit_state_dying && unit->object.type == _object_type_biped)
				{
					struct biped_datum *biped = (struct biped_datum *)object_get_and_verify_type(unit_index, _object_mask_biped);
					struct biped_definition *biped_definition = (struct biped_definition *)tag_get('bipd', biped->definition_index);

					if (TEST_FLAG(biped->biped.flags, 0) && !TEST_FLAG(biped_definition->biped.flags, 10))
					{
						state = _unit_state_dying_airborne;
					}
				}

				if (state != _unit_state_dying_airborne || !unit_animation_set_state(unit_index, state))
				{
					short index = build_damage_animation_index(damage_type, damage_direction, damage_part);
					short animation_index = animation_choose_random_permutation(	definition->object.animation_graph.index, unit_damage_animation_get(animation_graph, index));

					if (animation_index != NONE)
					{
						if (unit->unit.animation.state == _unit_state_throw_grenade)
						{
							unit_throw_grenade_release(unit_index, TRUE);
						}

						object_start_interpolation(unit_index, 3);
						unit->unit.animation.state = (char)state;
						unit_set_animation(unit_index, definition->object.animation_graph.index, animation_index);
						SET_FLAG(unit->unit.animation.flags, _unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, TRUE);

						if (dead)
						{
							if (died_flying || feign_death)
							{
								unit->unit.weapon_drop_delay_ticks = 0;
							}
							else
							{
								struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

								unit->unit.weapon_drop_delay_ticks = (char)random_range((short)(animation->frame_count >> 2), (short)((animation->frame_count >> 1) + (animation->frame_count >> 2)));
								unit->unit.weapon_drop_delay_ticks = MAX(unit->unit.weapon_drop_delay_ticks, 1);
							}
						}

						if (damage_direction != _damage_direction_front)
						{
							struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

							if (animation->runtime_parent_animation_index == unit_damage_animation_get(animation_graph, build_damage_animation_index(damage_type, 0, damage_part)))
							{
								damage_direction = _damage_direction_front;
							}
						}

						if (dead)
						{
							SET_FLAG(unit->unit.animation.flags, _unit_animation_fallen_on_front_bit, damage_direction == _damage_direction_back);
						}
					}
					else if (dead)
					{
						SET_FLAG(unit->unit.animation.flags, _unit_animation_ignore_translation_bit, TRUE);
						SET_FLAG(unit->unit.animation.flags, _unit_animation_fallen_on_front_bit, FALSE);

						if (TEST_FLAG(definition->unit.flags, 1))
						{
							unit_destroy(unit_index);
						}
					}
				}

				if (alignment_vector &&
					!TEST_FLAG(definition->unit.flags, 9) &&
					unit->object.type == _object_type_biped &&
					unit->object.parent_object_index == NONE &&
					(hard || dead))
				{
					real_vector2d vector;

					switch (damage_direction)
					{
					case _damage_direction_back:
						vector = *alignment_vector;
						break;
					case _damage_direction_front:
						negate_vector2d(alignment_vector, &vector);
						break;
					case _damage_direction_left:
						vector.i = -alignment_vector->j;
						vector.j = alignment_vector->i;
						break;
					case _damage_direction_right:
						vector.i = alignment_vector->j;
						vector.j = -alignment_vector->i;
						break;
					default:
						match_halt(THIS_FILE, 4562);
					}

					unit_align_facing(unit_index, &vector);
				}
			}
		}
	}
}

void unit_damage_aftermath(long unit_index, struct damage_data *damage_data, unsigned long being_damaged_flags, real shield_damage, real body_damage, real body_damage_multiplier, short body_part)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	struct damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);
	struct damage_definition *damage_definition = &damage_effect_definition->damage;
	real total_damage = shield_damage + body_damage;
	boolean died = TEST_FLAG(being_damaged_flags, _object_being_damaged_body_depleted_bit);
	boolean feign_death = FALSE;

	if (debug_damage_taken && unit->unit.player_index != NONE)
	{
		char const *attacker_name = "<unknown>";
		char const *effect_name = "<unknown>";

		if (damage_data->owner_object_index != NONE)
		{
			struct unit_datum *owner_object = (struct unit_datum *)object_get_and_verify_type(damage_data->owner_object_index, _object_mask_all);
			struct _object_definition *owner_definition = (struct _object_definition *)tag_get('obje', owner_object->definition_index);

			attacker_name = tag_name_strip_path(owner_definition->model.name);
		}

		if (damage_data->definition_index != NONE)
		{
			effect_name = tag_name_strip_path(tag_get_name(damage_data->definition_index));
		}

#ifdef DEBUG
		console_printf(FALSE, "p%d: body %.2f shld %.2f from %s %s", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index), body_damage, shield_damage, attacker_name, effect_name);
#endif
	}

	{
		real recent_damage = unit->object.recent_body_damage + unit->object.recent_shield_damage;

		if (recent_damage > 0.0f)
		{
			unit->unit.last_damage_category = damage_definition->category;
			unit->unit.delayed_damage_timer = 45;
			unit->unit.delayed_damage_peak = MAX(recent_damage, unit->unit.delayed_damage_peak);

			if (damage_data->owner_object_index != NONE)
			{
				unit->unit.delayed_damage_attacker_object_index = damage_data->owner_object_index;
			}
		}
	}

	if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
	{
		unit->unit.active_camouflage -= damage_definition->active_camouflage_damage;

		if (unit->unit.active_camouflage < 0.0f)
		{
			unit->unit.active_camouflage = 0.0f;
		}
	}

	{
		boolean died_flying = died && damage_definition->instantaneous_acceleration >= 2.0f;

		if (!died &&
			TEST_FLAG(unit->unit.flags, _unit_feign_death_allowed_bit) &&
			unit_definition->unit.feign_death_threshold > 0.0f &&
			unit_definition->unit.feign_death_time > 0.0f &&
			unit->object.body_vitality > 0.0f &&
			unit->object.recent_body_damage > unit_definition->unit.feign_death_threshold)
		{
			real feign_death_time = real_random_range(0.0f, 1.0f) + unit_definition->unit.feign_death_time;

			SET_FLAG(unit->object.damage_flags, _object_dead_bit, TRUE);
			feign_death = TRUE;
			unit->unit.feign_death_timer = (short)MAX(1.0f, feign_death_time * 30.0f);
			match_assert(THIS_FILE, 4740, unit->unit.feign_death_timer > 0);
		}

		if (!TEST_FLAG(damage_data->flags, _damage_silent_bit) &&
			(died || feign_death || !TEST_FLAG(unit->object.damage_flags, _object_dead_bit)) &&
			!TEST_FLAG(unit->unit.flags, _unit_impervious_bit) &&
			!TEST_FLAG(damage_definition->flags, _damage_does_not_ping_units_bit))
		{
			real_vector2d direction = *(real_vector2d *)&damage_data->direction;
			real_vector2d facing = *(real_vector2d *)&unit->object.forward;
			boolean ignore_hard_pings = FALSE;
			boolean force_hard_pings = FALSE;
			boolean angle_valid = FALSE;
			real angle = 0.0f;

			if (normalize2d(&direction) > 0.0f && normalize2d(&facing) > 0.0f)
			{
				angle = signed_angle_between_vectors2d(&direction, &facing);
				angle_valid = TRUE;
			}

			if (TEST_FLAG(unit_definition->unit.flags, 7) && !TEST_FLAG(damage_definition->flags, 2))
			{
				ignore_hard_pings = TRUE;
			}

			if (unit->unit.flaming_death_delay > 0)
			{
				ignore_hard_pings = TRUE;
			}

			if (being_damaged_flags & (FLAG(_object_being_damaged_region_destroyed_bit) | FLAG(_object_being_damaged_shield_depleted_bit) | FLAG(_object_being_damaged_force_hard_ping_bit)))
			{
				force_hard_pings = TRUE;
			}

			unit_ping_animation(unit_index, died, feign_death, died_flying, ignore_hard_pings, force_hard_pings, angle, body_part, angle_valid ? &direction : NULL);
		}
	}

	if (damage_data->owner_player_index != NONE && unit->unit.player_index != NONE)
	{
		game_engine_player_damaged_player(damage_data->owner_player_index, unit->unit.player_index, TEST_FLAG(being_damaged_flags, _object_being_damaged_by_friendly_bit));
	}

	if (damage_data->owner_player_index != NONE || damage_data->owner_object_index != NONE)
	{
		unit_record_damage(unit_index, total_damage, damage_definition->category, died, damage_data->owner_player_index, damage_data->owner_team_index, damage_data->owner_object_index);
	}

	if (!TEST_FLAG(damage_data->flags, _damage_silent_bit) &&
		(TEST_FLAG(being_damaged_flags, _object_being_damaged_body_depleted_bit) || body_damage > 0.0f || shield_damage > 0.0f))
	{
		unit_make_damage_sound(unit_index, damage_data, died || feign_death, TEST_FLAG(being_damaged_flags, _object_being_damaged_killed_instantly_bit), body_damage, shield_damage);
	}

	if (body_damage > 0.0f || shield_damage > 0.0f)
	{
		unit_unzoom(unit_index);
	}

	if (unit->object.type == _object_type_biped)
	{
		if (died)
		{
			ai_handle_death(unit_index, damage_data->owner_object_index, damage_definition->category);
		}
		else if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			ai_handle_damage(unit_index, damage_data->owner_object_index, damage_definition->category, total_damage, &damage_data->direction, FALSE);
		}
	}

	if (unit->unit.player_index != NONE && damage_definition->stun > 0.0f && (game_engine_running() || stun_enable))
	{
		struct game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information);
		real damage_stun = damage_definition->stun * damage_data->scale;
		real maximum_stun = damage_definition->maximum_stun * damage_data->scale;

		if (damage_stun < 0.0f)
		{
			damage_stun = 0.0f;
		}

		maximum_stun = PIN(maximum_stun, 0.0f, 1.0f);

		if (unit->unit.body_stun < maximum_stun)
		{
			unit->unit.body_stun += damage_stun;

			if (unit->unit.body_stun > maximum_stun)
			{
				unit->unit.body_stun = maximum_stun;
			}
		}

		{
			short stun_ticks = (short)(damage_definition->stun_time * 30.0f);
			short minimum_ticks = (short)(player_information->minimum_stun_time * 30.0f);
			short maximum_ticks = (short)(player_information->maximum_stun_time * 30.0f);

			unit->unit.body_stun_ticks = MAX(unit->unit.body_stun_ticks, minimum_ticks);
			unit->unit.body_stun_ticks += stun_ticks;
			unit->unit.body_stun_ticks = MIN(unit->unit.body_stun_ticks, maximum_ticks);
		}
	}

	if (died || feign_death)
	{
		unit_died(unit_index, feign_death);
	}
}

void unit_died(long unit_index, boolean feigned)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (!feigned)
	{
		unit->unit.feign_death_timer = 0;
		object_set_garbage(unit_index, TRUE);

		if (unit->unit.player_index != NONE)
		{
			player_died(unit->unit.player_index);
			unit->unit.player_index = NONE;
		}

		if (unit->unit.actor_index != NONE)
		{
			struct actor_datum *actor = actor_get(unit->unit.actor_index);

			unit->unit.fake_encounter_index = (short)actor->meta.encounter_index;
			unit->unit.fake_squad_index = actor->meta.squad_index;
			actor_died(unit->unit.actor_index);
			unit->unit.actor_index = NONE;
		}

		if (unit->unit.swarm_actor_index != NONE)
		{
			struct actor_datum *actor = actor_get(unit->unit.swarm_actor_index);

			unit->unit.fake_encounter_index = (short)actor->meta.encounter_index;
			unit->unit.fake_squad_index = actor->meta.squad_index;
			actor_swarm_unit_died(unit->unit.swarm_actor_index, unit_index);
			unit->unit.swarm_actor_index = NONE;
		}

		unit->unit.time_of_death = game_time_get();
	}
	else
	{
		match_assert(THIS_FILE, 5099, unit->unit.feign_death_timer > 0);

		{
			struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

			SET_FLAG(unit->unit.flags, _unit_feign_death_allowed_bit,
				real_seed_random(get_global_random_seed_address()) < unit_definition->unit.feign_death_repeat_chance);
		}
	}

	SET_FLAG(unit->unit.flags, _unit_actively_controlled_bit, FALSE);
	SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, FALSE);
	unit->unit.control_flags = 0;

	if (unit->unit.current_weapon_index != NONE)
	{
		weapon_owner_update(unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index), 0, 0.0f);
	}

	unit_stop_running_blindly(unit_index);

	if (unit->object.parent_object_index != NONE)
	{
		if (unit->unit.parent_seat_index != NONE)
		{
			unit_exit_seat_end(unit_index);
		}
		else
		{
			unit_detach_from_parent(unit_index);
		}
	}

	unit->unit.speech.queued.priority = 0;
	unit_drop_inventory_weapons(unit_index);
	unit_drop_current_equipment(unit_index);
	unit_drop_grenades(unit_index);

	if (!unit->unit.weapon_drop_delay_ticks)
	{
		unit_drop_current_weapon(unit_index, TRUE);
	}

	unit->unit.animation.overlay_action_animation.index = NONE;
	unit->unit.animation.action_animation.index = NONE;
	unit->unit.melee_attack_state = _unit_melee_attack_none;

	if (unit->unit.grenade_throw_state == 1)
	{
		unit->unit.grenade_throw_state = 0;
	}
}

short vehicle_scripting_load_magic(long unit_index, char const *seat_substring_name, long object_list_index)
{
	short entry_count = 0;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		short seat_indices[16];
		short seat_count = vehicle_scripting_find_available_seats(unit_index, seat_substring_name, NONE, seat_indices, NUMBEROF(seat_indices));
		long object_list_reference_index;
		long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

		while (object_index != NONE)
		{
			struct unit_datum *child_unit = (struct unit_datum *)object_get_and_verify_type(object_index, _object_mask_all);

			if (TEST_FLAG(_object_mask_unit, child_unit->object.type) && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
			{
				short index;

				for (index = 0; index < seat_count; index++)
				{
					short seat_index = seat_indices[index];

					if (seat_index != NONE)
					{
						struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);

						if (child_unit->object.type == _object_type_vehicle ||
							unit_set_or_test_seat_and_weapon_label(object_index, seat->label, NULL, FALSE))
						{
							if (child_unit->object.parent_object_index != NONE && child_unit->unit.parent_seat_index != NONE)
							{
								unit_exit_seat_end(object_index);
							}

							if (child_unit->object.parent_object_index == NONE &&
								unit_enter_seat(object_index, unit_index, seat_index))
							{
								seat_indices[index] = NONE;
								entry_count++;
								break;
							}
						}
					}
				}
			}

			object_index = object_list_get_next(object_list_index, &object_list_reference_index);
		}
	}

	return entry_count;
}

short vehicle_scripting_unload(long unit_index, char const *seat_substring_name)
{
	short exit_count = 0;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		boolean any_seat_label = !seat_substring_name || csstrlen(seat_substring_name) == 0;
		struct object_iterator iterator;
		struct unit_datum *child_unit;

		object_iterator_new(&iterator, _object_mask_unit, 0);

		while ((child_unit = (struct unit_datum *)object_iterator_next(&iterator)) != NULL)
		{
			if (child_unit->object.parent_object_index == unit_index)
			{
				char label[256];
				struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, child_unit->unit.parent_seat_index, struct unit_seat);

				csstrcpy(label, seat->label);
				strlwr(label);

				if ((any_seat_label || strstr(label, seat_substring_name)) && unit_try_and_exit_seat(iterator.index))
				{
					exit_count++;
				}
			}
		}
	}

	return exit_count;
}

short vehicle_scripting_find_available_seats(long unit_index, char const *seat_substring_name, short seat_desire_type, short *seat_indices, short seat_max_indices)
{
	struct unit_datum *vehicle = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(vehicle->definition_index);
	boolean match_all;
	short seat_index;
	short number_of_seats;

	match_assert(THIS_FILE, 6031, seat_substring_name);
	match_assert(THIS_FILE, 6032, (seat_desire_type == NONE) || ((seat_desire_type >= 0) && (seat_desire_type < NUMBER_OF_VEHICLE_SEAT_DESIRE_TYPES)));

	match_all = !seat_substring_name || csstrlen(seat_substring_name) == 0;
	number_of_seats = 0;

	for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
	{
		struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);
		char label[256];

		if (number_of_seats >= seat_max_indices)
		{
			break;
		}

		csstrcpy(label, seat->label);
		strlwr(label);

		if (match_all || strstr(label, seat_substring_name))
		{
			boolean desired = TRUE;

			switch (seat_desire_type)
			{
			case _vehicle_seat_desire_any_non_driver:
				desired = !TEST_FLAG(seat->flags, _unit_seat_is_driver_bit);
				break;
			case _vehicle_seat_desire_gunner:
				desired = TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit);
				break;
			case _vehicle_seat_desire_passenger:
				desired = !TEST_FLAG(seat->flags, _unit_seat_is_driver_bit) && !TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit);
				break;
			case _vehicle_seat_desire_driver:
				desired = TEST_FLAG(seat->flags, _unit_seat_is_driver_bit);
				break;
			}

			if (desired && !unit_seat_filled(unit_index, seat_index))
			{
				seat_indices[number_of_seats++] = seat_index;
			}
		}
	}

	return number_of_seats;
}

#define unit_get_current_weapon_index(unit_index) \
	unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index)

boolean unit_update(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	boolean update_time = FALSE;
	boolean jetpacking = FALSE;
	boolean toggle_integrated_light = FALSE;
	boolean allow_integrated_lights = game_engine_allow_integrated_lights(unit_index);
	static struct profile_section profile_section_unit_update = { "unit_update", NONE, TRUE };

	profile_enter(profile_section_unit_update);

	unit_verify_vectors(unit_index, "unit-update-begin");

	unit->unit.timer++;

	if (!unit_globals->used_time && unit->unit.timer > unit_globals->next_timer)
	{
		unit_globals->used_time = TRUE;
		update_time = TRUE;
		unit->unit.timer = 0;
	}
	else
	{
		unit_globals->highest_timer = MAX(unit_globals->highest_timer, unit->unit.timer);
	}

	if (TEST_FLAG(unit->unit.flags, _unit_running_blindly_bit))
	{
		unit_running_blind(unit_index, &unit->unit.desired_facing_vector);
		unit->unit.desired_aiming_vector = unit->unit.desired_facing_vector;
		unit->unit.desired_looking_vector = unit->unit.desired_facing_vector;
		unit->unit.throttle = *global_forward3d;
		unit->unit.control_flags = 0;
	}
	else if (!TEST_FLAG(unit->unit.flags, _unit_actively_controlled_bit))
	{
		unit->unit.desired_looking_vector = unit->object.forward;
		unit->unit.desired_aiming_vector = unit->object.forward;
		unit->unit.desired_facing_vector = unit->object.forward;
		unit->unit.throttle = *global_zero_vector3d;
		unit->unit.control_flags = 0;
	}

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_simple_creature_bit))
	{
		boolean has_driver = FALSE;

		if (unit->unit.persistent_control_timer > 0)
		{
			unit->unit.control_flags |= unit->unit.persistent_control_flags;

			if (TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit))
			{
				SET_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit, unit->unit.persistent_control_timer % 7 == 0);
				unit->unit.primary_trigger = 1.0f;
			}
			else
			{
				unit->unit.primary_trigger = 0.0f;
			}

			if (--unit->unit.persistent_control_timer == 0)
			{
				unit->unit.persistent_control_flags = 0;
			}
		}

		if (!TEST_FLAG(unit->unit.flags, _unit_possessed_by_recording_bit))
		{
			if (unit->unit.driver_object_index != NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
			{
				struct unit_datum *driver_unit = unit_get(unit->unit.driver_object_index);

				unit->object.owner_team_index = driver_unit->object.owner_team_index;
				has_driver = TRUE;

				if (driver_unit->unit.player_index != NONE ||
					(driver_unit->unit.animation.state != _unit_state_exiting_seat &&
					driver_unit->unit.animation.state != _unit_state_entering_seat))
				{
					match_assert_valid_real_normal3d(THIS_FILE, 696, &driver_unit->unit.desired_facing_vector);
					unit->unit.control_flags |= driver_unit->unit.control_flags & UNIT_CONTROL_DRIVER_MASK;
					unit->unit.desired_facing_vector = driver_unit->unit.desired_facing_vector;
					unit->unit.throttle = driver_unit->unit.throttle;
				}
			}

			if (unit->unit.gunner_object_index != NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
			{
				struct unit_datum *gunner_unit = unit_get(unit->unit.gunner_object_index);

				if (!has_driver)
				{
					unit->object.owner_team_index = gunner_unit->object.owner_team_index;
				}

				if (gunner_unit->unit.player_index != NONE ||
					(gunner_unit->unit.animation.state != _unit_state_exiting_seat &&
					gunner_unit->unit.animation.state != _unit_state_entering_seat))
				{
					match_assert_valid_real_normal3d(THIS_FILE, 720, &gunner_unit->unit.desired_aiming_vector);
					unit->unit.desired_aiming_vector = gunner_unit->unit.desired_aiming_vector;
					unit->unit.desired_looking_vector = gunner_unit->unit.desired_aiming_vector;
					unit->unit.control_flags |= gunner_unit->unit.control_flags & UNIT_CONTROL_GUNNER_MASK;
					unit->unit.primary_trigger = gunner_unit->unit.primary_trigger;
				}
			}

			if (unit->unit.control_flags & UNIT_CONTROL_GUNNER_MASK)
			{
				unit->unit.gunner_inactive_ticks = 0;
			}
			else if (unit->unit.gunner_inactive_ticks < 127)
			{
				unit->unit.gunner_inactive_ticks++;
			}
		}

		if (cheat.jetpack &&
			TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit) &&
			TEST_FLAG(unit->unit.control_flags, _unit_control_throw_grenade_bit))
		{
			jetpacking = TRUE;
		}

		if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
		{
			real change = 1.0f / 120.0f;

			if (game_engine_running() && unit->unit.cause_for_camo_regrowth)
			{
				if (unit->unit.cause_for_camo_regrowth == 1)
				{
					long weapon_index = unit_get_current_weapon_index(unit_index);

					if (weapon_index != NONE)
					{
						struct weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);

						if (weapon_definition->weapon.active_camo_regrowth_rate != 0.0f)
						{
							change = weapon_definition->weapon.active_camo_regrowth_rate;
						}
					}
				}
			}

			unit->unit.active_camouflage += change;

			if (unit->unit.active_camouflage > 1.0f)
			{
				unit->unit.active_camouflage = 1.0f;
				unit->unit.cause_for_camo_regrowth = 0;
			}
		}
		else
		{
			unit->unit.active_camouflage -= 1.0f / 120.0f;

			if (unit->unit.active_camouflage < 0.0f)
			{
				unit->unit.active_camouflage = 0.0f;
			}
		}

		if (TEST_FLAG(unit->unit.flags, _unit_super_camouflaged_bit))
		{
			unit->unit.active_camouflage_super_amount += 1.0f / 90.0f;

			if (unit->unit.active_camouflage_super_amount > 1.0f)
			{
				unit->unit.active_camouflage_super_amount = 1.0f;
			}
		}
		else
		{
			unit->unit.active_camouflage_super_amount -= 1.0f / 90.0f;

			if (unit->unit.active_camouflage_super_amount < 0.0f)
			{
				unit->unit.active_camouflage_super_amount = 0.0f;
			}
		}

		if (unit->unit.body_stun_ticks > 0)
		{
			if (--unit->unit.body_stun_ticks == 0)
			{
				unit->unit.body_stun = 0.0f;
			}
		}

		if (unit->unit.weapon_drop_delay_ticks > 0)
		{
			if (--unit->unit.weapon_drop_delay_ticks == 0)
			{
				unit_drop_current_weapon(unit_index, TRUE);
			}
		}

		if (unit->unit.feign_death_timer > 0 && TEST_FLAG(unit->object.flags, _object_at_rest_bit))
		{
			if (--unit->unit.feign_death_timer == 0)
			{
				if (unit->object.body_vitality > 0.0f)
				{
					short new_state;

					SET_FLAG(unit->object.damage_flags, _object_dead_bit, FALSE);
					new_state = TEST_FLAG(unit->unit.animation.flags, _unit_animation_fallen_on_front_bit) ? _unit_state_resurrect_front : _unit_state_resurrect_back;
					unit_set_actively_controlled(unit_index, TRUE);
					unit_set_or_test_seat_and_weapon_label(unit_index, base_seat_labels[_unit_base_seat_stand], NULL, TRUE);
					unit_animation_set_state(unit_index, new_state);
					SET_FLAG(unit->unit.animation.flags, _unit_animation_ignore_translation_bit, FALSE);

					if (unit->object.type == _object_type_biped)
					{
						biped_stop_limp_body_physics(unit_index);
					}

					unit_scream(unit_index, _unit_scream_resurrection);
				}
				else
				{
					unit_died(unit_index, FALSE);
				}
			}
		}
	}

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_has_no_aiming_bit))
	{
		if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			if (TEST_FLAG(unit->object.damage_flags, 10))
			{
				unit_drop_current_weapon(unit_index, TRUE);
			}
			else if (unit->unit.desired_weapon_index != unit->unit.current_weapon_index &&
				!unit_animation_busy(&unit->unit.animation))
			{
				long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.desired_weapon_index);

				if (weapon_index != NONE && unit_can_use_weapon(unit_index, weapon_index))
				{
					unit_ready_desired_weapon(unit_index, TRUE);
				}
			}

			if (unit->unit.desired_grenade_index != unit->unit.current_grenade_index &&
				!unit_animation_busy(&unit->unit.animation))
			{
				short grenade_index = unit_inventory_next_grenade(unit_index, unit->unit.desired_grenade_index, 0);

				if (grenade_index != NONE)
				{
					unit->unit.current_grenade_index = (char)grenade_index;
				}
			}

			if (cheat.infinite_ammo && unit->unit.player_index != NONE)
			{
				short grenade_index;

				for (grenade_index = 0; grenade_index < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_index++)
				{
					unit->unit.grenade_counts[grenade_index] = MAX(unit->unit.grenade_counts[grenade_index], 1);
				}

				if (unit->unit.desired_grenade_index == NONE)
				{
					unit->unit.desired_grenade_index = 0;
				}
			}

			if (unit->unit.desired_zoom_level != unit->unit.current_zoom_level)
			{
				unit->unit.current_zoom_level = unit->unit.desired_zoom_level;

				if (unit->unit.current_zoom_level == NONE)
				{
					unit->unit.integrated_night_vision_power = 0.0f;
				}

				if (local_player_index_from_unit_index(unit_index) != NONE)
				{
					long weapon_index = unit_get_current_weapon_index(unit_index);

					if (weapon_index != NONE)
					{
						struct weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);
						long sound_index = unit->unit.current_zoom_level == NONE ? weapon_definition->weapon.zoom_out_sound.index : weapon_definition->weapon.zoom_in_sound.index;
						real scale = 1.0f;

						if (unit->unit.current_zoom_level != NONE && weapon_definition->weapon.zoom_level_count > 1)
						{
							scale = (real)unit->unit.current_zoom_level / (weapon_definition->weapon.zoom_level_count - 1);
						}

						if (sound_index != NONE)
						{
							unspatialized_impulse_sound_new(sound_index, scale);
						}
					}
				}
			}
		}

		unit_verify_vectors(unit_index, "unit-update-prevectors");

		{
			real casual_modifier = unit->unit.aiming_speed == _unit_aiming_speed_casual ? unit_definition->unit.casual_aiming_modifier : 1.0f;
			real velocity_limit = casual_modifier * unit_definition->unit.aiming_velocity_maximum * (1.0f / 30.0f);
			real acceleration_limit = casual_modifier * unit_definition->unit.aiming_acceleration_maximum * (1.0f / 900.0f);
			real_vector3d last_aiming_vector = unit->unit.aiming_vector;
			real aiming_change;

			if (velocity_limit == 0.0f && acceleration_limit == 0.0f)
			{
				match_assert_valid_real_normal3d(THIS_FILE, 993, &unit->unit.desired_aiming_vector);
				unit->unit.aiming_vector = unit->unit.desired_aiming_vector;
				unit_clip_to_aiming_bounds(unit_index, &unit->unit.aiming_vector, TRUE);
				unit->unit.aiming_velocity = *global_zero_vector3d;
				unit_verify_vectors(unit_index, "unit-update-aim-set");
			}
			else if (unit->unit.animation.aiming_with_euler_screen)
			{
				real_matrix4x3 matrix;

				matrix.scale = 1.0f;
				object_get_orientation(unit_index, &matrix.forward, &matrix.up);
				cross_product3d(&matrix.up, &matrix.forward, &matrix.left);
				matrix.position = *global_origin3d;
				unit_euler_aiming_update(&matrix, &unit->unit.aiming_vector, &unit->unit.desired_aiming_vector, &unit->unit.aiming_velocity,
					&unit->unit.animation.aiming_screen_bounds, velocity_limit, acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-aim-euler");
			}
			else
			{
				angular_accelerate_to_position(&unit->unit.aiming_vector, &unit->unit.desired_aiming_vector, &unit->unit.aiming_velocity,
					velocity_limit, acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-aim-3d");
			}

			aiming_change = angle_between_vectors3d(&unit->unit.aiming_vector, &last_aiming_vector) / (unit_definition->unit.aiming_velocity_maximum * (1.0f / 30.0f));
			aiming_change = PIN(aiming_change, 0.0f, 1.0f);
			unit->unit.aiming_change = (byte)(aiming_change * 255.0f);

			match_assert_valid_real_normal3d(THIS_FILE, 1032, &unit->unit.aiming_vector);

			velocity_limit = casual_modifier * unit_definition->unit.looking_velocity_maximum * (1.0f / 30.0f);
			acceleration_limit = casual_modifier * unit_definition->unit.looking_acceleration_maximum * (1.0f / 900.0f);

			if (velocity_limit == 0.0f && acceleration_limit == 0.0f)
			{
				unit->unit.looking_vector = unit->unit.desired_looking_vector;
				unit_clip_to_aiming_bounds(unit_index, &unit->unit.looking_vector, FALSE);
				unit->unit.looking_velocity = *global_zero_vector3d;
				unit_verify_vectors(unit_index, "unit-update-look-set");
			}
			else if (unit->unit.animation.looking_with_euler_screen)
			{
				real_matrix4x3 matrix;

				matrix.scale = 1.0f;
				object_get_orientation(unit_index, &matrix.forward, &matrix.up);
				cross_product3d(&matrix.up, &matrix.forward, &matrix.left);
				matrix.position = *global_origin3d;
				unit_euler_aiming_update(&matrix, &unit->unit.looking_vector, &unit->unit.desired_looking_vector, &unit->unit.looking_velocity,
					&unit->unit.animation.looking_screen_bounds, velocity_limit, acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-look-euler");
			}
			else
			{
				angular_accelerate_to_position(&unit->unit.looking_vector, &unit->unit.desired_looking_vector, &unit->unit.looking_velocity,
					velocity_limit, acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-look-3d");
			}
		}

		match_assert_valid_real_normal3d(THIS_FILE, 1076, &unit->unit.looking_vector);

		unit_verify_vectors(unit_index, "unit-update-postvector");

		if (!jetpacking)
		{
			boolean throwing = TEST_FLAG(unit->unit.control_flags, _unit_control_throw_grenade_bit);

			switch (unit->unit.grenade_throw_state)
			{
			case 0:
				if (throwing)
				{
					unit_throw_grenade_begin(unit_index, NULL);
				}
				break;
			case 1:
				if (unit->object.animation.frame_index >= 2)
				{
					unit_throw_grenade_move_to_hand(unit_index);
				}
				break;
			case 3:
				if (unit->unit.animation.state != _unit_state_throw_grenade && !throwing)
				{
					unit->unit.grenade_throw_state = 0;
				}
				break;
			case 2:
				unit->unit.grenade_throw_ticks++;
				if (unit->unit.animation.state != _unit_state_throw_grenade)
				{
					unit_throw_grenade_release(unit_index, TRUE);
				}
				break;
			}
		}

		if (unit->unit.current_weapon_index != NONE)
		{
			unsigned long weapon_control_flags = 0;
			real primary_trigger = unit->unit.primary_trigger;

			if (unit->unit.current_weapon_index == unit->unit.desired_weapon_index)
			{
				boolean persistent_control = unit->unit.persistent_control_timer > 0 &&
					TEST_FLAG(unit->unit.persistent_control_flags, _unit_control_weapon_primary_trigger_bit);

				if (!jetpacking)
				{
					if (allow_integrated_lights && TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit))
					{
						weapon_control_flags = 1;
					}
					if (TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit))
					{
						weapon_control_flags |= 2;
					}
					if (TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_secondary_trigger_bit))
					{
						weapon_control_flags |= 4;
					}
				}

				if (TEST_FLAG(unit_definition_get(unit->definition_index)->unit.flags, _unit_integrated_light_controls_weapon_directly_bit))
				{
					weapon_set_integrated_light_power(unit_get_current_weapon_index(unit_index), unit->unit.integrated_light_power);
				}

				if (TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_reload_bit))
				{
					weapon_control_flags |= 8;
				}

				if (unit_animation_busy(&unit->unit.animation) && !persistent_control)
				{
					weapon_control_flags |= 0x10;
				}

				if (unit->object.type == _object_type_biped && ((struct biped_datum *)unit)->biped.player_melee_ticks > 0)
				{
					weapon_control_flags |= 0x10;
				}

				if (unit->unit.current_zoom_level != NONE)
				{
					weapon_control_flags |= 0x40;
				}
			}
			else
			{
				weapon_control_flags = 0x20;
			}

			weapon_owner_update(unit_get_current_weapon_index(unit_index), weapon_control_flags, primary_trigger);
		}
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1155, &unit->object.forward, &unit->object.up);
	match_assert_valid_real_normal3d(THIS_FILE, 1156, &unit->unit.aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1157, &unit->unit.looking_vector);

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_simple_creature_bit))
	{
		short seat_index;

		if (TEST_FLAG(unit->unit.animation.flags, _unit_animation_showing_acceleration_bit))
		{
			unit_seat_update(unit_index);
			unit->unit.seat_acceleration.i = 0.7f * unit->unit.seat_acceleration.i + 0.3f * unit->unit.seat_desired_acceleration.i;
			unit->unit.seat_acceleration.j = 0.7f * unit->unit.seat_acceleration.j + 0.3f * unit->unit.seat_desired_acceleration.j;
			unit->unit.seat_acceleration.k = 0.7f * unit->unit.seat_acceleration.k + 0.3f * unit->unit.seat_desired_acceleration.k;
		}

		for (seat_index = 0; seat_index < unit_definition->unit.powered_seats.count; seat_index++)
		{
			struct powered_seat_definition *powered_seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.powered_seats, seat_index, struct powered_seat_definition);
			boolean active;

			if (seat_index == _powered_seat_driver)
			{
				active = unit->unit.driver_object_index != NONE || TEST_FLAG(unit->unit.flags, _unit_actively_controlled_bit);
			}
			else
			{
				active = unit->unit.gunner_object_index != NONE && unit->unit.gunner_object_index != unit->unit.driver_object_index;
			}

			if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit) && active)
			{
				if (unit->unit.seat_power[seat_index] != 1.0f)
				{
					unit->unit.seat_power[seat_index] += 1.0f / (powered_seat->powerup_time * 30.0f);

					if (unit->unit.seat_power[seat_index] > 1.0f)
					{
						unit->unit.seat_power[seat_index] = 1.0f;
					}
				}
			}
			else if (unit->unit.seat_power[seat_index] != 0.0f)
			{
				unit->unit.seat_power[seat_index] -= 1.0f / (powered_seat->powerdown_time * 30.0f);

				if (unit->unit.seat_power[seat_index] < 0.0f)
				{
					unit->unit.seat_power[seat_index] = 0.0f;
				}
			}
		}
	}

	if (unit->unit.delayed_damage_timer > 0)
	{
		if (--unit->unit.delayed_damage_timer == 0)
		{
			ai_handle_damage(unit_index, unit->unit.delayed_damage_attacker_object_index, unit->unit.last_damage_category,
				unit->unit.delayed_damage_peak, NULL, TRUE);
			unit->unit.last_damage_category = 0;
			unit->unit.delayed_damage_attacker_object_index = NONE;
			unit->unit.delayed_damage_peak = 0.0f;
		}
	}

	unit_cause_continuous_melee_damage(unit_index);
	unit_dialogue_update(unit_index);

	if (update_time || unit->unit.player_index != NONE)
	{
		unit_refresh_illumination(unit_index);

		if (debug_unit_illumination && unit->unit.player_index != NONE)
		{
			long current_time = game_time_get();
			static long last_time = NONE;

			if (current_time >= last_time + 30)
			{
#ifdef DEBUG
				error(_error_silent, "player illumination: self %.2f ambient %.2f", unit->unit.self_illumination, unit->unit.ambient_illumination);
#endif
				last_time = current_time;
			}
		}
	}

	if (unit->unit.flaming_death_delay > 0)
	{
		if (--unit->unit.flaming_death_delay == 0)
		{
			unit_flame_to_death(unit_index);
		}
	}

	interpolate_scalar(&unit->unit.mouth_aperture, 0.0f, 0.1f);

	if (TEST_FLAG(unit->unit.flags, _unit_desired_integrated_light_on_bit))
	{
		if (!TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit))
		{
			toggle_integrated_light = TRUE;
		}

		SET_FLAG(unit->unit.flags, _unit_desired_integrated_light_on_bit, FALSE);
	}

	if (TEST_FLAG(unit->unit.flags, _unit_desired_integrated_light_off_bit))
	{
		if (TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit))
		{
			toggle_integrated_light = TRUE;
		}

		SET_FLAG(unit->unit.flags, _unit_desired_integrated_light_off_bit, FALSE);
	}

	if ((allow_integrated_lights && TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit)) ||
		unit->unit.integrated_light_battery <= 0.0f ||
		toggle_integrated_light)
	{
		if (unit_integrated_night_vision_is_active(unit_index) && TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit))
		{
			struct game_globals *game_globals = scenario_get_game_globals();
			struct game_globals_first_person_interface *game_globals_first_person_interface;
			long effect_index;

			match_assert(THIS_FILE, 1302, game_globals);
			game_globals_first_person_interface = TAG_BLOCK_GET_ELEMENT(&game_globals->first_person_interface, 0, struct game_globals_first_person_interface);
			match_assert(THIS_FILE, 1304, game_globals_first_person_interface);

			effect_index = TEST_FLAG(unit->unit.flags, _unit_integrated_night_vision_on_bit) ?
				game_globals_first_person_interface->night_vision_on_off_effect.index : game_globals_first_person_interface->night_vision_off_on_effect.index;

			if (effect_index != NONE)
			{
				effect_new_from_object(effect_index, unit_index, unit_index, NONE, 0.0f, 0.0f, NULL, NULL);
			}

			unit->unit.flags ^= FLAG(_unit_integrated_night_vision_on_bit);
		}

		if (!TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit))
		{
			if ((TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit) || unit->unit.integrated_light_battery > 0.2f) &&
				unit->object.parent_object_index == NONE)
			{
				effect_new_from_object(unit_definition->unit.integrated_light_toggle_effect.index, unit_index, unit_index, NONE, 0.0f, 0.0f, NULL, NULL);
				unit->unit.flags ^= FLAG(_unit_integrated_light_on_bit);
			}
		}
	}

	if (TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit))
	{
		if (!TEST_FLAG(unit_definition->unit.flags, _unit_integrated_light_fucking_lasts_forever_bit))
		{
			unit->unit.integrated_light_battery -= 1.0f / 3600.0f;
		}

		if (unit->object.parent_object_index != NONE || TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			SET_FLAG(unit->unit.flags, _unit_integrated_light_on_bit, FALSE);
		}

		if (unit->unit.integrated_light_power != 1.0f)
		{
			unit->unit.integrated_light_power += 1.0f / 6.0f;

			if (unit->unit.integrated_light_power > 1.0f)
			{
				unit->unit.integrated_light_power = 1.0f;
			}
		}
	}
	else
	{
		if (unit->unit.integrated_light_battery < 1.0f)
		{
			unit->unit.integrated_light_battery += 1.0f / 900.0f;
		}

		if (unit->unit.integrated_light_power != 0.0f)
		{
			unit->unit.integrated_light_power -= 1.0f / 24.0f;

			if (unit->unit.integrated_light_power < 0.0f)
			{
				unit->unit.integrated_light_power = 0.0f;
			}
		}
	}

	if (unit_integrated_night_vision_is_active(unit_index))
	{
		if (TEST_FLAG(unit->unit.flags, _unit_integrated_night_vision_on_bit))
		{
			if (unit->unit.integrated_night_vision_power != 1.0f)
			{
				unit->unit.integrated_night_vision_power += 1.0f / 12.0f;

				if (unit->unit.integrated_night_vision_power > 1.0f)
				{
					unit->unit.integrated_night_vision_power = 1.0f;
				}
			}
		}
		else if (unit->unit.integrated_night_vision_power != 0.0f)
		{
			unit->unit.integrated_night_vision_power -= 1.0f / 24.0f;

			if (unit->unit.integrated_night_vision_power < 0.0f)
			{
				unit->unit.integrated_night_vision_power = 0.0f;
			}
		}
	}

	unit_verify_vectors(unit_index, "unit-update-end");

	profile_exit(profile_section_unit_update);

	return TRUE;
}

short unit_update_animation(long unit_index, struct unit_animation_update_data *update)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	short result = 0;
	short desired_state = update->state_desired;
	boolean force = FALSE;

	match_assert(THIS_FILE, 2913, desired_state>=0 && desired_state<NUMBER_OF_UNIT_STATES);

	if (unit->object.parent_object_index == NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		short desired_base_seat_index = NONE;

		switch (unit->unit.animation.desired_state)
		{
		case _unit_animation_state_asleep:
			desired_base_seat_index = _unit_base_seat_asleep;
			break;
		case _unit_animation_state_alert:
			desired_base_seat_index = _unit_base_seat_alert;
			break;
		case _unit_animation_state_suspicious:
			desired_base_seat_index = _unit_base_seat_alert;
			break;
		case _unit_animation_state_in_combat:
			desired_base_seat_index = update->crouching ? _unit_base_seat_crouch : _unit_base_seat_stand;
			break;
		case _unit_animation_state_wary:
			desired_base_seat_index = _unit_base_seat_stand;
			break;
		case _unit_animation_state_flee:
			desired_base_seat_index = _unit_base_seat_flee;
			break;
		case _unit_animation_state_flaming:
			desired_base_seat_index = _unit_base_seat_flaming;
			break;
		}

		match_assert(THIS_FILE, 2931, desired_base_seat_index!=NONE);

		if (unit->unit.player_index != NONE && magic_base_animation_seat_index != NONE)
		{
			desired_base_seat_index = PIN(magic_base_animation_seat_index, 0, NUMBER_OF_UNIT_BASE_SEATS);
		}

		if (unit->unit.magic_seat_index != NONE)
		{
			desired_base_seat_index = unit->unit.magic_seat_index;
		}

		if (TEST_FLAG(unit->unit.control_flags, _unit_control_force_alert_bit))
		{
			desired_base_seat_index = _unit_base_seat_alert;
		}

		if (unit->unit.flaming_death_delay > 0)
		{
			desired_base_seat_index = _unit_base_seat_flaming;
		}

		if (unit->unit.animation.base_seat_index != desired_base_seat_index &&
			unit_animation_state_interruptable(&unit->unit.animation, desired_state))
		{
			unit_set_or_test_seat_and_weapon_label(unit_index, base_seat_label_get(desired_base_seat_index), unit_get_current_weapon_label(unit_index), TRUE);
		}
	}

	if (unit->unit.animation.soft_ping_animation.index != NONE)
	{
		if (unit_animation_update(unit_index, unit_definition->object.animation_graph.index, &unit->unit.animation.soft_ping_animation) == _animation_will_restart_on_next_frame)
		{
			unit->unit.animation.soft_ping_animation.index = NONE;
		}
	}

	if (unit->object.animation.animation_index != NONE)
	{
		short update_result = unit_animation_update(unit_index, unit->object.animation.animation_graph_index, (struct animation_state *)&unit->object.animation.animation_index);

		if (update_result == _animation_key_frame)
		{
			switch (unit->unit.animation.state)
			{
			case _unit_state_throw_grenade:
				unit_throw_grenade_release(unit_index, FALSE);
				break;
			case _unit_state_melee_attack:
			case _unit_state_melee_airborne:
			case _unit_state_leap_melee:
				unit_cause_melee_damage(unit_index, FALSE, NONE, NONE, NONE, NONE, NULL);
				break;
			}
		}
		else if (update_result == _animation_will_restart_on_next_frame)
		{
			switch (unit->unit.animation.state)
			{
			case _unit_state_leap_start:
				result = 1;
				desired_state = _unit_state_leap_airborne;
				break;
			case _unit_state_opening:
			case _unit_state_closing:
				unit->object.animation.frame_index--;
				break;
			case _unit_state_dying:
				{
					boolean destroy = FALSE;

					if (TEST_FLAG(unit_definition->unit.flags, 1))
					{
						if (TEST_FLAG(unit->object.flags, _object_at_rest_bit))
						{
							destroy = TRUE;
						}
						else if (unit->object.type == _object_type_biped)
						{
							struct biped_datum *biped = (struct biped_datum *)object_get_and_verify_type(unit_index, _object_mask_biped);
							struct biped_definition *biped_definition = (struct biped_definition *)tag_get('bipd', biped->definition_index);

							if (!TEST_FLAG(biped->biped.flags, 0) || TEST_FLAG(biped_definition->biped.flags, 10))
							{
								destroy = TRUE;
							}
						}
					}

					if (destroy)
					{
						unit_destroy(unit_index);
					}
					else
					{
						if (unit->object.type == _object_type_biped)
						{
							biped_start_limp_body_physics(unit_index);
						}

						SET_FLAG(unit->unit.animation.flags, _unit_animation_ignore_translation_bit, TRUE);
						unit->object.animation.frame_index--;
					}
				}
				break;
			case _unit_state_exiting_seat:
				{
					struct model *model = (struct model *)tag_get('mode', unit_definition->object.model.index);
					struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit->object.animation.animation_graph_index);
					struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);
					real_vector3d velocity;
					real_matrix4x3 matrix;

					animation_get_root_velocity(model, animation, unit->object.animation.frame_index, &velocity);
					matrix4x3_transform_vector(object_get_world_matrix(unit_index, &matrix), &velocity, &velocity);
					unit_exit_seat_end(unit_index);
					add_vectors3d(&unit->object.translational_velocity, &velocity, &unit->object.translational_velocity);
				}
				break;
			case _unit_state_entering_seat:
				{
					struct unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
					struct unit_definition *parent_definition = unit_definition_get(parent_unit->definition_index);
					struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

					object_set_visibility(unit_index, !TEST_FLAG(seat->flags, _unit_seat_is_invisible_bit));

					if (parent_unit->unit.driver_object_index == unit_index)
					{
						unit_close(unit->object.parent_object_index);
					}
				}
				break;
			}

			if (!unit_animation_state_loops(&unit->unit.animation))
			{
				force = TRUE;
			}
		}
	}

	if (unit->unit.animation.action_animation.index != NONE)
	{
		if (unit_animation_update(unit_index, unit_definition->object.animation_graph.index, &unit->unit.animation.action_animation) == _animation_will_restart_on_next_frame)
		{
			object_start_interpolation(unit_index, 6);
			unit_animation_start_action(unit_index, _unit_action_none);
		}
	}

	if (unit->unit.animation.overlay_action_animation.index != NONE)
	{
		switch (unit_animation_update(unit_index, unit_definition->object.animation_graph.index, &unit->unit.animation.overlay_action_animation))
		{
		case _animation_will_restart_on_next_frame:
		case _animation_looped:
			if (!unit_animation_overlay_action_loops(&unit->unit.animation))
			{
				unit->unit.animation.overlay_action = 0;
				unit->unit.animation.overlay_action_animation.index = NONE;
			}
			break;
		}
	}

	if (force ||
		(desired_state != unit->unit.animation.state && unit_animation_state_interruptable(&unit->unit.animation, desired_state)))
	{
		unit_animation_set_state(unit_index, desired_state);
	}

	return result;
}

boolean unit_clip_to_aiming_bounds(long unit_index, real_vector3d *vector, boolean use_aiming_screen)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean clipped = FALSE;
	boolean use_euler_screen = use_aiming_screen ? unit->unit.animation.aiming_with_euler_screen : unit->unit.animation.looking_with_euler_screen;
	real_rectangle2d const *bounds = use_aiming_screen ? &unit->unit.animation.aiming_screen_bounds : &unit->unit.animation.looking_screen_bounds;

	match_assert_valid_real_normal3d(THIS_FILE, 5608, vector);

	if (use_euler_screen)
	{
		real_matrix4x3 matrix;
		real_vector3d relative_vector;
		real_euler_angles2d relative_aiming_angles;

		matrix.scale = 1.0f;
		object_get_orientation(unit_index, &matrix.forward, &matrix.up);
		cross_product3d(&matrix.up, &matrix.forward, &matrix.left);
		matrix.position = *global_origin3d;

		matrix4x3_inverse_transform_normal(&matrix, vector, &relative_vector);
		match_assert_valid_real_vector3d(THIS_FILE, 5626, &relative_vector);

		euler_angles2d_from_vector3d(&relative_aiming_angles, &relative_vector);
		match_assert_valid_real(THIS_FILE, 5629, relative_aiming_angles.pitch);
		match_assert_valid_real(THIS_FILE, 5630, relative_aiming_angles.yaw);

		if (relative_aiming_angles.yaw < bounds->x0)
		{
			relative_aiming_angles.yaw = bounds->x0;
			clipped = TRUE;
		}
		else if (relative_aiming_angles.yaw > bounds->x1)
		{
			relative_aiming_angles.yaw = bounds->x1;
			clipped = TRUE;
		}

		if (relative_aiming_angles.pitch < bounds->y0)
		{
			relative_aiming_angles.pitch = bounds->y0;
			clipped = TRUE;
		}
		else if (relative_aiming_angles.pitch > bounds->y1)
		{
			relative_aiming_angles.pitch = bounds->y1;
			clipped = TRUE;
		}

		if (clipped)
		{
			match_assert_valid_real(THIS_FILE, 5661, relative_aiming_angles.pitch);
			match_assert_valid_real(THIS_FILE, 5662, relative_aiming_angles.yaw);
			vector3d_from_euler_angles2d(&relative_vector, &relative_aiming_angles);
			match_assert_valid_real_vector3d(THIS_FILE, 5665, &relative_vector);
			matrix4x3_transform_normal(&matrix, &relative_vector, vector);
			match_assert_valid_real_vector3d(THIS_FILE, 5667, vector);
		}
	}

	return clipped;
}

void unit_postprocess_node_matrices(long object_index, real_matrix4x3 *node_matrices)
{
	struct unit_datum *unit = unit_get(object_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_simple_creature_bit) && unit->unit.animation.seat_index != NONE)
	{
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);
		struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);

		if (unit->object.parent_object_index != NONE && unit_animation_vehicle_ik(&unit->unit.animation))
		{
			short ik_index;

			for (ik_index = 0; ik_index < seat->ik_points.count; ik_index++)
			{
				struct animation_graph_ik_point *ik_point = TAG_BLOCK_GET_ELEMENT(&seat->ik_points, ik_index, struct animation_graph_ik_point);

				object_inverse_kinematics(object_index, ik_point->marker_name, unit->object.parent_object_index, ik_point->attached_to_marker_name, node_matrices);
			}
		}

		if (unit->unit.current_weapon_index != NONE && unit_animation_weapon_ik(&unit->unit.animation))
		{
			short ik_index;

			for (ik_index = 0; ik_index < weapon_class->ik_points.count; ik_index++)
			{
				struct animation_graph_ik_point *ik_point = TAG_BLOCK_GET_ELEMENT(&weapon_class->ik_points, ik_index, struct animation_graph_ik_point);

				object_inverse_kinematics(object_index, ik_point->marker_name,
					unit_inventory_get_weapon(object_index, unit_get(object_index)->unit.current_weapon_index),
					ik_point->attached_to_marker_name, node_matrices);
			}

			SET_FLAG(unit->unit.animation.flags, _unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, FALSE);
		}
	}
}

void unit_debug_ninja_rope(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	real_point3d position;
	real_vector3d vector;
	struct collision_result collision;

	unit_get_camera_position(unit_index, &position);
	scale_vector3d(&unit->unit.aiming_vector, 25.0f, &vector);

	collision_log_begin_user(THIS_FILE, 6648, _collision_user_debugging);
	if (collision_test_vector(FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_structure_bit), &position, &vector, unit_index, &collision) &&
		collision.plane.n.k > 0.95f)
	{
		collision.point.z += 0.25f;
		object_translate(unit_index, &collision.point, NULL);
	}
	collision_log_end_user(THIS_FILE, 6657);
}

static __inline short unit_seat_animation_get(struct animation_graph_unit_seat const *seat, long index)
{
	return (index >= 0 && index < seat->animations.count) ? ((short *)seat->animations.address)[index] : NONE;
}

void unit_preprocess_node_orientations(long object_index, real_orientation *node_orientations)
{
	struct unit_datum *unit = unit_get(object_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);

	if (unit->unit.animation.action_animation.index != NONE)
	{
		replacement_animation_apply(TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->unit.animation.action_animation.index, struct animation),
			unit->unit.animation.action_animation.frame_index, node_orientations);
	}

	if (unit->unit.animation.overlay_action_animation.index != NONE)
	{
		overlay_animation_apply(TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->unit.animation.overlay_action_animation.index, struct animation),
			unit->unit.animation.overlay_action_animation.frame_index, node_orientations);
	}

	if (unit->unit.animation.soft_ping_animation.index != NONE)
	{
		overlay_animation_apply(TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->unit.animation.soft_ping_animation.index, struct animation),
			unit->unit.animation.soft_ping_animation.frame_index, node_orientations);
	}

	unit_verify_vectors(object_index, "unit-preprocess-nodes");

	unit->unit.animation.aiming_with_euler_screen = FALSE;
	unit->unit.animation.looking_with_euler_screen = FALSE;

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_simple_creature_bit) && unit->unit.animation.seat_index != NONE)
	{
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);

		if (unit->unit.animation.emotion_index != NONE)
		{
			short animation_index = unit_seat_animation_get(seat, _unit_seat_animation_emotions);

			if (unit->unit.override_emotion_animation_index != NONE)
			{
				animation_index = unit->unit.override_emotion_animation_index;
			}

			if (animation_index != NONE)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

				if (unit->unit.animation.emotion_index >= 0 && unit->unit.animation.emotion_index < animation->frame_count)
				{
					overlay_animation_apply(animation, unit->unit.animation.emotion_index, node_orientations);
				}
			}
		}

		if (unit->unit.mouth_aperture > 0.0f)
		{
			short animation_index = unit_seat_animation_get(seat, _unit_seat_animation_mouth_aperture);

			if (animation_index != NONE)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

				overlay_animation_apply_scaled(animation, 0, unit->unit.mouth_aperture, node_orientations);
			}
		}

		if (TEST_FLAG(unit->unit.animation.flags, _unit_animation_showing_acceleration_bit))
		{
			short i;

			for (i = 0; i < 3; i++)
			{
				short animation_index = unit_seat_animation_get(seat, _unit_seat_animation_acceleration_front_back + i);

				if (animation_index != NONE)
				{
					struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

					overlay_animation_apply_continuous(animation, (animation->frame_count - 1) * unit->unit.seat_acceleration.n[i], node_orientations);
				}
			}
		}

		if (!TEST_FLAG(unit_definition->unit.flags, _unit_has_no_aiming_bit) && unit_animation_aiming_screen(&unit->unit.animation))
		{
			struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);
			real_euler_angles2d relative_aiming_angles = *global_zero_angles2d;

			if (unit->unit.animation.aiming_screen_index != NONE)
			{
				struct animation_aiming_screen_bounds const *screen = &weapon_class->aiming_screen_bounds;
				real_matrix4x3 matrix;
				real_vector3d relative_aiming_vector;

				match_assert_valid_real_normal3d(THIS_FILE, 1648, &unit->unit.aiming_vector);

				matrix.scale = 1.0f;
				object_get_orientation(object_index, &matrix.forward, &matrix.up);
				cross_product3d(&matrix.up, &matrix.forward, &matrix.left);
				matrix.position = *global_origin3d;

				matrix4x3_inverse_transform_normal(&matrix, &unit->unit.aiming_vector, &relative_aiming_vector);
				match_assert_valid_real_vector3d(THIS_FILE, 1661, &relative_aiming_vector);

				euler_angles2d_from_vector3d(&relative_aiming_angles, &relative_aiming_vector);
				match_assert_valid_real(THIS_FILE, 1664, relative_aiming_angles.pitch);
				match_assert_valid_real(THIS_FILE, 1665, relative_aiming_angles.yaw);

				unit->unit.animation.aiming_with_euler_screen = TRUE;
				unit->unit.animation.aiming_screen_bounds.x0 = -(screen->negative_yaw_frame_count * screen->negative_yaw_delta);
				unit->unit.animation.aiming_screen_bounds.x1 = screen->positive_yaw_frame_count * screen->positive_yaw_delta;
				unit->unit.animation.aiming_screen_bounds.y0 = -(screen->negative_pitch_frame_count * screen->negative_pitch_delta);
				unit->unit.animation.aiming_screen_bounds.y1 = screen->positive_pitch_frame_count * screen->positive_pitch_delta;

				aiming_screen_apply(TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->unit.animation.aiming_screen_index, struct animation),
					screen, relative_aiming_angles.yaw, relative_aiming_angles.pitch, node_orientations);
			}

			if (unit->unit.current_weapon_index != NONE || unit->unit.player_index != NONE)
			{
				struct animation_aiming_screen_bounds const *screen = &seat->looking_screen_bounds;

				if (unit->unit.animation.looking_screen_index != NONE)
				{
					real_matrix4x3 matrix;
					real_vector3d relative_looking_vector;
					real_euler_angles2d relative_looking_angles;

					matrix.scale = 1.0f;
					object_get_orientation(object_index, &matrix.forward, &matrix.up);
					cross_product3d(&matrix.up, &matrix.forward, &matrix.left);
					matrix.position = *global_origin3d;

					matrix4x3_inverse_transform_normal(&matrix, &unit->unit.looking_vector, &relative_looking_vector);
					match_assert_valid_real_vector3d(THIS_FILE, 1703, &relative_looking_vector);

					euler_angles2d_from_vector3d(&relative_looking_angles, &relative_looking_vector);
					relative_looking_angles.yaw -= relative_aiming_angles.yaw;
					relative_looking_angles.pitch -= relative_aiming_angles.pitch;
					match_assert_valid_real(THIS_FILE, 1710, relative_looking_angles.pitch);
					match_assert_valid_real(THIS_FILE, 1711, relative_looking_angles.yaw);

					unit->unit.animation.looking_with_euler_screen = TRUE;
					unit->unit.animation.looking_screen_bounds.x0 = -(screen->negative_yaw_frame_count * screen->negative_yaw_delta);
					unit->unit.animation.looking_screen_bounds.x1 = screen->positive_yaw_frame_count * screen->positive_yaw_delta;
					unit->unit.animation.looking_screen_bounds.y0 = -(screen->negative_pitch_frame_count * screen->negative_pitch_delta);
					unit->unit.animation.looking_screen_bounds.y1 = screen->positive_pitch_frame_count * screen->positive_pitch_delta;

					aiming_screen_apply(TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->unit.animation.looking_screen_index, struct animation),
						screen, relative_looking_angles.yaw, relative_looking_angles.pitch, node_orientations);
				}
			}
		}
	}
}

short unit_find_nearby_seat(long unit_index, long parent_unit_index, short *parent_seat_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_datum *parent_unit = unit_get(parent_unit_index);
	struct unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	short return_seat_type = 0;
	short return_seat_index = NONE;

	if (!TEST_FLAG(parent_unit->object.damage_flags, _object_dead_bit) &&
		!TEST_FLAG(parent_unit->unit.flags, _unit_not_enterable_by_player_bit))
	{
		short seat_index;
		real best_seat_distance = REAL_MAX;
		boolean best_seat_driver = FALSE;

		for (seat_index = 0; seat_index < parent_unit_definition->unit.seats.count; seat_index++)
		{
			real_point3d entrance_point;
			real_point3d seat_point;
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, seat_index, struct unit_seat);

			if (unit_get_seat_entrance_point(unit_index, parent_unit_index, seat_index, &entrance_point, &seat_point, NULL))
			{
				real entrance_distance = distance3d(&entrance_point, &unit->object.bounding_sphere_center);
				real seat_distance = distance3d(&seat_point, &unit->object.bounding_sphere_center);
				real distance = MIN(entrance_distance, seat_distance);

				if (distance < 1.0f)
				{
					short this_seat_type = 0;

					if ((!TEST_FLAG(seat->flags, _unit_seat_not_valid_without_driver_bit) || parent_unit->unit.driver_object_index != NONE) &&
						seat->label[0] &&
						unit_set_or_test_seat_and_weapon_label(unit_index, seat->label, NULL, FALSE))
					{
						long seat_occupant_unit_index = NONE;

						if (unit_can_enter_seat(unit_index, parent_unit_index, seat_index, &seat_occupant_unit_index))
						{
							this_seat_type = 2;
						}
						else if (seat_occupant_unit_index != NONE)
						{
							struct unit_datum *occupant_unit = unit_get(seat_occupant_unit_index);

							if (occupant_unit->unit.actor_index != NONE && ai_try_vehicle_eviction(occupant_unit->unit.actor_index, unit_index, FALSE))
							{
								this_seat_type = 1;
							}
						}
					}

					if (this_seat_type > 0)
					{
						boolean this_seat_driver = TEST_FLAG(seat->flags, _unit_seat_is_driver_bit);
						real distance_multiplier = 1.0f;

						if (best_seat_driver && !this_seat_driver)
						{
							distance_multiplier = 1.5f;
						}

						if (return_seat_index == NONE || this_seat_type > return_seat_type || distance * distance_multiplier < best_seat_distance)
						{
							return_seat_type = this_seat_type;
							return_seat_index = seat_index;
							best_seat_driver = this_seat_driver;
							best_seat_distance = distance;
						}
					}
				}
			}
		}
	}

	match_assert(THIS_FILE, 4088, parent_seat_index != NULL);
	*parent_seat_index = return_seat_index;

	return return_seat_type;
}

void unit_render_debug(long unit_index)
{
	#ifdef DEBUG
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (debug_objects_unit_vectors[0])
	{
		real_point3d camera_position;
		real_point3d origin;

		unit_get_camera_position(unit_index, &camera_position);
		object_get_origin(unit_index, &origin);
		origin.z += 0.1f;

		render_debug_vector(TRUE, &camera_position, &unit->unit.aiming_vector, 1.0f, global_real_argb_white);
		render_debug_vector(TRUE, &camera_position, &unit->unit.desired_aiming_vector, 0.5f, global_real_argb_red);
		render_debug_vector(TRUE, &origin, &unit->object.forward, 1.0f, global_real_argb_white);
		render_debug_vector(TRUE, &origin, &unit->unit.desired_facing_vector, 0.5f, global_real_argb_red);
	}

	if (debug_objects_unit_seats[0])
	{
		long player_unit_index = player_get(local_player_get_player_index(render.local_player_index))->unit_index;

		if (player_unit_index != NONE)
		{
			short seat_index;

			for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
			{
				real_point3d entrance_point;
				real_point3d seat_point;
				real_point3d marker_point;

				if (unit_get_seat_entrance_point(player_unit_index, unit_index, seat_index, &entrance_point, &seat_point, &marker_point))
				{
					render_debug_point(TRUE, &entrance_point, 0.25f, global_real_argb_red);
					render_debug_point(TRUE, &seat_point, 0.25f, global_real_argb_blue);
					render_debug_point(TRUE, &marker_point, 0.25f, global_real_argb_yellow);
				}
			}
		}
	}

	if (debug_objects_unit_mouth_apeture[0])
	{
		struct object_marker marker;
		real_point3d position;

		object_get_marker_by_name(unit_index, "head", &marker, 1);
		position = marker.matrix.position;
		render_debug_string_at_point(FALSE, &position, csprintf(temporary, "%.2f", unit->unit.mouth_aperture), global_real_argb_orange);
	}
#endif
}

void unit_euler_aiming_update(real_matrix4x3 const *orientation, real_vector3d *aiming_vector, real_vector3d const *desired_aiming_vector, real_vector3d *aiming_velocity, real_rectangle2d const *aiming_bounds, real angular_velocity_limit, real angular_acceleration_limit)
{
	boolean circular_yaw;
	boolean hit_target;
	real_vector3d achievable_desired_aiming_vector;
	real_vector3d relative_aiming_vector;
	real_vector3d relative_desired_aiming_vector;
	real_vector3d relative_final_vector;
	real_euler_angles2d aiming_angles;
	real_euler_angles2d relative_angles;
	real_euler_angles2d end_aiming_angles;
	real_euler_angles2d desired_aiming_angles;
	real_euler_angles2d angular_velocity;
	real_euler_angles2d end_angular_velocity;
	struct euler_axis_plan yaw_plan;
	struct euler_axis_plan pitch_plan;
	real current_velocity_magnitude;

	match_assert(THIS_FILE, 2402, angular_velocity_limit >= 0.0f);
	match_assert(THIS_FILE, 2403, (angular_acceleration_limit > 0.0f) && (angular_acceleration_limit < 10000.0f));

	if (orientation)
	{
		matrix4x3_inverse_transform_normal(orientation, aiming_vector, &relative_aiming_vector);
		matrix4x3_inverse_transform_normal(orientation, desired_aiming_vector, &relative_desired_aiming_vector);
	}
	else
	{
		relative_aiming_vector = *aiming_vector;
		relative_desired_aiming_vector = *desired_aiming_vector;
	}

	circular_yaw = aiming_bounds->x1 - aiming_bounds->x0 - 2.0f * _pi > -_real_epsilon;
	euler_angles2d_from_vector3d(&aiming_angles, &relative_aiming_vector);
	euler_angles2d_from_vector3d(&desired_aiming_angles, &relative_desired_aiming_vector);

	{
		boolean achievable = TRUE;

		if (circular_yaw)
		{
			if (desired_aiming_angles.yaw < aiming_bounds->x0)
			{
				desired_aiming_angles.yaw += 2.0f * _pi;
				match_assert(THIS_FILE, 2433, desired_aiming_angles.yaw <= aiming_bounds->x1);
			}
			else if (desired_aiming_angles.yaw > aiming_bounds->x1)
			{
				desired_aiming_angles.yaw -= 2.0f * _pi;
				match_assert(THIS_FILE, 2438, desired_aiming_angles.yaw >= aiming_bounds->x0);
			}
		}
		else
		{
			if (desired_aiming_angles.yaw < aiming_bounds->x0)
			{
				desired_aiming_angles.yaw = aiming_bounds->x0;
				achievable = FALSE;
			}
			else if (desired_aiming_angles.yaw > aiming_bounds->x1)
			{
				desired_aiming_angles.yaw = aiming_bounds->x1;
				achievable = FALSE;
			}
		}

		if (desired_aiming_angles.pitch < aiming_bounds->y0)
		{
			desired_aiming_angles.pitch = aiming_bounds->y0;
			achievable = FALSE;
		}
		else if (desired_aiming_angles.pitch > aiming_bounds->y1)
		{
			desired_aiming_angles.pitch = aiming_bounds->y1;
			achievable = FALSE;
		}

		if (achievable)
		{
			achievable_desired_aiming_vector = *desired_aiming_vector;
		}
		else
		{
			vector3d_from_euler_angles2d(&achievable_desired_aiming_vector, &desired_aiming_angles);

			if (orientation)
			{
				matrix4x3_transform_normal(orientation, &achievable_desired_aiming_vector, &achievable_desired_aiming_vector);
				normalize3d(&achievable_desired_aiming_vector);
			}
		}
	}

	{
		real_vector3d velocity_axis = *aiming_velocity;

		current_velocity_magnitude = normalize3d(&velocity_axis);

		if (current_velocity_magnitude != 0.0f)
		{
			real_vector3d rotated_aiming_vector = relative_aiming_vector;
			real_euler_angles2d rotated_aiming_angles;

			rotate_vector_about_axis(&rotated_aiming_vector, &velocity_axis, sine(current_velocity_magnitude), cosine(current_velocity_magnitude));
			euler_angles2d_from_vector3d(&rotated_aiming_angles, &rotated_aiming_vector);
			angular_velocity.yaw = rotated_aiming_angles.yaw - aiming_angles.yaw;
			angular_velocity.pitch = rotated_aiming_angles.pitch - aiming_angles.pitch;
		}
		else
		{
			angular_velocity.yaw = 0.0f;
			angular_velocity.pitch = 0.0f;
		}
	}

	relative_angles.yaw = aiming_angles.yaw - desired_aiming_angles.yaw;
	relative_angles.pitch = aiming_angles.pitch - desired_aiming_angles.pitch;

	if (circular_yaw)
	{
		if (relative_angles.yaw > _pi)
		{
			relative_angles.yaw -= 2.0f * _pi;
		}
		else if (relative_angles.yaw < -_pi)
		{
			relative_angles.yaw += 2.0f * _pi;
		}
	}

	unit_euler_axis_buildplan(relative_angles.yaw, angular_velocity.yaw, angular_velocity_limit, angular_acceleration_limit, &yaw_plan);
	unit_euler_axis_buildplan(relative_angles.pitch, angular_velocity.pitch, angular_velocity_limit, angular_acceleration_limit, &pitch_plan);
	unit_euler_axis_couple(&yaw_plan, &pitch_plan, angular_velocity_limit, angular_acceleration_limit);

	{
		boolean hit_yaw = unit_euler_axis_doplan(&yaw_plan, 1.0f, relative_angles.yaw, &relative_angles.yaw, angular_velocity.yaw, &end_angular_velocity.yaw);
		boolean hit_pitch = unit_euler_axis_doplan(&pitch_plan, 1.0f, relative_angles.pitch, &relative_angles.pitch, angular_velocity.pitch, &end_angular_velocity.pitch);

		hit_target = hit_yaw && hit_pitch;
	}

	if (hit_target)
	{
		*aiming_vector = achievable_desired_aiming_vector;
		*aiming_velocity = *global_zero_vector3d;
	}
	else
	{
		end_aiming_angles.yaw = desired_aiming_angles.yaw + relative_angles.yaw;
		end_aiming_angles.pitch = desired_aiming_angles.pitch + relative_angles.pitch;

		if (circular_yaw)
		{
			if (end_aiming_angles.yaw < aiming_bounds->x0)
			{
				end_aiming_angles.yaw += 2.0f * _pi;
				match_assert(THIS_FILE, 2725, end_aiming_angles.yaw <= aiming_bounds->x1);
			}
			else if (end_aiming_angles.yaw > aiming_bounds->x1)
			{
				end_aiming_angles.yaw -= 2.0f * _pi;
				match_assert(THIS_FILE, 2730, end_aiming_angles.yaw >= aiming_bounds->x0);
			}
		}
		else
		{
			end_aiming_angles.yaw = PIN(end_aiming_angles.yaw, aiming_bounds->x0, aiming_bounds->x1);
		}

		end_aiming_angles.pitch = PIN(end_aiming_angles.pitch, aiming_bounds->y0, aiming_bounds->y1);

		match_assert(THIS_FILE, 2739, (end_aiming_angles.yaw >= aiming_bounds->x0) && (end_aiming_angles.yaw <= aiming_bounds->x1));
		match_assert(THIS_FILE, 2740, (end_aiming_angles.pitch >= aiming_bounds->y0) && (end_aiming_angles.pitch <= aiming_bounds->y1));

		vector3d_from_euler_angles2d(&relative_final_vector, &end_aiming_angles);

		{
			real dot;
			real aiming_velocity_magnitude;
			real_euler_angles2d further_angles;
			real_vector3d further_vector;

			further_angles.yaw = end_aiming_angles.yaw + end_angular_velocity.yaw;
			further_angles.pitch = end_aiming_angles.pitch + end_angular_velocity.pitch;
			vector3d_from_euler_angles2d(&further_vector, &further_angles);
			dot = dot_product3d(&relative_final_vector, &further_vector);
			dot = PIN(dot, -1.0f, 1.0f);
			cross_product3d(&relative_final_vector, &further_vector, aiming_velocity);
			normalize3d(aiming_velocity);
			aiming_velocity_magnitude = arccosine(dot);
			aiming_velocity_magnitude = MIN(aiming_velocity_magnitude, angular_velocity_limit);
			scale_vector3d(aiming_velocity, aiming_velocity_magnitude, aiming_velocity);
		}

		if (orientation)
		{
			matrix4x3_transform_normal(orientation, &relative_final_vector, aiming_vector);
			normalize3d(aiming_vector);
		}
		else
		{
			*aiming_vector = relative_final_vector;
		}
	}

	match_assert_valid_real_normal3d(THIS_FILE, 2793, aiming_vector);
}

static void unit_euler_axis_buildplan(real current_location, real current_velocity, real velocity_limit, real acceleration_limit, struct euler_axis_plan *plan)
{
	plan->accel_a = REAL_MAX;
	plan->accel_t = REAL_MAX;
	plan->coast_t = REAL_MAX;
	plan->decel_a = REAL_MAX;
	plan->decel_t = REAL_MAX;
	plan->initial_p = current_location;
	plan->initial_v = current_velocity;
	plan->stopped = fabs(plan->initial_p) < 1e-3f && fabs(plan->initial_v) < 1e-3f;

	if (plan->stopped)
	{
		plan->accel_a = 0.0f;
		plan->accel_t = 0.0f;
		plan->coast_t = 0.0f;
		plan->decel_a = 0.0f;
		plan->decel_t = 0.0f;
	}
	else
	{
		real stop_t = fabs(plan->initial_v) / acceleration_limit;
		boolean stop_by_accelerating = plan->initial_v > 0.0f;

		if (plan->initial_v * (stop_t / 2.0f) / 2.0f + plan->initial_p < 0.0f)
		{
			unit_euler_axis_buildplan(-current_location, -current_velocity, velocity_limit, acceleration_limit, plan);
			plan->initial_p *= -1.0f;
			plan->initial_v *= -1.0f;
			plan->accel_a *= -1.0f;
			plan->decel_a *= -1.0f;
		}
		else
		{
			real estimated_p = stop_t * (plan->initial_v / 2.0f) + plan->initial_p;

			if (estimated_p < 0.0f)
			{
				match_assert(THIS_FILE, 1975, plan->initial_p > -1e-03f);
				match_assert(THIS_FILE, 1976, plan->initial_v < 0);

				plan->accel_a = 0.0f;
				plan->accel_t = 0.0f;
				plan->decel_a = plan->initial_v * plan->initial_v / (2.0f * plan->initial_p);
				plan->decel_t = -plan->initial_v / plan->decel_a;
				plan->coast_t = 0.0f;
			}
			else
			{
				real t;
				real actual_t;
				real allowed_t;

				if (stop_by_accelerating)
				{
					t = square_root(estimated_p / acceleration_limit);
				}
				else
				{
					real t0;
					real t1;
					real a = -acceleration_limit;
					real b = 2.0f * plan->initial_v;
					real c = estimated_p;
					real disc = b * b - 4.0f * a * c;

					match_assert(THIS_FILE, 2027, disc >= 0);

					t0 = (-b - square_root(disc)) / (2.0f * a);
					t1 = (-b + square_root(disc)) / (2.0f * a);

					if (t0 >= 0.0f && (t1 < 0.0f || t0 < t1))
					{
						t = t0;
					}
					else
					{
						t = MAX(0.0f, t1);
					}
				}

				match_assert(THIS_FILE, 2042, t >= 0);

				if (velocity_limit > 0.0f)
				{
					if (stop_by_accelerating)
					{
						allowed_t = velocity_limit / acceleration_limit;
					}
					else
					{
						allowed_t = (velocity_limit + plan->initial_v) / acceleration_limit;
					}

					allowed_t = MAX(0.0f, allowed_t);
					actual_t = MIN(t, allowed_t);
				}
				else
				{
					allowed_t = actual_t = t;
				}

				plan->accel_a = -acceleration_limit;
				plan->decel_a = acceleration_limit;

				if (stop_by_accelerating)
				{
					plan->accel_t = actual_t + stop_t;
					plan->decel_t = actual_t;
				}
				else
				{
					plan->accel_t = actual_t;
					plan->decel_t = actual_t + stop_t;
				}

				if (actual_t < t)
				{
					real coasting_vel = plan->accel_a * plan->accel_t + plan->initial_v;
					real extra_d = coasting_vel * 2.0f * (t - actual_t) - (t - actual_t) * acceleration_limit * (t - actual_t);

					match_assert(THIS_FILE, 2128, coasting_vel < 0);
					plan->coast_t = extra_d / coasting_vel;
					match_assert(THIS_FILE, 2130, plan->coast_t >= 0);
					match_assert(THIS_FILE, 2131, plan->coast_t + actual_t >= t);
				}
				else
				{
					plan->coast_t = 0.0f;
				}
			}
		}

		match_assert(THIS_FILE, 2140, REAL_MAX != plan->accel_a);
		match_assert(THIS_FILE, 2141, REAL_MAX != plan->accel_t);
		match_assert(THIS_FILE, 2142, REAL_MAX != plan->coast_t);
		match_assert(THIS_FILE, 2143, REAL_MAX != plan->decel_a);
		match_assert(THIS_FILE, 2144, REAL_MAX != plan->decel_t);
	}
}

static void unit_euler_axis_couple(struct euler_axis_plan *plan1, struct euler_axis_plan *plan2, real velocity_limit, real acceleration_limit)
{
	real t_extension;
	struct euler_axis_plan *adjust_plan = NULL;

	if (!plan1->stopped && !plan2->stopped)
	{
		real complete_t1 = plan1->accel_t + plan1->coast_t + plan1->decel_t;
		real complete_t2 = plan2->accel_t + plan2->coast_t + plan2->decel_t;

		if (plan1->accel_t > 0.0f && complete_t1 < complete_t2)
		{
			adjust_plan = plan1;
			t_extension = complete_t2 - complete_t1;
		}
		else if (plan2->accel_t > 0.0f && complete_t2 < complete_t1)
		{
			adjust_plan = plan2;
			t_extension = complete_t1 - complete_t2;
		}
	}

	if (adjust_plan)
	{
		real a;
		real b;
		real c;
		real disc;
		real t_chop;

		match_assert(THIS_FILE, 2222, t_extension > 0);

		a = acceleration_limit;
		b = (adjust_plan->coast_t + t_extension) * acceleration_limit;
		c = -t_extension * fabs(adjust_plan->accel_a * adjust_plan->accel_t + adjust_plan->initial_v);
		disc = b * b - 4.0f * a * c;
		match_assert(THIS_FILE, 2244, disc >= 0);
		t_chop = (-b + square_root(disc)) / (2.0f * a);
		t_chop = MIN(t_chop, MIN(adjust_plan->accel_t, adjust_plan->decel_t));

		if (t_chop > 0.0f)
		{
			real new_coasting_vel = (adjust_plan->accel_t - t_chop) * adjust_plan->accel_a + adjust_plan->initial_v;

			adjust_plan->accel_t -= t_chop;
			adjust_plan->decel_t -= t_chop;
			adjust_plan->coast_t = (2.0f * new_coasting_vel * t_chop + t_chop * adjust_plan->accel_a * t_chop) / new_coasting_vel;
			match_assert(THIS_FILE, 2264, (adjust_plan->accel_t >= 0) && (adjust_plan->decel_t >= 0));
		}
	}
}

static boolean unit_euler_axis_doplan(struct euler_axis_plan *plan, real delta_t, real current_location, real *out_location, real current_velocity, real *out_velocity)
{
	boolean stopped = plan->stopped;
	real cur_location = current_location;
	real cur_velocity = current_velocity;

	if (!stopped)
	{
		real cur_t = delta_t;
		real t;

		if (cur_t > 0.0f && plan->accel_t > 0.0f)
		{
			t = MIN(cur_t, plan->accel_t);
			cur_location = cur_velocity * t + plan->accel_a * t * t / 2.0f + cur_location;
			cur_velocity = plan->accel_a * t + cur_velocity;
			cur_t -= t;
		}

		if (cur_t > 0.0f && plan->coast_t > 0.0f)
		{
			t = MIN(cur_t, plan->coast_t);
			cur_location = cur_velocity * t + cur_location;
			cur_t -= t;
		}

		if (cur_t > 0.0f && plan->decel_t > 0.0f)
		{
			t = MIN(cur_t, plan->decel_t);
			cur_location = cur_velocity * t + plan->decel_a * t * t / 2.0f + cur_location;
			cur_velocity = plan->decel_a * t + cur_velocity;
			cur_t -= t;
		}

		if (cur_t > 0.0f)
		{
			stopped = TRUE;
		}
	}

	*out_location = cur_location;
	*out_velocity = cur_velocity;

	return stopped;
}

boolean unit_controllable(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	return TEST_FLAG(unit->unit.flags, _unit_controllable_bit);
}

void unit_set_controllable(long unit_index, boolean controllable)
{
	struct unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->unit.flags, _unit_controllable_bit, controllable);
}

void unit_set_possessed(long unit_index, boolean possessed)
{
	struct unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->unit.flags, _unit_possessed_by_recording_bit, possessed);
}

boolean unit_is_busy(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;

	switch (unit->unit.animation.state)
	{
	case _unit_state_hard_ping:
	case _unit_state_dying_airborne:
	case _unit_state_dying:
	case _unit_state_entering_seat:
	case _unit_state_exiting_seat:
	case _unit_state_ai_impulse:
	case _unit_state_melee_attack:
	case _unit_state_melee_airborne:
	case _unit_state_melee_continuous:
	case _unit_state_throw_grenade:
	case _unit_state_resurrect_front:
	case _unit_state_resurrect_back:
	case _unit_state_leap_start:
	case _unit_state_leap_melee:
		result = TRUE;
		break;
	}

	return result;
}

void unit_scripting_set_emotion_animation(long unit_index, char const *animation_name)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		short animation_index = animation_graph_get_animation_by_name(unit->object.animation.animation_graph_index, animation_name);

		if (animation_index != NONE)
		{
			unit->unit.override_emotion_animation_index = animation_index;
		}
		else
		{
			console_warning("couldn't find the emotion animation '%s'", animation_name);
		}
	}
}

void unit_scripting_suspended(long unit_index, boolean suspended)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_suspended_bit, suspended);
		unit->object.translational_velocity = *global_zero_vector3d;

		if (unit->object.type == _object_type_biped)
		{
			struct biped_datum *biped = biped_get(unit_index);

			SET_FLAG(biped->biped.flags, _biped_airborne_bit, FALSE);
		}
	}
}

void unit_scripting_can_blink(long unit_index, boolean can_blink)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_cannot_blink_bit, !can_blink);
	}
}

void unit_scripting_doesnt_drop_items(long object_list_index)
{
	long object_list_reference_index;
	long unit_index;

	for (unit_index = object_list_get_first(object_list_index, &object_list_reference_index);
		unit_index != NONE;
		unit_index = object_list_get_next(object_list_index, &object_list_reference_index))
	{
		struct unit_datum *unit = unit_try_and_get(unit_index);

		if (unit)
		{
			SET_FLAG(unit->unit.flags, _unit_doesnt_drop_items_bit, TRUE);
		}
	}
}

boolean unit_scripting_vehicle_test_seat_list(long unit_index, char const *seat_name, long object_list_index)
{
	boolean result = FALSE;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		short seat_index;

		for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
		{
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);

			if (!_stricmp(seat_name, seat->label))
			{
				struct object_iterator iterator;
				struct unit_datum *rider;

				object_iterator_new(&iterator, _object_mask_unit, 0);
				while ((rider = (struct unit_datum *)object_iterator_next(&iterator)) != NULL)
				{
					if (rider->object.parent_object_index == unit_index && rider->unit.parent_seat_index == seat_index)
					{
						long object_list_reference_index;
						long list_unit_index;

						for (list_unit_index = object_list_get_first(object_list_index, &object_list_reference_index);
							list_unit_index != NONE;
							list_unit_index = object_list_get_next(object_list_index, &object_list_reference_index))
						{
							if (iterator.index == list_unit_index)
							{
								break;
							}
						}
						if (iterator.index == list_unit_index)
						{
							result = TRUE;
						}
						break;
					}
				}
			}
		}
	}

	return result;
}

boolean unit_scripting_vehicle_test_seat(long unit_index, char const *seat_name, long child_index)
{
	boolean result = FALSE;

	if (unit_index != NONE && child_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		short seat_index;

		for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
		{
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);

			if (!_stricmp(seat_name, seat->label))
			{
				struct unit_datum *child = unit_get(child_index);

				if (child->object.parent_object_index == unit_index && child->unit.parent_seat_index == seat_index)
				{
					result = TRUE;
					break;
				}
			}
		}
	}

	return result;
}

long unit_scripting_unit_riders(long unit_index)
{
	long object_list_index = NONE;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		object_list_index = object_list_new();
		if (object_list_index != NONE)
		{
			long child_index = unit->object.first_child_object_index;

			while (child_index != NONE)
			{
				struct unit_datum *child = (struct unit_datum *)object_get_and_verify_type(child_index, _object_mask_all);

				if (TEST_FLAG(_object_mask_unit, child->object.type) && child->unit.parent_seat_index != NONE)
				{
					object_list_add(object_list_index, child_index);
				}
				child_index = child->object.next_object_index;
			}
		}
	}

	return object_list_index;
}

long unit_scripting_unit_driver(long unit_index)
{
	struct unit_datum *unit = unit_try_and_get(unit_index);
	long driver_object_index = NONE;

	if (unit)
	{
		driver_object_index = unit->unit.driver_object_index;
	}

	return driver_object_index;
}

long unit_scripting_unit_gunner(long unit_index)
{
	struct unit_datum *unit = unit_try_and_get(unit_index);
	long gunner_object_index = NONE;

	if (unit)
	{
		gunner_object_index = unit->unit.gunner_object_index;
	}

	return gunner_object_index;
}

void unit_shield_sapping_update(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->unit.animation.state == _unit_state_shield_sapping)
	{
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit->object.animation.animation_graph_index);
		struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);

		if (unit->object.animation.animation_index >= animation->private_loop_frame_index)
		{
			struct data_iterator iterator;
			struct player_datum *player;
			boolean sapped = FALSE;
			real radius = 4.0f;

			data_iterator_new(&iterator, player_data);
			while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
			{
				if (player->unit_index != NONE)
				{
					struct unit_datum *player_unit = unit_get(player->unit_index);

					if (distance_squared3d(&player_unit->object.bounding_sphere_center, &unit->object.bounding_sphere_center) < radius * radius)
					{
						struct damage_data damage_data;

						damage_data_new(&damage_data, unit_definition->unit.melee_damage.index);
						damage_data.owner_object_index = unit_index;
						object_cause_damage(&damage_data, player->unit_index, NONE, NONE, NONE, NULL);
						sapped = TRUE;
					}
				}
			}

			if (!sapped)
			{
				unit->unit.shield_sap_timeout++;
			}
			else
			{
				unit->unit.shield_sap_timeout = 0;
			}
		}
	}
}

long units_debug_get_next_unit(long unit_index)
{
	struct object_iterator iterator;
	struct unit_datum *unit;
	long next_unit_index = NONE;

	if (unit_index != NONE)
	{
		object_iterator_new(&iterator, _object_mask_unit, 0);
		while ((unit = (struct unit_datum *)object_iterator_next(&iterator)) != NULL)
		{
			if (iterator.index == unit_index)
			{
				break;
			}
		}

		while ((unit = (struct unit_datum *)object_iterator_next(&iterator)) != NULL)
		{
			if (unit->unit.actor_index == NONE && unit->unit.swarm_actor_index == NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
			{
				next_unit_index = iterator.index;
				break;
			}
		}
	}

	if (next_unit_index == NONE)
	{
		object_iterator_new(&iterator, _object_mask_unit, 0);
		while ((unit = (struct unit_datum *)object_iterator_next(&iterator)) != NULL)
		{
			if (unit->unit.actor_index == NONE && unit->unit.swarm_actor_index == NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
			{
				return iterator.index;
			}
		}
	}

	return next_unit_index;
}

long units_debug_get_closest_unit(long unit_index)
{
	struct object_iterator iterator;
	struct unit_datum *unit;
	long closest_unit_index = NONE;
	real closest_distance = REAL_MAX;

	object_iterator_new(&iterator, _object_mask_biped, 0);
	while ((unit = (struct unit_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (iterator.index != unit_index && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			real distance;

			if (unit_index != NONE)
			{
				real_point3d origin;
				real_point3d position;

				object_get_origin(unit_index, &origin);
				object_get_origin(iterator.index, &position);
				distance = distance3d(&origin, &position);
			}
			else
			{
				distance = 0.0f;
			}

			if (distance < closest_distance)
			{
				closest_unit_index = iterator.index;
				closest_distance = distance;
			}
		}
	}

	return closest_unit_index;
}

boolean unit_set_user_animation(long unit_index, char const *animation_name, short index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);

	match_assert(THIS_FILE, 6689, index>=0 && index<NUMBER_OF_UNIT_USER_ANIMATIONS);

	return FALSE;
}

boolean any_unit_is_dangerous(void)
{
	struct object_iterator iterator;
	struct unit_datum *unit;

	object_iterator_new(&iterator, _object_mask_unit, 1);
	while ((unit = (struct unit_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (unit->unit.animation.state == _unit_state_throw_grenade && unit->unit.grenade_throw_state != 3)
		{
			return TRUE;
		}
		if ((unit->unit.animation.state == _unit_state_dying || unit->unit.animation.state == _unit_state_dying_airborne) &&
			!TEST_FLAG(unit->unit.animation.flags, _unit_animation_ignore_translation_bit))
		{
			return TRUE;
		}
	}

	return FALSE;
}

boolean unit_can_see_point(long unit_index, real_point3d const *point, real theta)
{
	boolean result = FALSE;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct object_marker marker;
		real_vector3d vector;

		object_get_marker_by_name(unit_index, "head", &marker, 1);
		vector_from_points3d(&marker.matrix.position, point, &vector);
		normalize3d(&vector);

		if (dot_product3d(&unit->unit.looking_vector, &vector) > (real)cos(theta))
		{
			result = TRUE;
		}
	}

	return result;
}

boolean unit_driven_by_ai(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.driver_object_index != NONE)
	{
		unit = unit_get(unit->unit.driver_object_index);
	}

	return unit->unit.actor_index != NONE;
}

boolean unit_gunned_by_ai(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.gunner_object_index != NONE)
	{
		unit = unit_get(unit->unit.gunner_object_index);
	}

	return unit->unit.actor_index != NONE;
}

void unit_set_desired_flashlight_state(long unit_index, boolean state)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (state)
		{
			SET_FLAG(unit->unit.flags, _unit_desired_integrated_light_on_bit, TRUE);
		}
		else
		{
			SET_FLAG(unit->unit.flags, _unit_desired_integrated_light_off_bit, TRUE);
		}
	}
}

boolean unit_get_current_flashlight_state(long unit_index)
{
	boolean result = FALSE;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		result = TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit);
	}

	return result;
}

void unit_detach_from_parent(long object_index)
{
	struct unit_datum *unit = unit_get(object_index);

	if (unit->object.parent_object_index != NONE)
	{
		struct unit_datum *parent = unit_get(unit->object.parent_object_index);
		real_vector3d detach_velocity;

		{
			real_point3d parent_origin;
			real_point3d unit_origin;

			object_get_origin(unit->object.parent_object_index, &parent_origin);
			object_get_origin(object_index, &unit_origin);
			vector_from_points3d(&parent_origin, &unit_origin, &detach_velocity);
		}

		if (normalize3d(&detach_velocity) == 0.0f)
		{
			detach_velocity = unit->object.forward;
		}

		scale_vector3d(&detach_velocity, 0.6f / TICKS_PER_SECOND, &detach_velocity);
		object_detach(object_index);

		{
			real_point3d new_position = unit->object.position;

			scenario_ensure_point_within_world(&new_position);
			object_set_position(object_index, &new_position, NULL, NULL);
		}

		SET_FLAG(unit->object.flags, _object_at_rest_bit, FALSE);
		SET_FLAG(unit->unit.flags, _unit_attached_melee_attack_bit, FALSE);
		add_vectors3d(&detach_velocity, &unit->object.translational_velocity, &unit->object.translational_velocity);
		object_set_visibility(object_index, TRUE);
		object_compute_node_matrices(object_index);
	}
}

boolean unit_seat_filled(long parent_object_index, short seat_index)
{
	struct object_iterator iterator;
	struct unit_datum *unit;
	boolean result = FALSE;

	object_iterator_new(&iterator, _object_mask_unit, 0);
	while ((unit = (struct unit_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (unit->object.parent_object_index == parent_object_index && unit->unit.parent_seat_index == seat_index)
		{
			result = TRUE;
			break;
		}
	}

	return result;
}

boolean unit_seat_is_driver(long vehicle_index, short seat_index)
{
	struct unit_datum *unit = unit_get(vehicle_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	boolean result = FALSE;

	if (seat_index >= 0 && seat_index < unit_definition->unit.seats.count)
	{
		struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);

		result = TEST_FLAG(seat->flags, _unit_seat_is_driver_bit);
	}

	return result;
}

boolean unit_seat_is_gunner(long vehicle_index, short seat_index)
{
	struct unit_datum *unit = unit_get(vehicle_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	boolean result = FALSE;

	if (seat_index >= 0 && seat_index < unit_definition->unit.seats.count)
	{
		struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);

		result = TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit);
	}

	return result;
}

boolean unit_seat_allow_noncombatants(long vehicle_index, short seat_index)
{
	struct unit_datum *unit = unit_get(vehicle_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	boolean result = FALSE;

	if (seat_index >= 0 && seat_index < unit_definition->unit.seats.count)
	{
		struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);

		result = TEST_FLAG(seat->flags, _unit_seat_allow_noncombatants_bit);
	}

	return result;
}

static void unit_update_driver_and_gunner(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	long child_index = unit->object.first_child_object_index;

	while (child_index != NONE)
	{
		struct unit_datum *child = (struct unit_datum *)object_get_and_verify_type(child_index, _object_mask_all);

		if (TEST_FLAG(_object_mask_unit, child->object.type) && child->unit.parent_seat_index != NONE)
		{
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, child->unit.parent_seat_index, struct unit_seat);

			if (TEST_FLAG(seat->flags, _unit_seat_is_driver_bit) &&
				!TEST_FLAG(unit->unit.flags, _unit_actively_controlled_bit) && unit->unit.driver_object_index == NONE)
			{
				unit->unit.driver_object_index = child_index;
				if (TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit) && unit->unit.gunner_object_index == NONE)
				{
					unit->unit.gunner_object_index = child_index;
				}
			}
			else if (TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit))
			{
				if (unit->unit.gunner_object_index == NONE || unit->unit.gunner_object_index == unit->unit.driver_object_index)
				{
					unit->unit.gunner_object_index = child_index;
				}
			}
		}
		child_index = child->object.next_object_index;
	}
}

long unit_get_current_equipment(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	return unit->unit.equipment_object_index;
}

boolean unit_add_grenade_to_inventory(long unit_index, long equipment_index)
{
	struct equipment_definition *equipment_definition = equipment_definition_get(equipment_get(equipment_index)->definition_index);
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;
	struct game_globals_grenade *grenade = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, equipment_definition->equipment.grenade_type, struct game_globals_grenade);

	match_assert(THIS_FILE, 7282, equipment_definition->equipment.powerup_type==_equipment_powerup_grenade);

	if (grenade && unit->unit.grenade_counts[equipment_definition->equipment.grenade_type] < grenade->maximum_count)
	{
		unit->unit.grenade_counts[equipment_definition->equipment.grenade_type]++;

		if (local_player_index_from_unit_index(unit_index) != NONE)
		{
			equipment_handle_pickup(equipment_index);
		}
		object_delete(equipment_index);
		result = TRUE;
	}

	return result;
}

short unit_add_grenade_type_to_inventory(long unit_index, short grenade_type, short grenade_count)
{
	struct unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7309, grenade_count>=0);
	match_assert(THIS_FILE, 7310, (grenade_type >= 0) && (grenade_type < NUMBER_OF_UNIT_GRENADE_TYPES));

	unit->unit.grenade_counts[grenade_type] += (char)grenade_count;
	unit->unit.desired_grenade_index = (char)grenade_type;
	unit->unit.current_grenade_index = (char)grenade_type;

	return unit->unit.grenade_counts[grenade_type];
}

boolean unit_add_equipment_to_inventory(long unit_index, long equipment_index, short mode)
{
	boolean result = FALSE;
	struct equipment_definition *equipment_definition = equipment_definition_get(equipment_get(equipment_index)->definition_index);
	struct unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7329, equipment_definition->equipment.powerup_type!=_equipment_powerup_none);
	match_assert(THIS_FILE, 7330, equipment_definition->equipment.powerup_type!=_equipment_powerup_grenade);

	if (unit->unit.equipment_object_index != NONE && mode == _unit_add_weapon_as_current_weapon)
	{
		object_delete(unit->unit.equipment_object_index);
		unit->unit.equipment_object_index = NONE;
	}

	if (unit->unit.equipment_object_index == NONE)
	{
		object_disconnect_from_map(equipment_index);
		object_set_visibility(equipment_index, FALSE);

		if (local_player_index_from_unit_index(unit_index) != NONE)
		{
			equipment_handle_pickup(equipment_index);
		}
		item_in_unit_inventory(equipment_index, unit_index);
		unit->unit.equipment_object_index = equipment_index;

		result = TRUE;
	}

	return result;
}

void unit_delete_current_equipment(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.equipment_object_index != NONE)
	{
		object_delete(unit->unit.equipment_object_index);
		unit->unit.equipment_object_index = NONE;
	}
}

void unit_delete_all_weapons(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	short weapon_index;

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		if (unit->unit.weapon_object_indices[weapon_index] != NONE && weapon_index != unit->unit.current_weapon_index)
		{
			object_delete(unit->unit.weapon_object_indices[weapon_index]);
			unit->unit.weapon_object_indices[weapon_index] = NONE;

			if (weapon_index == unit->unit.desired_weapon_index)
			{
				unit->unit.desired_weapon_index = NONE;
			}
			if (weapon_index == unit->unit.current_weapon_index)
			{
				unit->unit.current_weapon_index = NONE;
			}
		}
	}
}

boolean unit_has_weapon_definition_index(long unit_index, long weapon_definition_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;
	short weapon_index;

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		long weapon_object_index = unit->unit.weapon_object_indices[weapon_index];

		if (weapon_object_index != NONE &&
			((struct object_datum *)object_get_and_verify_type(weapon_object_index, _object_mask_weapon))->definition_index == weapon_definition_index)
		{
			result = TRUE;
			break;
		}
	}

	return result;
}

static short unit_first_free_weapon_index(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	short free_weapon_index = NONE;
	short weapon_index;

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		if (unit->unit.weapon_object_indices[weapon_index] == NONE)
		{
			free_weapon_index = weapon_index;
			break;
		}
	}

	return free_weapon_index;
}

short unit_get_weapon_count(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	short count = 0;
	short weapon_index;

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		if (unit->unit.weapon_object_indices[weapon_index] != NONE)
		{
			struct weapon_definition *weapon_definition = weapon_definition_get(((struct object_datum *)object_get_and_verify_type(unit->unit.weapon_object_indices[weapon_index], _object_mask_weapon))->definition_index);

			if (!TEST_FLAG(weapon_definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit))
			{
				count++;
			}
		}
	}

	return count;
}

boolean unit_approve_weapon_pickup(long unit_index, long new_weapon_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct object_datum *new_weapon = (struct object_datum *)object_get_and_verify_type(new_weapon_index, _object_mask_weapon);
	struct weapon_definition *weapon_definition = weapon_definition_get(new_weapon->definition_index);
	boolean result = TRUE;
	short weapon_index;

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		if (unit->unit.weapon_object_indices[weapon_index] != NONE)
		{
			struct object_datum *weapon = (struct object_datum *)object_get_and_verify_type(unit->unit.weapon_object_indices[weapon_index], _object_mask_weapon);

			if (new_weapon->definition_index == weapon->definition_index)
			{
				result = FALSE;
			}
		}
	}

	return result;
}

short unit_get_grenade_count(long unit_index, short grenade_type)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (grenade_type != NONE)
	{
		match_assert(THIS_FILE, 7847, grenade_type==NONE || (grenade_type>=0 && grenade_type<NUMBER_OF_UNIT_GRENADE_TYPES));

		return unit->unit.grenade_counts[grenade_type];
	}

	return 0;
}

short unit_get_current_grenade_type(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7864, unit->unit.current_grenade_index==NONE || (unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<NUMBER_OF_UNIT_GRENADE_TYPES));

	return unit->unit.current_grenade_index;
}

static void unit_throw_grenade_move_to_hand(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	struct game_globals_grenade *grenade = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, unit->unit.current_grenade_index, struct game_globals_grenade);
	struct object_marker marker;
	struct object_placement_data data;
	long grenade_object_index;

	if (!(unit->unit.player_index != NONE && (cheat.infinite_ammo || game_engine_infinite_grenades(unit->unit.player_index))) &&
		!(unit->unit.actor_index != NONE && actor_has_unlimited_grenades(unit->unit.actor_index)))
	{
		match_assert(THIS_FILE, 7966, unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<NUMBER_OF_UNIT_GRENADE_TYPES);
		match_assert(THIS_FILE, 7967, unit->unit.grenade_counts[unit->unit.current_grenade_index]>0);

		unit->unit.grenade_counts[unit->unit.current_grenade_index]--;
	}

	object_get_marker_by_name(unit_index, "left hand", &marker, 1);
	object_placement_data_new(&data, grenade->projectile.index, unit_index);
	data.flags |= 2;
	data.forward = unit_get(unit_index)->unit.aiming_vector;
	normalize3d(perpendicular3d(&data.forward, &data.up));
	data.position = marker.matrix.position;

	grenade_object_index = object_new(&data);
	if (grenade_object_index != NONE)
	{
		object_attach_to_node(unit_index, grenade_object_index, marker.node_index);
		unit->unit.grenade_object_index = grenade_object_index;
		unit->unit.grenade_throw_state = 2;
	}
	else
	{
		unit->unit.grenade_throw_state = 3;
	}
}

static void unit_throw_grenade_release(long unit_index, boolean thrown)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->unit.grenade_throw_state == 2)
	{
		if (unit->unit.grenade_object_index != NONE)
		{
			real_vector3d velocity;
			long grenade_index = unit->unit.grenade_object_index;

			object_detach(grenade_index);

			if (unit->unit.actor_index != NONE)
			{
				real_point3d origin;

				object_get_origin(unit->unit.grenade_object_index, &origin);
				actor_aim_grenade(unit->unit.actor_index, &origin, &velocity);
			}
			else
			{
				if (unit->unit.player_index != NONE)
				{
					struct game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information);
					real_vector3d forward;
					real_vector3d left;
					real_vector3d up;
					real_point3d new_grenade_origin;

					forward = unit->unit.aiming_vector;

					if (normalize3d(cross_product3d(global_up3d, &forward, &left)) == 0.0f)
					{
						left = *global_up3d;
					}

					normalize3d(cross_product3d(&forward, &left, &up));
					unit_get_camera_position(unit_index, &new_grenade_origin);
					point_from_line3d(&new_grenade_origin, &forward, player_information->grenade_origin.i, &new_grenade_origin);
					point_from_line3d(&new_grenade_origin, &left, player_information->grenade_origin.j, &new_grenade_origin);
					point_from_line3d(&new_grenade_origin, &up, player_information->grenade_origin.k, &new_grenade_origin);
					object_translate(grenade_index, &new_grenade_origin, NULL);
				}

				{
					real scale = unit_definition->unit.grenade_velocity * (1.0f / TICKS_PER_SECOND);

					scale_vector3d(&unit->unit.aiming_vector, scale, &velocity);
				}
			}

			if (thrown)
			{
				real power = (real)unit->unit.grenade_throw_ticks / (real)unit->unit.grenade_throw_full_power_ticks;

				if (power < 1.0f)
				{
					real_vector3d fumble_velocity;
					real range = real_seed_random_range(get_global_random_seed_address(), 0.6f * (1.0f / TICKS_PER_SECOND), 1.4f * (1.0f / TICKS_PER_SECOND));

					scale_vector3d(&unit->unit.aiming_vector, range, &fumble_velocity);
					scale_vector3d(&velocity, power, &velocity);
					point_from_line3d((real_point3d *)&velocity, &fumble_velocity, 1.0f - power, (real_point3d *)&velocity);
				}
			}

			{
				struct object_datum *grenade = object_get(grenade_index);

				subtract_vectors3d(&velocity, &grenade->object.translational_velocity, &velocity);
				projectile_accelerate(grenade_index, &velocity);
			}

			unit->unit.grenade_throw_state = 3;
			unit->unit.grenade_object_index = NONE;

			{
				real_point3d camera_position;

				unit_get_camera_position(unit_index, &camera_position);

				if (!object_force_inside_bsp(grenade_index, &camera_position))
				{
					object_delete(grenade_index);
				}
			}
		}
	}
}

static void unit_seat_update(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	real_vector3d const *acceleration_scale;
	struct object_marker marker;
	boolean valid = FALSE;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		struct unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		struct unit_definition *parent_definition = unit_definition_get(parent_unit->definition_index);
		struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

		if (object_get_marker_by_name(unit->object.parent_object_index, seat->marker_name, &marker, 1))
		{
			object_get_origin(unit->object.parent_object_index, &marker.matrix.position);
			acceleration_scale = &seat->acceleration_scale;
			valid = TRUE;
		}
	}
	else
	{
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

		marker.matrix.position = unit->object.position;
		marker.matrix.forward = unit->object.forward;
		marker.matrix.up = unit->object.up;
		acceleration_scale = &unit_definition->unit.acceleration_scale;
		valid = TRUE;
	}

	if (valid)
	{
		real_vector3d velocity;
		real_vector3d acceleration;
		real_vector3d left;

		velocity.i = marker.matrix.position.x - unit->unit.seat_last_position.x;
		velocity.j = marker.matrix.position.y - unit->unit.seat_last_position.y;
		velocity.k = marker.matrix.position.z - unit->unit.seat_last_position.z;

		acceleration.i = velocity.i - unit->unit.seat_last_velocity.i;
		acceleration.j = velocity.j - unit->unit.seat_last_velocity.j;
		acceleration.k = velocity.k - unit->unit.seat_last_velocity.k;

		cross_product3d(&marker.matrix.up, &marker.matrix.forward, &left);

		unit->unit.seat_desired_acceleration.i = dot_product3d(&acceleration, &marker.matrix.forward) * acceleration_scale->i + 0.5f;
		unit->unit.seat_desired_acceleration.j = dot_product3d(&acceleration, &left) * acceleration_scale->j + 0.5f;
		unit->unit.seat_desired_acceleration.k = dot_product3d(&acceleration, &marker.matrix.up) * acceleration_scale->k + 0.5f;

		unit->unit.seat_desired_acceleration.i = PIN(unit->unit.seat_desired_acceleration.i, 0.0f, 1.0f);
		unit->unit.seat_desired_acceleration.j = PIN(unit->unit.seat_desired_acceleration.j, 0.0f, 1.0f);
		unit->unit.seat_desired_acceleration.k = PIN(unit->unit.seat_desired_acceleration.k, 0.0f, 1.0f);

		unit->unit.seat_last_position = marker.matrix.position;
		unit->unit.seat_last_velocity = velocity;
	}
	else
	{
		unit->unit.seat_desired_acceleration.i = unit->unit.seat_desired_acceleration.j = unit->unit.seat_desired_acceleration.k = 0.5f;
	}
}

static char const *base_seat_label_get(short base_seat_index)
{
	match_assert(THIS_FILE, 8207, base_seat_index>=0 && base_seat_index<NUMBER_OF_UNIT_BASE_SEATS);

	return base_seat_labels[base_seat_index];
}

static short seat_label_to_base_seat_index(char const *seat_label)
{
	short result = NONE;
	short base_seat_index;

	for (base_seat_index = 0; base_seat_index < NUMBER_OF_UNIT_BASE_SEATS; base_seat_index++)
	{
		if (!_stricmp(seat_label, base_seat_labels[base_seat_index]))
		{
			result = base_seat_index;
			break;
		}
	}

	return result;
}

static char const *base_weapon_label_get(short base_weapon_index)
{
	char const *base_weapon_labels[NUMBER_OF_UNIT_BASE_WEAPONS] =
	{
		"unarmed"
	};

	match_assert(THIS_FILE, 8259, base_weapon_index>=0 && base_weapon_index<NUMBER_OF_UNIT_BASE_WEAPONS);

	return base_weapon_labels[base_weapon_index];
}

static void unit_set_animation(long unit_index, long animation_graph_index, short animation_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	unit->object.animation.animation_graph_index = animation_graph_index;
	unit->object.animation.animation_index = animation_index;
	unit->object.animation.frame_index = 0;

#ifdef DEBUG
	if (debug_unit_all_animations)
	{
		char const *animation_name = "<none>";

		if (animation_graph_index != NONE)
		{
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, animation_graph_index);

			if (animation_index != NONE)
			{
				animation_name = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation)->name;
			}
		}

		if (ai_debug.selected_actor_index == NONE ||
			unit->unit.actor_index == ai_debug.selected_actor_index ||
			unit->unit.swarm_actor_index == ai_debug.selected_actor_index)
		{
			console_printf(FALSE, "%s: animation %s", tag_name_strip_path(tag_get_name(unit->definition_index)), animation_name);
		}
	}
#endif
}

static short unit_animation_update(long unit_index, long animation_graph_index, struct animation_state *state)
{
	long sound_definition_index;
	short result = animation_update(animation_graph_index, state, &sound_definition_index);

	if (sound_definition_index != NONE)
	{
		object_impulse_sound_new(unit_index, sound_definition_index, 0, global_origin3d, global_forward3d, 1.0f);
	}

	return result;
}

static void unit_refresh_illumination(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_datum *parent_unit = unit_try_and_get(unit->object.parent_object_index);

	if (!parent_unit)
	{
		real_rgb_color illumination_color;

		lights_illumination_at_point(&unit->object.position, &unit->object.location, &illumination_color);
		unit->unit.ambient_illumination = real_rgb_color_brightness(&illumination_color);
		unit->unit.self_illumination = object_get_self_illumination(unit_index);
	}
	else
	{
		unit->unit.ambient_illumination = parent_unit->unit.ambient_illumination;
		unit->unit.self_illumination = parent_unit->unit.self_illumination;
	}
}

static long unit_get_weapon(struct unit_datum *unit, short index)
{
	long weapon_index = NONE;

	if (index != NONE)
	{
		match_assert(THIS_FILE, 8364, index>=0 && index<MAXIMUM_WEAPONS_PER_UNIT);

		weapon_index = unit->unit.weapon_object_indices[index];
	}

	return weapon_index;
}

static void unit_drop_item(long unit_index, long item_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct item_datum *item = item_get(item_index);

	if (item->object.parent_object_index == NONE)
	{
		object_reconnect_to_map(item_index, NULL);
		object_set_visibility(item_index, TRUE);
		object_attach_to_marker(unit_index, "left hand", item_index, "");
	}
	else
	{
		match_assert(THIS_FILE, 8389, item->object.parent_object_index==unit_index);
	}

	item_in_unit_inventory(item_index, NONE);
	object_detach(item_index);

	item->object.translational_velocity = *global_zero_vector3d;
	item->object.angular_velocity = *global_zero_vector3d;

	{
		real_vector3d item_velocity;

		seed_random_vector_in_cone3d(get_global_random_seed_address(), &unit->unit.aiming_vector, 0.0f, 22.5f * _pi / 180.0f, &item_velocity);
		scale_vector3d(&item_velocity, real_seed_random_range(get_global_random_seed_address(), 0.8f / TICKS_PER_SECOND, 1.2f / TICKS_PER_SECOND), &item_velocity);

		{
			real_vector3d unit_velocity;

			object_get_velocities(unit_index, &unit_velocity, NULL);
			add_vectors3d(&item_velocity, &unit_velocity, &item_velocity);
		}

		item->item.ignore_object_index = unit_index;
		item_accelerate(item_index, &item_velocity, FALSE);
	}

	{
		real_point3d camera_position;

		unit_get_camera_position(unit_index, &camera_position);

		if (!object_force_inside_bsp(item_index, &camera_position) && !game_engine_running())
		{
			object_delete(item_index);
		}
	}

	if (TEST_FLAG(unit->unit.flags, _unit_doesnt_drop_items_bit))
	{
		object_delete(item_index);
	}
}

static void unit_drop_grenades(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	short grenade_type;

	for (grenade_type = 0; grenade_type < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_type++)
	{
		struct game_globals_grenade *grenade = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, grenade_type, struct game_globals_grenade);

		while (unit->unit.grenade_counts[grenade_type] > 0)
		{
			struct object_placement_data data;
			long item_index;

			object_placement_data_new(&data, grenade->item.index, unit_index);
			item_index = object_new(&data);
			if (item_index != NONE)
			{
				object_disconnect_from_map(item_index);
				unit_drop_item(unit_index, item_index);
			}

			unit->unit.grenade_counts[grenade_type]--;
		}
	}
}

static void unit_drop_inventory_weapons(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	short weapon_index;

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		long weapon_object_index = unit->unit.weapon_object_indices[weapon_index];

		if (weapon_object_index != NONE && weapon_index != unit->unit.current_weapon_index)
		{
			struct object_datum *weapon = (struct object_datum *)object_get_and_verify_type(weapon_object_index, _object_mask_weapon);

			match_vassert(THIS_FILE, 8498, !TEST_FLAG(weapon->object.flags, _object_connected_to_map_bit),
				csprintf(temporary, "a %s tried to drop a %s which was connected to the map.", tag_get_name(unit->definition_index), tag_get_name(weapon->definition_index)));

			unit_drop_item(unit_index, weapon_object_index);

			if (weapon_index == unit->unit.desired_weapon_index)
			{
				unit->unit.desired_weapon_index = unit->unit.current_weapon_index;
			}
			unit->unit.weapon_object_indices[weapon_index] = NONE;

			if (!weapon_can_be_fired(weapon_object_index))
			{
				object_delete(weapon_object_index);
			}
		}
	}
}

void unit_handle_region_destroyed(long unit_index, short region_index, unsigned long region_damage_flags)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		unit_scream(unit_index, TEST_FLAG(region_damage_flags, 9) ? _unit_scream_destroyed_head : _unit_scream_destroyed_limb);
	}
}

static void unit_melee_sound(long unit_index, long damage_definition_index, short material_type)
{
	struct material_definition *material = scenario_material_definition_get(material_type);

	if (material->melee_hit_sound.index != NONE)
	{
		object_impulse_sound_new(unit_index, material->melee_hit_sound.index, NONE, global_origin3d, global_forward3d, 1.0f);
	}

	if (damage_definition_index != NONE)
	{
		struct damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_definition_index);

		if (damage_effect_definition->sound.index != NONE)
		{
			object_impulse_sound_new(unit_index, damage_effect_definition->sound.index, NONE, global_origin3d, global_forward3d, 1.0f);
		}
	}
}

static void unit_cause_continuous_melee_damage(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->unit.melee_attack_state == _unit_melee_attack_continuous &&
		unit->object.parent_object_index != NONE &&
		unit_definition->unit.melee_damage.index != NONE)
	{
		boolean collided = FALSE;
		real_point3d collision_point;
		real_plane3d collision_plane;
		struct collision_model_test_vector_result vector_result;
		struct damage_data damage_data;

		if (!unit->unit.melee_continuous_damage_effect_timer)
		{
			struct collision_model_instance instance;

			collision_log_begin_user(THIS_FILE, 8934, _collision_user_melee);

			if (collision_model_instance_new(&instance, unit->object.parent_object_index))
			{
				real_point3d origin;
				real_vector3d vector;

				object_get_origin(unit_index, &origin);
				scale_vector3d(&unit->object.forward, 0.2f, &vector);
				point_from_line3d(&origin, &vector, -0.5f, &origin);

				if (collision_model_test_vector(&instance, FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit), &origin, &vector, &vector_result))
				{
					point_from_line3d(&origin, &vector, vector_result.bsp_result.t, &collision_point);
					matrix4x3_transform_plane(&instance.matrices[vector_result.node_index], vector_result.bsp_result.plane, &collision_plane);
					if (TEST_FLAG(vector_result.bsp_result.plane_designator, LONG_BITS - 1))
					{
						plane3d_negate(&collision_plane, &collision_plane);
					}
					collided = TRUE;
				}
			}

			collision_log_end_user(THIS_FILE, 8958);
		}

		damage_data_new(&damage_data, unit_definition->unit.melee_damage.index);
		damage_data.owner_object_index = unit_index;
		damage_data.owner_team_index = unit->object.owner_team_index;
		damage_data.owner_player_index = unit->unit.player_index;
		damage_data.scale = 1.0f / 30.0f;

		if (collided)
		{
			damage_data.epicenter = collision_point;
			damage_data.origin = damage_data.epicenter;
			damage_data.direction = unit->object.forward;
			damage_data.flags |= 2;
			unit->unit.melee_continuous_damage_effect_timer = 10;
			object_cause_damage(&damage_data, unit->object.parent_object_index, vector_result.node_index, vector_result.region_index, vector_result.bsp_result.material_index, &collision_plane.n);
		}
		else
		{
			object_cause_damage(&damage_data, unit->object.parent_object_index, NONE, NONE, NONE, NULL);
		}

		unit->unit.melee_continuous_damage_effect_timer--;
	}
}

void unit_set_enterable_by_player(long unit_index, boolean enterable_by_player)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_not_enterable_by_player_bit, !enterable_by_player);
	}
}

void unit_set_emotion(long unit_index, short emotion_index)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		unit->unit.animation.emotion_index = (char)emotion_index;
		object_start_interpolation(unit_index, 6);
	}
}

void unit_aim_without_turning(long unit_index, boolean aim_without_turning)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_aim_without_turning_bit, aim_without_turning);
	}
}

short unit_get_custom_animation_time(long unit_index)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->unit.animation.state == _unit_state_user_animation)
		{
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit->object.animation.animation_graph_index);
			struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);

			return (short)MAX(animation->frame_count - unit->object.animation.frame_index - 2, 0);
		}
	}

	return 0;
}

boolean unit_is_playing_custom_animation(long unit_index)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		return unit->unit.animation.state == _unit_state_user_animation;
	}

	return FALSE;
}

boolean unit_start_user_animation(long unit_index, long animation_graph_index, char const *animation_name, boolean interpolate)
{
	if (unit_index != NONE && animation_graph_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, animation_graph_index);
		short animation_index = animation_graph_get_animation_by_name(animation_graph_index, animation_name);

		if (animation_index != NONE)
		{
			short permutation_index = animation_choose_random_permutation(animation_graph_index, animation_index);
			struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, permutation_index, struct animation);

			if (animation->type != _animation_overlay && animation->type == _animation_base)
			{
				if (unit->unit.animation.state == _unit_state_user_animation && unit->object.animation.animation_index != NONE)
				{
					struct animation *current_animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);

					if (current_animation->runtime_parent_animation_index == animation->runtime_parent_animation_index)
					{
						if (unit->object.animation.frame_index + 2 == current_animation->private_key_frame_index)
						{
							unit->object.animation.frame_index--;
							return FALSE;
						}
						if (unit->object.animation.frame_index < current_animation->private_key_frame_index)
						{
							return FALSE;
						}
					}
				}

				if (interpolate)
				{
					object_start_interpolation(unit_index, 6);
				}
				unit->unit.animation.state = _unit_state_user_animation;
				unit_set_animation(unit_index, animation_graph_index, permutation_index);
				unit->unit.animation.flags |= FLAG(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit);
				object_compute_node_matrices_recursive(unit_index);
				return TRUE;
			}
		}
		else
		{
			console_warning("the animation '%s' doesn't exist in the graph '%s'", animation_name, tag_get_name(animation_graph_index));
		}
	}

	return FALSE;
}

void unit_set_mouth_aperture(long unit_index, real aperture)
{
	struct unit_datum *unit = unit_get(unit_index);

	real *mouth_aperture = &unit->unit.mouth_aperture;

	*mouth_aperture += PIN(aperture - *mouth_aperture, -0.3f, 0.3f);
}

short unit_inventory_get_must_be_readied_weapon(long unit_index)
{
	short result = NONE;
	struct unit_datum *unit = unit_get(unit_index);
	short weapon_index;

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		long weapon_object_index = unit->unit.weapon_object_indices[weapon_index];

		if (weapon_object_index != NONE && weapon_must_be_readied(weapon_object_index))
		{
			result = weapon_index;
			break;
		}
	}

	return result;
}

boolean unit_has_weapon(long unit_index, long weapon_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;
	long inventory_index;

	for (inventory_index = 0; inventory_index < MAXIMUM_WEAPONS_PER_UNIT; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] == weapon_index)
		{
			result = TRUE;
			break;
		}
	}

	return result;
}

boolean unit_has_weapon_with_flag(long unit_index, long flag)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;
	long inventory_index;

	for (inventory_index = 0; inventory_index < MAXIMUM_WEAPONS_PER_UNIT; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE)
		{
			struct weapon_datum *weapon = weapon_get(unit->unit.weapon_object_indices[inventory_index]);

			if (TEST_FLAG(weapon->weapon.flags, flag))
			{
				result = TRUE;
				break;
			}
		}
	}

	return result;
}

void unit_start_running_blindly(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (!TEST_FLAG(unit->unit.flags, _unit_running_blindly_bit))
	{
		real_vector3d vector;
		real variance;

		SET_FLAG(unit->unit.flags, _unit_running_blindly_bit, TRUE);

		if (unit->unit.actor_index != NONE && actor_get_running_blind_vector(unit->unit.actor_index, &vector))
		{
			unit->unit.run_blindly_angle = 0.0f;
			variance = 0.43633232f;
		}
		else
		{
			real_euler_angles2d angles;

			euler_angles2d_from_vector3d(&angles, &unit->object.forward);
			if (angles.yaw > _pi)
			{
				angles.yaw -= 2.0f * _pi;
			}

			unit->unit.run_blindly_angle = angles.yaw;
			variance = 1.7453293f;
		}

		unit->unit.run_blindly_angle += real_random_range(-variance, variance);
	}
}

void unit_stop_running_blindly(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->unit.flags, _unit_running_blindly_bit, FALSE);
}

void unit_flame_to_death(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, struct game_globals_falling_damage);

	unit_stop_running_blindly(unit_index);
	SET_FLAG(unit->unit.flags, 7, FALSE);
	SET_FLAG(unit->object.damage_flags, 11, FALSE);

	if (falling_damage && falling_damage->flaming_death_damage.index != NONE)
	{
		struct unit_datum *attacker = (struct unit_datum *)object_try_and_get_and_verify_type(unit->unit.flaming_death_attacker_object_index, _object_mask_all);
		struct damage_data damage_data;

		damage_data_new(&damage_data, falling_damage->flaming_death_damage.index);
		if (attacker)
		{
			damage_data.owner_player_index = attacker->object.owner_player_index;
			damage_data.owner_object_index = attacker->object.owner_object_index == NONE ? unit->unit.flaming_death_attacker_object_index : attacker->object.owner_object_index;
			damage_data.owner_team_index = attacker->object.owner_team_index;
		}
		object_cause_damage(&damage_data, unit_index, NONE, NONE, NONE, NULL);
	}

	if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
#ifdef DEBUG
		error(2, "WARNING: %s tried to die from flaming to death but couldn't", tag_name_strip_path(tag_get_name(unit->definition_index)));
#endif
		SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit, TRUE);
	}
}

boolean unit_flying_through_air(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;

	if (unit->object.type == _object_type_biped)
	{
		result = biped_flying_through_air(unit_index);
	}

	return result;
}

static boolean unit_set_or_test_seat_and_weapon_label(long unit_index, char const *seat_label, char const *weapon_label, boolean set)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
	boolean result = FALSE;
	short seat_index;

	for (seat_index = 0; seat_index < animation_graph->unit_seats.count; seat_index++)
	{
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, seat_index, struct animation_graph_unit_seat);

		if (!seat_label || !_stricmp(seat_label, seat->label))
		{
			short weapon_class_index;

			for (weapon_class_index = 0; weapon_class_index < seat->weapon_classes.count; weapon_class_index++)
			{
				struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, weapon_class_index, struct animation_graph_weapon_class);
				short weapon_type_index;

				for (weapon_type_index = 0; weapon_type_index < weapon_class->weapon_types.count; weapon_type_index++)
				{
					struct animation_graph_weapon_type *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, weapon_type_index, struct animation_graph_weapon_type);

					if (!weapon_label ||
						(!csstrcmp(weapon_label, "unarmed") && !weapon_type->label[0]) ||
						!_stricmp(weapon_label, weapon_type->label))
					{
						if (set)
						{
							boolean has_vehicle_animations = 
								unit_animation_block_get(&seat->animations, 2) != NONE ||
								unit_animation_block_get(&seat->animations, 3) != NONE ||
								unit_animation_block_get(&seat->animations, 4) != NONE;
							short base_seat_index;

							if (unit->unit.animation.state != _unit_state_user_animation)
							{
								unit->unit.animation.state = NONE;
							}
							unit->unit.animation.seat_index = (char)seat_index;
							base_seat_index = seat_label_to_base_seat_index(seat_label);
							unit->unit.animation.base_seat_index = (char)base_seat_index;
							unit->unit.animation.weapon_index = (char)weapon_class_index;
							unit->unit.animation.weapon_type_index = (char)weapon_type_index;
							SET_FLAG(unit->unit.animation.flags, _unit_animation_showing_acceleration_bit, has_vehicle_animations);
						}
						result = TRUE;
						break;
					}
				}
			}
		}
	}

	return result;
}

void unit_adjust_projectile_ray(long unit_index, real_point3d *origin, real_vector3d *forward, real *inherited_velocity, boolean offset_origin, boolean offset_aim)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (offset_aim)
	{
		*forward = unit->unit.aiming_vector;
	}

	if (offset_origin)
	{
		real_point3d camera_position;
		real_vector3d camera_to_origin;

		unit_get_camera_position(unit_index, &camera_position);
		vector_from_points3d(&camera_position, origin, &camera_to_origin);
		point_from_line3d(&camera_position, forward, (dot_product3d(&camera_to_origin, forward)), origin);
	}

	{
		real_vector3d owner_velocity;

		object_get_velocities(unit_index, &owner_velocity, NULL);
		*inherited_velocity = dot_product3d(forward, &owner_velocity);
	}
}

static boolean unit_animation_set_state(long unit_index, short new_state)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
	struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);
	struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);
	struct animation_graph_weapon_type *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, unit->unit.animation.weapon_type_index, struct animation_graph_weapon_type);
	boolean state_none = unit->unit.animation.state == NONE;
	boolean interpolate = FALSE;
	boolean result = TRUE;
	short old_state = unit->unit.animation.state;
	short frame_count;

	if (state_none || new_state != old_state)
	{
		short class_animation_index = NONE;
		short seat_animation_index = NONE;
		short animation_index = NONE;

		if (unit->unit.animation.state == _unit_state_throw_grenade)
		{
			unit_throw_grenade_release(unit_index, TRUE);
		}

		switch (new_state)
		{
		case _unit_state_idle:
			class_animation_index = _unit_weapon_class_animation_idle;
			break;
		case _unit_state_gesture:
			class_animation_index = _unit_weapon_class_animation_gesture;
			break;
		case _unit_state_turn_left:
			class_animation_index = _unit_weapon_class_animation_turning_left;
			break;
		case _unit_state_turn_right:
			class_animation_index = _unit_weapon_class_animation_turning_right;
			break;
		case _unit_state_move_front:
			class_animation_index = _unit_weapon_class_animation_moving_front;
			break;
		case _unit_state_move_back:
			class_animation_index = _unit_weapon_class_animation_moving_back;
			break;
		case _unit_state_move_left:
			class_animation_index = _unit_weapon_class_animation_moving_left;
			break;
		case _unit_state_move_right:
			class_animation_index = _unit_weapon_class_animation_moving_right;
			break;
		case _unit_state_stunned_move_front:
			class_animation_index = _unit_weapon_class_animation_moving_wounded_front;
			break;
		case _unit_state_stunned_move_back:
			class_animation_index = _unit_weapon_class_animation_moving_wounded_back;
			break;
		case _unit_state_stunned_move_left:
			class_animation_index = _unit_weapon_class_animation_moving_wounded_left;
			break;
		case _unit_state_stunned_move_right:
			class_animation_index = _unit_weapon_class_animation_moving_wounded_right;
			break;
		case _unit_state_slide_front:
			class_animation_index = _unit_weapon_class_animation_sliding_front;
			break;
		case _unit_state_slide_back:
			class_animation_index = _unit_weapon_class_animation_sliding_back;
			break;
		case _unit_state_slide_left:
			class_animation_index = _unit_weapon_class_animation_sliding_left;
			break;
		case _unit_state_slide_right:
			class_animation_index = _unit_weapon_class_animation_sliding_right;
			break;
		case _unit_state_airborne:
			class_animation_index = _unit_weapon_class_animation_airborne;
			break;
		case _unit_state_land_soft:
			class_animation_index = _unit_weapon_class_animation_land_soft;
			break;
		case _unit_state_land_hard:
			class_animation_index = _unit_weapon_class_animation_land_hard;
			break;
		case _unit_state_throw_grenade:
			class_animation_index = _unit_weapon_class_animation_throw_grenade;
			break;
		case _unit_state_melee_attack:
			class_animation_index = _unit_weapon_class_animation_melee_attack;
			break;
		case _unit_state_melee_airborne:
			class_animation_index = _unit_weapon_class_animation_melee_airborne;
			break;
		case _unit_state_melee_continuous:
			class_animation_index = _unit_weapon_class_animation_melee_continuous;
			break;
		case _unit_state_resurrect_front:
			class_animation_index = _unit_weapon_class_animation_resurrect_front;
			break;
		case _unit_state_resurrect_back:
			class_animation_index = _unit_weapon_class_animation_resurrect_back;
			break;
		case _unit_state_feeding:
			class_animation_index = _unit_weapon_class_animation_feeding;
			break;
		case _unit_state_leap_start:
			class_animation_index = _unit_weapon_class_animation_leap_start;
			break;
		case _unit_state_leap_airborne:
			class_animation_index = _unit_weapon_class_animation_leap_airborne;
			break;
		case _unit_state_leap_melee:
			class_animation_index = _unit_weapon_class_animation_leap_melee;
			break;
		case _unit_state_flying_front:
			seat_animation_index = _unit_seat_animation_flying_front;
			break;
		case _unit_state_flying_back:
			seat_animation_index = _unit_seat_animation_flying_back;
			break;
		case _unit_state_flying_left:
			seat_animation_index = _unit_seat_animation_flying_left;
			break;
		case _unit_state_flying_right:
			seat_animation_index = _unit_seat_animation_flying_right;
			break;
		case _unit_state_dying_airborne:
			seat_animation_index = _unit_seat_animation_airborne_dead;
			break;
		case _unit_state_dying:
			seat_animation_index = _unit_seat_animation_landing_dead;
			break;
		case _unit_state_opening:
			seat_animation_index = _unit_seat_animation_opening;
			break;
		case _unit_state_closing:
			seat_animation_index = _unit_seat_animation_closing;
			break;
		case _unit_state_hovering:
			seat_animation_index = _unit_seat_animation_hovering;
			break;
				}

		if (class_animation_index != NONE)
		{
			animation_index = unit_animation_block_get(&weapon_class->animations, class_animation_index);
		}
		else if (seat_animation_index != NONE)
		{
			animation_index = unit_animation_block_get(&seat->animations, seat_animation_index);
		}

		if (debug_unit_animations && unit->object.type == _object_type_biped && animation_index == NONE)
		{
#ifdef DEBUG
			console_warning("MISSING: %s '%s %s %s'", tag_name_strip_path(unit_definition->object.animation_graph.name), seat->label,
				seat_animation_index == NONE ? weapon_class->label : animation_list_get_string(&unit_seat_animation_list, seat_animation_index),
				class_animation_index == NONE ? "" : animation_list_get_string(&weapon_class_animation_list, class_animation_index));
#endif
		}

		if (animation_index == NONE && !unit_animation_state_can_be_entered_without_animation(new_state))
		{
			return FALSE;
		}

		unit_set_animation(unit_index, unit_definition->object.animation_graph.index,
			animation_choose_random_permutation(unit_definition->object.animation_graph.index, animation_index));
		old_state = unit->unit.animation.state;
		frame_count = unit_animation_compute_interpolation_frame_count(old_state, new_state);
		interpolate = TRUE;
	}

	{
		short aiming_screen_index = unit_animation_state_get_aiming_screen_index(new_state);

		if (state_none || aiming_screen_index != unit_animation_state_get_aiming_screen_index(old_state))
		{
			unit->unit.animation.aiming_screen_index = animation_choose_random_permutation(unit_definition->object.animation_graph.index,
				unit_animation_block_get(&weapon_class->animations, aiming_screen_index));
			if (debug_unit_animations && unit->object.type == _object_type_biped &&
				unit->unit.animation.aiming_screen_index == NONE && aiming_screen_index != unit->unit.animation.aiming_screen_index)
			{
#ifdef DEBUG
				console_warning("MISSING: %s '%s %s %s'", tag_name_strip_path(unit_definition->object.animation_graph.name), seat->label, weapon_class->label,
					animation_list_get_string(&weapon_class_animation_list, aiming_screen_index));
#endif
			}

			interpolate = TRUE;
			frame_count = 6;

			if (state_none)
			{
				unit->unit.animation.looking_screen_index = animation_choose_random_permutation(unit_definition->object.animation_graph.index,
					unit_animation_block_get(&seat->animations, _unit_seat_animation_looking));
				if (debug_unit_animations && unit->object.type == _object_type_biped && unit->unit.animation.looking_screen_index == NONE)
				{
#ifdef DEBUG
					console_warning("MISSING: %s '%s %s'", tag_name_strip_path(unit_definition->object.animation_graph.name), seat->label,
						animation_list_get_string(&unit_seat_animation_list, _unit_seat_animation_looking));
#endif
				}
			}
		}
	}

	if (interpolate)
	{
		object_start_interpolation(unit_index, frame_count);
	}
	unit->unit.animation.state = (char)new_state;

	return result;
}

void unit_abort_animation(long unit_index)
{
	unit_animation_set_state(unit_index, _unit_state_idle);
}

long unit_inventory_get_weapon(long unit_index, short index)
{
	return unit_get_weapon(unit_get(unit_index), index);
}

void unit_set_actively_controlled(long unit_index, boolean actively_controlled)
{
	struct unit_datum *unit = unit_get(unit_index);
	short weapon_index;

	if (unit->unit.actor_index != NONE || unit->unit.swarm_actor_index != NONE || unit->unit.player_index != NONE)
	{
		actively_controlled = TRUE;
	}

	actively_controlled = !TEST_FLAG(unit->object.damage_flags, _object_dead_bit) && actively_controlled;
	SET_FLAG(unit->unit.flags, _unit_actively_controlled_bit, actively_controlled);
	SET_FLAG(unit->unit.flags, _unit_controllable_bit, actively_controlled);

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		if (unit->unit.weapon_object_indices[weapon_index] != NONE)
		{
			item_in_unit_inventory(unit->unit.weapon_object_indices[weapon_index], unit_index);
		}
	}

	unit_update_driver_and_gunner(unit_index);
}

void unit_open(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_animation_set_state(unit_index, _unit_state_opening);
	}
}

void unit_close(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_animation_set_state(unit_index, _unit_state_closing);
	}
}

boolean unit_overcharged(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	long weapon_index = unit_inventory_get_weapon(unit_index, unit->unit.current_weapon_index);

	if (weapon_index != NONE)
	{
		return weapon_overcharged(weapon_index);
	}

	return FALSE;
}

boolean unit_set_seat(long unit_index, char const *name)
{
	boolean result = FALSE;

	if (unit_set_or_test_seat_and_weapon_label(unit_index, name, NULL, TRUE))
	{
		result = TRUE;
	}

	return result;
}

void units_set_desired_flashlight_state(long object_list_index, boolean state)
{
	long object_list_reference_index;
	long unit_index;

	for (unit_index = object_list_get_first(object_list_index, &object_list_reference_index);
		unit_index != NONE;
		unit_index = object_list_get_next(object_list_index, &object_list_reference_index))
	{
		if (unit_try_and_get(unit_index))
		{
			unit_set_desired_flashlight_state(unit_index, state);
		}
	}
}

static char const *unit_get_seat_label(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		struct unit_datum *parent = unit_get(unit->object.parent_object_index);
		struct unit_definition *parent_definition = unit_definition_get(parent->definition_index);
		struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

		return seat->label;
	}

	return base_seat_label_get(unit->unit.animation.base_seat_index);
}

void unit_drop_current_equipment(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.equipment_object_index != NONE)
	{
		unit_drop_item(unit_index, unit->unit.equipment_object_index);
		unit->unit.equipment_object_index = NONE;
	}
}

boolean unit_can_use_weapon(long unit_index, long weapon_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct object_datum *weapon = (struct object_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
	char const *seat_label = unit_get_seat_label(unit_index);
	char const *weapon_label = weapon_get_label(weapon_index);
	boolean result = unit_set_or_test_seat_and_weapon_label(unit_index, seat_label, weapon_label, FALSE);

	if (result)
	{
		result = game_engine_allow_pick_up(unit_index, weapon_index);
	}

	return result;
}

boolean unit_approve_weapon_swap(long unit_index, long new_weapon_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct object_datum *new_weapon = (struct object_datum *)object_get_and_verify_type(new_weapon_index, _object_mask_weapon);
	struct weapon_definition *weapon_definition = weapon_definition_get(new_weapon->definition_index);
	long current_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
	boolean result = TRUE;

	if (current_weapon_index != NONE)
	{
		short weapon_index;

		for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
		{
			if (unit->unit.weapon_object_indices[weapon_index] != NONE)
			{
				struct weapon_datum *weapon = weapon_get(unit->unit.weapon_object_indices[weapon_index]);

				if (new_weapon->definition_index == weapon->definition_index)
				{
					if (weapon_index != unit->unit.current_weapon_index ||
						!(weapon->weapon.age > 0.0f) ||
						!(((struct weapon_datum *)new_weapon)->weapon.age < weapon->weapon.age))
					{
						result = FALSE;
					}
				}
			}
		}
	}
	else
	{
		result = FALSE;
	}

	return result;
}

static short unit_weapon_next_index(long unit_index, short current_index, short delta)
{
	struct unit_datum *unit = unit_get(unit_index);
	short next_index = NONE;
	short inventory_index;

	if (current_index == NONE)
	{
		current_index = 0;
	}
	else
	{
		match_assert(THIS_FILE, 7744, current_index>=0 && current_index<MAXIMUM_WEAPONS_PER_UNIT);
	}

	inventory_index = current_index;
	do
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE && unit_can_use_weapon(unit_index, unit->unit.weapon_object_indices[inventory_index]))
		{
			if (delta != 0 || next_index == NONE || unit->unit.weapon_last_used_at_game_time[next_index] < unit->unit.weapon_last_used_at_game_time[inventory_index])
			{
				next_index = inventory_index;
			}

			if (weapon_must_be_readied(unit->unit.weapon_object_indices[inventory_index]) || inventory_index != current_index)
			{
				break;
			}
		}

		if (delta < 0)
		{
			inventory_index = (inventory_index == 0) ? MAXIMUM_WEAPONS_PER_UNIT - 1 : inventory_index - 1;
		}
		else
		{
			inventory_index = (inventory_index == MAXIMUM_WEAPONS_PER_UNIT - 1) ? 0 : inventory_index + 1;
		}
	} while (inventory_index != current_index);

	return next_index;
}

boolean unit_drop_current_weapon(long unit_index, boolean force)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
	short next_index = unit_weapon_next_index(unit_index, unit->unit.current_weapon_index, 1);
	boolean result = FALSE;

	if (weapon_index != NONE && (next_index != unit->unit.current_weapon_index || force))
	{
		struct object_datum *weapon = (struct object_datum *)object_get_and_verify_type(weapon_index, _object_mask_all);

		if (!TEST_FLAG(weapon->object.flags, _object_hidden_bit) && weapon_put_away(weapon_index, force))
		{
			first_person_weapon_message_from_unit(unit_index, 13);
			unit_drop_item(unit_index, weapon_index);
			unit->unit.weapon_object_indices[unit->unit.current_weapon_index] = NONE;
			unit->unit.current_weapon_index = NONE;
			unit->unit.desired_weapon_index = unit_weapon_next_index(unit_index, NONE, 0);

			if (!weapon_can_be_fired(weapon_index))
			{
				object_delete(weapon_index);
			}
			result = TRUE;
		}
	}

	return result;
}

static char const *unit_get_current_weapon_label(long unit_index)
{
	long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);

	return weapon_index == NONE ? "unarmed" : weapon_get_label(weapon_index);
}

void scripting_set_magic_base_seat(char const *seat_label)
{
	magic_base_animation_seat_index = seat_label_to_base_seat_index(seat_label);
}

void unit_scripting_set_seat(long unit_index, char const *seat_label)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		unit->unit.magic_seat_index = (char)seat_label_to_base_seat_index(seat_label);
	}
}

void unit_handle_deleted_object(long unit_index, long deleted_object_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	short weapon_index;

	if (unit->unit.grenade_object_index == deleted_object_index)
	{
		unit->unit.grenade_object_index = NONE;
	}
	if (unit->unit.driver_object_index == deleted_object_index)
	{
		unit->unit.driver_object_index = NONE;
	}
	if (unit->unit.gunner_object_index == deleted_object_index)
	{
		unit->unit.gunner_object_index = NONE;
	}

	for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
	{
		if (unit->unit.weapon_object_indices[weapon_index] == deleted_object_index)
		{
			unit->unit.weapon_object_indices[weapon_index] = NONE;
			if (weapon_index == unit->unit.desired_weapon_index)
			{
				unit->unit.desired_weapon_index = NONE;
			}
			if (weapon_index == unit->unit.current_weapon_index)
			{
				unit->unit.current_weapon_index = NONE;
			}
		}
	}

	if (unit->unit.current_weapon_index == NONE)
	{
		unit->unit.desired_weapon_index = unit_weapon_next_index(unit_index, NONE, 0);
	}
	if (unit->unit.equipment_object_index == deleted_object_index)
	{
		unit->unit.equipment_object_index = NONE;
	}
	if (unit->unit.delayed_damage_attacker_object_index == deleted_object_index)
	{
		unit->unit.delayed_damage_attacker_object_index = NONE;
	}
}

void unit_cause_melee_damage(long unit_index, boolean silent, long target_object_index, short target_node_index, short target_region_index, short target_material_index, real_vector3d const *target_object_normal)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit_definition->unit.melee_damage.index != NONE)
	{
		real_point3d melee_origin;

		{
			struct object_marker marker;

			if (object_get_marker_by_name(unit_index, "melee", &marker, 1) == 1)
			{
				struct collision_result collision;

				melee_origin = marker.matrix.position;

				collision_log_begin_user(THIS_FILE, 8633, _collision_user_bipeds);
				if (collision_test_line(_collision_test_for_projectiles_flags, &unit->object.bounding_sphere_center, &melee_origin, NONE, &collision))
				{
					melee_origin = unit->object.bounding_sphere_center;
				}
				collision_log_end_user(THIS_FILE, 8641);
			}
			else
			{
				melee_origin = unit->object.bounding_sphere_center;
			}
		}

		{
			long damage_definition_index = unit_definition->unit.melee_damage.index;
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
			struct damage_data damage_data;

			if (weapon_index != NONE)
			{
				struct weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);

				if (TEST_FLAG(weapon_definition->weapon.flags, 15))
				{
					damage_definition_index = weapon_definition->weapon.melee_attack_damage.index;
				}
			}

			damage_data_new(&damage_data, damage_definition_index);
			damage_data.location = unit->object.location;
			damage_data.owner_object_index = unit_index;
			damage_data.owner_team_index = unit->object.owner_team_index;
			damage_data.owner_player_index = unit->unit.player_index;
			damage_data.origin = melee_origin;
			damage_data.epicenter = unit->object.bounding_sphere_center;

			if (target_object_index == NONE)
			{
				area_of_effect_cause_damage(&damage_data, NONE);
			}
			else
			{
				object_cause_damage(&damage_data, target_object_index, target_node_index, target_region_index, target_material_index, target_object_normal);
			}

			if (!silent && damage_data.material_type != NONE)
			{
				unit_melee_sound(unit_index, damage_definition_index, damage_data.material_type);
			}
		}
	}

	unit->unit.melee_attack_state = _unit_melee_attack_none;
}

void unit_cause_player_melee_damage(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	long target_object_index = NONE;
	short target_object_type;
	real target_t;
	short target_material_type = NONE;
	short target_breakable_surface_index = NONE;
	long target_surface_index;
	long damage_definition_index = NONE;
	long damage_response_definition_index = NONE;
	real_point3d head_position;

	unit_get_head_position(unit_index, &head_position);

	collision_log_begin_user(THIS_FILE, 8722, _collision_user_melee);

	{
		real_vector3d x_axis;
		real_vector3d y_axis;
		short dx;
		short dy;

		normalize3d(perpendicular3d(&unit->unit.aiming_vector, &x_axis));
		cross_product3d(&unit->unit.aiming_vector, &x_axis, &y_axis);

		for (dx = -2; dx <= 2; dx++)
		{
			for (dy = -2; dy <= 2; dy++)
			{
				struct collision_result collision;
				real_vector3d vector;

				set_real_vector3d(&vector, (y_axis.i * dy + x_axis.i * dx) * 0.1f + unit->unit.aiming_vector.i * 0.8f, (y_axis.j * dy + x_axis.j * dx) * 0.1f + unit->unit.aiming_vector.j * 0.8f, (y_axis.k * dy + x_axis.k * dx) * 0.1f + unit->unit.aiming_vector.k * 0.8f);

				if (collision_test_vector(_collision_test_for_projectiles_flags, &head_position, &vector, unit_index, &collision))
				{
					switch (collision.type)
					{
					case _collision_result_structure:
						if (target_object_index == NONE)
						{
							target_material_type = collision.material_type;
							if (TEST_FLAG(collision.flags, 3))
							{
								target_breakable_surface_index = collision.breakable_surface_index;
								target_surface_index = collision.surface_index;
							}
						}
						break;

					case _collision_result_object:
						{
							long object_index = collision.object_index;
							struct unit_datum *object = (struct unit_datum *)object_get_and_verify_type(object_index, _object_mask_all);

							if (object->object.type != _object_type_weapon && object->object.parent_object_index != NONE)
							{
								object_index = object->object.parent_object_index;
								object = (struct unit_datum *)object_get_and_verify_type(object_index, _object_mask_all);
							}

							if (target_object_index == NONE ||
								(object->object.type == _object_type_biped && target_object_type == _object_type_biped && target_t > collision.t) ||
								(object->object.type == _object_type_biped && target_object_type != _object_type_biped))
							{
								target_object_index = object_index;
								target_object_type = object->object.type;
								target_material_type = collision.material_type;
								target_t = collision.t;
							}
						}
						break;
					}
				}
			}
		}
	}

	collision_log_end_user(THIS_FILE, 8790);

	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			struct weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);

			damage_definition_index = weapon_definition->weapon.melee_attack_damage.index;
			damage_response_definition_index = weapon_definition->weapon.melee_attack_response.index;
		}
	}

	if (damage_definition_index == NONE)
	{
		damage_definition_index = unit_definition->unit.melee_damage.index;
	}

	if (target_object_index != NONE)
	{
		struct unit_datum *target = (struct unit_datum *)object_get_and_verify_type(target_object_index, _object_mask_all);

		if (target->object.type == _object_type_vehicle)
		{
			struct _object_definition *object_definition = (struct _object_definition *)tag_get('obje', target->definition_index);
			real_vector3d acceleration;

			scale_vector3d(&unit->unit.aiming_vector, object_definition->acceleration_scale * 0.035f, &acceleration);
			vehicle_accelerate(target_object_index, &acceleration);
		}
	}

	if (damage_definition_index != NONE)
	{
		struct damage_data damage_data;

		damage_data_new(&damage_data, damage_definition_index);
		damage_data.flags |= 1;
		damage_data.location = unit->object.location;
		damage_data.owner_object_index = unit_index;
		damage_data.owner_team_index = unit->object.owner_team_index;
		damage_data.owner_player_index = unit->unit.player_index;
		damage_data.origin = head_position;
		damage_data.epicenter = unit->object.bounding_sphere_center;
		damage_data.direction = unit->unit.aiming_vector;
		damage_data.material_type = (short)target_material_type;

		if (target_object_index == NONE)
		{
			if (target_breakable_surface_index != NONE)
			{
				breakable_surface_damage(target_breakable_surface_index, &damage_data, target_surface_index);
			}
		}
		else
		{
			struct game_globals_player_information *player_information;

			if (((struct unit_datum *)object_get_and_verify_type(target_object_index, _object_mask_all))->object.type == _object_type_machine)
			{
				machine_try_to_open_with_damage(target_object_index);
			}

			player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information);
			if (player_information->run_forward_speed > 0.0f)
			{
				damage_data.scale = dot_product3d(&unit->object.forward, &unit->object.translational_velocity) * 30.0f / player_information->run_forward_speed;
				damage_data.scale = PIN(damage_data.scale, 0.0f, 1.0f);
			}

			if (unit->object.type == _object_type_biped && biped_get(unit_index)->biped.airborne_ticks > 15)
			{
				damage_data.scale = 1.5f;
			}

			if (((struct unit_datum *)object_get_and_verify_type(target_object_index, _object_mask_all))->object.type == _object_type_biped)
			{
				object_cause_damage(&damage_data, target_object_index, NONE, NONE, NONE, NULL);
			}
		}
	}

	if ((short)target_material_type != NONE)
	{
		unit_melee_sound(unit_index, damage_definition_index, (short)target_material_type);

		if (damage_response_definition_index != NONE)
		{
			struct damage_data damage_data;

			damage_data_new(&damage_data, damage_response_definition_index);
			damage_data.flags |= 8;
			negate_vector3d(&unit->unit.aiming_vector, &damage_data.direction);
			damage_data.epicenter = unit->object.bounding_sphere_center;
			damage_data.origin = unit->object.bounding_sphere_center;
			object_cause_damage(&damage_data, unit_index, NONE, NONE, NONE, NULL);
		}
	}

	unit->unit.melee_attack_state = _unit_melee_attack_none;
}

void unit_stop_custom_animation(long unit_index)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->unit.animation.state == _unit_state_user_animation)
		{
			unit_animation_set_state(unit_index, _unit_state_idle);
		}
	}
}

boolean unit_custom_animation_at_frame(long unit_index, long animation_graph_index, char const *animation_name, boolean interpolate, short frame_index)
{
	boolean result = FALSE;

	if (unit_start_user_animation(unit_index, animation_graph_index, animation_name, interpolate))
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit->object.animation.animation_graph_index);
		struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);

		if (frame_index >= 0 && frame_index < animation->frame_count)
		{
			unit->object.animation.frame_index = frame_index;
			result = TRUE;
		}
	}

	return result;
}

static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index == NONE)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 9346, alignment_vector);

		set_real_vector3d(&unit->object.forward, alignment_vector->i, alignment_vector->j, 0.0f);
		unit->object.up = *global_up3d;

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 9350, &unit->object.forward, &unit->object.up);
	}
}

void unit_start_flaming_to_death(long unit_index, long attacker_object_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	unit_drop_current_weapon(unit_index, TRUE);
	SET_FLAG(unit->unit.flags, 7, TRUE);
	SET_FLAG(unit->object.damage_flags, _object_dead_bit, FALSE);
	SET_FLAG(unit->object.damage_flags, 11, TRUE);

	if (!unit->unit.flaming_death_delay)
	{
		short ticks = seed_random_range(get_global_random_seed_address(), 60, 150);

		unit->unit.flaming_death_delay = (byte)PIN(ticks, 1, 255);
		unit->unit.flaming_death_attacker_object_index = attacker_object_index;
		unit_start_running_blindly(unit_index);
	}
}

static void unit_running_blind(long unit_index, real_vector3d *run_vector)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean actor_controlled = FALSE;

	if (unit->unit.actor_index != NONE && actor_get_running_blind_vector(unit->unit.actor_index, run_vector))
	{
		actor_controlled = TRUE;
	}
	else
	{
		*run_vector = *global_forward3d;
	}

	match_assert_valid_real_normal3d(THIS_FILE, 9534, run_vector);

	{
		real angular_acceleration;
		real positive_angle_allowed = 1.0f;
		real negative_angle_allowed = 1.0f;

		if (actor_controlled)
		{
			real positive_distance = MAXIMUM_RUN_BLINDLY_ANGLE - unit->unit.run_blindly_angle;
			real negative_distance = MAXIMUM_RUN_BLINDLY_ANGLE + unit->unit.run_blindly_angle;

			positive_angle_allowed = MIN(positive_angle_allowed, positive_distance / (MAXIMUM_RUN_BLINDLY_ANGLE * RUN_BLINDLY_BOUNDS_FRACTION));
			negative_angle_allowed = MIN(negative_angle_allowed, negative_distance / (MAXIMUM_RUN_BLINDLY_ANGLE * RUN_BLINDLY_BOUNDS_FRACTION));
		}

		{
			real positive_distance = MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY - unit->unit.run_blindly_angle_delta;
			real negative_distance = MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY + unit->unit.run_blindly_angle_delta;

			positive_angle_allowed = MIN(positive_angle_allowed, positive_distance / (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY * RUN_BLINDLY_BOUNDS_FRACTION));
			negative_angle_allowed = MIN(negative_angle_allowed, negative_distance / (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY * RUN_BLINDLY_BOUNDS_FRACTION));
		}

		if (positive_angle_allowed < negative_angle_allowed)
		{
			if (positive_angle_allowed < -1.0f)
			{
				angular_acceleration = -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION;
			}
			else
			{
				angular_acceleration = real_seed_random_range(get_global_random_seed_address(), -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION,
					MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION * MIN(1.0f, positive_angle_allowed));
			}
		}
		else
		{
			if (negative_angle_allowed < -1.0f)
			{
				angular_acceleration = MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION;
			}
			else
			{
				angular_acceleration = real_seed_random_range(get_global_random_seed_address(),
					-MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION * MIN(1.0f, negative_angle_allowed), MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION);
			}
		}

		unit->unit.run_blindly_angle_delta += angular_acceleration;
		unit->unit.run_blindly_angle += unit->unit.run_blindly_angle_delta;

		if (unit->unit.run_blindly_angle < -_pi)
		{
			unit->unit.run_blindly_angle += 2.0f * _pi;
		}
		else if (unit->unit.run_blindly_angle > _pi)
		{
			unit->unit.run_blindly_angle -= 2.0f * _pi;
		}

		rotate_vector_about_axis(run_vector, global_up3d, (real)sin(unit->unit.run_blindly_angle), (real)cos(unit->unit.run_blindly_angle));
	}

	match_assert_valid_real_normal3d(THIS_FILE, 9605, run_vector);
}

boolean unit_has_animation_to_enter_seat(long unit_index, long target_unit_index, short seat_index)
{
	struct unit_datum *target = unit_get(target_unit_index);
	struct unit_definition *target_definition = unit_definition_get(target->definition_index);

	boolean result = FALSE;

	if (seat_index >= 0 && seat_index < target_definition->unit.seats.count)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->object.type == _object_type_vehicle)
		{
			result = TRUE;
		}
		else
		{
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&target_definition->unit.seats, seat_index, struct unit_seat);

			if (unit_set_or_test_seat_and_weapon_label(unit_index, seat->label, NULL, FALSE))
			{
				result = TRUE;
			}
		}
	}

	return result;
}

void unit_unzoom(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (local_player_index_from_unit_index(unit_index) != NONE &&
		unit->unit.current_zoom_level != NONE)
	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			struct weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);

			if (weapon_definition->weapon.zoom_out_sound.index != NONE)
			{
				unspatialized_impulse_sound_new(weapon_definition->weapon.zoom_out_sound.index, 1.0f);
			}
		}
	}

	unit->unit.current_zoom_level = NONE;
	unit->unit.desired_zoom_level = NONE;
	unit->unit.integrated_night_vision_power = 0.0f;
	player_control_unzoom(unit_index);
}

real unit_get_zoom_magnification(long unit_index, short zoom_level)
{
	real magnification = 1.0f;
	struct unit_datum *unit = unit_get(unit_index);
	long weapon_index = unit_inventory_get_weapon(unit_index, unit->unit.current_weapon_index);

	if (weapon_index != NONE)
	{
		magnification = weapon_get_zoom_magnification(weapon_index, zoom_level);
	}

	return magnification;
}

static boolean unit_integrated_night_vision_is_active(long unit_index)
{
	boolean result = FALSE;
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.current_zoom_level != NONE)
	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			struct weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);

			if (TEST_FLAG(weapon_definition->weapon.flags, _weapon_enables_unit_integrated_night_vision_bit))
			{
				result = TRUE;
			}
		}
	}

	return result;
}

boolean unit_melee_attack_begin(long unit_index, boolean continuous, real_vector2d const *alignment_vector)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	boolean result = FALSE;

	if (!unit_animation_busy(&unit->unit.animation))
	{
		boolean airborne = FALSE;
		short state;

		if (unit->object.type == _object_type_biped)
		{
			struct biped_datum *biped = (struct biped_datum *)unit;

			airborne = TEST_FLAG(biped->biped.flags, _biped_airborne_bit);
		}

		if (continuous)
		{
			state = _unit_state_melee_continuous;
		}
		else if (unit->unit.animation.state == _unit_state_leap_airborne)
		{
			state = _unit_state_leap_melee;
		}
		else
		{
			state = airborne ? _unit_state_melee_airborne : _unit_state_melee_attack;
		}

		if (unit_animation_set_state(unit_index, state) || continuous)
		{
			if (TEST_FLAG(unit_definition->unit.flags, _unit_melee_attack_is_fatal_bit))
			{
				unit->unit.animation.state = _unit_state_dying;
			}

			if (alignment_vector)
			{
				unit_align_facing(unit_index, alignment_vector);
			}

			if (continuous)
			{
				unit->unit.melee_attack_state = _unit_melee_attack_continuous;
				unit->unit.melee_continuous_damage_effect_timer = 0;
			}
			else
			{
				unit->unit.melee_attack_state = _unit_melee_attack_starting;
			}
			result = TRUE;
		}
	}

	return result;
}

boolean unit_leap_begin(long unit_index, real_vector2d const *alignment_vector)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;

	if (!unit_animation_busy(&unit->unit.animation))
	{
		boolean airborne = FALSE;

		if (unit->object.type == _object_type_biped)
		{
			struct biped_datum *biped = (struct biped_datum *)unit;

			airborne = TEST_FLAG(biped->biped.flags, _biped_airborne_bit);
		}

		if (!airborne && unit_animation_set_state(unit_index, _unit_state_leap_start))
		{
			if (alignment_vector)
			{
				unit_align_facing(unit_index, alignment_vector);
			}
			result = TRUE;
		}
	}

	return result;
}

boolean unit_unsuspecting(long unit_index, real_point3d const *attacker_position)
{
	struct unit_datum *unit = unit_try_and_get(unit_index);

	if (unit && unit->object.type == _object_type_biped)
	{
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

		if (!TEST_FLAG(unit_definition->unit.flags, _unit_never_unsuspecting_bit))
		{
			real_vector3d vector;

			vector_from_points3d(attacker_position, &unit->object.bounding_sphere_center, &vector);
			if (dot_product3d(&vector, &unit->unit.looking_vector) > 0.0f ||
				!csstrcmp(base_seat_label_get(_unit_base_seat_asleep), unit_get_seat_label(unit_index)))
			{
				return TRUE;
			}
		}
	}

	return FALSE;
}

boolean unit_add_weapon_to_inventory(long unit_index, long weapon_index, short mode)
{
	struct object_datum *weapon = (struct object_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;

	if (TEST_FLAG(weapon->object.flags, _object_connected_to_map_bit) &&
		weapon->object.parent_object_index == NONE &&
		unit_can_use_weapon(unit_index, weapon_index) &&
		game_engine_picking_up(unit_index, weapon_index))
	{
		short inventory_index;

		if (mode == 2)
		{
			unit_delete_all_weapons(unit_index);
		}

		inventory_index = unit_first_free_weapon_index(unit_index);
		if (inventory_index != NONE)
		{
			object_disconnect_from_map(weapon_index);
			object_set_visibility(weapon_index, FALSE);
			item_in_unit_inventory(weapon_index, unit_index);
			unit->unit.weapon_object_indices[inventory_index] = weapon_index;
			unit->unit.weapon_last_used_at_game_time[inventory_index] = 0;

			switch (mode)
			{
			case 0:
				unit->unit.desired_weapon_index = unit_weapon_next_index(unit_index, unit->unit.current_weapon_index, 0);
				break;
			case 1:
				if (!TEST_FLAG(unit->unit.control_flags, 11))
				{
					player_control_set_desired_weapon(unit_index, inventory_index);
				}
			case 2:
				unit->unit.desired_weapon_index = inventory_index;
				break;
			}

			result = TRUE;
		}
	}

	return result;
}

static void unit_ready_desired_weapon(long unit_index, boolean immediately)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	long desired_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.desired_weapon_index);
	long current_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);

	if (current_weapon_index != NONE && weapon_put_away(current_weapon_index, immediately))
	{
		object_detach(current_weapon_index);
		object_disconnect_from_map(current_weapon_index);
		object_activate(current_weapon_index);
		object_set_visibility(current_weapon_index, FALSE);
		item_in_unit_inventory(current_weapon_index, unit_index);
		unit->unit.current_weapon_index = NONE;
	}

	if (unit->unit.current_weapon_index == NONE)
	{
		if (desired_weapon_index != NONE)
		{
			unit_set_or_test_seat_and_weapon_label(unit_index, unit_get_seat_label(unit_index), weapon_get_label(desired_weapon_index), TRUE);

			{
				struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
				struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);
				struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);

				object_reconnect_to_map(desired_weapon_index, NULL);
				object_set_visibility(desired_weapon_index, TRUE);
				object_attach_to_marker(unit_index, weapon_class->hand_marker_name, desired_weapon_index, weapon_class->grip_marker_name);
				unit->unit.current_weapon_index = unit->unit.desired_weapon_index;
				if (unit->unit.current_weapon_index != NONE)
				{
					unit->unit.weapon_last_used_at_game_time[unit->unit.current_weapon_index] = game_time_get();
				}
				weapon_ready(desired_weapon_index);
			}
		}
		else
		{
			unit_set_or_test_seat_and_weapon_label(unit_index, unit_get_seat_label(unit_index), "unarmed", TRUE);
			unit->unit.current_weapon_index = NONE;
		}

		unit_unzoom(unit_index);
	}
}

boolean unit_start_animation_impulse(long unit_index, short animation_impulse, real_vector2d const *alignment_vector)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;

	if (unit_can_play_animation_impulse(unit_index, animation_impulse))
	{
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
		struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);
		struct animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, unit->unit.animation.weapon_index, struct animation_graph_weapon_class);
		short frame_count;
		short class_animation_index = unit_animation_impulse_get_index(animation_impulse, &frame_count);
		short animation_index = (class_animation_index >= 0 && class_animation_index < weapon_class->animations.count) ? ((short *)weapon_class->animations.address)[class_animation_index] : NONE;

		if (animation_index != NONE)
		{
			object_start_interpolation(unit_index, frame_count);
			unit_set_animation(unit_index, unit_definition->object.animation_graph.index,
				animation_choose_random_permutation(unit_definition->object.animation_graph.index, animation_index));
			unit->unit.animation.flags |= FLAG(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit);
			unit->unit.animation.state = _unit_state_ai_impulse;

			if (alignment_vector && unit->object.type == _object_type_biped && unit->object.parent_object_index == NONE)
			{
				unit_align_facing(unit_index, alignment_vector);
			}
			result = TRUE;
		}
	}

	return result;
}

short unit_inventory_next_weapon(long unit_index, short current_index, short delta)
{
	return unit_weapon_next_index(unit_index, current_index, delta);
}

boolean unit_throw_grenade_begin(long unit_index, real_vector2d const *alignment_vector)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
	boolean result = FALSE;

	if (unit_get_grenade_count(unit_index, unit_get_current_grenade_type(unit_index)) > 0 &&
		!unit_animation_busy(&unit->unit.animation) &&
		!weapon_prevents_grenade_throwing(weapon_index))
	{
		if (weapon_index != NONE)
		{
			weapon_stop_reload(weapon_index);
		}
		biped_stop_melee_attack(unit_index);
		unit->unit.animation.action = _unit_action_none;
		unit->unit.animation.action_animation.index = NONE;

		if (unit_animation_set_state(unit_index, _unit_state_throw_grenade))
		{
			struct game_globals_grenade *grenade;

			unit->unit.grenade_throw_state = 1;
			unit->unit.grenade_throw_ticks = 0;

			{
				struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, unit->object.animation.animation_index, struct animation);

				unit->unit.grenade_throw_full_power_ticks = animation->private_key_frame_index - unit->object.animation.frame_index + 1;
			}

			if (alignment_vector)
			{
				unit_align_facing(unit_index, alignment_vector);
			}
			else
			{
				real_vector2d facing;

				facing.i = unit->unit.aiming_vector.i;
				facing.j = unit->unit.aiming_vector.j;
				if (normalize2d(&facing) > 0.0f)
				{
					unit_align_facing(unit_index, &facing);
				}
			}

			first_person_weapon_message_from_unit(unit_index, 17);
			player_control_unzoom(unit_index);

			grenade = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, unit->unit.current_grenade_index, struct game_globals_grenade);
			if (grenade->throwing_effect.index != NONE)
			{
				effect_new_from_object(grenade->throwing_effect.index, unit_index, unit_index, NONE, 0.0f, 0.0f, NULL, NULL);
			}
			result = TRUE;
		}
	}

	return result;
}

void scripting_magic_melee_attack(void)
{
	unit_melee_attack_begin(player_get(0)->unit_index, FALSE, NULL);
}

void unit_impact_melee_damage(long unit_index, long impact_object_index, short impact_node_index, short impact_region_index, short impact_material_index, real_point3d const *impact_point, real_vector3d const *impact_normal, struct location const *impact_location)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	struct unit_datum *impact_object = (struct unit_datum *)object_get_and_verify_type(impact_object_index, _object_mask_all);

	if (TEST_FLAG(unit_definition->unit.flags, _unit_impact_melee_die_on_shield_bit) &&
		impact_object->object.type == _object_type_biped &&
		impact_object->object.shield_vitality > 0.0f &&
		TEST_FLAG(unit_definition_get(impact_object->definition_index)->unit.flags, 22))
	{
		unit_cause_melee_damage(unit_index, TRUE, impact_object_index, impact_node_index, impact_region_index, impact_material_index, impact_normal);
		object_deplete_body(unit_index);
		object_delete(unit_index);
	}
	else if (TEST_FLAG(unit_definition->unit.flags, _unit_impact_melee_attaches_bit))
	{
		if (TEST_FLAG(_object_mask_unit, impact_object->object.type) && !TEST_FLAG(impact_object->object.damage_flags, _object_dead_bit))
		{
			long parent_object_index = impact_object->object.parent_object_index;
			boolean attach = TRUE;

			while (parent_object_index != NONE)
			{
				struct unit_datum *parent_object = (struct unit_datum *)object_get_and_verify_type(parent_object_index, _object_mask_all);

				if (parent_object_index == unit_index || parent_object->object.type != _object_type_vehicle)
				{
					attach = FALSE;
					break;
				}
				parent_object_index = parent_object->object.parent_object_index;
			}

			if (attach)
			{
				real_vector3d left;

				unit->object.translational_velocity = *global_zero_vector3d;
				unit->object.angular_velocity = *global_zero_vector3d;
				unit->object.forward = *impact_normal;
				negate_vector3d(&unit->object.forward, &unit->object.forward);

				cross_product3d(&unit->object.up, &unit->object.forward, &left);
				if (normalize3d(&left) == 0.0f)
				{
					cross_product3d(global_up3d, &unit->object.forward, &left);
					if (normalize3d(&left) == 0.0f)
					{
						left = *global_forward3d;
					}
				}
				cross_product3d(&unit->object.forward, &left, &unit->object.up);

				object_translate(unit_index, impact_point, impact_location);
				object_attach_to_node(impact_object_index, unit_index, impact_node_index);
				SET_FLAG(unit->object.flags, _object_at_rest_bit, TRUE);
				SET_FLAG(unit->unit.flags, _unit_attached_melee_attack_bit, TRUE);
				unit_melee_attack_begin(unit_index, TRUE, NULL);
			}
		}
	}
}

boolean unit_solo_player_integrated_night_vision_is_active(void)
{
	boolean result = FALSE;

	if (local_player_count() == 1)
	{
		long player_index = local_player_get_player_index(local_player_get_next(NONE));

		if (player_index != NONE)
		{
			long unit_index = player_get(player_index)->unit_index;

			if (unit_index != NONE)
			{
				result = unit_integrated_night_vision_is_active(unit_index);
			}
		}
	}

	return result;
}

static void unit_adjust_for_seat_change(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	unit->unit.desired_weapon_index = unit_weapon_next_index(unit_index, unit->unit.current_weapon_index, 0);
	unit_ready_desired_weapon(unit_index, TRUE);
}

static void unit_add_initial_weapons(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	short index;

	for (index = 0; index < unit_definition->unit.initial_weapons.count; index++)
	{
		struct unit_initial_weapon *initial_weapon = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.initial_weapons, index, struct unit_initial_weapon);

		if (initial_weapon->reference.index != NONE)
		{
			struct object_placement_data placement_data;
			long weapon_index;

			object_placement_data_new(&placement_data, initial_weapon->reference.index, unit_index);
			weapon_index = object_new(&placement_data);

			if (weapon_index != NONE)
			{
				struct weapon_datum *weapon = weapon_get(weapon_index);

				if (game_engine_running() && unit_has_weapon_definition_index(unit_index, weapon->definition_index))
				{
					object_delete(weapon_index);
				}
				else if (unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_normally))
				{
				}
				else
				{
					object_delete(weapon_index);
				}
			}
		}
	}
}

boolean unit_enter_seat(long unit_index, long vehicle_index, short seat_index)
{
	boolean result = FALSE;

	if (unit_can_enter_seat(unit_index, vehicle_index, seat_index, NULL))
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_datum *vehicle = unit_get(vehicle_index);
		struct unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
		struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, struct unit_seat);
		struct object_marker marker;
		real_point3d origin;
		real_vector3d offset;
		char const *marker_name;

		match_assert(THIS_FILE, 4245, unit->object.parent_object_index==NONE);

		object_get_origin(unit_index, &origin);
		marker_name = seat->marker_name;
		object_get_marker_by_name(vehicle_index, marker_name, &marker, 1);
		vector_from_points3d(&marker.matrix.position, &origin, &offset);
		matrix4x3_inverse_transform_vector(&marker.matrix, &offset, &offset);
		object_attach_to_marker(vehicle_index, marker_name, unit_index, "");
		unit->unit.parent_seat_index = seat_index;
		unit->object.parent_object_index = vehicle_index;
		unit_update_driver_and_gunner(vehicle_index);

		{
			struct unit_datum *unit = unit_get(unit_index);

			unit->unit.desired_weapon_index = unit_weapon_next_index(unit_index, unit->unit.current_weapon_index, 0);
		}
		unit_ready_desired_weapon(unit_index, TRUE);

		{
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
			char const *weapon_label = (weapon_index == NONE) ? "unarmed" : weapon_get_label(weapon_index);

			if (!unit_set_or_test_seat_and_weapon_label(unit_index, seat->label, weapon_label, TRUE))
			{
				unit_set_or_test_seat_and_weapon_label(unit_index, seat->label, NULL, TRUE);
			}
		}

		{
			struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
			struct animation_graph_unit_seat *animation_seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);

			short animation_index = unit_animation_block_get(&animation_seat->animations, _unit_seat_animation_enter);

			if (animation_index != NONE)
			{
				object_start_interpolation(unit_index, 6);
				unit_set_animation(unit_index, unit_definition->object.animation_graph.index,
					animation_choose_random_permutation(unit_definition->object.animation_graph.index, animation_index));
				unit->unit.animation.state = _unit_state_entering_seat;
				object_offset_interpolation(unit_index, &offset);
				object_compute_node_matrices_recursive(unit_index);
			}
		}

		ai_handle_enter_vehicle(unit_index, vehicle_index);
		unit_unzoom(unit_index);
		result = TRUE;
	}

	return result;
}

void unit_exit_seat_end(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	long parent_unit_index = unit->object.parent_object_index;

	if (parent_unit_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		struct unit_datum *parent_unit = unit_get(parent_unit_index);
		struct unit_definition *parent_definition = unit_definition_get(parent_unit->definition_index);
		struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);
		real_matrix4x3 *node_matrix = object_get_node_matrix(unit_index, 0);
		struct object_marker marker;
		real_vector3d offset;
		real_vector3d relative_offset;
		real_point3d default_translation;
		real_matrix4x3 *inverse_matrix;
		real_matrix4x3 matrix;
		real_point3d position;
		struct unit_animation_update_data update_data;

		object_get_marker_by_name(parent_unit_index, seat->marker_name, &marker, 1);
		vector_from_points3d(&marker.matrix.position, &node_matrix->position, &offset);
		matrix4x3_inverse_transform_vector(&marker.matrix, &offset, &relative_offset);

		{
			struct model *model = (struct model *)tag_get('mode', unit_definition_get(unit->definition_index)->object.model.index);
			struct model_node *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, 0, struct model_node);

			inverse_matrix = &node->runtime_default_inverse_matrix;
			default_translation = node->default_translation;
		}

		if (parent_unit->unit.driver_object_index == unit_index && parent_unit->unit.animation.state != _unit_state_opening)
		{
			unit_open(unit->object.parent_object_index);
		}

		unit->unit.last_vehicle_index = parent_unit_index;
		unit->unit.game_time_at_last_vehicle_exit = game_time_get();
		if (unit->unit.driver_object_index == unit_index)
		{
			unit->unit.driver_object_index = NONE;
		}
		if (unit->unit.gunner_object_index == unit_index)
		{
			unit->unit.gunner_object_index = NONE;
		}

		object_detach(unit_index);
		position.x = unit->object.position.x + offset.i;
		position.y = unit->object.position.y + offset.j;
		position.z = unit->object.position.z + offset.k - default_translation.z;
		object_set_position(unit_index, &position, NULL, NULL);
		node_matrix = object_get_node_matrix(unit_index, 0);
		matrix4x3_multiply(node_matrix, inverse_matrix, &matrix);
		unit->object.forward = matrix.forward;
		unit->object.up = matrix.up;
		object_set_visibility(unit_index, TRUE);
		unit->unit.parent_seat_index = NONE;
		unit->unit.animation.base_seat_index = 2;

		if (parent_unit->unit.driver_object_index == unit_index)
		{
			parent_unit->unit.driver_object_index = NONE;
		}
		if (parent_unit->unit.gunner_object_index == unit_index)
		{
			parent_unit->unit.gunner_object_index = NONE;
		}

		unit_update_driver_and_gunner(parent_unit_index);
		unit_adjust_for_seat_change(unit_index);

		update_data.state_desired = _unit_state_airborne;
		update_data.crouching = FALSE;
		unit_update_animation(unit_index, &update_data);

		{
			real_orientation *node_orientations = (real_orientation *)object_block_get(unit_index, unit, original_node_orientations);

			node_orientations->translation = default_translation;
		}

		if (unit->object.type == _object_type_biped)
		{
			biped_exit_seat_end(unit_index, parent_unit_index);
		}
		object_compute_node_matrices_recursive(unit_index);
	}
}

boolean unit_try_and_exit_seat(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	boolean result = FALSE;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		if (unit->object.type == _object_type_vehicle)
		{
			unit_exit_seat_end(unit_index);
		}
		else if (!unit_animation_busy(&unit->unit.animation))
		{
			struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, unit_definition->object.animation_graph.index);
			struct animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, unit->unit.animation.seat_index, struct animation_graph_unit_seat);

			{
				short animation_index = unit_animation_block_get(&seat->animations, _unit_seat_animation_seat_exit);

				if (animation_index != NONE)
				{
					if (unit_get(unit->object.parent_object_index)->unit.driver_object_index == unit_index)
					{
						unit_open(unit->object.parent_object_index);
					}

					unit_set_animation(unit_index, unit_definition->object.animation_graph.index,
						animation_choose_random_permutation(unit_definition->object.animation_graph.index, animation_index));
					object_set_visibility(unit_index, TRUE);
					unit->unit.animation.state = _unit_state_exiting_seat;
					ai_handle_exit_vehicle(unit_index, unit->object.parent_object_index);
					result = TRUE;
				}
			}
		}
	}

	return result;
}

void unit_scripting_enter_vehicle(long unit_index, long vehicle_index, char const *seat_label)
{
	if (unit_index != NONE && vehicle_index != NONE && csstrlen(seat_label) > 0)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_exit_seat_end(unit_index);
			}

			if (unit->object.parent_object_index == NONE)
			{
				struct unit_datum *vehicle = unit_get(vehicle_index);
				struct unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
				short seat_index;

				for (seat_index = 0; seat_index < vehicle_definition->unit.seats.count; seat_index++)
				{
					struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, struct unit_seat);

					if (!_stricmp(seat_label, seat->label) &&
						!unit_seat_filled(vehicle_index, seat_index) &&
						(unit->object.type == _object_type_vehicle ||
						unit_set_or_test_seat_and_weapon_label(unit_index, seat->label, NULL, FALSE)))
					{
						unit_enter_seat(unit_index, vehicle_index, seat_index);
						break;
					}
				}
			}
		}
	}
}

void unit_scripting_exit_vehicle(long unit_index)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_try_and_exit_seat(unit_index);
		}
	}
}
