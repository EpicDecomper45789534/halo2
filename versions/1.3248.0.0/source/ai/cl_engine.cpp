#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/pathfinding_utilities.h"
#include "ai/swarms.h"
#include "creatures/creatures.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animations.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\cl_engine.cpp"

enum
{
	MAXIMUM_NUMBER_OF_COMMAND_SCRIPTS = 40,
	MAXIMUM_NUMBER_OF_JOINT_COMMAND_SCRIPTS = 10
};

enum
{
	_ai_atom_action_berserk = 0,
	_ai_atom_action_surprise_front,
	_ai_atom_action_surprise_back,
	_ai_atom_action_evade_left,
	_ai_atom_action_evade_right,
	_ai_atom_action_dive_forward,
	_ai_atom_action_dive_back,
	_ai_atom_action_dive_left,
	_ai_atom_action_dive_right,
	_ai_atom_action_shakefist,
	_ai_atom_action_taunt,
	NUMBER_OF_AI_ATOM_ACTIONS
};

enum
{
	_ai_atom_grenade_modifier_toss = 0,
	_ai_atom_grenade_modifier_lob,
	_ai_atom_grenade_modifier_bounce,
	NUMBER_OF_AI_ATOM_GRENADE_MODIFIERS
};

enum
{
	_ai_atom_wait_modifier_alerted = 0,
	_ai_atom_wait_modifier_visible_enemy,
	_ai_atom_wait_modifier_told_to_advance,
	NUMBER_OF_AI_ATOM_WAIT_MODIFIERS
};

/* ---------- types */

struct ai_recording_reference_definition
{
	char recording_name[32];
	unsigned long unused[2];
};

/* ---------- prototypes */

static long command_script_new(long script_index, long thread_index);
long cs_queue_command_script(long actor_index, short script_index, long thread_index);
void cs_remove_joint_command_script(long joint_cs_index);
void cs_remove_command_script(long actor_index, long cs_index);
short cs_advance_script(long actor_index, long cs_index);
static void cs_command_reset(cs_command *command);
static short cs_helper(long actor_index, short (*function)(long, long, obey_individual_simple_control *, long), long cs_index);
static short cs_engine_command_reset(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index);
short cs_engine_command_end(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index);

/* ---------- globals */

char *g_atom_names[NUMBER_OF_AI_ATOMS] =
{
	"Pause",
	"Go to",
	"Go by",
	"Go to and face",
	"Move direction",
	"Grenade",
	"Vehicle",
	"Jump",
	"Targeted jump",
	"Recording",
	"Action",
	"Vocalize",
	"Wait",
	"Die",
	"Behavior",
	"Fly to",
	"Fly by",
	"Fly to and face",
	"Formation",
	"Start to",
	"Approach",
	"Deploy turret",
	"Switch",
	"Finished",
};

s_data_array *joint_command_script_data;
s_data_array *command_script_data;
command_script_globals cs_globals;

/* ---------- private variables */

static profile_section ai_general_command_scripts = { "ai_general_command_scripts", NONE, true };
static profile_section ai_general_command_scripts_execution = { "ai_general_command_scripts_execution", NONE, true };

static behavior_state *global_new_state_data;
static short *global_new_behavior;

/* ---------- code */

void cs_initialize_for_new_map(void)
{
	data_make_valid(command_script_data);
	data_make_valid(joint_command_script_data);
}

void cs_dispose_from_old_map(void)
{
	data_make_invalid(command_script_data);
	data_make_invalid(joint_command_script_data);
}

long cs_attach_command_script(long actor_index, short script_index, long thread_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long cs_index;

	if (global_script_context.current_actor_index != NONE && actor_index == ai_index_get_actor(global_script_context.current_actor_index))
	{
		long current_cs_index = actor->commands.first_command_script_index;
		while (current_cs_index != NONE)
		{
			command_script_datum *cs = DATUM_GET(command_script_data, current_cs_index, command_script_datum);
			cs->abort = true;
			current_cs_index = cs->next_cs;
		}
		cs_index = cs_queue_command_script(actor_index, script_index, thread_index);
	}
	else
	{
		while (actor->commands.first_command_script_index != NONE)
		{
			cs_remove_command_script(actor_index, actor->commands.first_command_script_index);
		}
		cs_index = command_script_new(script_index, thread_index);
		actor->commands.first_command_script_index = cs_index;
		actor->commands.active_list = cs_index;
		if (cs_index != NONE)
		{
			cs_helper(actor_index, cs_engine_command_reset, cs_index);
		}
	}

	return cs_index;
}

static long command_script_new(long script_index, long thread_index)
{
	long cs_index = datum_new(command_script_data);
	if (cs_index != NONE)
	{
		command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
		cs->script_index = script_index;
		if (thread_index != NONE)
		{
			cs->thread_index = thread_index;
		}
		else
		{
			cs->thread_index = hs_runtime_command_script_begin((short)script_index);
		}
		cs->status = _cs_status_sleeping;
		cs->joint_cs_index = NONE;
		cs->next_cs = NONE;
		cs->shoot_at_target = false;
		cs->look_at_target = false;
		cs->face_lower_weapon = false;
		cs->aim_at_target = false;
		cs->crouch = false;
		cs->crouch_speed = 0.0f;
		cs->vehicle_speed_valid = false;
		cs->turn_urgency_valid = false;
		cs->boosting = false;
		cs->ignore_obstacles = false;
		cs->abort = false;
		cs->abort_on_alert = false;
		cs->abort_on_damage = false;
		cs->abort_on_combat_status = NUMBER_OF_ACTOR_COMBAT_STATUS_LEVELS;
		cs->enable_targeting = false;
		cs->enable_looking = false;
		cs->enable_moving = false;
		cs->enable_dialogue = false;
		cs->suppress_global_dialogue = false;
		cs->forced_combat_status = 0;
		cs->style_index_valid = false;
		cs->action_pending = false;
		cs->action_animation_impulse = NONE;
		cs->animation_mode = NONE;
		cs->grenade_throw_started = false;
		cs->grenade_throw_trajectory_type = NONE;
		cs->movement_started = false;
		cs->moving_after_start_to = false;
		cs_approach_reset(cs_index);
	}
	else
	{
		error(_error_category_ai, _error_silent, "Warning: ran out of command-script datums!");
	}

	return cs_index;
}

long cs_attach_command_script(long actor_index, short script_index)
{
	return cs_attach_command_script(actor_index, script_index, NONE);
}

long cs_stack_command_script(long actor_index, short script_index, long thread_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long cs_index = command_script_new(script_index, thread_index);
	if (cs_index != NONE)
	{
		command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
		if (actor->commands.first_command_script_index != NONE)
		{
			command_script_datum *old_cs = DATUM_GET(command_script_data, actor->commands.first_command_script_index, command_script_datum);
			if (old_cs->status == _cs_status_executing)
			{
				old_cs->status = _cs_status_interrupted;
			}
		}
		cs->next_cs = actor->commands.first_command_script_index;
		actor->commands.first_command_script_index = cs_index;
		actor->commands.active_list = cs_index;
		cs_helper(actor_index, cs_engine_command_reset, cs_index);
	}

	return cs_index;
}

long cs_stack_command_script(long actor_index, short script_index)
{
	return cs_stack_command_script(actor_index, script_index, NONE);
}

long cs_queue_command_script(long actor_index, short script_index, long thread_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long cs_index = command_script_new(script_index, thread_index);
	if (cs_index != NONE)
	{
		long *link = &actor->commands.first_command_script_index;
		while (*link != NONE)
		{
			command_script_datum *cs = DATUM_GET(command_script_data, *link, command_script_datum);
			link = &cs->next_cs;
		}
		*link = cs_index;
		if (actor->commands.first_command_script_index == cs_index)
		{
			actor->commands.active_list = cs_index;
		}
	}

	return cs_index;
}

long cs_queue_command_script(long actor_index, short script_index)
{
	return cs_queue_command_script(actor_index, script_index, NONE);
}

bool cs_transfer(long cs_index, short transfer_mode, long from_actor_index, long to_actor_index)
{
	long new_cs_index = NONE;
	command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
	long thread_index = cs->thread_index;
	long joint_cs_index;
	bool result;
	command_script_datum *new_cs;

	switch (transfer_mode)
	{
	case _cs_transfer_replace:
		new_cs_index = cs_attach_command_script(to_actor_index, (short)cs->script_index, thread_index);
		break;
	case _cs_transfer_stack:
		new_cs_index = cs_stack_command_script(to_actor_index, (short)cs->script_index, thread_index);
		break;
	case _cs_transfer_queue:
		new_cs_index = cs_queue_command_script(to_actor_index, (short)cs->script_index, thread_index);
		break;
	}

	if (new_cs_index != NONE)
	{
		new_cs = DATUM_GET(command_script_data, new_cs_index, command_script_datum);
		joint_cs_index = cs->joint_cs_index;
		if (joint_cs_index != NONE)
		{
			joint_command_script_datum *joint_cs = DATUM_GET(joint_command_script_data, joint_cs_index, joint_command_script_datum);
			for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
			{
				if (joint_cs->members[member_index].actor_index == from_actor_index)
				{
					joint_cs->members[member_index].actor_index = to_actor_index;
					joint_cs->members[member_index].cs_index = new_cs_index;
					break;
				}
			}
		}
		new_cs->status = _cs_status_sleeping;
		new_cs->waiting_for_joint = cs->waiting_for_joint;
		cs->joint_cs_index = NONE;
		cs->thread_index = NONE;
		cs->command.atom_type = _ai_atom_finished;
		result = true;
	}
	else
	{
		result = false;
	}

	return result;
}

void cs_remove_joint_command_script(long joint_cs_index)
{
	joint_command_script_datum *joint_cs = DATUM_GET(joint_command_script_data, joint_cs_index, joint_command_script_datum);
	for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
	{
		if (joint_cs->members[member_index].actor_index != NONE)
		{
			long cs_index = joint_cs->members[member_index].cs_index;
			command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
			cs->thread_index = NONE;
			cs->joint_cs_index = NONE;
			cs_remove_command_script(joint_cs->members[member_index].actor_index, cs_index);
		}
	}
	if (joint_cs->thread_index != NONE)
	{
		hs_thread_delete(joint_cs->thread_index);
	}
	datum_delete(joint_command_script_data, joint_cs_index);
}

void cs_remove_from_joint_cs(long joint_cs_index, long actor_index)
{
	joint_command_script_datum *joint_cs = DATUM_GET(joint_command_script_data, joint_cs_index, joint_command_script_datum);
	bool any_remaining = false;

	for (short member_index = 0; member_index < joint_cs->member_count; member_index++)
	{
		if (joint_cs->members[member_index].cs_index != NONE)
		{
			command_script_datum *cs = DATUM_GET(command_script_data, joint_cs->members[member_index].cs_index, command_script_datum);
			match_assert(THIS_FILE, 642, joint_cs->members[member_index].actor_index != NONE);
			if (joint_cs->members[member_index].actor_index == actor_index)
			{
				cs->joint_cs_index = NONE;
				joint_cs->members[member_index].actor_index = NONE;
				joint_cs->members[member_index].cs_index = NONE;
			}
			else if (joint_cs->members[member_index].actor_index != NONE)
			{
				any_remaining = true;
				cs->abort = true;
			}
		}
	}

	if (!any_remaining)
	{
		if (joint_cs->thread_index != NONE)
		{
			hs_thread_delete(joint_cs->thread_index);
		}
		datum_delete(joint_command_script_data, joint_cs_index);
	}
}

void cs_remove_command_script(long actor_index, long cs_index)
{
	command_script_datum *script = DATUM_GET(command_script_data, cs_index, command_script_datum);
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (script->joint_cs_index != NONE)
	{
		cs_remove_from_joint_cs(script->joint_cs_index, actor_index);
	}
	else if (script->thread_index != NONE)
	{
		hs_thread_delete(script->thread_index);
	}

	long *next = &actor->commands.first_command_script_index;
	while (*next != NONE)
	{
		if (*next == cs_index)
		{
			*next = script->next_cs;
			break;
		}
		command_script_datum *cs = DATUM_GET(command_script_data, *next, command_script_datum);
		next = &cs->next_cs;
	}

	if (actor->commands.active_list == cs_index)
	{
		actor->commands.active_list = NONE;
	}

	datum_delete(command_script_data, cs_index);
}

void cs_remove_all(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long cs_index = actor->commands.first_command_script_index;
	while (cs_index != NONE)
	{
		command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
		long next_cs_index = cs->next_cs;
		cs_remove_command_script(actor_index, cs_index);
		cs_index = next_cs_index;
	}
}

short cs_advance_script(long actor_index, long cs_index)
{
	command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	short result;

	if (cs->thread_index != NONE)
	{
		if (!cs->waiting_for_joint)
		{
			global_script_context.current_actor_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index) | (_ai_index_actor << 30);
			if (actor->meta.squad_index != NONE)
			{
				global_script_context.current_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index);
			}
			else
			{
				global_script_context.current_squad_index = AI_INDEX_NONE_ACTOR;
			}
			cs_globals.actor_index = actor_index;
			cs_globals.cs_index = cs_index;
			cs_command_reset(&cs->command);
			result = hs_runtime_command_script_evaluate(cs->thread_index);
			cs_globals.actor_index = NONE;
			cs_globals.cs_index = NONE;
			global_script_context.current_actor_index = NONE;

			if (cs->waiting_for_joint)
			{
				cs->status = _cs_status_sleeping;
				result = _hs_command_script_running;
			}
			else if (cs->command.atom_type == _ai_atom_switch)
			{
				return cs_advance_script(actor_index, cs_index);
			}
			else if (cs->command.atom_type == _ai_atom_finished)
			{
				cs->status = _cs_status_finished;
				result = _hs_command_script_finished;
			}
			else if (result == _hs_command_script_running)
			{
				cs->status = _cs_status_sleeping;
			}
			else if (result == _hs_command_script_finished)
			{
				cs->status = _cs_status_finished;
			}
			else if (result == _hs_command_script_atom)
			{
				cs->status = _cs_status_executing;
			}
		}
		else
		{
			cs->status = _cs_status_sleeping;
			result = _hs_command_script_running;
		}
	}
	else
	{
		cs->status = _cs_status_failed;
		result = _hs_command_script_none;
	}

	return result;
}

static void cs_command_reset(cs_command *command)
{
	command->atom_type = NONE;
	command->ref_index = NONE;
	command->ref_index2 = NONE;
}

void cs_actor_interrupt_command_script(long actor_index, long cs_index)
{
	command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
	cs_helper(actor_index, cs_engine_command_end, cs_index);
	cs->status = _cs_status_interrupted;
}

static short cs_helper(long actor_index, short (*function)(long, long, obey_individual_simple_control *, long), long cs_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	short result = _cs_failed;

	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_index != NONE)
		{
			short num_failed = 0;
			short num_finished = 0;
			short total_count = 0;
			result = _cs_failed;

			swarm_creature_iterator iterator;
			swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
			creature_datum *creature;
			while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
			{
				swarm_creature_state *creature_state = (creature->creature.ai_state_type == _ai_creature_state_swarm)
					? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(iterator.creature_index, creature, &creature->creature.ai_state_storage)
					: NULL;
				if (creature_state)
				{
					creature_state->obey.status = function(actor_index, iterator.creature_index, &creature_state->obey, cs_index);
					if (creature_state->obey.status == _cs_failed)
					{
						num_failed++;
					}
					else if (creature_state->obey.status == _cs_finished)
					{
						num_finished++;
					}
					total_count++;
				}
			}

			if ((real)(num_failed + num_finished) >= (real)total_count * 0.8f)
			{
				result = (num_failed > num_finished) ? _cs_failed : _cs_finished;
			}
			else
			{
				result = _cs_executing;
			}
		}
	}
	else
	{
		actor->commands.simple_control.status = function(actor_index, actor->meta.unit_index, &actor->commands.simple_control, cs_index);
		result = actor->commands.simple_control.status;
	}

	return result;
}

static short cs_engine_command_reset(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index)
{
	csmemset(control, 0, sizeof(obey_individual_simple_control));
	control->status = _cs_executing;
	return _cs_executing;
}

short cs_engine_command_end(long actor_index, long object_index, obey_individual_simple_control *control, long cs_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	command_script_datum *script = DATUM_GET(command_script_data, cs_index, command_script_datum);
	cs_command *current_command = &script->command;
	short result = _cs_finished;

	switch (current_command->atom_type)
	{
	case _ai_atom_go_to:
	case _ai_atom_go_by:
	case _ai_atom_go_to_and_face:
	case _ai_atom_fly_to:
	case _ai_atom_fly_by:
	case _ai_atom_fly_to_and_face:
		if (actor->meta.unit_index != NONE)
		{
			actor_move_halt(actor_index);
		}
		else
		{
			SET_BIT(control->simple_control_flags, _obey_simple_destination_bit, false);
		}
		break;
	case _ai_atom_move_direction:
		SET_BIT(control->simple_control_flags, _obey_simple_directmovement_bit, false);
		control->directmovement.facing = NONE;
		break;
	case _ai_atom_jump:
	case _ai_atom_targeted_jump:
		SET_BIT(control->simple_control_flags, _obey_simple_jump_bit, false);
		control->jump.delay_ticks = 0;
		break;
	case _ai_atom_vehicle:
	case _ai_atom_behavior:
	case _ai_atom_formation:
		SET_BIT(control->simple_control_flags, _obey_simple_executing_behavior_bit, false);
		break;
	}

	return result;
}

void cs_approach_reset(long cs_index)
{
	command_script_datum *script = DATUM_GET(command_script_data, cs_index, command_script_datum);
	if (script->approach_pending || script->approach_object_index != NONE)
	{
		script->approach_pending = false;
		script->approach_object_index = NONE;
		script->approach_within_range = false;
		script->aim_at_target = false;
		script->look_at_target = false;
	}
}

void cs_apply_persistent_state(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	match_assert(THIS_FILE, 2388, !actor->meta.swarm);

	if (actor->commands.first_command_script_index != NONE)
	{
		command_script_datum *script = DATUM_GET(command_script_data, actor->commands.first_command_script_index, command_script_datum);
		if (script->status == _cs_status_executing || script->status == _cs_status_sleeping)
		{
			if (script->shoot_at_target)
			{
				actor->orders.combat.shoot_at_target = true;
				actor->orders.combat.raise_weapon = true;
				actor->orders.combat.lower_weapon = false;
			}
			else if (script->aim_at_target)
			{
				if (script->face_lower_weapon)
				{
					actor->orders.combat.raise_weapon = false;
					actor->orders.combat.lower_weapon = true;
				}
				else
				{
					actor->orders.combat.raise_weapon = true;
					actor->orders.combat.lower_weapon = false;
				}
			}
			else if (!script->enable_targeting)
			{
				actor->orders.combat.raise_weapon = false;
				actor->orders.combat.lower_weapon = true;
			}

			if (script->look_at_target)
			{
				bool look_success = false;
				switch (script->look_target.type)
				{
				case _cs_target_specification_object:
					actor->orders.look.look_type = _look_type_default;
					actor->orders.look.look_direction.type = _direction_specification_object;
					actor->orders.look.look_direction.object_index = script->look_target.index;
					actor->orders.look.idle_look_type = NONE;
					look_success = true;
					break;
				case _cs_target_specification_point:
					if (valid_point_ref(script->look_target.index))
					{
						cs_point *pref = cs_point_get(script->look_target.index);
						real_point3d world_point;
						ai_point_get_position(&pref->position, &world_point);
						actor->orders.look.look_type = _look_type_default;
						actor->orders.look.look_direction.type = _direction_specification_point;
						actor->orders.look.look_direction.point = world_point;
						actor->orders.look.idle_look_type = NONE;
						look_success = true;
					}
					break;
				}
				if (!look_success)
				{
					actor->orders.look.look_type = _look_type_default;
					actor->orders.look.look_direction.type = _direction_specification_vector;
					actor->orders.look.look_direction.vector = actor->input.facing_vector;
					actor->orders.look.idle_look_type = NONE;
				}
			}
			else if (script->status == _cs_status_sleeping && !script->enable_looking && !script->aim_at_target)
			{
				actor->orders.look.look_type = _look_type_default;
				actor->orders.look.look_direction.type = _direction_specification_vector;
				actor->orders.look.look_direction.vector = actor->input.facing_vector;
				actor->orders.look.idle_look_type = NONE;
			}

			if (script->aim_at_target)
			{
				bool aim_success = false;
				ai_point3d aim_position;
				switch (script->aim_target.type)
				{
				case _cs_target_specification_object:
					{
						void *object = object_try_and_get_and_verify_type(script->aim_target.index, NONE);
						if (object)
						{
							actor->orders.look.aim_type = _aim_type_facing;
							actor->orders.look.aim_direction.type = _direction_specification_object;
							actor->orders.look.aim_direction.object_index = script->aim_target.index;
							ai_get_center_of_mass(script->aim_target.index, &aim_position.point);
							aim_position.reference_frame = NONE;
							aim_success = true;
						}
					}
					break;
				case _cs_target_specification_point:
					if (valid_point_ref(script->aim_target.index))
					{
						cs_point *pref = cs_point_get(script->aim_target.index);
						real_point3d world_point;
						ai_point_get_position(&pref->position, &world_point);
						actor->orders.look.aim_type = _aim_type_facing;
						actor->orders.look.aim_direction.type = _direction_specification_point;
						actor->orders.look.aim_direction.point = world_point;
						aim_position = pref->position;
						aim_success = true;
					}
					break;
				}
				if (aim_success)
				{
					if (script->shoot_at_target)
					{
						actor->orders.combat.use_manual_target_point = true;
						actor->orders.combat.target_point = aim_position;
						actor->orders.combat.disregard_visibility = true;
						actor->orders.combat.override_firing_restrictions = true;
					}
				}
				else
				{
					actor->orders.look.aim_type = _aim_type_facing;
					actor->orders.look.aim_direction.type = _direction_specification_vector;
					actor->orders.look.aim_direction.vector = actor->input.facing_vector;
				}
				actor->orders.move.move_face_exactly = script->face_exactly;
			}
			else if (script->status == _cs_status_sleeping && !script->enable_looking)
			{
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_vector;
				actor->orders.look.aim_direction.vector = actor->input.facing_vector;
			}
			else if (script->enable_targeting)
			{
				if (script->shoot_at_target)
				{
					actor->orders.look.aim_type = _aim_type_facing;
					actor->orders.look.aim_direction.type = _direction_specification_target;
				}
				else
				{
					actor->orders.look.aim_type = _aim_type_default;
					actor->orders.look.aim_direction.type = _direction_specification_target;
				}
			}

			actor->orders.move.ignore_obstacles = script->ignore_obstacles;
			if (script->moving_after_start_to)
			{
				if (actor_path_executing(actor_index) || (actor_path_failed(actor_index) && !script->failsafe_pathfinding))
				{
					script->moving_after_start_to = true;
				}
				else
				{
					script->moving_after_start_to = false;
				}
			}
			if (script->status == _cs_status_sleeping && !script->enable_moving && !script->moving_after_start_to)
			{
				actor->orders.move.scripted_disallow_movement = true;
			}
			if (script->boosting)
			{
				actor_unit_control_boost(actor_index, true);
			}
			if (!script->approach_pending && script->approach_object_index != NONE)
			{
				bool pathfind = true;
				real_point3d origin;
				object_get_origin(script->approach_object_index, &origin);
				real distance_sq = distance_squared3d(&actor->input.position.body_position, &origin);
				if (distance_sq < script->approach_distance_sq)
				{
					pathfind = false;
					if (actor_path_executing(actor_index))
					{
						actor_path_clear(actor_index);
					}
					if (!script->approach_within_range)
					{
						actor_find_pathfinding_location(actor_index);
						script->approach_anchor = actor->input.pathfinding_point;
						script->approach_within_range = true;
					}
				}
				else
				{
					real maximum_distance_squared;
					if (script->approach_within_range)
					{
						maximum_distance_squared = script->approach_follow_distance_sq;
					}
					else
					{
						maximum_distance_squared = script->approach_max_distance_sq;
					}
					real_point3d anchor_point;
					ai_point_get_position(&script->approach_anchor, &anchor_point);
					real distance_from_anchor_sq = distance_squared3d(&anchor_point, &origin);
					if (distance_from_anchor_sq > maximum_distance_squared)
					{
						pathfind = false;
					}
				}
				if (pathfind && actor->meta.pathfinding_timeslice)
				{
					long sector_index;
					ai_point3d position;
					object_get_pathfinding_location(script->approach_object_index, &sector_index, &position);
					if (actor_move_to_point(actor_index, &position, sector_index, script->approach_object_index, false))
					{
						if (script->approach_distance_sq > 0.0f)
						{
							actor->control.path.destination_orders.destination_tolerance = square_root(script->approach_distance_sq) * 0.75f;
						}
					}
				}
				behavior_stimulus_register(actor_index, _null_discrete_behavior, 1, _desire_important, _root_behavior, _dive_impulse, _custom_entry_type_after);
				actor->orders.move.scripted_disallow_movement = false;
			}
			if (script->suppress_global_dialogue)
			{
				ai_globals_dialogue_suppress(2.0f);
			}
			if (script->turn_urgency_valid)
			{
				actor->orders.move.scripted_turn_urgency = script->turn_urgency;
			}
			else
			{
				actor->orders.move.scripted_turn_urgency = 0.0f;
			}
			if (script->vehicle_speed_valid)
			{
				actor->control.path.destination_orders.scripted_speed = script->vehicle_speed;
			}
			else
			{
				actor->control.path.destination_orders.scripted_speed = 0.0f;
			}
			if (script->animation_mode != NONE)
			{
				actor->orders.move.override_movement_type = (string_id)script->animation_mode;
			}
			actor->orders.move.stationary_crouch = script->crouch;
			actor->orders.move.moving_crouch = script->crouch;
		}
	}
}

void cs_handle_deleted_object(long actor_index, long deleted_object_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	long cs_index = actor->commands.first_command_script_index;
	while (cs_index != NONE)
	{
		command_script_datum *script = DATUM_GET(command_script_data, cs_index, command_script_datum);
		if (script->look_at_target && script->look_target.type == _cs_target_specification_object && script->look_target.index == deleted_object_index)
		{
			script->look_at_target = false;
			script->look_target.index = NONE;
		}
		if (script->aim_at_target && script->aim_target.type == _cs_target_specification_object && script->aim_target.index == deleted_object_index)
		{
			script->aim_at_target = false;
			script->aim_target.index = NONE;
		}
		if (script->approach_object_index == deleted_object_index)
		{
			cs_approach_reset(cs_index);
		}
		cs_index = script->next_cs;
	}
}

bool cs_get_crouch_modifier(long actor_index, real *speed)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	bool result = false;
	if (actor->commands.first_command_script_index != NONE && !actor->meta.swarm)
	{
		command_script_datum *script = DATUM_GET(command_script_data, actor->commands.first_command_script_index, command_script_datum);
		if ((script->status == _cs_status_executing || script->status == _cs_status_sleeping) && script->crouch_speed > 0.0f)
		{
			*speed = script->crouch_speed;
			result = true;
		}
	}
	return result;
}

bool valid_point_ref(long index);
