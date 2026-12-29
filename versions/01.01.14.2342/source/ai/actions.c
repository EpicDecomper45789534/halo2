/*
ACTIONS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "main/main.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_definitions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/encounters.h"
#include "ai/path.h"
#include "ai/path_structure_bsp.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actions.c"

/* ---------- macros */

#ifdef DEBUG
#define AI_DEBUG_ONLY(statement) statement
#else
#define AI_DEBUG_ONLY(statement) ((void)0)
#endif

#define AI_INDEX_GET_TYPE(ai_index) ((unsigned long)(ai_index) >> 30)
#define AI_INDEX_GET_SUBINDEX(ai_index) (((ai_index) >> 16) & 0xFF)

#define conversation_header_get(index) (DATUM_GET(conversation_data, index, struct conversation_header))

/* ---------- types */

struct conversation_header
{
	short identifier;
	short conversation_definition_index;
};

struct action_specification
{
	long action;
	char const *name;
	real_argb_color const **color;
	unsigned long data_size;
	short action_class;
	void (*begin)(long actor_index);
	boolean (*perform)(long actor_index);
	void (*update)(long actor_index);
	void (*control)(long actor_index);
	void (*end)(long actor_index);
	void (*modify_color)(long actor_index, real_argb_color *color);
	void (*replace_prop)(long actor_index, long prop_index, long replacement_prop_index);
	void (*flush_position_indices)(long actor_index);
	void (*flush_structure_indices)(long actor_index);
};

struct dive_possibility
{
	short animation_impulse;
	short animation_direction;
	real bias;
};

/* ---------- prototypes */

boolean action_alert_setup(long actor_index, short move_position_order, short move_position_index, struct alert_state_data *state_data);
void action_alert_begin(long actor_index);
boolean action_alert_perform(long actor_index);
void action_alert_update(long actor_index);
void action_alert_control(long actor_index);
void action_alert_flush_position_indices(long actor_index);
void action_alert_flush_structure_indices(long actor_index);
boolean action_avoid_setup(long actor_index, struct avoid_state_data *state_data);
void action_avoid_begin(long actor_index);
boolean action_avoid_perform(long actor_index);
void action_avoid_update(long actor_index);
void action_avoid_control(long actor_index);
void action_avoid_end(long actor_index);
boolean action_charge_setup(long actor_index, short goal, struct charge_state_data *state_data);
void action_charge_begin(long actor_index);
boolean action_charge_perform(long actor_index);
void action_charge_update(long actor_index);
void action_charge_control(long actor_index);
void action_converse_begin(long actor_index);
boolean action_converse_perform(long actor_index);
void action_converse_update(long actor_index);
void action_converse_control(long actor_index);
void action_converse_end(long actor_index);
void action_converse_replace_prop(long actor_index, long prop_index, long replacement_prop_index);
boolean action_fight_setup(long actor_index, struct fight_state_data *state_data);
void action_fight_begin(long actor_index);
boolean action_fight_perform(long actor_index);
void action_fight_update(long actor_index);
void action_fight_control(long actor_index);
void action_fight_end(long actor_index);
boolean action_flee_setup(long actor_index, short panic_type, long prop_index, boolean forced, boolean allow_occluded_points, boolean flee_from_last_visible_location, struct flee_state_data *state_data);
void action_flee_begin(long actor_index);
boolean action_flee_perform(long actor_index);
void action_flee_update(long actor_index);
void action_flee_control(long actor_index);
void action_flee_end(long actor_index);
void action_flee_modify_color(long actor_index, real_argb_color *color);
void action_flee_replace_prop(long actor_index, long prop_index, long replacement_prop_index);
void action_flee_flush_position_indices(long actor_index);
boolean action_guard_setup_current_position(long actor_index, struct guard_state_data *state_data);
boolean action_guard_setup_find_position(long actor_index, long wait_ticks, struct guard_state_data *state_data);
boolean action_guard_setup_from_fleeing(long actor_index, struct flee_state_data *flee_data, struct guard_state_data *state_data);
boolean action_guard_setup_from_combat_transition(long actor_index, struct guard_state_data *state_data);
boolean action_guard_setup_postcombat(long actor_index, struct guard_state_data *state_data);
void action_guard_begin(long actor_index);
boolean action_guard_perform(long actor_index);
void action_guard_update(long actor_index);
void action_guard_control(long actor_index);
void action_guard_end(long actor_index);
void action_guard_modify_color(long actor_index, real_argb_color *color);
void action_guard_replace_prop(long actor_index, long prop_index, long replacement_prop_index);
void action_guard_flush_position_indices(long actor_index);
void action_guard_flush_structure_indices(long actor_index);
void action_obey_begin(long actor_index);
boolean action_obey_perform(long actor_index);
void action_obey_update(long actor_index);
void action_obey_control(long actor_index);
void action_obey_end(long actor_index);
boolean action_search_setup_target(long actor_index, boolean charging, struct search_state_data *state_data);
boolean action_search_setup_pursuit(long actor_index, short firing_position_index, boolean tenacious, struct search_state_data *state_data);
boolean action_search_setup_undirected(long actor_index, boolean sneaking, struct search_state_data *state_data);
void action_search_begin(long actor_index);
boolean action_search_perform(long actor_index);
void action_search_update(long actor_index);
void action_search_control(long actor_index);
void action_search_flush_position_indices(long actor_index);
void action_sleep_control(long actor_index);
boolean action_uncover_setup_target(long actor_index, boolean able_to_search, struct uncover_state_data *state_data);
boolean action_uncover_setup_pursuit(long actor_index, short firing_position_index, struct uncover_state_data *state_data);
void action_uncover_begin(long actor_index);
boolean action_uncover_perform(long actor_index);
void action_uncover_update(long actor_index);
void action_uncover_control(long actor_index);
void action_uncover_modify_color(long actor_index, real_argb_color *color);
void action_uncover_flush_position_indices(long actor_index);
boolean action_vehicle_setup_specific(long actor_index, long vehicle_index, short seat_index, struct vehicle_state_data *state_data);
boolean action_vehicle_setup_impromptu(long actor_index, long vehicle_index, real attempt_distance, real continue_distance, struct vehicle_state_data *state_data);
void action_vehicle_begin(long actor_index);
boolean action_vehicle_perform(long actor_index);
void action_vehicle_update(long actor_index);
void action_vehicle_control(long actor_index);
boolean action_wait_setup(long actor_index, boolean was_actively_searching, struct wait_state_data *state_data);
void action_wait_begin(long actor_index);
boolean action_wait_perform(long actor_index);
void action_wait_update(long actor_index);
void action_wait_control(long actor_index);

__inline real square(real x)
{
	return x * x;
}

static boolean actor_action_allowed_to_enter_vehicle(long actor_index, long vehicle_index);
static void actor_action_determine_pursuit_options(long actor_index, short when_to_search_at_target, short when_to_pursue, short when_to_search_pursuit, boolean controlled_by_group, boolean wait_after_pursuit, boolean pursuit_forbidden, boolean forced_to_charge, boolean *allow_target_uncover, boolean *allow_uncover_search, boolean *allow_target_search, boolean *allow_pursuit, boolean *allow_pursuit_search, boolean *allow_wait);
static boolean actor_pursuit_consider_nearby_actor(long actor_index, boolean pursuit_coordinator, long friend_actor_index);
static boolean actor_action_find_escape_from_danger(long actor_index, short *escape_direction_reference, real *escape_distance_reference, real_vector2d *alignment_vector_reference, boolean *escape_is_ledge_reference);

/* ---------- globals */

struct data_array *conversation_data;
real_argb_color global_temporary_render_color;

const struct action_specification global_action_functions[NUMBER_OF_ACTOR_ACTIONS] =
{
	{ _actor_action_none, "none", &global_real_argb_black, 0, _action_class_noncombat },
	{ _actor_action_sleep, "sleep", &global_real_argb_lightblue, 0, _action_class_noncombat,
		NULL, NULL, NULL, action_sleep_control },
	{ _actor_action_alert, "alert", &global_real_argb_cyan, sizeof(struct alert_state_data), _action_class_noncombat,
		action_alert_begin, action_alert_perform, action_alert_update, action_alert_control,
		NULL, NULL, NULL, action_alert_flush_position_indices, action_alert_flush_structure_indices },
	{ _actor_action_fight, "fight", &global_real_argb_white, sizeof(struct fight_state_data), _action_class_active,
		action_fight_begin, action_fight_perform, action_fight_update, action_fight_control, action_fight_end },
	{ _actor_action_flee, "flee", &global_real_argb_yellow, sizeof(struct flee_state_data), _action_class_transitory,
		action_flee_begin, action_flee_perform, action_flee_update, action_flee_control, action_flee_end,
		action_flee_modify_color, action_flee_replace_prop, action_flee_flush_position_indices },
	{ _actor_action_uncover, "uncover", &global_real_argb_blue, sizeof(struct uncover_state_data), _action_class_pursuit,
		action_uncover_begin, action_uncover_perform, action_uncover_update, action_uncover_control, NULL,
		action_uncover_modify_color, NULL, action_uncover_flush_position_indices },
	{ _actor_action_guard, "guard", &global_real_argb_salmon, sizeof(struct guard_state_data), _action_class_passive,
		action_guard_begin, action_guard_perform, action_guard_update, action_guard_control, action_guard_end,
		action_guard_modify_color, action_guard_replace_prop, action_guard_flush_position_indices, action_guard_flush_structure_indices },
	{ _actor_action_search, "search", &global_real_argb_aqua, sizeof(struct search_state_data), _action_class_pursuit,
		action_search_begin, action_search_perform, action_search_update, action_search_control,
		NULL, NULL, NULL, action_search_flush_position_indices },
	{ _actor_action_wait, "wait", &global_real_argb_magenta, sizeof(struct wait_state_data), _action_class_pursuit,
		action_wait_begin, action_wait_perform, action_wait_update, action_wait_control },
	{ _actor_action_vehicle, "vehicle", &global_real_argb_darkgreen, sizeof(struct vehicle_state_data), _action_class_transitory,
		action_vehicle_begin, action_vehicle_perform, action_vehicle_update, action_vehicle_control },
	{ _actor_action_charge, "charge", &global_real_argb_red, sizeof(struct charge_state_data), _action_class_active,
		action_charge_begin, action_charge_perform, action_charge_update, action_charge_control },
	{ _actor_action_obey, "obey", &global_real_argb_purple, sizeof(struct obey_state_data), _action_class_transitory,
		action_obey_begin, action_obey_perform, action_obey_update, action_obey_control, action_obey_end },
	{ _actor_action_converse, "converse", &global_real_argb_orange, sizeof(struct converse_state_data), _action_class_transitory,
		action_converse_begin, action_converse_perform, action_converse_update, action_converse_control, action_converse_end,
		NULL, action_converse_replace_prop },
	{ _actor_action_avoid, "avoid", &global_real_argb_grey, sizeof(struct avoid_state_data), _action_class_transitory,
		action_avoid_begin, action_avoid_perform, action_avoid_update, action_avoid_control, action_avoid_end },
};

const struct dive_possibility global_dive_animation_table[] =
{
	{ 10, _actor_evade_left, 1.5f },
	{ 6, _actor_evade_left, 0.0f },
	{ 11, _actor_evade_right, 1.5f },
	{ 7, _actor_evade_right, 0.0f },
	{ 8, _actor_evade_forward, 1.5f },
	{ 9, _actor_evade_back, 1.5f },
	{ NONE, NONE, 0.0f }
};

const short global_state_move_position_orders[NUMBER_OF_ACTOR_DEFAULT_STATES] =
{
	0, 0, 0, 1, 2, 3, 4, 5, 0, 0, 0, 0
};

const short global_default_states[NUMBER_OF_ACTOR_DEFAULT_STATES] =
{
	0, 2, 2, 3, 4, 5, 6, 7, 8, 9, 9, 8
};

char const *global_actor_mode_names[NUMBER_OF_ACTOR_MODES] =
{
	"asleep",
	"alert",
	"combat"
};

/* ---------- public code */

boolean actor_action_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 143, (actor->state.action >= 0) && (actor->state.action < NUMBER_OF_ACTOR_ACTIONS));
	if (global_action_functions[actor->state.action].perform)
	{
		result = global_action_functions[actor->state.action].perform(actor_index);
	}

	return result;
}

void actor_action_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 158, (actor->state.action >= 0) && (actor->state.action < NUMBER_OF_ACTOR_ACTIONS));
	if (global_action_functions[actor->state.action].update)
	{
		global_action_functions[actor->state.action].update(actor_index);
	}
}

void actor_action_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 173, (actor->state.action >= 0) && (actor->state.action < NUMBER_OF_ACTOR_ACTIONS));
	if (global_action_functions[actor->state.action].control)
	{
		global_action_functions[actor->state.action].control(actor_index);
	}
}

void actor_action_replace_prop(
	long actor_index,
	long prop_index,
	long replacement_prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 190, (actor->state.action >= 0) && (actor->state.action < NUMBER_OF_ACTOR_ACTIONS));
	if (global_action_functions[actor->state.action].replace_prop)
	{
		global_action_functions[actor->state.action].replace_prop(actor_index, prop_index, replacement_prop_index);
	}
}

void actor_action_flush_position_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 205, (actor->state.action >= 0) && (actor->state.action < NUMBER_OF_ACTOR_ACTIONS));
	if (global_action_functions[actor->state.action].flush_position_indices)
	{
		global_action_functions[actor->state.action].flush_position_indices(actor_index);
	}
}

void actor_action_flush_structure_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 220, (actor->state.action >= 0) && (actor->state.action < NUMBER_OF_ACTOR_ACTIONS));
	if (global_action_functions[actor->state.action].flush_structure_indices)
	{
		global_action_functions[actor->state.action].flush_structure_indices(actor_index);
	}
}

boolean actor_action_handle_panic_from_surprise(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean result = FALSE;

	if (actor->stimuli.was_surprised && TEST_FLAG(actor_definition->flags, 10))
	{
		if (actor->stimuli.panic_type == _actor_panic_none || actor->stimuli.panic_prop_index == NONE)
		{
			actor->stimuli.panic_prop_index = actor->stimuli.surprise_prop_index;
		}
		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_surprise);
		actor->stimuli.was_surprised = FALSE;
		result = TRUE;
	}

	match_assert(THIS_FILE, 528, (actor->stimuli.panic_type == 0) || (actor->stimuli.panic_prop_index != 0x00000000));

	return result;
}

boolean actor_action_handle_panic_from_damage(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean result = FALSE;

	if (actor->stimuli.was_damaged && (AI_BEHAVIOR(flee_always) || actor->input.recent_body_damage > actor_definition->panic.panic_damage_threshold))
	{
		if (actor->stimuli.panic_type == _actor_panic_none || actor->stimuli.panic_prop_index == NONE)
		{
			actor->stimuli.panic_prop_index = actor_perception_find_recent_damaging_prop_index(actor_index, TRUE);
		}
		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_damage);
		actor->stimuli.was_damaged = FALSE;
		result = TRUE;
	}

	match_assert(THIS_FILE, 552, (actor->stimuli.panic_type == 0) || (actor->stimuli.panic_prop_index != 0x00000000));

	return result;
}

boolean actor_action_handle_panic_from_burning_to_death(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->input.burning_to_death)
	{
		long prop_index = NONE;

		if (actor->meta.unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(actor->meta.unit_index);
			long unit_index = ai_get_responsible_unit(unit->unit.flaming_death_attacker_object_index, TRUE);

			if (unit_index != NONE)
			{
				prop_index = prop_get_active_by_unit_index(actor_index, unit_index);
			}
		}
		if (actor->stimuli.panic_type == _actor_panic_none || actor->stimuli.panic_prop_index == NONE)
		{
			actor->stimuli.panic_prop_index = prop_index;
		}
		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_burning_to_death);
		result = TRUE;
	}

	return result;
}

boolean actor_action_handle_panic_from_attached_projectiles(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->input.delayed_attached_projectile_index != NONE)
	{
		struct object_datum *object = object_try_and_get(actor->input.delayed_attached_projectile_index);
		long prop_index = NONE;

		if (object)
		{
			long unit_index = ai_get_responsible_unit(object->object.owner_object_index, TRUE);

			if (unit_index != NONE)
			{
				prop_index = prop_get_active_by_unit_index(actor_index, unit_index);
			}
		}
		if (actor->stimuli.panic_type == _actor_panic_none || actor->stimuli.panic_prop_index == NONE)
		{
			actor->stimuli.panic_prop_index = prop_index;
		}
		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_delayed_projectile_attached_to_us);
		result = TRUE;
	}

	return result;
}

boolean actor_action_handle_panic_from_attached_melee_attackers(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->input.melee_attacker_attached)
	{
		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_melee_attached_to_us);
		actor->stimuli.panic_prop_index = NONE;
		result = TRUE;
	}

	return result;
}

boolean actor_action_handle_berserking_from_attacking_mode(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean result = FALSE;

	if (TEST_FLAG(actor_definition->flags, 19) && !actor->external_orders.defending && actor->state.combat_status >= 5)
	{
		actor->stimuli.berserk_type = MAX(actor->stimuli.berserk_type, _actor_berserk_attacking);
		result = TRUE;
	}

	return result;
}

boolean actor_action_handle_berserking_from_proximity(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean result = FALSE;

	if (actor->state.combat_status >= 5)
	{
		struct prop_datum *prop = prop_get(actor->target.target_prop_index);

		match_assert(THIS_FILE, 737, actor->target.target_prop_index != NONE);

		if (prop->distance < actor_definition->berserk.proximity_berserk_distance)
		{
			actor->stimuli.berserk_type = MAX(actor->stimuli.berserk_type, _actor_berserk_proximity);
			result = TRUE;
		}
	}

	return result;
}

boolean actor_action_handle_berserking_from_damage(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean result = FALSE;

	if (actor->stimuli.was_damaged &&
		actor->input.recent_body_damage > actor_definition->berserk.damage_berserk_amount &&
		actor->input.body_vitality < actor_definition->berserk.damage_berserk_threshold)
	{
		actor->stimuli.berserk_type = MAX(actor->stimuli.berserk_type, _actor_berserk_damage);
		actor->stimuli.was_damaged = FALSE;
		result = TRUE;
	}

	return result;
}

boolean actor_action_deny_transition(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->state.command_list_index != NONE && actor->state.command_list_delay_timer > 0)
	{
		result = TRUE;
	}

	if (actor->meta.encounter_index != NONE)
	{
		struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);
		struct squad_datum *squad = encounter_get_squad(encounter, actor->meta.squad_index);

		if (squad->delay_timer > 0)
		{
			if (actor->state.combat_status >= 5)
			{
				encounter_squad_timer_expire(actor->meta.encounter_index, actor->meta.squad_index);
			}
			else
			{
				result = TRUE;
			}
		}
	}

	if (actor->state.action == _actor_action_obey &&
		!actor->state.action_data.obey.initiative &&
		!actor->state.action_data.obey.finished)
	{
		result = TRUE;
	}

	return result;
}

static boolean actor_action_allowed_to_enter_vehicle(
	long actor_index,
	long vehicle_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = TRUE;

	if (vehicle_index == actor->emotions.vehicle_ignore_index && game_time_get() < actor->emotions.vehicle_ignore_time)
	{
		result = FALSE;
	}

	return result;
}

boolean actor_action_handle_vehicle_exit(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->input.vehicle_index != NONE)
	{
		struct prop_iterator iterator;
		struct prop_datum *prop;
		boolean exit_vehicle = FALSE;
		boolean forced = FALSE;

		prop_iterator_new(&iterator, actor_index);
		while ((prop = prop_iterator_next(&iterator)) != NULL)
		{
			if (prop->state >= 2 && prop->state <= 3 && prop->player && prop->enemy && prop->vehicle_index == actor->input.vehicle_index)
			{
				exit_vehicle = TRUE;
				forced = exit_vehicle;
				break;
			}
		}

		if (actor->stimuli.vehicle_eviction)
		{
			exit_vehicle = TRUE;
		}

		if (actor->input.vehicle_passenger &&
			(actor->input.delayed_attached_projectile_index != NONE ||
			(actor->danger_zone.danger_type == _actor_danger_zone_projectile && actor->danger_zone.attached_to_us)))
		{
			forced = TRUE;
			exit_vehicle = TRUE;
		}

		if (exit_vehicle)
		{
			actor->emotions.last_vehicle_exit_forced = forced;
			if (unit_try_and_exit_seat(actor->meta.unit_index))
			{
				actor->emotions.vehicle_ignore_index = actor->input.vehicle_index;
				actor->emotions.vehicle_ignore_time = game_time_get() + 180;
				result = TRUE;
			}
			actor->emotions.last_vehicle_exit_forced = FALSE;
		}
	}

	actor->stimuli.vehicle_eviction = FALSE;

	return result;
}

boolean actor_action_allow_cover_seeking(
	long actor_index,
	boolean unopposable)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean result = TRUE;

	if (!unopposable && !actor->external_orders.playfighting)
	{
		if (actor_definition->defensive.hide_target_not_visible_time > 0.0f)
		{
			if (actor->state.combat_status >= 7)
			{
				result = FALSE;
			}
			else
			{
				short ticks = (short)(actor_definition->defensive.hide_target_not_visible_time * 30.0f);

				if (actor->target.target_last_visible_time != NONE && game_time_get() < actor->target.target_last_visible_time + ticks)
				{
					result = FALSE;
				}
			}
		}

		if (actor_definition->defensive.cover_damage_threshold > 0.0f &&
			actor->input.recent_body_damage < actor_definition->defensive.cover_damage_threshold)
		{
			result = FALSE;
		}
	}

	if (actor->emotions.berserk)
	{
		result = FALSE;
	}

	if (actor->input.vehicle_passenger)
	{
		result = FALSE;
	}

	return result;
}

static void actor_action_determine_pursuit_options(
	long actor_index,
	short when_to_search_at_target,
	short when_to_pursue,
	short when_to_search_pursuit,
	boolean controlled_by_group,
	boolean wait_after_pursuit,
	boolean pursuit_forbidden,
	boolean forced_to_charge,
	boolean *allow_target_uncover,
	boolean *allow_uncover_search,
	boolean *allow_target_search,
	boolean *allow_pursuit,
	boolean *allow_pursuit_search,
	boolean *allow_wait)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop;

	if (when_to_search_at_target == 2 || (when_to_search_at_target == 1 && controlled_by_group))
	{
		*allow_target_search = FALSE;
	}

	if (when_to_pursue == 2 || (when_to_pursue == 1 && controlled_by_group))
	{
		*allow_pursuit = FALSE;
		*allow_pursuit_search = FALSE;
	}
	else if (when_to_search_pursuit == 2 || (when_to_search_pursuit == 1 && controlled_by_group))
	{
		*allow_pursuit_search = FALSE;
	}

	if (pursuit_forbidden)
	{
		*allow_pursuit = FALSE;
		*allow_pursuit_search = FALSE;
		*allow_wait = FALSE;
	}

	if (actor->target.target_prop_index == NONE)
	{
		*allow_target_uncover = FALSE;
		*allow_target_search = FALSE;
		return;
	}
	prop = prop_get(actor->target.target_prop_index);

	*allow_target_uncover = !prop->tried_to_uncover;
	*allow_target_search = !prop->tried_to_search;

	if (forced_to_charge)
	{
		*allow_target_uncover = FALSE;
	}
	else if (*allow_target_search)
	{
		if (prop->state >= 2 && prop->state <= 3)
		{
			actor_perception_find_prop_pathfinding_location(actor_index, actor->target.target_prop_index);
		}
		*allow_target_search = actor_nearby_firing_positions(actor_index, &prop->pathfinding_point, prop->pathfinding_surface_index, 1);
	}

	if (!*allow_uncover_search && actor->state.combat_status < 3)
	{
		*allow_target_uncover = FALSE;
	}

	if (actor->input.vehicle_driver_type > 0)
	{
		*allow_wait = FALSE;
	}

	if (actor->input.vehicle_driver_type == 4)
	{
		*allow_target_search = FALSE;
		*allow_pursuit_search = FALSE;
	}
}

boolean actor_action_can_stop_guarding(
	long actor_index,
	short guard_investigate_threshold,
	short cower_investigate_threshold)
{
	struct actor_datum *actor = actor_get(actor_index);

	boolean result;

	match_assert(THIS_FILE, 2697, actor->state.action == _actor_action_guard);

	if (actor->state.action_data.guard.cower)
	{
		result = actor->state.combat_status >= cower_investigate_threshold;
	}
	else if (actor->state.action_data.guard.wait_ticks > 0 &&
		actor->state.combat_status < guard_investigate_threshold &&
		(actor->external_orders.postcombat_type <= 0 || actor->state.action_data.guard.post_combat))
	{
		result = FALSE;
	}
	else
	{
		result = TRUE;
	}

	return result;
}

boolean actor_action_can_stop_conversing(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = TRUE;

	if (actor->external_orders.conversation_index != NONE)
	{
		struct conversation_header *conversation = conversation_header_get(actor->external_orders.conversation_index);
		struct ai_conversation *definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_conversations, conversation->conversation_definition_index, struct ai_conversation);
		word flags = definition->flags;

		if (((flags & FLAG(1)) && actor->situation.specific_threats[8]))
		{
			result = TRUE;
		}
		else if (((flags & FLAG(2)) && actor->target.target_type >= 9))
		{
			result = TRUE;
		}
		else if (((flags & FLAG(3)) && actor->target.target_type >= 6))
		{
			result = TRUE;
		}
		else
		{
			result = FALSE;
		}
	}

	return result;
}

void actor_action_change(
	long actor_index,
	long new_action_type,
	union action_state_data *new_action_data)
{
	struct actor_datum *actor = actor_get(actor_index);

	AI_DEBUG_ONLY(++ai_profile.meters[_ai_meter_action_change].current_count);

	match_assert(THIS_FILE, 2947, (new_action_type >= 0) && (new_action_type < NUMBER_OF_ACTOR_ACTIONS));
	match_assert(THIS_FILE, 2948, global_action_functions[new_action_type].action == new_action_type);
	match_assert(THIS_FILE, 2951, (actor->state.action >= 0) && (actor->state.action < NUMBER_OF_ACTOR_ACTIONS));

	if (global_action_functions[actor->state.action].end)
	{
		global_action_functions[actor->state.action].end(actor_index);
	}

	if (global_action_functions[new_action_type].action_class == _action_class_noncombat)
	{
		if (actor->state.mode >= _actor_mode_combat)
		{
			actor->state.mode = _actor_mode_alert;
		}
	}
	else if (actor->state.mode < _actor_mode_combat)
	{
		actor->state.mode = _actor_mode_combat;
	}

	actor_clear_discarded_firing_positions(actor_index, FALSE);

	if (global_action_functions[new_action_type].data_size > 0 && new_action_data)
	{
		csmemcpy(&actor->state.action_data, new_action_data, global_action_functions[new_action_type].data_size);
	}

	actor->state.action = (short)new_action_type;
	actor->state.action_changed = TRUE;

	if (global_action_functions[actor->state.action].begin)
	{
		global_action_functions[actor->state.action].begin(actor_index);
	}
}

boolean actor_action_test_grenade(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	long time = game_time_get();
#ifdef DEBUG
	struct actor_debug_info *debug_info = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif

	AI_DEBUG_ONLY(debug_info->grenade_eval_time = time);

	if (actor->input.vehicle_index != NONE)
	{
		AI_DEBUG_ONLY(debug_info->grenade_decision = 0);
		return FALSE;
	}

	if (actor->meta.encounter_index != NONE)
	{
		struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);
		real timeout = variant_definition->grenade_combat.encounter_grenade_timeout;
		short timeout_ticks;

		timeout *= game_difficulty_get_team_value(_game_difficulty_grenade_timer_scale, encounter->team_index);
		if (actor->external_orders.playfighting)
		{
			timeout *= 2.0f;
		}
		timeout_ticks = (short)(timeout * 30.0f);

		if (encounter->last_grenade_throw_time != NONE && encounter->last_grenade_throw_time + timeout_ticks > time)
		{
			AI_DEBUG_ONLY(debug_info->grenade_decision = 5);
			AI_DEBUG_ONLY(debug_info->grenade_encounter_timeout_ticks = (short)(timeout_ticks - time + encounter->last_grenade_throw_time));
			return FALSE;
		}
	}

	{
		real_point3d target_point;
		long target_prop_index;
		long ignore_object_index;

		if (actor_combat_find_grenade_target(actor_index, &target_point, &target_prop_index, &ignore_object_index))
		{
			short enemy_count;

			if (actor_combat_check_collateral_damage(actor_index, variant_definition->grenade_combat.enemy_radius,
				variant_definition->grenade_combat.collateral_damage_radius, &target_point, &enemy_count))
			{
				if (enemy_count >= variant_definition->grenade_combat.minimum_enemy_count)
				{
					if (actor_combat_plan_grenade_trajectory(actor_index, variant_definition->grenade_combat.trajectory_type,
						&target_point, target_prop_index, ignore_object_index))
					{
						AI_DEBUG_ONLY(debug_info->grenade_decision = 10);
						return TRUE;
					}
					else
					{
						AI_DEBUG_ONLY(debug_info->grenade_decision = 9);
					}
				}
				else
				{
					AI_DEBUG_ONLY(debug_info->grenade_enemy_count = enemy_count);
					AI_DEBUG_ONLY(debug_info->grenade_decision = 7);
					AI_DEBUG_ONLY(debug_info->grenade_required_enemy_count = variant_definition->grenade_combat.minimum_enemy_count);
				}
			}
			else
			{
				AI_DEBUG_ONLY(debug_info->grenade_decision = 8);
			}
		}
		else
		{
			AI_DEBUG_ONLY(debug_info->grenade_decision = 6);
		}
	}

	return FALSE;
}

boolean actor_action_try_to_seek_cover(
	long actor_index,
	boolean allow_occluded_points,
	boolean flee_from_last_visible_location)
{
	struct actor_datum *actor = actor_get(actor_index);
	union action_state_data action_data;
	boolean result = FALSE;

	if (action_flee_setup(actor_index, 0, actor->target.target_prop_index, FALSE, allow_occluded_points, flee_from_last_visible_location, &action_data.flee))
	{
		actor_action_change(actor_index, _actor_action_flee, &action_data);
		result = TRUE;
	}

	return result;
}

boolean actor_action_try_to_panic(
	long actor_index,
	short panic_type,
	long prop_index,
	boolean forced)
{
	union action_state_data action_data;
	boolean result = FALSE;

	if (action_flee_setup(actor_index, panic_type, prop_index, forced, FALSE, FALSE, &action_data.flee))
	{
		actor_action_change(actor_index, _actor_action_flee, &action_data);
		result = TRUE;
	}

	return result;
}

boolean actor_action_try_to_enter_vehicle(
	long actor_index,
	long vehicle_index,
	char const *seat_substring_name,
	short seat_desire_type,
	short precomputed_seat_count,
	short *precomputed_seat_indices)
{
	struct actor_datum *actor = actor_get(actor_index);
	short seat_indices[16];
	short seat_count;
	short i;
	union action_state_data action_data;

	if (!precomputed_seat_indices)
	{
		precomputed_seat_indices = seat_indices;
		seat_count = vehicle_scripting_find_available_seats(vehicle_index, seat_substring_name, seat_desire_type, precomputed_seat_indices, 16);
	}
	else
	{
		seat_count = precomputed_seat_count;
	}

	for (i = 0; i < seat_count; i++)
	{
		short seat_index = precomputed_seat_indices[i];

		if (seat_index != NONE &&
			unit_has_animation_to_enter_seat(actor->meta.unit_index, vehicle_index, seat_index) &&
			action_vehicle_setup_specific(actor_index, vehicle_index, seat_index, &action_data.vehicle))
		{
			actor_action_change(actor_index, _actor_action_vehicle, &action_data);
			precomputed_seat_indices[i] = NONE;
			return TRUE;
		}
	}

	return FALSE;
}

struct pursuit_location *actor_get_pursuit_location(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct pursuit_location *location = NULL;

	if (actor->state.action == _actor_action_search)
	{
		location = &actor->state.action_data.search.pursuit_location;
	}
	else if (actor->state.action == _actor_action_uncover)
	{
		location = &actor->state.action_data.uncover.pursuit_location;
	}

	return location;
}

static boolean actor_pursuit_consider_nearby_actor(
	long actor_index,
	boolean pursuit_coordinator,
	long friend_actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_datum *friend_actor = (struct actor_datum *)datum_try_and_get(actor_data, friend_actor_index);
	boolean result = FALSE;

	if (friend_actor &&
		friend_actor->state.combat_status >= 2 && friend_actor->state.combat_status < 4 &&
		(friend_actor->state.action == _actor_action_search ||
		friend_actor->state.action == _actor_action_uncover ||
		(!pursuit_coordinator &&
		(friend_actor->state.action == _actor_action_wait ||
		(friend_actor->state.action == _actor_action_guard &&
		!friend_actor->state.action_data.guard.cower &&
		friend_actor->state.action_data.guard.wait_ticks > 0)))) &&
		actor_type_get_pursuit_controller(friend_actor->meta.type) != pursuit_coordinator)
	{
		result = TRUE;
	}

	return result;
}

char const *actor_action_name(
	short action)
{
	char const *name = "unknown";

	if (action >= 0 && action < NUMBER_OF_ACTOR_ACTIONS)
	{
		name = global_action_functions[action].name;
	}

	return name;
}

char const *actor_mode_name(
	short mode)
{
	char const *name = "unknown";

	if (mode >= 0 && mode < NUMBER_OF_ACTOR_MODES)
	{
		name = global_actor_mode_names[mode];
	}

	return name;
}

real_argb_color const *actor_action_debug_color(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	global_temporary_render_color = *global_real_argb_black;

	if (actor->state.action >= 0 && actor->state.action < NUMBER_OF_ACTOR_ACTIONS)
	{
		global_temporary_render_color = **global_action_functions[actor->state.action].color;
		if (global_action_functions[actor->state.action].modify_color)
		{
			global_action_functions[actor->state.action].modify_color(actor_index, &global_temporary_render_color);
		}
	}

	return &global_temporary_render_color;
}

short actor_action_class(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 3736, (actor->state.action >= 0) && (actor->state.action < NUMBER_OF_ACTOR_ACTIONS));

	return global_action_functions[actor->state.action].action_class;
}

short actor_action_get_default_state(
	short default_state)
{
	short result = 0;

	if (default_state >= 0 && default_state < NUMBER_OF_ACTOR_DEFAULT_STATES)
	{
		result = global_default_states[default_state];
	}

	return result;
}

boolean actor_action_set_default_state(
	long actor_index,
	short new_default_state)
{
	struct actor_datum *actor = actor_get(actor_index);
	long time = game_time_get();
	union action_state_data action_data;
	boolean result = FALSE;

	if (new_default_state != NONE ||
		actor->state.last_default_state_time == NONE ||
		actor->state.last_default_state_time + 45 < time)
	{
		short state;

		actor->state.last_default_state_time = time;

		if (new_default_state != NONE)
		{
			state = new_default_state;
		}
		else if (actor->state.initial_state != NONE)
		{
			state = actor->state.initial_state;
			actor->state.initial_state = NONE;
		}
		else
		{
			state = actor->state.default_state != NONE ? actor->state.default_state : 0;
		}

		switch (state)
		{
		case 1:
			if (actor->state.mode != _actor_mode_asleep)
			{
				actor->state.mode = _actor_mode_asleep;
				actor_action_change(actor_index, _actor_action_sleep, NULL);
				result = TRUE;
			}
			break;

		case 8:
			if (actor->state.action != _actor_action_guard || actor->state.action_data.guard.guard_location_type != 1)
			{
				if (action_guard_setup_current_position(actor_index, &action_data.guard))
				{
					actor_action_change(actor_index, _actor_action_guard, &action_data);
					result = TRUE;
				}
			}
			break;

		case 9:
			if (actor->state.action == _actor_action_guard)
			{
				if (actor->state.action_data.guard.guard_location_type != 3)
				{
					actor->state.action_data.guard.find_new_guard_position = TRUE;
				}
			}
			else if (action_guard_setup_find_position(actor_index, 0, &action_data.guard))
			{
				actor_action_change(actor_index, _actor_action_guard, &action_data);
				result = TRUE;
			}
			break;

		case 10:
			if (actor_action_class(actor_index) != _action_class_pursuit)
			{
				actor->state.mode = _actor_mode_combat;
				actor->state.artificial_combat_status = 2;
				actor->state.combat_status = 2;
				if (!actor_action_handle_lost_contact(actor_index) &&
					action_guard_setup_current_position(actor_index, &action_data.guard))
				{
					actor_action_change(actor_index, _actor_action_guard, &action_data);
					result = TRUE;
				}
			}
			break;

		case 11:
			if (actor->state.action != _actor_action_flee)
			{
				if (action_flee_setup(actor_index, _actor_panic_scripted, NONE, TRUE, FALSE, FALSE, &action_data.flee))
				{
					actor_action_change(actor_index, _actor_action_flee, &action_data);
					result = TRUE;
				}
				else if (actor->state.action != _actor_action_guard &&
					action_guard_setup_current_position(actor_index, &action_data.guard))
				{
					actor_action_change(actor_index, _actor_action_guard, &action_data);
					result = TRUE;
				}
			}
			break;

		case 0:
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
		case 7:
			if (actor->state.action != _actor_action_alert ||
				actor->state.action_data.alert.move_position_order != global_state_move_position_orders[state])
			{
				if (action_alert_setup(actor_index, global_state_move_position_orders[state], NONE, &action_data.alert))
				{
					actor_action_change(actor_index, _actor_action_alert, &action_data);
					result = TRUE;
				}
			}
			break;
		}

		if (!result && actor->state.action == _actor_action_none)
		{
			if (action_alert_setup(actor_index, 0, NONE, &action_data.alert))
			{
				actor_action_change(actor_index, _actor_action_alert, &action_data);
				result = TRUE;
			}
		}
	}

	return result;
}

boolean actor_action_handle_initial_action(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->state.action == _actor_action_none && actor->state.mode != _actor_mode_braindead)
	{
		result = actor_action_set_default_state(actor_index, NONE);
	}

	return result;
}

boolean actor_action_handle_pending_command_list(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->state.command_list_index != NONE &&
		(actor->state.command_list_immediate ||
		(actor->state.mode != _actor_mode_braindead && !actor_action_deny_transition(actor_index))))
	{
		union action_state_data action_data;

		if (action_obey_command_list_setup(actor_index, actor->state.command_list_index, &action_data))
		{
			actor_action_change(actor_index, _actor_action_obey, &action_data);
			result = TRUE;
		}
		actor->state.command_list_immediate = FALSE;
		actor->state.command_list_index = NONE;
	}

	return result;
}

boolean actor_action_handle_surprise(
	long actor_index,
	short minimum_surprise_level)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	boolean result = FALSE;

	if (!actor->input.vehicle_passenger && actor->stimuli.surprise_level >= minimum_surprise_level)
	{
		real_vector2d alignment_vector;
		short animation_impulse;
		long unit_index;
		short hostility;

		if (actor->stimuli.surprise_has_vector)
		{
			alignment_vector = *(real_vector2d *)&actor->stimuli.surprise_vector;
			normalize2d(&alignment_vector);
			if (!(dot_product2d(&alignment_vector, (real_vector2d *)&actor->control.desired_facing_vector) >= 0.0f))
			{
				animation_impulse = 5;
				alignment_vector.i = -alignment_vector.i;
				alignment_vector.j = -alignment_vector.j;
			}
			else
			{
				animation_impulse = 4;
			}
		}
		else
		{
			alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
			normalize2d(&alignment_vector);
			animation_impulse = 4;
		}

		actor_move_animation_impulse(actor_index, animation_impulse, &alignment_vector);

		unit_index = NONE;
		hostility = 0;
		if (actor->stimuli.surprise_prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(actor->stimuli.surprise_prop_index);

			unit_index = prop->unit_index;
			hostility = prop->enemy ? 3 : 2;
		}
		ai_communication_event(41, actor->meta.unit_index, unit_index, hostility, NONE, NONE, NULL);

		if (variant_definition->ranged_combat.surprise_wildfire_time > 0.0f)
		{
			actor_combat_fire_wildly(actor_index, (long)(variant_definition->ranged_combat.surprise_wildfire_time * 30.0f));
		}
		if (variant_definition->ranged_combat.surprise_delay_time > 0.0f)
		{
			actor_combat_disable_bursts(actor_index, (long)(variant_definition->ranged_combat.surprise_delay_time * 30.0f));
		}

		actor_stimulus_was_surprised(actor_index);

		if (actor->stimuli.surprise_prop_index != NONE)
		{
			actor_situation_try_new_target(actor_index, actor->stimuli.surprise_prop_index);
		}

		result = TRUE;
	}

	actor->stimuli.surprise_level = 0;

	return result;
}

boolean actor_action_handle_panic_transition(
	long actor_index,
	short minimum_panic_level,
	boolean enforced_calm,
	short force_panic_level)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->stimuli.panic_type >= minimum_panic_level && !actor->input.vehicle_passenger)
	{
		if (actor->state.action == _actor_action_flee && actor->state.action_data.flee.panic_type > 0)
		{
			actor->state.action_data.flee.panic_type = MAX(actor->state.action_data.flee.panic_type, actor->stimuli.panic_type);
		}
		else if (actor->emotions.last_flee_failed_time == NONE || actor->emotions.last_flee_failed_time + 7 < game_time_get())
		{
			boolean forced = actor->stimuli.panic_type >= force_panic_level;

			match_assert(THIS_FILE, 661, actor->stimuli.panic_prop_index != 0x00000000);

			if (enforced_calm && !forced)
			{
				ai_communication_event(34, actor->meta.unit_index, NONE, NONE, NONE, NONE, NULL);
			}
			else
			{
				result = actor_action_try_to_panic(actor_index, actor->stimuli.panic_type, actor->stimuli.panic_prop_index, forced);
			}
		}
	}

	actor->stimuli.panic_type = _actor_panic_none;

	return result;
}

boolean actor_action_handle_berserking_from_attached_projectiles(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	struct actor_variant_definition *firing_variant_definition = actor_combat_get_firing_variant_definition(actor_index);
	boolean result = FALSE;

	if (actor->input.delayed_attached_projectile_index != NONE && actor->state.combat_status >= 5)
	{
		struct prop_datum *prop = prop_get(actor->target.target_prop_index);

		match_assert(THIS_FILE, 712, actor->target.target_prop_index != NONE);

		if (prop->distance < firing_variant_definition->ranged_combat.berserk_firing_range_upper_bound &&
			real_seed_random(get_global_random_seed_address()) < actor_definition->berserk.grenade_attached_chance)
		{
			actor->stimuli.berserk_type = MAX(actor->stimuli.berserk_type, _actor_berserk_attached_projectiles);
			result = TRUE;
		}
	}

	return result;
}

boolean actor_action_handle_vehicle_entry(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	long time = game_time_get();
	boolean result = FALSE;

	if (!(actor->state.action == _actor_action_flee && actor->state.action_data.flee.panic_type > 0) &&
		actor->state.action != _actor_action_obey &&
		(actor->emotions.last_vehicle_check_time == NONE || actor->emotions.last_vehicle_check_time + 45 < time))
	{
		real best_distance_squared;
		real best_attempt_distance;
		real best_continue_distance;
		long best_vehicle_index;
		union action_state_data action_data;

		actor->emotions.last_vehicle_check_time = time;
		best_distance_squared = REAL_MAX;
		best_attempt_distance = REAL_MAX;
		best_continue_distance = REAL_MAX;
		best_vehicle_index = NONE;

		if (TEST_FLAG(actor_definition->flags, 12))
		{
			struct prop_iterator iterator;
			struct prop_datum *prop;

			prop_iterator_new(&iterator, actor_index);
			while ((prop = prop_iterator_next(&iterator)) != NULL)
			{
				if (prop->state >= 2 && prop->state <= 3 && prop->player && !prop->enemy && prop->vehicle_index != NONE &&
					actor_action_allowed_to_enter_vehicle(actor_index, prop->vehicle_index))
				{
					struct unit_datum *vehicle = (struct unit_datum *)object_try_and_get_and_verify_type(prop->vehicle_index, _object_mask_vehicle);

					if (vehicle && vehicle->unit.driver_object_index == prop->unit_index)
					{
						real_point3d origin;
						real distance_squared;

						object_get_origin(prop->vehicle_index, &origin);
						distance_squared = distance_squared3d(&actor->input.position.body_position, &origin);
						if (distance_squared < 100.0f && distance_squared < best_distance_squared)
						{
							best_distance_squared = prop->distance * prop->distance;
							best_vehicle_index = prop->vehicle_index;
							best_attempt_distance = 8.0f;
							best_continue_distance = 10.0f;
						}
					}
				}
			}
		}

		if (best_vehicle_index == NONE && actor->state.certain_combat_timer >= 60)
		{
			short i;

			for (i = 0; i < ai_globals->enterable_vehicle_count; i++)
			{
				struct ai_vehicle_enterable *enterable = &ai_globals->enterable_vehicles[i];

				if (object_try_and_get_and_verify_type(enterable->vehicle_index, _object_mask_vehicle) &&
					actor_action_allowed_to_enter_vehicle(actor_index, enterable->vehicle_index))
				{
					real_point3d origin;
					real distance_squared;
					boolean match;

					object_get_origin(enterable->vehicle_index, &origin);
					distance_squared = distance_squared3d(&origin, &actor->input.position.body_position);
					if (!(distance_squared < best_distance_squared))
					{
						continue;
					}
					if (enterable->radius != REAL_MAX && distance_squared > enterable->radius * enterable->radius)
					{
						continue;
					}
					if (enterable->team_bitmask > 0 &&
						(actor->meta.team_index == NONE || !(enterable->team_bitmask & FLAG(actor->meta.team_index))))
					{
						continue;
					}
					if (enterable->actor_type_bitmask > 0 && !(enterable->actor_type_bitmask & FLAG(actor->meta.type)))
					{
						continue;
					}
					if (enterable->ai_indices_count > 0)
					{
						short j;

						match = FALSE;
						for (j = 0; j < enterable->ai_indices_count; j++)
						{
							long ai_index = enterable->ai_indices[j];

							if (ai_index != NONE)
							{
								match = DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
								if (match)
								{
									switch (AI_INDEX_GET_TYPE(ai_index))
									{
									case 1:
										match = actor->meta.platoon_index == AI_INDEX_GET_SUBINDEX(ai_index);
										break;

									case 2:
										match = actor->meta.squad_index == AI_INDEX_GET_SUBINDEX(ai_index);
										break;
									}
								}
								if (match)
								{
									break;
								}
							}
						}
						if (!match)
						{
							continue;
						}
					}

					best_vehicle_index = enterable->vehicle_index;
					best_distance_squared = distance_squared;
					best_attempt_distance = enterable->radius + 3.0f;
					best_continue_distance = enterable->radius + 6.0f;
				}
			}
		}

		if (best_vehicle_index != NONE &&
			action_vehicle_setup_impromptu(actor_index, best_vehicle_index, best_attempt_distance, best_continue_distance, &action_data.vehicle))
		{
			actor_action_change(actor_index, _actor_action_vehicle, &action_data);
			result = TRUE;
		}
	}

	return result;
}

static boolean actor_action_find_escape_from_danger(
	long actor_index,
	short *escape_direction_reference,
	real *escape_distance_reference,
	real_vector2d *alignment_vector_reference,
	boolean *escape_is_ledge_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct unit_datum *unit = unit_get(actor->meta.unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	real escape_distance = unit_definition->unit.dive_distance;
	boolean escape_is_ledge = FALSE;
	boolean escape_found = FALSE;
	short escape_direction = NONE;
	real_vector2d alignment_vector;

	match_assert(THIS_FILE, 1393, actor->danger_zone.danger_type > _actor_danger_zone_none);

	if (escape_distance > 0.0f)
	{
		struct actor_definition *actor_definition;
		real maximum_ledge_height;
		real_vector3d danger_vector;
		real_vector3d left_vector;
		real_vector3d right_vector;
		real_point3d left_point;
		real_point3d right_point;
		struct path_collision_result collision_result;
		boolean left_is_ledge;
		boolean right_is_ledge;
		boolean left_possible;
		boolean right_possible;
		boolean left_safe;
		boolean right_safe;
		real left_distance;
		real right_distance;

		set_real_vector2d(&alignment_vector, -actor->danger_zone.velocity.i, -actor->danger_zone.velocity.j);
		if (normalize2d(&alignment_vector) < 1.0f / 30.0f)
		{
			alignment_vector.i = actor->danger_zone.position.x - actor->input.position.body_position.x;
			alignment_vector.j = actor->danger_zone.position.y - actor->input.position.body_position.y;
			if (normalize2d(&alignment_vector) == 0.0f)
			{
				alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
				if (normalize2d(&alignment_vector) == 0.0f)
				{
					alignment_vector = *global_forward2d;
				}
			}
		}

		actor_definition = actor_definition_get(actor->meta.definition_index);
		maximum_ledge_height = TEST_FLAG(actor_definition->flags, 25) ? 8.0f : 0.0f;

		vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);
		set_real_vector3d(&left_vector, -alignment_vector.j, alignment_vector.i, 0.0f);
		set_real_vector3d(&right_vector, alignment_vector.j, -alignment_vector.i, 0.0f);
		point_from_line3d(&actor->input.position.body_position, &left_vector, escape_distance, &left_point);
		point_from_line3d(&actor->input.position.body_position, &right_vector, escape_distance, &right_point);

		left_possible = actor_move_try_evasion_vector(actor_index, (real_vector2d *)&left_vector, escape_distance,
			maximum_ledge_height, &left_is_ledge, &collision_result);
		left_distance = point_to_line_distance3d(&left_point, &actor->danger_zone.position, &danger_vector);
		left_safe = left_possible && left_distance > actor->danger_zone.danger_radius;

		right_possible = actor_move_try_evasion_vector(actor_index, (real_vector2d *)&right_vector, escape_distance,
			maximum_ledge_height, &right_is_ledge, &collision_result);
		right_distance = point_to_line_distance3d(&right_point, &actor->danger_zone.position, &danger_vector);
		right_safe = right_possible && right_distance > actor->danger_zone.danger_radius;

		if (left_possible)
		{
			if (right_possible)
			{
				real difference = left_distance - right_distance;

				if (left_is_ledge > right_is_ledge || left_safe > right_safe || difference > 0.3f)
				{
					escape_direction = _actor_evade_left;
					escape_found = TRUE;
					escape_is_ledge = left_is_ledge;
				}
				else if (right_is_ledge > left_is_ledge || right_safe > left_safe || difference < -0.3f)
				{
					escape_direction = _actor_evade_right;
					escape_found = TRUE;
					escape_is_ledge = right_is_ledge;
				}
				else
				{
					escape_direction = _actor_evade_random_side;
					escape_found = left_safe;
				}
			}
			else
			{
				escape_direction = _actor_evade_left;
				escape_is_ledge = left_is_ledge;
				escape_found = left_safe;
			}
		}
		else if (right_possible)
		{
			escape_found = right_safe;
			escape_direction = _actor_evade_right;
			escape_is_ledge = right_is_ledge;
		}
	}

	match_assert(THIS_FILE, 1484, escape_direction_reference && escape_distance_reference && alignment_vector_reference);

	*escape_direction_reference = escape_direction;
	*escape_distance_reference = escape_distance;
	*escape_is_ledge_reference = escape_is_ledge;
	*alignment_vector_reference = alignment_vector;

	return escape_found;
}

boolean actor_action_handle_active_cover_seeking(
	long actor_index,
	boolean allow_panicking,
	boolean force_panicking)
{
	struct actor_datum *actor = actor_get(actor_index);
#ifdef DEBUG
	struct actor_debug_info *debug_info = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean result = FALSE;

	if (actor->meta.timeslice)
	{
		AI_DEBUG_ONLY(debug_info->active_cover_valid = TRUE);
		AI_DEBUG_ONLY(debug_info->active_cover_decision = 4);
		AI_DEBUG_ONLY(debug_info->active_cover_target_visible_ticks = (short)(actor->target.target_last_visible_time == NONE ?
			1000 : game_time_get() - actor->target.target_last_visible_time));
		AI_DEBUG_ONLY(debug_info->active_cover_shield_vitality = actor->input.shield_vitality);

		if (actor->input.shield_vitality <= actor_definition->defensive.shield_fraction_hide)
		{
			short action_class = actor_action_class(actor_index);

			AI_DEBUG_ONLY(debug_info->active_cover_decision = 0);
			if (!actor->emotions.berserk && (action_class == _action_class_active || action_class == _action_class_pursuit))
			{
				AI_DEBUG_ONLY(debug_info->active_cover_decision = 1);
				if (actor->state.combat_status >= 2)
				{
					long time = game_time_get();

					AI_DEBUG_ONLY(debug_info->active_cover_decision = 2);
					if (actor->emotions.last_active_cover_seeking_time == NONE ||
						time >= actor->emotions.last_active_cover_seeking_time + 30)
					{
						AI_DEBUG_ONLY(debug_info->active_cover_decision = 3);
						actor->emotions.last_active_cover_seeking_time = time;
						if (actor_action_allow_cover_seeking(actor_index, FALSE))
						{
							AI_DEBUG_ONLY(debug_info->active_cover_decision = 5);
							if (actor_action_try_to_seek_cover(actor_index, TRUE, FALSE))
							{
								AI_DEBUG_ONLY(debug_info->active_cover_decision = 6);
								result = TRUE;
							}
							else if (allow_panicking &&
								actor_action_try_to_panic(actor_index, 4, actor->target.target_prop_index, force_panicking))
							{
								AI_DEBUG_ONLY(debug_info->active_cover_decision = 7);
								result = TRUE;
							}
						}
					}
				}
			}
		}
	}

	return result;
}

boolean actor_action_handle_combat_selection(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	struct actor_variant_definition *firing_variant_definition = actor_combat_get_firing_variant_definition(actor_index);
	boolean result = FALSE;
	struct prop_datum *prop = NULL;
	real target_distance = REAL_MAX;
	union action_state_data action_data;

	if (actor->target.target_prop_index != NONE)
	{
		prop = prop_get(actor->target.target_prop_index);
		target_distance = prop->distance;

		if (actor->state.action == _actor_action_charge && actor->state.action_data.charge.goal == 1)
		{
			if (prop->currently_damaging_me ||
				(prop->shooting && prop->quantized_distance <= 1) ||
				(actor_definition->defensive.stalking_discovery_time > 0.0f &&
				actor->state.action_data.charge.stalking_discovery_timer >= (short)(actor_definition->defensive.stalking_discovery_time * 30.0f)))
			{
				if (target_distance > firing_variant_definition->ranged_combat.combat_range_upper_bound)
				{
					result = actor_action_try_to_seek_cover(actor_index, FALSE, FALSE);
				}
				if (!result)
				{
					actor_berserk(actor_index, TRUE);
				}
			}
		}

		if (!(actor_has_ranged_weapon(actor_index) && (prop->vehicle_index != NONE || prop->swarm)) &&
			!(actor->state.action == _actor_action_charge &&
			(actor->state.action_data.charge.goal == 2 || actor->state.action_data.charge.goal == 3)) &&
			!result &&
			!actor->meta.swarm &&
			actor->input.vehicle_index == NONE &&
			actor->control.fire_state != 2)
		{
			struct unit_datum *unit = unit_get(actor->meta.unit_index);
			long time = game_time_get();
			boolean berserk = actor->emotions.berserk;
			real delay;
			real melee_range;

			if (!actor_has_ranged_weapon(actor_index) && !TEST_FLAG(actor_definition->flags, 17))
			{
				berserk = TRUE;
			}

			if (actor->emotions.berserk)
			{
				delay = 0.0f;
			}
			else
			{
				delay = actor_definition->berserk.melee_attack_delay_timer;
			}
			delay *= game_difficulty_get_value(_game_difficulty_melee_delay_scale);
			delay += game_difficulty_get_value(_game_difficulty_melee_delay_bonus);

			melee_range = berserk ? variant_definition->ranged_combat.berserk_melee_range : variant_definition->ranged_combat.melee_range;

			if ((actor->emotions.last_melee_check_time == NONE || actor->emotions.last_melee_check_time + 10 < time) &&
				target_distance <= melee_range &&
				(!actor->external_orders.disable_charging ||
				target_distance <= MAX(0.0f, actor_definition->berserk.melee_attack_range) + 0.8f) &&
				(actor->emotions.last_melee_attack_time == NONE ||
				!(delay * 30.0f + actor->emotions.last_melee_attack_time >= time)))
			{
				actor_has_ranged_weapon(actor_index);
				actor->emotions.last_melee_check_time = time;
				if (action_charge_setup(actor_index, 2, &action_data.charge))
				{
					actor_action_change(actor_index, _actor_action_charge, &action_data);
					result = TRUE;
				}
			}
		}

		if (actor->state.action != _actor_action_charge && !actor->external_orders.disable_charging && !result &&
			actor->input.vehicle_driver_type > 0)
		{
			struct vehicle_datum *vehicle = (struct vehicle_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
			struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, *(long *)vehicle);
			long last_time = actor->emotions.last_vehicle_charge_time;

			if (last_time == NONE || vehicle_definition->vehicle.ai_charge_repeat_time * 30.0f + last_time < game_time_get())
			{
				if (actor->input.vehicle_driver_type == 4 &&
					target_distance > firing_variant_definition->ranged_combat.melee_range &&
					prop->line_of_sight == 0)
				{
					if (action_charge_setup(actor_index, 4, &action_data.charge))
					{
						actor_action_change(actor_index, _actor_action_charge, &action_data);
						result = TRUE;
					}
				}
			}
		}
	}

	if (!result)
	{
		boolean charge = actor->emotions.forced_to_charge && !actor->external_orders.disable_charging;
		boolean restart = FALSE;

		if (!actor->external_orders.disable_charging && !actor_has_ranged_weapon(actor_index) &&
			TEST_FLAG(actor_definition->flags, 24))
		{
			charge = TRUE;
		}

		if (actor->state.action == _actor_action_charge)
		{
			short goal = actor->state.action_data.charge.goal;

			if (goal == 2 || goal == 3)
			{
				if (!actor->state.action_data.charge.finished_melee_attack &&
					!actor->state.action_data.charge.aborted_melee_attack &&
					!actor->state.action_data.charge.unable_to_advance)
				{
					charge = TRUE;
				}
				else
				{
					restart = TRUE;
				}
			}
			else if (actor->external_orders.disable_charging)
			{
				charge = FALSE;
			}
			else if (goal == 4 || goal == 5)
			{
				if (!actor->state.action_data.charge.unable_to_advance && actor->input.vehicle_driver_type > 1)
				{
					charge = TRUE;
					if (goal == 4)
					{
						struct vehicle_datum *vehicle = (struct vehicle_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
						struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, *(long *)vehicle);

						if (actor->control.path.at_destination &&
							actor->control.path.destination_orders.destination_type == 5 &&
							actor->control.path.destination_orders.prop.prop_index == actor->target.target_prop_index)
						{
							charge = FALSE;
						}
						else if (target_distance < vehicle_definition->vehicle.ai_strafing_stop_range)
						{
							charge = FALSE;
						}
						else if (vehicle_definition->vehicle.ai_strafing_stop_range * 2.0f > target_distance &&
							dot_product3d(&actor->input.facing_vector, &prop->actor_to_prop) < 0.5f)
						{
							charge = FALSE;
						}
					}
				}
				else
				{
					restart = TRUE;
				}
			}
		}

		if (charge && (restart || actor->state.action != _actor_action_charge))
		{
			if (action_charge_setup(actor_index, 0, &action_data.charge))
			{
				actor_action_change(actor_index, _actor_action_charge, &action_data);
				result = TRUE;
			}
			else
			{
				charge = FALSE;
			}
		}

		if (!charge && !result && actor->state.action != _actor_action_fight)
		{
			boolean success = action_fight_setup(actor_index, &action_data.fight);

			match_assert(THIS_FILE, 2171, success);
			actor_action_change(actor_index, _actor_action_fight, &action_data);
			result = TRUE;
		}

		if (!result)
		{
			if (charge)
			{
				match_assert(THIS_FILE, 2182, actor->state.action == _actor_action_charge);

				{
					short goal = actor->state.action_data.charge.goal;

					if (goal == 2 || goal == 3)
					{
						match_assert(THIS_FILE, 2185, !actor->state.action_data.charge.finished_melee_attack && !actor->state.action_data.charge.aborted_melee_attack && !actor->state.action_data.charge.unable_to_advance);
					}
					else if (goal == 4 || goal == 5)
					{
						match_assert(THIS_FILE, 2189, !actor->state.action_data.charge.unable_to_advance);
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 2194, actor->state.action == _actor_action_fight);
			}
		}
	}

	return result;
}

boolean actor_action_handle_lost_contact(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	struct encounter_datum *encounter = actor->meta.encounter_index == NONE ? NULL : encounter_get(actor->meta.encounter_index);
	boolean handled = FALSE;
	boolean stand_down = FALSE;
	boolean postcombat = FALSE;
	union action_state_data action_data;

	if (encounter && encounter->stand_down && actor->state.combat_status <= 2 &&
		actor->state.artificial_combat_status == 0 && actor->state.suspicion_combat_status == 0)
	{
		stand_down = TRUE;
	}

	if (actor->external_orders.postcombat_type > 0 && actor->state.combat_status <= 2 &&
		actor->state.suspicion_combat_status == 0)
	{
		postcombat = TRUE;
	}

	if (actor->state.mode >= _actor_mode_combat || actor_action_class(actor_index) != _action_class_noncombat)
	{
		if (!actor->input.vehicle_passenger && !postcombat && !stand_down && actor->state.combat_status >= 2)
		{
			struct prop_datum *prop = actor->target.target_prop_index == NONE ? NULL : prop_get(actor->target.target_prop_index);
			boolean tenacious = FALSE;
			boolean allow_target_uncover = FALSE;
			boolean allow_uncover_search = FALSE;
			boolean allow_target_search = FALSE;
			boolean allow_pursuit = FALSE;
			boolean allow_pursuit_search = FALSE;
			boolean allow_wait = FALSE;

			if (!prop || !prop->abandoned_search)
			{
				short when_to_search_at_target = actor_type_get_when_to_search_at_target(actor->meta.type);
				short when_to_pursue = actor_type_get_when_to_pursue(actor->meta.type);
				short when_to_search_pursuit = actor_type_get_when_to_search_pursuit(actor->meta.type);
				boolean pursuit_controller = actor_type_get_pursuit_controller(actor->meta.type);
				long group_pursuit_restriction = 0;
				boolean controlled_by_group = FALSE;
				boolean wait_after_pursuit = FALSE;

				if (prop)
				{
					allow_uncover_search = TRUE;
					allow_target_uncover = TRUE;
				}
				allow_pursuit = TRUE;
				allow_target_search = TRUE;
				allow_pursuit_search = TRUE;

				if (actor->meta.encounter_index != NONE)
				{
					encounter_modify_pursuit_desires(actor->meta.encounter_index, actor->meta.squad_index, &tenacious,
						(short *)&group_pursuit_restriction, &pursuit_controller, &when_to_search_at_target,
						&when_to_pursue, &when_to_search_pursuit);

					if (actor->meta.swarm)
					{
						allow_target_search = TRUE;
						allow_uncover_search = TRUE;
						allow_target_uncover = TRUE;
						allow_pursuit_search = TRUE;
						allow_pursuit = TRUE;
					}
					else
					{
						encounter_determine_pursuit_availability(actor->meta.encounter_index, actor_index,
							(short)group_pursuit_restriction, pursuit_controller, &allow_target_uncover,
							&allow_uncover_search, &allow_target_search, &allow_pursuit, &allow_pursuit_search,
							&controlled_by_group, &wait_after_pursuit, &allow_wait);
					}
				}

				actor_action_determine_pursuit_options(actor_index, when_to_search_at_target, when_to_pursue,
					when_to_search_pursuit, controlled_by_group, wait_after_pursuit, FALSE,
					actor->emotions.forced_to_charge, &allow_target_uncover, &allow_uncover_search,
					&allow_target_search, &allow_pursuit, &allow_pursuit_search, &allow_wait);
			}

			if (actor->firing_positions.pursuit_prop_index != actor->target.target_prop_index)
			{
				actor->firing_positions.pursuit_positions_count = 0;
				actor->firing_positions.pursuit_prop_index = actor->target.target_prop_index;
				actor->firing_positions.pursuit_fired_at_orphan = FALSE;
				actor->firing_positions.pursuit_communicated_lost_contact = FALSE;
			}

			if (allow_target_uncover &&
				action_uncover_setup_target(actor_index, allow_target_search, &action_data.uncover))
			{
				actor_action_change(actor_index, _actor_action_uncover, &action_data);
				handled = TRUE;
			}
			else
			{
				actor_perception_tried_to_uncover(actor_index, actor->target.target_prop_index);

				if (allow_target_search &&
					action_search_setup_target(actor_index, actor->emotions.forced_to_charge, &action_data.search))
				{
					actor_action_change(actor_index, _actor_action_search, &action_data);
					handled = TRUE;
				}
				else
				{
					actor_perception_tried_to_search(actor_index, actor->target.target_prop_index);

					if (actor->firing_positions.pursuit_fired_at_orphan && !actor->firing_positions.pursuit_communicated_lost_contact)
					{
						ai_communication_event(13, actor->meta.unit_index, actor_target_unit_index(actor_index), NONE, NONE, NONE, NULL);
						actor->firing_positions.pursuit_communicated_lost_contact = TRUE;
					}

					if (allow_pursuit)
					{
						short firing_position_index = NONE;
						boolean continuing_uncover = FALSE;
						boolean started = FALSE;

						actor->state.searching = TRUE;

						if (actor->meta.swarm)
						{
							if (allow_pursuit_search &&
								action_search_setup_undirected(actor_index, tenacious, &action_data.search))
							{
								actor_action_change(actor_index, _actor_action_search, &action_data);
								started = TRUE;
							}
						}
						else
						{
							if (actor->state.action == _actor_action_uncover && allow_pursuit_search &&
								actor->state.action_data.uncover.pursuit_location.type == 1)
							{
								firing_position_index = actor->state.action_data.uncover.pursuit_location.firing_position_index;
								continuing_uncover = TRUE;
							}

							if (firing_position_index == NONE)
							{
								short maximum_positions = actor->external_orders.pursuit_group_prop_index == NONE ?
									actor_definition->pursuit.uncoordinated_pursuit_positions :
									actor_definition->pursuit.coordinated_pursuit_positions;

								if (tenacious || actor->firing_positions.pursuit_prop_index != actor->target.target_prop_index ||
									actor->firing_positions.pursuit_positions_count < maximum_positions)
								{
									struct firing_position_evaluation_context context;
									struct firing_position best_position;
									long owner;
									struct path_state path_state;
									boolean path_state_valid;

									csmemset(&context, 0, sizeof(context));
									context.evaluation_mode = 5;
									context.evaluation_data.pursue.orphan_prop_index = actor->target.target_prop_index;
									context.evaluation_data.pursue.last_perceived_time = prop == NULL ? NONE : prop->last_perceived_time;
									context.evaluation_data.pursue.tenacious = tenacious;
									context.find_path_direction_from_target = actor->target.target_prop_index != NONE;
									context.allowed_position_mask = actor_get_firing_position_group(actor_index, 5, FALSE);
									context.maximum_search_range = 20.0f;

									firing_position_index = actor_select_firing_position(actor_index, &context, &best_position,
										&owner, &path_state, &path_state_valid);
								}
							}

							if (firing_position_index != NONE)
							{
								if (!continuing_uncover &&
									action_uncover_setup_pursuit(actor_index, firing_position_index, &action_data.uncover))
								{
									actor_action_change(actor_index, _actor_action_uncover, &action_data);
									started = TRUE;
								}
								else if (allow_pursuit_search &&
									action_search_setup_pursuit(actor_index, firing_position_index, tenacious, &action_data.search))
								{
									actor_action_change(actor_index, _actor_action_search, &action_data);
									started = TRUE;
								}
							}
						}

						if (started)
						{
							long orphan_time;

							handled = TRUE;
							orphan_time = prop == NULL ? NONE : prop->last_perceived_time;
							if (actor->meta.encounter_index != NONE &&
								encounter_mark_examined_pursuit_position(actor->meta.encounter_index, actor_index, firing_position_index, orphan_time))
							{
								if (actor->firing_positions.pursuit_positions_count == 0)
								{
									ai_communication_event(16, actor->meta.unit_index, NONE, NONE, NONE, NONE, NULL);
								}
								actor->firing_positions.pursuit_positions_count++;
							}
						}
					}

					if (!handled)
					{
						if (actor->firing_positions.pursuit_positions_count > 0 && actor->meta.unit_index != NONE)
						{
							ai_communication_event(19, actor->meta.unit_index, NONE, NONE, NONE, NONE, NULL);
						}

						if (!actor->meta.swarm && allow_wait && action_wait_setup(actor_index, allow_pursuit, &action_data.wait))
						{
							actor_action_change(actor_index, _actor_action_wait, &action_data);
							handled = TRUE;
						}
					}
				}
			}
		}

		if (postcombat)
		{
			if (actor->state.action == _actor_action_guard && actor->state.action_data.guard.post_combat)
			{
				handled = TRUE;
			}
			else if (action_guard_setup_postcombat(actor_index, &action_data.guard))
			{
				actor_action_change(actor_index, _actor_action_guard, &action_data);
				handled = TRUE;
			}
		}

		if (!handled && stand_down)
		{
			match_assert(THIS_FILE, 2629, encounter);
			handled = actor_action_set_default_state(actor_index, NONE);
		}

		if (!handled && actor_action_class(actor_index) != _action_class_passive)
		{
			long wait_ticks = 0;
			boolean success;

			if (!(actor->state.action == _actor_action_search && !actor->state.action_data.search.search_failed) &&
				actor->state.action != _actor_action_wait)
			{
				wait_ticks = 90;
			}

			actor_perception_abandoned_search(actor_index, actor->target.target_prop_index);
			success = action_guard_setup_find_position(actor_index, wait_ticks, &action_data.guard);
			match_assert(THIS_FILE, 2658, success);
			actor_action_change(actor_index, _actor_action_guard, &action_data);
			handled = TRUE;
		}
	}
	else
	{
		handled = TRUE;
	}

	match_assert(THIS_FILE, 2663, handled || (actor_action_class(actor_index) == _action_class_passive));

	return handled;
}

boolean actor_action_handle_done_fleeing(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->state.action == _actor_action_flee && actor->state.action_data.flee.done_fleeing)
	{
		union action_state_data action_data;
		boolean success = action_guard_setup_from_fleeing(actor_index, &actor->state.action_data.flee, &action_data.guard);

		match_assert(THIS_FILE, 2681, success);
		actor_action_change(actor_index, _actor_action_guard, &action_data);
		result = TRUE;
	}

	return result;
}

boolean actor_action_handle_combat_status(
	long actor_index,
	boolean allow_initiative,
	boolean force_decision)
{
	struct actor_datum *actor = actor_get(actor_index);
	short action_class = actor_action_class(actor_index);
	boolean result = FALSE;
	boolean initiative = force_decision ? TRUE : allow_initiative;

	switch (action_class)
	{
	case _action_class_passive:
	case _action_class_transitory:
		if (initiative)
		{
			if (actor->state.combat_status >= 5)
			{
				result = actor_action_handle_combat_selection(actor_index);
			}
			else if (actor->state.combat_status >= 2 || actor->state.action == _actor_action_alert ||
				(actor->state.combat_status == 0 &&
				(actor->external_orders.stand_down || actor->external_orders.postcombat_type > 0)))
			{
				result = actor_action_handle_lost_contact(actor_index);
			}
		}
		break;

	case _action_class_noncombat:
		break;

	case _action_class_active:
		if (actor->state.combat_status >= 4)
		{
			result = actor_action_handle_combat_selection(actor_index);
		}
		else
		{
			result = actor_action_handle_lost_contact(actor_index);
		}
		break;

	case _action_class_pursuit:
		if (initiative && actor->state.combat_status >= 4)
		{
			result = actor_action_handle_combat_selection(actor_index);
		}
		else if (actor->state.combat_status < 2)
		{
			result = actor_action_handle_lost_contact(actor_index);
		}
		else if (actor->target.target_prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(actor->target.target_prop_index);

			if (actor->target.target_prop_index != actor->firing_positions.pursuit_prop_index ||
				(!prop->tried_to_uncover &&
				!(actor->state.action == _actor_action_uncover && actor->state.action_data.uncover.pursuit_location.type == 0)) ||
				(!prop->tried_to_search &&
				!(actor->state.action == _actor_action_uncover && actor->state.action_data.uncover.pursuit_location.type == 0) &&
				!(actor->state.action == _actor_action_search && actor->state.action_data.search.pursuit_location.type == 0)))
			{
				result = actor_action_handle_lost_contact(actor_index);
			}
		}
		break;

	default:
		match_halt(THIS_FILE, 2841);
		break;
	}

	if (!result && force_decision)
	{
		result = actor_action_handle_lost_contact(actor_index);
	}

	return result;
}

boolean actor_action_handle_combat_failure(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->state.action == _actor_action_charge)
	{
		short goal = actor->state.action_data.charge.goal;

		if (goal == 2 || goal == 3)
		{
			if (actor->state.action_data.charge.finished_melee_attack ||
				actor->state.action_data.charge.aborted_melee_attack ||
				actor->state.action_data.charge.unable_to_advance)
			{
				result = actor_action_handle_combat_selection(actor_index);
			}
		}
		else if (goal == 4 || goal == 5)
		{
			if (actor->state.action_data.charge.unable_to_advance)
			{
				result = actor_action_handle_combat_selection(actor_index);
			}
		}
	}

	return result;
}

boolean actor_action_handle_exit_pursuit(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;
	boolean lost_contact = FALSE;

	switch (actor->state.action)
	{
	case _actor_action_wait:
		if (actor->state.action_data.wait.wait_done)
		{
			actor_perception_abandoned_search(actor_index, actor->target.target_prop_index);
			lost_contact = TRUE;
		}
		break;

	case _actor_action_search:
		if (actor->state.action_data.search.search_done)
		{
			if (actor->state.action_data.search.pursuit_location.type == 0)
			{
				actor_perception_tried_to_search(actor_index, actor->target.target_prop_index);
			}
			lost_contact = TRUE;
		}
		break;

	case _actor_action_uncover:
		if (actor->state.action_data.uncover.uncover_done)
		{
			if (actor->state.action_data.uncover.pursuit_location.type == 0)
			{
				actor_perception_tried_to_uncover(actor_index, actor->target.target_prop_index);
			}
			lost_contact = TRUE;
		}
		break;
	}

	if (lost_contact)
	{
		result = actor_action_handle_lost_contact(actor_index);
	}

	return result;
}

boolean actor_action_try_to_throw_grenade(
	long actor_index,
	boolean known_trajectory)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct unit_datum *unit = unit_get(actor->meta.unit_index);
	boolean result = FALSE;

	if (!unit_is_busy(actor->meta.unit_index) && !(unit->object.current_body_damage > 0.0f))
	{
		if (!known_trajectory && !actor_action_test_grenade(actor_index))
		{
			actor->control.grenade_trying_to_throw = FALSE;
		}

		if (actor->control.grenade_trying_to_throw)
		{
			real_vector2d direction;

			direction.i = actor->control.grenade_current_target.x - actor->input.position.body_position.x;
			direction.j = actor->control.grenade_current_target.y - actor->input.position.body_position.y;

			if (normalize2d(&direction) > 0.0f &&
				!(dot_product2d(&direction, (real_vector2d *)&actor->input.facing_vector) < 0.8660254f))
			{
				actor->orders.combat.throw_grenade = TRUE;
				actor->control.grenade_trying_to_throw = FALSE;
				if (actor->meta.encounter_index != NONE)
				{
					struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);

					encounter->last_grenade_throw_time = game_time_get();
				}
				result = TRUE;
			}
		}
	}

	return result;
}

boolean actor_action_consider_grenade(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	boolean result = FALSE;

	if (actor->control.grenade_trying_to_throw)
	{
		result = TRUE;
	}
	else if (ai_globals->grenades_enabled &&
		variant_definition->grenade_combat.grenade_type != NONE &&
		variant_definition->grenade_combat.trajectory_type != NONE)
	{
		long time = game_time_get();

		if (actor->control.grenade_last_check_time == NONE ||
			time >= variant_definition->grenade_combat.throw_grenade_delay * 30.0f + actor->control.grenade_last_check_time)
		{
			real chance = variant_definition->grenade_combat.throw_grenade_chance;

			chance *= game_difficulty_get_team_value(_game_difficulty_grenade_chance_scale, actor->meta.team_index);
			actor->control.grenade_last_check_time = time;

			if (real_seed_random(get_global_random_seed_address()) < chance && actor_action_test_grenade(actor_index))
			{
				actor->control.grenade_trying_to_throw = TRUE;
				actor_action_try_to_throw_grenade(actor_index, TRUE);
				result = TRUE;
			}
		}
	}

	return result;
}

boolean actor_action_try_to_evade(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->input.vehicle_index == NONE &&
		!actor_move_animation_busy(actor_index) &&
		!actor->control.moving &&
		actor->target.target_prop_index != NONE)
	{
		struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
		struct unit_definition *unit_definition = unit_definition_get(unit_get(actor->meta.unit_index)->definition_index);
		struct prop_datum *prop = prop_get(actor->target.target_prop_index);

		if (unit_definition->unit.evade_distance > 0.0f)
		{
			real_vector2d direction;

			if ((TEST_FLAG(actor_definition->flags, 21) ?
				dot_product3d(&prop->actor_to_prop, &actor->input.facing_vector) :
				(direction = *(real_vector2d *)&prop->actor_to_prop,
				normalize2d(&direction) > 0.0f ? dot_product2d(&direction, (real_vector2d *)&actor->input.facing_vector) : 1.0f)) > 0.4f)
			{
				real_vector2d alignment_vector;
				short evade_direction;
				boolean is_ledge;
				struct path_collision_result collision_result;

				evade_direction = _actor_evade_random_side;
				alignment_vector = *(real_vector2d *)&prop->actor_to_prop;
				normalize2d(&alignment_vector);

				if (actor_move_try_evasion_direction(actor_index, &alignment_vector, unit_definition->unit.evade_distance,
					&evade_direction, 0.0f, &is_ledge, &collision_result))
				{
					short animation_impulse;

					if (evade_direction == _actor_evade_right)
					{
						animation_impulse = 7;
					}
					else
					{
						match_assert(THIS_FILE, 3299, evade_direction == _actor_evade_left);
						animation_impulse = 6;
					}

					if (unit_test_animation_impulse(actor->meta.unit_index, animation_impulse))
					{
						result = actor_move_animation_impulse(actor_index, animation_impulse, &alignment_vector);
					}
				}
			}
		}
	}

	return result;
}

boolean actor_action_try_to_dive(
	long actor_index,
	short escape_direction,
	real dive_distance,
	real_vector2d *alignment_vector,
	real maximum_ledge_height)
{
	struct actor_datum *actor = actor_get(actor_index);
#ifdef DEBUG
	struct actor_debug_info *debug_info = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	boolean is_ledge = FALSE;
	struct path_collision_result collision_result;
	boolean result = FALSE;

	AI_DEBUG_ONLY(debug_info->dive_decision_time = game_time_get());

	if (actor->input.vehicle_index == NONE &&
		actor_move_try_evasion_direction(actor_index, alignment_vector, dive_distance, &escape_direction,
		maximum_ledge_height, &is_ledge, &collision_result))
	{
		real_vector2d direction;
		real_vector2d facing;
		real_vector2d left;
		real scores[4];
		real best_score;
		short animation_impulse;
		short animation_direction;
		struct dive_possibility const *possibility;

		switch (escape_direction)
		{
		case _actor_evade_left:
			set_real_vector2d(&direction, -alignment_vector->j, alignment_vector->i);
			break;

		case _actor_evade_right:
			set_real_vector2d(&direction, alignment_vector->j, -alignment_vector->i);
			break;

		case _actor_evade_forward:
			set_real_vector2d(&direction, alignment_vector->i, alignment_vector->j);
			break;

		case _actor_evade_back:
			set_real_vector2d(&direction, alignment_vector->i, alignment_vector->j);
			break;

		default:
			match_halt(THIS_FILE, 3364);
			break;
		}

		set_real_vector2d(&left, -actor->input.facing_vector.j, actor->input.facing_vector.i);
		animation_impulse = NONE;
		animation_direction = NONE;
		best_score = -0.5f;

		scores[2] = dot_product2d(&direction, (real_vector2d *)&actor->input.facing_vector);
		scores[0] = dot_product2d(&direction, &left);
		scores[3] = -scores[2];
		scores[1] = -scores[0];

		for (possibility = global_dive_animation_table; possibility->animation_impulse != NONE; possibility++)
		{
			match_assert(THIS_FILE, 3390, (possibility->animation_direction >= 0) && (possibility->animation_direction < 4));

			if (scores[possibility->animation_direction] + possibility->bias > best_score &&
				unit_test_animation_impulse(actor->meta.unit_index, possibility->animation_impulse))
			{
				animation_impulse = possibility->animation_impulse;
				animation_direction = possibility->animation_direction;
				best_score = scores[animation_direction] + possibility->bias;
			}
		}

		if (animation_impulse == NONE)
		{
			AI_DEBUG_ONLY(debug_info->dive_decision = 2);
		}
		else
		{
			real_vector2d animation_vector;

			switch (animation_direction)
			{
			case _actor_evade_left:
				set_real_vector2d(&animation_vector, direction.j, -direction.i);
				break;

			case _actor_evade_right:
				set_real_vector2d(&animation_vector, -direction.j, direction.i);
				break;

			case _actor_evade_forward:
				animation_vector = direction;
				break;

			case _actor_evade_back:
				animation_vector = direction;
				break;

			default:
				match_halt(THIS_FILE, 3433);
				break;
			}

			result = actor_move_animation_impulse(actor_index, animation_impulse, &animation_vector);
			if (result)
			{
				ai_communication_event(44, actor->meta.unit_index, NONE, NONE, NONE, NONE, NULL);
				AI_DEBUG_ONLY(debug_info->dive_decision = 4);
			}
			else
			{
				AI_DEBUG_ONLY(debug_info->dive_decision = 3);
			}
		}
	}
	else
	{
		AI_DEBUG_ONLY(debug_info->dive_decision = 1);
	}

	return result;
}

boolean actors_searching_same_position(
	long actor_index,
	long friend_actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_datum *friend_actor = actor_get(friend_actor_index);
	struct pursuit_location *location = actor_get_pursuit_location(actor_index);
	struct pursuit_location *friend_location = actor_get_pursuit_location(friend_actor_index);
	boolean result = FALSE;

	if (location && friend_location)
	{
		if (location->type == 0 && friend_location->type == 0)
		{
			struct prop_datum *prop = (struct prop_datum *)datum_try_and_get(prop_data, actor->target.target_prop_index);
			struct prop_datum *friend_prop = (struct prop_datum *)datum_try_and_get(prop_data, friend_actor->target.target_prop_index);

			if (prop && friend_prop && distance_squared3d(&prop->body_position, &friend_prop->body_position) < 0.7f * 0.7f)
			{
				result = TRUE;
			}
		}
		else if (location->type == 1 && friend_location->type == 1)
		{
			result = location->firing_position_index == friend_location->firing_position_index;
		}
		else if (location->type == 2 && friend_location->type == 2)
		{
			result = TRUE;
		}
	}

	return result;
}

long actor_pursuit_find_nearby_actors(
	long actor_index,
	boolean pursuit_coordinator)
{
	struct actor_datum *actor = actor_get(actor_index);
	short desired_count = pursuit_coordinator ? 2 : 1;
	long count = 0;
	long best_prop_index = NONE;
	real best_distance = REAL_MAX;
	struct prop_iterator iterator;
	struct prop_datum *prop;

	prop_iterator_new(&iterator, actor_index);
	while ((prop = prop_iterator_next(&iterator)) != NULL)
	{
		if (!prop->enemy && !prop->dead && prop->actor_index != NONE &&
			(!pursuit_coordinator || (prop->state >= 2 && prop->state <= 3)) &&
			actor_pursuit_consider_nearby_actor(actor_index, pursuit_coordinator, prop->actor_index))
		{
			count++;
			if (prop->distance < best_distance)
			{
				best_prop_index = iterator.index;
				best_distance = prop->distance;
			}
		}
	}

	if (count < desired_count && actor->meta.encounter_index != NONE)
	{
		struct encounter_actor_iterator actor_iterator;
		struct actor_datum *friend_actor;

		encounter_actor_iterator_new(&actor_iterator, actor->meta.encounter_index);
		while ((friend_actor = encounter_actor_iterator_next(&actor_iterator)) != NULL)
		{
			if (friend_actor->meta.unit_index != NONE &&
				actor_pursuit_consider_nearby_actor(actor_index, pursuit_coordinator, actor_iterator.index))
			{
				long prop_index = prop_get_active_by_unit_index(actor_index, friend_actor->meta.unit_index);

				if (prop_index == NONE)
				{
					prop_index = prop_get_base_by_unit_index(actor_index, friend_actor->meta.unit_index, TRUE, FALSE);
				}
				if (prop_index != NONE)
				{
					real distance = distance3d(&actor->input.position.body_position, &friend_actor->input.position.body_position);

					count++;
					if (distance < best_distance)
					{
						best_distance = distance;
						best_prop_index = prop_index;
					}
					if (count >= desired_count)
					{
						break;
					}
				}
			}
		}
	}

	actor->external_orders.pursuit_group_prop_index = best_prop_index;

	return count;
}

boolean actor_action_handle_berserk_transition(
	long actor_index,
	short berserk_level)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->stimuli.berserk_type >= berserk_level && !actor->emotions.berserk)
	{
		actor_berserk(actor_index, TRUE);
		if (actor->state.combat_status >= 4)
		{
			result = actor_action_handle_combat_selection(actor_index);
		}
	}

	actor->stimuli.berserk_type = _actor_berserk_none;

	return result;
}

boolean actor_action_handle_combat_transition(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->state.mode < _actor_mode_combat && actor->stimuli.combat_transition != 0)
	{
			union action_state_data action_data;

			actor->state.mode = _actor_mode_combat;
			if (action_guard_setup_from_combat_transition(actor_index, &action_data.guard))
			{
				actor_action_change(actor_index, _actor_action_guard, &action_data);
			}
			else
			{
				actor_action_handle_combat_selection(actor_index);
			}
			actor->stimuli.combat_transition = 0;
			result = TRUE;
	}
	else if (actor->state.mode == _actor_mode_combat && actor->state.combat_status == 0)
	{
		actor_action_class(actor_index);
	}

	return result;
}

boolean actor_action_handle_grenade_throwing(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	boolean result = FALSE;

	if (actor->target.target_type >= 5 &&
		!(actor->state.action == _actor_action_flee && actor->state.action_data.flee.panic_type > 0))
	{
		struct prop_datum *prop = prop_get(actor->target.target_prop_index);

		switch (variant_definition->grenade_combat.stimulus_type)
		{
		case 2:
			if (prop->swarm || (actor->state.action == _actor_action_flee && actor->state.action_data.flee.panic_type == 0))
			{
				result = actor_action_consider_grenade(actor_index);
			}
			break;

		case 1:
			if (actor->state.combat_status >= 5)
			{
				result = actor_action_consider_grenade(actor_index);
			}
			break;
		}

		if (actor->control.grenade_trying_to_throw)
		{
			actor_action_try_to_throw_grenade(actor_index, FALSE);
		}
	}
	else
	{
		actor->control.grenade_trying_to_throw = FALSE;
	}

	return result;
}

boolean actor_action_handle_evasion(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	long time = game_time_get();
	boolean result = FALSE;
	real threshold;

	if (actor->emotions.unopposable_retreat_timer > 0 && actor->input.vehicle_index == NONE)
	{
		struct prop_datum *prop = prop_get(actor->emotions.unopposable_retreat_prop_index);

		if (prop->unopposable_enemy && (prop->line_of_sight == 0 || prop->line_of_sight == 1) &&
			(actor->emotions.last_defensive_cover_seeking_time == NONE ||
			actor->emotions.last_defensive_cover_seeking_time + 30 <= time))
		{
			actor->emotions.last_defensive_cover_seeking_time = time;
			if (actor_action_allow_cover_seeking(actor_index, TRUE))
			{
				if (actor_action_try_to_seek_cover(actor_index, FALSE, TRUE))
				{
					result = TRUE;
				}
				else if (TEST_FLAG(actor_definition->flags, 22) &&
					actor_action_try_to_panic(actor_index, 5, actor->emotions.unopposable_retreat_prop_index, FALSE))
				{
					result = TRUE;
				}
			}
		}
	}

	if (!result)
	{
		threshold = actor->emotions.currently_defending && !actor->emotions.berserk ?
			actor_definition->defensive.evasion_danger_threshold_defending :
			actor_definition->defensive.evasion_danger_threshold_attacking;

		if (actor->external_orders.playfighting && actor_definition->defensive.evasion_seek_cover_chance > 0.0f)
		{
			threshold = MIN(threshold, 1.1f);
		}

		if (actor->emotions.perceived_danger > threshold)
		{
			boolean seek_cover;
			boolean evade;

			if (!actor->control.moving)
			{
				real_seed_random(get_global_random_seed_address());
			}

			if (variant_definition->grenade_combat.stimulus_type == 2 && actor_action_consider_grenade(actor_index))
			{
				actor->emotions.perceived_danger = 0.0f;
				result = TRUE;
			}

			seek_cover = TRUE;
			evade = TRUE;

			if (actor->emotions.defensive_crouch && TEST_FLAG(actor_definition->flags, 5))
			{
				seek_cover = FALSE;
				if (actor->target.target_prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(actor->target.target_prop_index);

					if (prop->quantized_facing <= 2 && prop->quantized_distance <= 1)
					{
						seek_cover = TRUE;
					}
				}
			}

			if (actor->state.action == _actor_action_charge &&
				(actor->state.action_data.charge.goal == 2 || actor->state.action_data.charge.goal == 3))
			{
				evade = FALSE;
			}

			if (!result && seek_cover &&
				(actor->emotions.last_defensive_cover_seeking_time == NONE ||
				actor->emotions.last_defensive_cover_seeking_time + 30 <= time))
			{
				actor->emotions.last_defensive_cover_seeking_time = time;
				if (actor_action_allow_cover_seeking(actor_index, FALSE) &&
					real_seed_random(get_global_random_seed_address()) < actor_definition->defensive.evasion_seek_cover_chance &&
					actor_action_try_to_seek_cover(actor_index, FALSE, TRUE))
				{
					ai_communication_event(24, actor->meta.unit_index, actor_target_unit_index(actor_index), NONE, NONE, NONE, NULL);
					actor->emotions.perceived_danger = 0.0f;
					result = TRUE;
				}
			}

			if (!result && evade && actor->emotions.evasion_delay_timer == 0 && actor_action_try_to_evade(actor_index))
			{
				actor->emotions.perceived_danger = 0.0f;
				actor->emotions.evasion_delay_timer = (short)(actor_definition->defensive.evasion_delay_timer * 30.0f);
				actor->firing_positions.moved_away_from_firing_position = TRUE;
				result = TRUE;
			}
		}
	}

	return result;
}

boolean actor_action_handle_danger_avoidance(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
#ifdef DEBUG
	struct actor_debug_info *debug_info = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	boolean result = FALSE;
	boolean running_into_danger = FALSE;

	AI_DEBUG_ONLY(debug_info->danger_avoidance_time = game_time_get());
	AI_DEBUG_ONLY(debug_info->danger_decision = 0);
	AI_DEBUG_ONLY(debug_info->dive_decision = 0);
	AI_DEBUG_ONLY(debug_info->danger_abandoned_path = FALSE);

	if (actor->danger_zone.danger_type == _actor_danger_zone_none)
	{
		AI_DEBUG_ONLY(debug_info->danger_decision = 0);
	}
	else if (!actor->danger_zone.noticed_danger)
	{
		AI_DEBUG_ONLY(debug_info->danger_decision = 1);
	}
	else if (actor->danger_zone.attached_to_us)
	{
		AI_DEBUG_ONLY(debug_info->danger_decision = 13);
	}
	else
	{
		if (distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.bounding_sphere_center) >
			SQR(actor->danger_zone.bounding_sphere_radius + 3.0f))
		{
			AI_DEBUG_ONLY(debug_info->danger_decision = 4);
			AI_DEBUG_ONLY(debug_info->danger_far_distance = distance3d(&actor->input.position.body_position, &actor->danger_zone.bounding_sphere_center));
			AI_DEBUG_ONLY(debug_info->danger_far_radius = actor->danger_zone.bounding_sphere_radius + 3.0f);
		}
		else if (actor_move_animation_busy(actor_index))
		{
			AI_DEBUG_ONLY(debug_info->danger_decision = 2);
		}
		else if (actor->input.vehicle_passenger)
		{
			AI_DEBUG_ONLY(debug_info->danger_decision = 3);
		}
		else
		{
			real_vector3d danger_vector;
			real distance_squared;
			boolean in_danger;
			boolean near_danger;
			boolean destination_in_danger;

			vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);
			distance_squared = point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &danger_vector);
			in_danger = distance_squared < square(actor->danger_zone.danger_radius);
			near_danger = distance_squared < square(actor->danger_zone.danger_radius + 3.5f);

			if (actor_path_has_path(actor_index))
			{
				distance_squared = point_to_line_distance_squared3d((real_point3d *)&actor->control.path.path.endpoint,
					&actor->danger_zone.position, &danger_vector);
				if (distance_squared < square(actor->danger_zone.danger_radius))
				{
					destination_in_danger = TRUE;
				}
				else
				{
					destination_in_danger = FALSE;
				}

				if (actor->control.moving && !in_danger && !destination_in_danger)
				{
					real_vector3d movement;

					movement.i = actor->control.moving_towards_vector.i * 3.0f;
					movement.j = actor->control.moving_towards_vector.j * 3.0f;
					movement.k = actor->control.moving_towards_vector.k * 3.0f;
					distance_squared = vector_to_line_distance_squared3d(&actor->input.position.body_position, &movement,
						&actor->danger_zone.position, &danger_vector);
					if (distance_squared < square(actor->danger_zone.danger_radius))
					{
						running_into_danger = TRUE;
					}
					else
					{
						running_into_danger = FALSE;
					}
				}
				else
				{
					running_into_danger = FALSE;
				}
			}
			else
			{
				destination_in_danger = in_danger;
				running_into_danger = FALSE;
			}

			if (destination_in_danger || running_into_danger)
			{
				if (actor->firing_positions.current_position_index != NONE)
				{
					actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, TRUE);
					AI_DEBUG_ONLY(debug_info->danger_abandoned_path = TRUE);
				}
			}

			if (!in_danger)
			{
				AI_DEBUG_ONLY(debug_info->danger_decision = 5);
				AI_DEBUG_ONLY(debug_info->danger_zone_distance = square_root(distance_squared));
				AI_DEBUG_ONLY(debug_info->danger_zone_radius = actor->danger_zone.danger_radius);
			}
			else
			{
				real time;
				boolean imminent = FALSE;
				short hostility_type;
				short escape_direction;
				real escape_distance;
				real_vector2d alignment_vector;
				boolean escape_is_ledge;
				boolean escape_safe;

				time = fast_vector_intersection_with_sphere(&actor->danger_zone.position, &danger_vector,
					&actor->input.position.body_position, actor->danger_zone.danger_radius);
				if (time < REAL_MAX)
				{
					time *= 45.0f;
				}

				switch (actor->danger_zone.danger_type)
				{
				case _actor_danger_zone_vehicle:
					if (time < 30.0f)
					{
						imminent = TRUE;
					}
					break;

				case _actor_danger_zone_projectile:
					if (time == 0.0f && actor->danger_zone.projectile.time_until_explosion != NONE &&
						actor->danger_zone.projectile.time_until_explosion < 20)
					{
						imminent = TRUE;
					}
					break;

				case _actor_danger_zone_suicide:
					if (time == 0.0f && actor->danger_zone.suicide.time_until_death != NONE &&
						actor->danger_zone.suicide.time_until_death < 30)
					{
						imminent = TRUE;
					}
					break;
				}

				if ((actor->danger_zone.hostility == 0 || imminent) && !actor->danger_zone.communicated)
				{
					hostility_type = NONE;
					switch (actor->danger_zone.hostility)
					{
					case 2:
						hostility_type = 1;
						break;

					case 1:
						hostility_type = 2;
						break;

					case 0:
						hostility_type = 3;
						break;
					}

					if (actor->danger_zone.danger_type == _actor_danger_zone_projectile)
					{
						ai_communication_event(12, actor->meta.unit_index, NONE, hostility_type, NONE, NONE, NULL);
					}
					actor->danger_zone.communicated = TRUE;
				}

				escape_safe = actor_action_find_escape_from_danger(actor_index, &escape_direction, &escape_distance,
					&alignment_vector, &escape_is_ledge);

				if (escape_direction == NONE)
				{
					AI_DEBUG_ONLY(debug_info->danger_decision = 7);
				}
				else if (actor->danger_zone.allow_dive_evasion && actor->input.vehicle_index == NONE)
				{
					boolean dive = FALSE;

					switch (actor->danger_zone.danger_type)
					{
					case _actor_danger_zone_vehicle:
						if (imminent)
						{
							AI_DEBUG_ONLY(debug_info->danger_decision = 11);
							dive = TRUE;
						}
						break;

					case _actor_danger_zone_projectile:
						if ((escape_safe || escape_is_ledge) && time < 7.0f)
						{
							AI_DEBUG_ONLY(debug_info->danger_decision = 9);
							dive = TRUE;
						}
						else if (imminent)
						{
							AI_DEBUG_ONLY(debug_info->danger_decision = 10);
							dive = TRUE;
						}
						break;

					case _actor_danger_zone_suicide:
						if ((escape_safe || escape_is_ledge) && time == 0.0f)
						{
							AI_DEBUG_ONLY(debug_info->danger_decision = 9);
							dive = TRUE;
						}
						else if (imminent)
						{
							AI_DEBUG_ONLY(debug_info->danger_decision = 10);
							dive = TRUE;
						}
						break;
					}

					if (dive)
					{
						struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
						real maximum_ledge_height = TEST_FLAG(actor_definition->flags, 25) ? 8.0f : 0.0f;

						result = actor_action_try_to_dive(actor_index, escape_direction, escape_distance,
							&alignment_vector, maximum_ledge_height);

						if (!result && near_danger &&
							(actor_path_at_destination(actor_index) || !actor->control.moving || running_into_danger) &&
							!actor->emotions.forced_to_charge &&
							(actor_action_class(actor_index) == _action_class_passive ||
							actor_action_class(actor_index) == _action_class_pursuit))
						{
							union action_state_data action_data;

							if (action_avoid_setup(actor_index, &action_data.avoid))
							{
								actor_action_change(actor_index, _actor_action_avoid, &action_data);
								result = TRUE;
							}
						}
					}
					else
					{
						AI_DEBUG_ONLY(debug_info->danger_decision = 8);
						AI_DEBUG_ONLY(debug_info->danger_intersect_time = time);
					}
				}
				else
				{
					AI_DEBUG_ONLY(debug_info->danger_decision = 6);
				}
			}
		}
	}

	return result;
}
