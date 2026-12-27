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

long cs_queue_command_script(long actor_index, short script_index, long thread_index);
short cs_advance_script(long actor_index, long cs_index);
static void cs_command_reset(cs_command *command);
short cs_helper(long actor_index, short (*function)(long, long, obey_individual_simple_control *, long), long cs_index);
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

long cs_attach_command_script(long actor_index, short script_index, long thread_index);

long cs_attach_command_script(long actor_index, short script_index);

long cs_stack_command_script(long actor_index, short script_index, long thread_index);

long cs_stack_command_script(long actor_index, short script_index);

long cs_queue_command_script(long actor_index, short script_index);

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
