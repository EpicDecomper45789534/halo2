/*
ACTION_OBEY.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include <stdio.h>
#include <stdlib.h>
#include "math/random_math.h"
#include "math/real_math.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animations.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs_runtime.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_dialogue.h"
#include "units/dialogue_definitions.h"
#include "units/units.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_definitions.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/encounters.h"
#include "ai/path.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_obey.c"

enum
{
	MAXIMUM_VEHICLE_POSSIBILITIES= 16
};

enum
{
	_ai_atom_pause= 0,
	_ai_atom_go_to,
	_ai_atom_go_to_and_face,
	_ai_atom_move_in_direction,
	_ai_atom_look,
	_ai_atom_animation_mode,
	_ai_atom_crouch,
	_ai_atom_shoot,
	_ai_atom_grenade,
	_ai_atom_vehicle,
	_ai_atom_running_jump,
	_ai_atom_targeted_jump,
	_ai_atom_script,
	_ai_atom_animate,
	_ai_atom_recording,
	_ai_atom_action,
	_ai_atom_vocalize,
	_ai_atom_targeting,
	_ai_atom_initiative,
	_ai_atom_wait,
	_ai_atom_loop,
	_ai_atom_die,
	_ai_atom_move_immediate,
	_ai_atom_look_random,
	_ai_atom_look_player,
	_ai_atom_look_object,
	_ai_atom_set_radius,
	_ai_atom_teleport
};

/* ---------- structures */

struct vehicle_possibility
{
	real distance_squared;
	long vehicle_index;
};

typedef void (*obey_individual_function)(long actor_index, long unit_index, short command_list_index,
	struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, void *data);

/* ---------- prototypes */

static void action_obey_individual_setup(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, void *data);
static void action_obey_individual_flush_command_indices(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, void *data);
static void action_obey_individual_begin(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, void *data);
static void action_obey_individual_advance(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, void *data);
static void action_obey_individual_end(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, void *data);
static void action_obey_individual_perform(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, void *data);
static void action_obey_individual_update(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, void *data);
static void action_obey_individuals_iterate(long actor_index, boolean initialize, struct obey_state_data *state_data, obey_individual_function function, void *data);
static boolean action_obey_command_begin(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control);
static boolean action_obey_command_perform(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control);
static void action_obey_command_end(long actor_index, long unit_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control, byte *next_command_index);
static void action_obey_directmovement_update_facing(long actor_index, long unit_index, struct obey_individual_simple_control *simple_control);

/* ---------- private code */

static int __cdecl vehicle_possibility_qsort(
	void const *a,
	void const *b)
{
	struct vehicle_possibility const *possibility_a= (struct vehicle_possibility const *)a;
	struct vehicle_possibility const *possibility_b= (struct vehicle_possibility const *)b;

	if (possibility_a->distance_squared < possibility_b->distance_squared)
	{
		return -1;
	}
	else if (possibility_a->distance_squared > possibility_b->distance_squared)
	{
		return 1;
	}

	return 0;
}

static void action_obey_command_end(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control,
	byte *next_command_index)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct ai_command_list *command_list= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, command_list_index, struct ai_command_list);

	if (simple_control->current_command_index < command_list->commands.count)
	{
		struct ai_command_definition *command= TAG_BLOCK_GET_ELEMENT(&command_list->commands, simple_control->current_command_index, struct ai_command_definition);

		switch (command->atom_type)
		{
		case _ai_atom_go_to:
		case _ai_atom_go_to_and_face:
			if (unit_index == actor->meta.unit_index)
			{
				actor_move_halt(actor_index);
			}
			if (complex_control)
			{
				complex_control->destination_valid= FALSE;
				complex_control->destination_facing= FALSE;
			}
			break;

		case _ai_atom_move_in_direction:
		case _ai_atom_move_immediate:
			simple_control->simple_control_flags&= ~1;
			simple_control->directmovement.facing= NONE;
			break;

		case _ai_atom_shoot:
			if (complex_control)
			{
				complex_control->shoot_at_target= FALSE;
			}
			break;

		case _ai_atom_running_jump:
		case _ai_atom_targeted_jump:
			simple_control->simple_control_flags&= ~4;
			simple_control->jump.delay_ticks= 0;
			break;

		case _ai_atom_loop:
			{
				boolean looping= TRUE;

				if (command->atom_modifier == 1)
				{
					looping= !TEST_FLAG(simple_control->metadata_flags, 3);
					SET_FLAG(simple_control->metadata_flags, 3, FALSE);
					SET_FLAG(simple_control->metadata_flags, 4, looping);
				}

				if (looping)
				{
					if (command->command_index == simple_control->current_command_index)
					{
#ifdef DEBUG
						char description[512];

						ai_debug_describe_actor(actor_index, NONE, TRUE, description, sizeof(description));
						error(2, "%s: command list %s entry #%d tried to loop to itself", description, command_list->name, simple_control->current_command_index);
#endif
					}
					else if (simple_control->loop_counter >= 10)
					{
#ifdef DEBUG
						char description[512];

						ai_debug_describe_actor(actor_index, NONE, TRUE, description, sizeof(description));
						error(2, "%s: command list %s is stuck looping (aborting on loop #%d)", description, command_list->name, simple_control->current_command_index);
#endif
					}
					else
					{
						*next_command_index= (byte)command->command_index;
						simple_control->loop_counter++;
					}
				}
			}
			break;

		case _ai_atom_animate:
			{
				struct biped_datum *biped= (struct biped_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_biped);

				if (biped)
				{
					biped->biped.flags&= ~0xc;
				}
			}
			break;

		case _ai_atom_look:
		case _ai_atom_look_random:
		case _ai_atom_look_player:
		case _ai_atom_look_object:
			if (unit_index == actor->meta.unit_index)
			{
				actor_look_secondary_stop(actor_index);
			}
			break;
		}
	}

	return;
}

static void action_obey_individual_setup(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control,
	void *data)
{
	boolean *targeting_reference= (boolean *)data;

	csmemset(simple_control, 0, sizeof(struct obey_individual_simple_control));
	simple_control->current_command_index= (boolean)NONE;

	match_assert(THIS_FILE, 1360, targeting_reference);
	SET_FLAG(simple_control->metadata_flags, 0, *targeting_reference);

	if (complex_control)
	{
		csmemset(complex_control, 0, sizeof(struct obey_individual_complex_control));
		complex_control->override_movement_type= NONE;
	}

	return;
}

static void action_obey_individual_flush_command_indices(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control,
	void *data)
{
	struct ai_command_list *command_list= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, command_list_index, struct ai_command_list);

	if (simple_control->current_command_index >= command_list->commands.count)
	{
		simple_control->current_command_index= (boolean)NONE;
	}

	return;
}

static void action_obey_individual_begin(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control,
	void *data)
{
	struct ai_command_list *command_list= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, command_list_index, struct ai_command_list);

	if (command_list->flags & 0x10)
	{
		struct unit_datum *unit= (struct unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

		unit->unit.flags|= 0x1000;
	}

	return;
}

static void action_obey_individual_advance(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control,
	void *data)
{
	SET_FLAG(simple_control->metadata_flags, 4, FALSE);
	SET_FLAG(simple_control->metadata_flags, 3, TRUE);

	return;
}

static void action_obey_individual_end(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control,
	void *data)
{
	struct unit_datum *unit= (struct unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

	if (!TEST_FLAG(simple_control->metadata_flags, 1))
	{
		byte next_command_index;

		action_obey_command_end(actor_index, unit_index, command_list_index, simple_control, complex_control, &next_command_index);
	}

	unit->unit.flags&= ~0x1000;

	return;
}

static void action_obey_individuals_iterate(
	long actor_index,
	boolean initialize,
	struct obey_state_data *state_data,
	obey_individual_function function,
	void *data)
{
	struct actor_datum *actor= actor_get(actor_index);

	match_assert(THIS_FILE, 1553, !actor->meta.swarm || (actor->meta.swarm_cache_index != NONE));

	if (actor->meta.swarm)
	{
		struct swarm_datum *swarm= swarm_get(actor->meta.swarm_cache_index);
		short i;

		for (i= 0; i < swarm->unit_count; i++)
		{
			struct swarm_component_datum *component= swarm_component_get(swarm->component_indices[i]);

			if (initialize)
			{
				csmemset(&component->obey, 0, sizeof(struct obey_individual_simple_control));
				SET_FLAG(component->flags, 2, FALSE);
				SET_FLAG(component->flags, 3, TRUE);
			}

			if (TEST_FLAG(component->flags, 3))
			{
				function(actor_index, swarm->unit_indices[i], (word)state_data->command_list_index, &component->obey, NULL, data);
			}
		}
	}
	else
	{
		function(actor_index, actor->meta.unit_index, state_data->command_list_index, &state_data->simple_control, &state_data->complex_control, data);
	}

	return;
}

/* ---------- public code */

boolean action_obey_command_list_setup(
	long actor_index,
	short command_list_index,
	union action_state_data *action_data)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct scenario *scenario= global_scenario_get();
	struct obey_state_data *state_data= (struct obey_state_data *)action_data;
	boolean success= FALSE;

	match_assert(THIS_FILE, 1597, state_data);
	csmemset(state_data, 0, sizeof(struct obey_state_data));

	if (command_list_index >= 0 && command_list_index < scenario->ai_command_lists.count)
	{
		struct ai_command_list *command_list= TAG_BLOCK_GET_ELEMENT(&scenario->ai_command_lists, command_list_index, struct ai_command_list);

		if (actor->meta.swarm && actor->meta.swarm_cache_index == NONE)
		{
			if (actor->meta.active)
			{
#ifdef DEBUG
				char description[256];

				ai_debug_describe_actor(actor_index, NONE, TRUE, description, sizeof(description));
				error(2, "swarm actor %s cannot execute command list, ran out of swarm caches", description);
#endif
			}
			else
			{
				actor->state.command_list_index= command_list_index;
			}
		}
		else if (command_list->runtime_structure_bsp_reference_index != NONE &&
			command_list->runtime_structure_bsp_reference_index != global_structure_bsp_index)
		{
			error(2, "wrong structure bsp, cannot execute command list %s", command_list);
		}
		else
		{
			boolean initiative;
			boolean targeting;
			boolean allow_looking;
			boolean allow_communication;

			success= TRUE;
			state_data->command_list_index= command_list_index;
			initiative= TEST_FLAG(command_list->flags, 0);
			targeting= TEST_FLAG(command_list->flags, 1);
			allow_looking= !TEST_FLAG(command_list->flags, 2);
			allow_communication= !TEST_FLAG(command_list->flags, 3);

			if (!allow_looking)
			{
				actor_look_secondary_stop(actor_index);
			}

			state_data->initiative= initiative;
			state_data->allow_looking= allow_looking;
			state_data->allow_communication= allow_communication;
			action_obey_individuals_iterate(actor_index, TRUE, state_data, action_obey_individual_setup, &targeting);

		}
	}

	return success;
}

void action_obey_flush_command_indices(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct obey_state_data *state_data= &actor->state.action_data.obey;
	struct scenario *scenario= global_scenario_get();

	if (state_data->command_list_index >= 0 && state_data->command_list_index < scenario->ai_command_lists.count)
	{
		action_obey_individuals_iterate(actor_index, FALSE, state_data, action_obey_individual_flush_command_indices, NULL);
	}
	else
	{
		state_data->command_list_index= NONE;
		state_data->finished= TRUE;
		actor_action_change(actor_index, 0, NULL);
	}

	return;
}

void action_obey_flush_structure_indices(
	long actor_index)
{
	struct obey_state_data *state_data= &actor_get(actor_index)->state.action_data.obey;

	if (state_data->complex_control.destination_valid)
	{
		state_data->complex_control.destination_surface_index= NONE;
	}

	return;
}

void action_obey_advance_command_list(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);

	action_obey_individuals_iterate(actor_index, FALSE, &actor->state.action_data.obey, action_obey_individual_advance, NULL);

	return;
}

void action_obey_begin(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);

	action_obey_individuals_iterate(actor_index, FALSE, &actor->state.action_data.obey, action_obey_individual_begin, NULL);

	return;
}

void action_obey_end(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);

	action_obey_individuals_iterate(actor_index, FALSE, &actor->state.action_data.obey, action_obey_individual_end, NULL);

	return;
}

void action_obey_describe_command(
	struct scenario *scenario,
	struct ai_command_definition *command,
	char *buffer,
	long buffer_size)
{
	char const *look_types[]= { "idle aim weapon", "idle turn around", "idle look with head", "forced exact facing", "forced aim weapon" };

	switch (command->atom_type)
	{
	case _ai_atom_pause:
		_snprintf(buffer, buffer_size, "pause %.1f", command->parameter1);
		break;

	case _ai_atom_go_to:
		{
			char const *modifiers[]= { "stop_at_point", "keep_moving" };

			_snprintf(buffer, buffer_size, "go to (p%d) %s", command->point1_index, modifiers[command->atom_modifier]);
		}
		break;

	case _ai_atom_go_to_and_face:
		_snprintf(buffer, buffer_size, "go to (p%d) and face (p%d)", command->point1_index, command->point2_index);
		break;

	case _ai_atom_move_in_direction:
		{
			char const *directions[]= { "forwards", "left", "right", "backwards", "any-facing" };

			if (command->point1_index == NONE)
			{
				_snprintf(buffer, buffer_size, "move %s along angle %.1f, dist %.2f", directions[command->atom_modifier], command->parameter2, command->parameter1);
			}
			else
			{
				_snprintf(buffer, buffer_size, "move %s towards (p%d), dist %.2f", directions[command->atom_modifier], command->point1_index, command->parameter1);
			}
		}
		break;

	case _ai_atom_move_immediate:
		{
			char const *directions[]= { "forwards", "left", "right", "backwards" };

			_snprintf(buffer, buffer_size, "move %s for %.1f sec", directions[command->atom_modifier], command->parameter1);
		}
		break;

	case _ai_atom_look:
		_snprintf(buffer, buffer_size, "look %s at (p%d) for %.1f", look_types[command->atom_modifier], command->point1_index, command->parameter1);
		break;

	case _ai_atom_look_random:
		_snprintf(buffer, buffer_size, "look %s at random one of (p%d-p%d) for %.1f-%.1f", look_types[command->atom_modifier], command->point1_index, command->point2_index, command->parameter1, command->parameter2);
		break;

	case _ai_atom_look_player:
		_snprintf(buffer, buffer_size, "look %s at player for %.1f", look_types[command->atom_modifier], command->parameter1);
		break;

	case _ai_atom_look_object:
		{
			char const *name= "<error>";

			if (command->object_name_index >= 0 && command->object_name_index < scenario->object_names.count)
			{
				name= TAG_BLOCK_GET_ELEMENT(&scenario->object_names, command->object_name_index, struct scenario_object_name)->name;
			}

			_snprintf(buffer, buffer_size, "look %s at %s for %.1f", look_types[command->atom_modifier], name, command->parameter1);
		}
		break;

	case _ai_atom_animation_mode:
		{
			char const *modes[]= { "noncombat", "asleep", "combat", "panic" };

			_snprintf(buffer, buffer_size, "animation mode %s", modes[command->atom_modifier]);
		}
		break;

	case _ai_atom_crouch:
		{
			char const *modes[]= { "disable", "enable" };

			_snprintf(buffer, buffer_size, "crouch %s", modes[command->atom_modifier]);
		}
		break;

	case _ai_atom_shoot:
		_snprintf(buffer, buffer_size, "shoot at (p%d) for %.1f", command->point1_index, command->parameter1);
		break;

	case _ai_atom_grenade:
		_snprintf(buffer, buffer_size, "throw grenade at (p%d)", command->point1_index);
		break;

	case _ai_atom_vehicle:
		{
			char const *seats[]= { "any-non-driver", "gunner", "passenger", "driver", "any-seat" };

			_snprintf(buffer, buffer_size, "enter vehicle as %s if within %.1f", seats[command->atom_modifier], command->parameter1);
		}
		break;

	case _ai_atom_running_jump:
		_snprintf(buffer, buffer_size, "running jump");
		break;

	case _ai_atom_targeted_jump:
		_snprintf(buffer, buffer_size, "targeted jump (%.2fh, %.2fv)", command->parameter1, command->parameter2);
		break;

	case _ai_atom_script:
		{
			char const *modes[]= { "wait-for-finish", "wake-and-continue" };
			char const *name= "<error>";

			if (command->script_reference_index == NONE)
			{
				name= "NONE";
			}
			else if (command->script_reference_index >= 0 && command->script_reference_index < scenario->ai_script_references.count)
			{
				name= TAG_BLOCK_GET_ELEMENT(&scenario->ai_script_references, command->script_reference_index, struct ai_script_reference_definition)->script_name;
			}

			_snprintf(buffer, buffer_size, "script %s %s", name, modes[command->atom_modifier]);
		}
		break;

	case _ai_atom_animate:
		{
			char const *name= "<error>";

			if (command->animation_reference_index == NONE)
			{
				name= "NONE";
			}
			else if (command->animation_reference_index >= 0 && command->animation_reference_index < scenario->ai_animation_references.count)
			{
				name= TAG_BLOCK_GET_ELEMENT(&scenario->ai_animation_references, command->animation_reference_index, struct ai_animation_reference_definition)->animation_name;
			}

			_snprintf(buffer, buffer_size, "animate %s", name);
		}
		break;

	case _ai_atom_recording:
		{
			char const *name= "<error>";

			if (command->recording_reference_index == NONE)
			{
				name= "NONE";
			}
			else if (command->recording_reference_index >= 0 && command->recording_reference_index < scenario->ai_recording_references.count)
			{
				name= TAG_BLOCK_GET_ELEMENT(&scenario->ai_recording_references, command->recording_reference_index, struct ai_recording_reference_definition)->recording_name;
			}

			_snprintf(buffer, buffer_size, "play recording %s", name);
		}
		break;

	case _ai_atom_vocalize:
		_snprintf(buffer, buffer_size, "vocalize %s", dialogue_get_vocalization_name(command->atom_modifier, FALSE));
		break;

	case _ai_atom_targeting:
		{
			char const *modes[]= { "enable", "disable" };

			_snprintf(buffer, buffer_size, "targeting %s", modes[command->atom_modifier]);
		}
		break;

	case _ai_atom_action:
		{
			char const *actions[]= { "berserk", "surprise-front", "surprise-back", "evade-left", "evade-right", "dive-fwd", "dive-back", "dive-left", "dive-right", "vehicle-woohoo", "vehicle-scared" };

			_snprintf(buffer, buffer_size, "action %s", actions[command->atom_modifier]);
		}
		break;

	case _ai_atom_initiative:
		{
			char const *modes[]= { "enable", "disable" };

			_snprintf(buffer, buffer_size, "initiative %s", modes[command->atom_modifier]);
		}
		break;

	case _ai_atom_wait:
		{
			char const *modes[]= { "until alerted", "until visible enemy", "until told to advance" };

			_snprintf(buffer, buffer_size, "wait %s", modes[command->atom_modifier]);
		}
		break;

	case _ai_atom_loop:
		{
			char const *modes[]= { "always", "only until told to advance" };

			if (command->command_index == NONE)
			{
				_snprintf(buffer, buffer_size, "loop to <none> %s", modes[command->atom_modifier]);
			}
			else
			{
				_snprintf(buffer, buffer_size, "loop to #%d %s", command->command_index, modes[command->atom_modifier]);
			}
		}
		break;

	case _ai_atom_set_radius:
		_snprintf(buffer, buffer_size, "set radius %.2f", command->parameter1);
		break;

	case _ai_atom_teleport:
		{
			char face[256];

			csstrcpy(face, "");
			if (command->point2_index != NONE)
			{
				sprintf(face, " and face at (p%d)", command->point2_index);
			}

			_snprintf(buffer, buffer_size, "teleport to (p%d)%s", command->point1_index, face);
		}
		break;

	case _ai_atom_die:
		_snprintf(buffer, buffer_size, "die");
		break;

	default:
		_snprintf(buffer, buffer_size, "<unknown %d>", command->atom_type);
		break;
	}

	return;
}

/* ---------- private code */

static void action_obey_directmovement_update_facing(
	long actor_index,
	long unit_index,
	struct obey_individual_simple_control *simple_control)
{
	struct actor_datum *actor= actor_get(actor_index);
	real_vector3d facing;

	if (unit_index == actor->meta.unit_index)
	{
		facing= actor->input.facing_vector;
	}
	else
	{
		unit_get_facing_vector(unit_index, &facing);
	}

	switch (simple_control->directmovement.facing)
	{
	case 0:
		simple_control->directmovement.vector= facing;
		break;

	case 1:
		negate_vector3d(&facing, &simple_control->directmovement.vector);
		break;

	case 2:
	case 3:
		{
			real_vector3d side;

			cross_product3d(global_up3d, &facing, &side);
			if (normalize3d(&side) == 0.f)
			{
				struct object_datum *object= (struct object_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

				cross_product3d(&object->object.up, &facing, &side);
				if (normalize3d(&side) == 0.f)
				{
					side= *global_forward3d;
				}
			}

			if (simple_control->directmovement.facing == 2)
			{
				simple_control->directmovement.vector= side;
			}
			else
			{
				negate_vector3d(&side, &simple_control->directmovement.vector);
			}
		}
		break;
	}

	return;
}

static boolean action_obey_command_begin(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct actor_definition *actor_definition= (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct actor_variant_definition *actor_variant_definition= actor_variant_definition_get(actor->meta.variant_definition_index);
	struct ai_command_list *command_list= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, command_list_index, struct ai_command_list);
	boolean result= FALSE;

	if (simple_control->current_command_index < command_list->commands.count)
	{
		struct ai_command_definition *command= TAG_BLOCK_GET_ELEMENT(&command_list->commands, simple_control->current_command_index, struct ai_command_definition);
		short command_number= simple_control->current_command_index + 1;

		switch (command->atom_type)
		{
		case _ai_atom_pause:
			simple_control->pause_timer= (short)(command->parameter1 * 30.f);
			result= TRUE;
			break;

		case _ai_atom_go_to:
		case _ai_atom_go_to_and_face:
			if (complex_control)
			{
				if (command->point1_index >= 0 && command->point1_index < command_list->points.count)
				{
					struct ai_command_point_definition *point= TAG_BLOCK_GET_ELEMENT(&command_list->points, command->point1_index, struct ai_command_point_definition);

					simple_control->pause_timer= 0;
					complex_control->destination_valid= TRUE;
					complex_control->destination_keep_moving= command->atom_modifier == 1;
					complex_control->destination_point= point->position;
					complex_control->destination_surface_index= point->surface_index;
					result= actor_move_to_point(actor_index, &complex_control->destination_point, complex_control->destination_surface_index, NONE);

					if (result)
					{
						if (complex_control->destination_keep_moving)
						{
							actor_move_keep_moving_past_destination(actor_index);
						}

						if (command->atom_type == _ai_atom_go_to_and_face &&
							command->point2_index >= 0 && command->point2_index < command_list->points.count)
						{
							struct ai_command_point_definition *facing_point= TAG_BLOCK_GET_ELEMENT(&command_list->points, command->point2_index, struct ai_command_point_definition);

							complex_control->destination_facing= TRUE;
							complex_control->destination_facing_point= facing_point->position;
						}
					}
				}
			}
			break;

		case _ai_atom_look:
		case _ai_atom_look_random:
		case _ai_atom_look_player:
		case _ai_atom_look_object:
			if (complex_control)
			{
				short point_index= NONE;
				long prop_index= NONE;
				long unit_index= NONE;
				real duration= command->parameter1;

				if (command->atom_type == _ai_atom_look)
				{
					if (command->point1_index >= 0 && command->point1_index < command_list->points.count)
					{
						point_index= command->point1_index;
						duration= command->parameter1;
					}
				}
				else if (command->atom_type == _ai_atom_look_random)
				{
					if (command->point1_index >= 0 && command->point1_index < command_list->points.count &&
						command->point2_index >= 0 && command->point2_index < command_list->points.count)
					{
						point_index= random_range(command->point1_index, command->point2_index + 1);

						if (command->parameter1 == 0.f && command->parameter2 == 0.f)
						{
							duration= real_random_range(actor_definition->looking.idle_look_noncombat.idle_look_time_lower_bound,
								actor_definition->looking.idle_look_noncombat.idle_look_time_upper_bound);
						}
						else
						{
							duration= real_random_range(command->parameter1, command->parameter2);
						}
					}
				}
				else if (command->atom_type == _ai_atom_look_player)
				{
					{
						struct prop_iterator iterator;
						struct prop_datum *prop;
						real closest_distance_squared= REAL_MAX;

						prop_iterator_new(&iterator, actor_index);
						while ((prop= prop_iterator_next(&iterator)) != NULL)
						{
							if (prop->state >= 2 && prop->state <= 3 && prop->player && prop->distance < closest_distance_squared)
							{
								closest_distance_squared= prop->distance;
								prop_index= iterator.index;
							}
						}
					}

					if (prop_index == NONE)
					{
						struct data_iterator iterator;
						struct player_datum *player;
						real closest_distance_squared= REAL_MAX;

						data_iterator_new(&iterator, player_data);
						while ((player= (struct player_datum *)data_iterator_next(&iterator)) != NULL)
						{
							if (player->unit_index != NONE)
							{
								real_point3d head_position;
								real distance;

								unit_get_head_position(player->unit_index, &head_position);
								distance= distance_squared3d(&head_position, &actor->input.position.head_position);
								if (distance < closest_distance_squared)
								{
									closest_distance_squared= distance;
									unit_index= player->unit_index;
								}
							}
						}
					}
				}
				else if (command->atom_type == _ai_atom_look_object)
				{
					struct scenario *scenario= global_scenario_get();

					if (command->object_name_index >= 0 && command->object_name_index < scenario->object_names.count)
					{
						long named_object_index= object_index_from_name_index(command->object_name_index);

						if (object_try_and_get_and_verify_type(named_object_index, _object_mask_unit))
						{
							prop_index= prop_get_active_by_unit_index(actor_index, named_object_index);
							unit_index= named_object_index;
						}
					}
				}

				if (duration > 0.f &&
					(prop_index != NONE || unit_index != NONE || (point_index >= 0 && point_index < command_list->points.count)))
				{
					short priority;
					struct direction_specification direction;

					priority= 1;
					if (command->atom_modifier == 1)
					{
						priority= 5;
					}
					else if (command->atom_modifier == 2)
					{
						priority= 2;
					}
					else if (command->atom_modifier == 4)
					{
						priority= 7;
					}
					else if (command->atom_modifier == 3)
					{
						priority= 8;
					}

					if (prop_index != NONE)
					{
						direction.type= 1;
						direction.prop_index= prop_index;
					}
					else if (unit_index != NONE)
					{
						direction.type= 3;
						unit_get_head_position(unit_index, &direction.point);
					}
					else
					{
						struct ai_command_point_definition *point= TAG_BLOCK_GET_ELEMENT(&command_list->points, point_index, struct ai_command_point_definition);

						direction.type= 3;
						direction.point= point->position;
					}

					actor_look_secondary(actor_index, 0xd, priority, &direction);
					simple_control->pause_timer= (short)(duration * 30.f);
					result= TRUE;
				}
			}
			break;

		case _ai_atom_move_in_direction:
			if (unit_index == actor->meta.unit_index)
			{
				simple_control->directmovement.start_position= actor->input.position.body_position;
			}
			else
			{
				object_get_origin(unit_index, &simple_control->directmovement.start_position);
			}

			if (command->point1_index >= 0 && command->point1_index < command_list->points.count)
			{
				struct ai_command_point_definition *point= TAG_BLOCK_GET_ELEMENT(&command_list->points, command->point1_index, struct ai_command_point_definition);

				vector_from_points3d(&simple_control->directmovement.start_position, &point->position, &simple_control->directmovement.vector);
				if (!(normalize3d(&simple_control->directmovement.vector) > 0.f))
				{
					result= FALSE;
					break;
				}
			}
			else if (command->parameter2 >= 0.f && command->parameter2 < 360.f)
			{
				vector3d_from_angle(&simple_control->directmovement.vector, command->parameter2 * 0.0174532924f);
			}
			else
			{
				break;
			}

			result= TRUE;
			if (command->atom_modifier >= 0 && command->atom_modifier <= 3)
			{
				simple_control->directmovement.facing= command->atom_modifier;
			}
			else
			{
				simple_control->directmovement.facing= NONE;
			}

			if (unit_index == actor->meta.unit_index)
			{
				actor_move_halt(actor_index);
			}

			SET_FLAG(simple_control->simple_control_flags, 1, FALSE);
			SET_FLAG(simple_control->simple_control_flags, 0, TRUE);
			break;

		case _ai_atom_move_immediate:
			if (command->atom_modifier >= 0 && command->atom_modifier <= 3)
			{
				simple_control->directmovement.facing= command->atom_modifier;
			}
			else
			{
				simple_control->directmovement.facing= 0;
			}

			action_obey_directmovement_update_facing(actor_index, unit_index, simple_control);
			simple_control->pause_timer= (short)(command->parameter1 * 30.f);
			simple_control->simple_control_flags|= 3;
			result= TRUE;
			break;

		case _ai_atom_running_jump:
			if (unit_index != actor->meta.unit_index || actor->input.vehicle_index == NONE)
			{
				boolean running;

				SET_FLAG(simple_control->simple_control_flags, 3, FALSE);
				SET_FLAG(simple_control->simple_control_flags, 4, FALSE);
				SET_FLAG(simple_control->simple_control_flags, 2, TRUE);

				if (unit_index == actor->meta.unit_index)
				{
					running= actor->control.moving && actor->control.moving_facing_direction == 0;
				}
				else
				{
					struct unit_datum *unit= unit_get(unit_index);

					running= unit->object.parent_object_index == NONE &&
						dot_product3d(&unit->object.translational_velocity, &unit->object.forward) > 0.0666666701f;
				}

				simple_control->jump.delay_ticks= running ? 0 : 10;
				simple_control->pause_timer= 60;
				result= TRUE;
			}
			break;

		case _ai_atom_targeted_jump:
			if (unit_index != actor->meta.unit_index || actor->input.vehicle_index == NONE)
			{
				SET_FLAG(simple_control->simple_control_flags, 3, FALSE);
				SET_FLAG(simple_control->simple_control_flags, 4, TRUE);
				SET_FLAG(simple_control->simple_control_flags, 2, TRUE);
				simple_control->jump.delay_ticks= 0;
				simple_control->jump.target_horizontal_vel= command->parameter1;
				simple_control->jump.target_vertical_vel= command->parameter2;
				simple_control->pause_timer= 60;
				result= TRUE;
			}
			break;

		case _ai_atom_animation_mode:
			if (complex_control && command->atom_modifier >= 0 && command->atom_modifier < 4)
			{
				complex_control->override_movement_type= command->atom_modifier;
				result= TRUE;
			}
			break;

		case _ai_atom_crouch:
			if (complex_control)
			{
				result= TRUE;
				complex_control->override_crouch= command->atom_modifier == 1;
			}
			break;

		case _ai_atom_targeting:
			SET_FLAG(simple_control->metadata_flags, 0, command->atom_modifier == 0);
			result= TRUE;
			break;

		case _ai_atom_initiative:
			if (unit_index == actor->meta.unit_index)
			{
				actor->state.action_data.obey.initiative= command->atom_modifier == 0;
				result= TRUE;
			}
			break;

		case _ai_atom_set_radius:
			if (complex_control && command->parameter1 > 0.f)
			{
				complex_control->destination_radius_valid= TRUE;
				complex_control->destination_radius= command->parameter1;
				result= TRUE;
			}
			break;

		case _ai_atom_action:
			if (complex_control)
			{
				complex_control->play_action= FALSE;

				switch (command->atom_modifier)
				{
				case 0:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 0;
					complex_control->action_communication_type= 0x2a;
					break;

				case 1:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 4;
					complex_control->action_communication_type= 0x29;
					break;

				case 2:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 5;
					complex_control->action_communication_type= 0x29;
					break;

				case 3:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 6;
					complex_control->action_communication_type= NONE;
					break;

				case 4:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 7;
					complex_control->action_communication_type= NONE;
					break;

				case 5:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 8;
					complex_control->action_communication_type= 0x2c;
					break;

				case 6:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 9;
					complex_control->action_communication_type= 0x2c;
					break;

				case 7:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 10;
					complex_control->action_communication_type= 0x2c;
					break;

				case 8:
					complex_control->play_action= TRUE;
					complex_control->action_animation_impulse= 11;
					complex_control->action_communication_type= 0x2c;
					break;

				case 9:
					complex_control->action_communication_type= 0x26;
					complex_control->action_animation_impulse= NONE;
					complex_control->play_action= TRUE;
					break;

				case 10:
					complex_control->action_communication_type= 0x27;
					complex_control->action_animation_impulse= NONE;
					complex_control->play_action= TRUE;
					break;
				}

				result= complex_control->play_action;
			}
			break;

		case _ai_atom_shoot:
			if (complex_control && command->point1_index >= 0 && command->point1_index < command_list->points.count)
			{
				struct ai_command_point_definition *point= TAG_BLOCK_GET_ELEMENT(&command_list->points, command->point1_index, struct ai_command_point_definition);

				complex_control->shoot_at_target= TRUE;
				complex_control->shoot_target= point->position;
				complex_control->shoot_burst_length= command->parameter1;
				result= TRUE;
			}
			break;

		case _ai_atom_grenade:
			if (complex_control && actor_variant_definition->grenade_combat.grenade_type != NONE &&
				command->point1_index >= 0 && command->point1_index < command_list->points.count)
			{
				struct ai_command_point_definition *point= TAG_BLOCK_GET_ELEMENT(&command_list->points, command->point1_index, struct ai_command_point_definition);

				unit_add_grenade_type_to_inventory(actor->meta.unit_index, (word)actor_variant_definition->grenade_combat.grenade_type, 1);
				complex_control->grenade_throw_started= FALSE;
				complex_control->grenade_throw_depress_trigger= FALSE;
				complex_control->grenade_target= point->position;
				complex_control->grenade_throw_trajectory_type= 0;
				if (command->atom_modifier >= 0 && command->atom_modifier < 3)
				{
					complex_control->grenade_throw_trajectory_type= command->atom_modifier;
				}

				simple_control->pause_timer= 60;
				result= TRUE;
			}
			break;

		case _ai_atom_vehicle:
			if (unit_index == actor->meta.unit_index)
			{
				struct object_iterator iterator;
				struct vehicle_possibility possibilities[MAXIMUM_VEHICLE_POSSIBILITIES];
				short count= 0;
				short seat_desire_type= NONE;
				short i;

				object_iterator_new(&iterator, _object_mask_vehicle, 0);
				while (object_iterator_next(&iterator))
				{
					real_point3d origin;
					real distance;

					object_get_origin(iterator.index, &origin);
					distance= distance_squared3d(&actor->input.position.body_position, &origin);
					if (command->parameter1 == 0.f || distance < command->parameter1 * command->parameter1)
					{
						possibilities[count].distance_squared= distance;
						possibilities[count].vehicle_index= iterator.index;
						if (++count >= NUMBEROF(possibilities))
						{
							break;
						}
					}
				}

				if (count > 1)
				{
					qsort(possibilities, count, sizeof(struct vehicle_possibility), vehicle_possibility_qsort);
				}

				if (command->atom_modifier >= 0 && command->atom_modifier < 5)
				{
					seat_desire_type= command->atom_modifier;
				}

				for (i= 0; i < count; i++)
				{
					if (actor_action_try_to_enter_vehicle(actor_index, possibilities[i].vehicle_index, "", seat_desire_type, 0, NULL))
					{
						simple_control->metadata_flags|= 4;
						result= TRUE;
						break;
					}
				}
			}
			break;

		case _ai_atom_animate:
			if (command->animation_reference_index != NONE)
			{
				struct ai_animation_reference_definition *reference= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_animation_references,
					command->animation_reference_index, struct ai_animation_reference_definition);
				long animation_graph_index= reference->animation_graph.index;
				boolean absolute_movement= FALSE;
				boolean ignore_collisions= FALSE;
				boolean interpolation= TRUE;

				if (animation_graph_index == NONE)
				{
					struct object_datum *object= (struct object_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);
					struct unit_definition *unit_definition= (struct unit_definition *)tag_get('unit', object->definition_index);

					animation_graph_index= unit_definition->object.animation_graph.index;
				}

				switch (command->atom_modifier)
				{
				case 3:
					interpolation= FALSE;
					break;

				case 4:
					interpolation= FALSE;
					absolute_movement= TRUE;
					break;

				case 5:
					interpolation= FALSE;
				case 2:
					ignore_collisions= TRUE;
				case 1:
					absolute_movement= TRUE;
					break;
				}

				if (unit_start_user_animation(unit_index, animation_graph_index, reference->animation_name, interpolation))
				{
					struct biped_datum *biped= (struct biped_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_biped);

					if (biped)
					{
						SET_FLAG(biped->biped.flags, _biped_absolute_movement_bit, absolute_movement);
						SET_FLAG(biped->biped.flags, _biped_no_collision_bit, ignore_collisions);
					}

					result= TRUE;
				}
			}
			break;

		case _ai_atom_recording:
			if (command->recording_reference_index >= 0 &&
				command->recording_reference_index < global_scenario_get()->ai_recording_references.count)
			{
				short animation_index= scenario_get_animation_by_name(global_scenario_get(),
					TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_recording_references, command->recording_reference_index,
						struct ai_recording_reference_definition)->recording_name);

				if (animation_index != NONE)
				{
					result= recorded_animation_play(unit_index, animation_index);
				}
			}
			break;

		case _ai_atom_script:
			if (command->script_reference_index >= 0 &&
				command->script_reference_index < global_scenario_get()->ai_script_references.count)
			{
				result= hs_wake_by_name(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_script_references, command->script_reference_index,
					struct ai_script_reference_definition)->script_name);
			}
			break;

		case _ai_atom_loop:
			if (command->command_index >= 0 && command->command_index < command_list->commands.count &&
				command->command_index != simple_control->current_command_index)
			{
				result= TRUE;
			}
			break;

		case _ai_atom_die:
			{
				struct object_datum *object= (struct object_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

				if (command->atom_modifier == 1)
				{
					object->object.damage_flags|= 0x40;
				}
				else
				{
					object->object.damage_flags|= 0x20;
				}

				result= TRUE;
			}
			break;

		case _ai_atom_vocalize:
			{
				short vocalization_type= command->atom_modifier;
				long sound_definition_index= NONE;
				short priority= unit_test_speech(unit_index, 6, TRUE, TRUE, NULL, &vocalization_type, &sound_definition_index);

				if (priority > 0)
				{
					struct unit_speech_item speech_item;

					csmemset(&speech_item, 0, sizeof(speech_item));
					speech_item.vocalization_type= vocalization_type;
					speech_item.sound_definition_index= sound_definition_index;
					speech_item.priority= 6;
					ai_communication_packet_new(&speech_item.ai);
					unit_speak(unit_index, priority, &speech_item);
					result= TRUE;
				}
			}
			break;

		case _ai_atom_teleport:
			if (command->point1_index >= 0 && command->point1_index < command_list->points.count)
			{
				struct ai_command_point_definition *point= TAG_BLOCK_GET_ELEMENT(&command_list->points, command->point1_index, struct ai_command_point_definition);
				real_vector3d facing;

				unit_get_facing_vector(unit_index, &facing);

				if (command->point2_index >= 0 && command->point2_index < command_list->points.count)
				{
					struct ai_command_point_definition *facing_point= TAG_BLOCK_GET_ELEMENT(&command_list->points, command->point2_index, struct ai_command_point_definition);
					struct biped_datum *biped= (struct biped_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_biped);
					struct biped_definition *biped_definition= !biped ? NULL : (struct biped_definition *)tag_get('bipd', biped->definition_index);

					vector_from_points3d(&point->position, &facing_point->position, &facing);
					if (biped_definition && (TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) || TEST_FLAG(biped_definition->biped.flags, 6)))
					{
						if (normalize3d(&facing) == 0.f)
						{
							unit_get_facing_vector(unit_index, &facing);
						}
					}
					else
					{
						facing.k= 0.f;
						if (normalize2d((real_vector2d *)&facing) == 0.f)
						{
							unit_get_facing_vector(unit_index, &facing);
						}
					}
				}

				object_set_position(unit_index, &point->position, &facing, NULL);
				object_reset(unit_index);
				object_compute_node_matrices_recursive(unit_index);

				if (unit_index == actor->meta.unit_index)
				{
					actor_input_sample_position(actor_index, actor->meta.unit_index, &actor->input.position);
					actor_move_halt(actor_index);
				}

				result= TRUE;
			}
			break;

		case _ai_atom_wait:
			result= TRUE;
			break;
		}

#ifdef DEBUG
		if (ai_debug.print_command_lists)
		{
			char name[256];

			if (actor->meta.encounter_index == NONE)
			{
				csstrcpy(name, "<no encounter>");
			}
			else
			{
				struct encounter_definition *encounter= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
					DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
				struct squad_definition *squad= TAG_BLOCK_GET_ELEMENT(&encounter->squads, actor->meta.squad_index, struct squad_definition);

				sprintf(name, "%s/%s", encounter->name, squad->name);
			}

			action_obey_describe_command(global_scenario_get(), command, temporary, sizeof(temporary));
			error(2, "%s: %s #%d%s: %s", name, command_list->name, command_number, result ? "" : " FAILED", temporary);
		}
#endif
	}

	return result;
}

static boolean action_obey_command_perform(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct ai_command_list *command_list= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, command_list_index, struct ai_command_list);
	boolean done= TRUE;

	if (simple_control->current_command_index < command_list->commands.count)
	{
		struct ai_command_definition *current_command= TAG_BLOCK_GET_ELEMENT(&command_list->commands, simple_control->current_command_index, struct ai_command_definition);

		switch (current_command->atom_type)
		{
		case _ai_atom_pause:
		case _ai_atom_look:
		case _ai_atom_move_immediate:
		case _ai_atom_look_random:
		case _ai_atom_look_player:
		case _ai_atom_look_object:
			done= simple_control->pause_timer == 0;
			break;

		case _ai_atom_go_to:
		case _ai_atom_go_to_and_face:
			if (unit_index == actor->meta.unit_index && complex_control)
			{
				done= actor_path_at_destination(actor_index);
				if (!done && complex_control->destination_keep_moving && complex_control->destination_valid)
				{
					real tolerance= actor_destination_tolerance(actor_index);
					real_vector3d delta;
					real distance_squared;

					vector_from_points3d(&actor->input.position.body_position, &complex_control->destination_point, &delta);
					distance_squared= magnitude_squared3d(&delta);
					if (distance_squared < tolerance * tolerance)
					{
						done= TRUE;
					}
					else if (distance_squared < (tolerance + 0.5f) * (tolerance + 0.5f))
					{
						struct object_datum *object= (struct object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);

						if (dot_product3d(&object->object.translational_velocity, &delta) < 0.f)
						{
							done= TRUE;
						}
					}
				}

				if (current_command->atom_type == _ai_atom_go_to_and_face || current_command->atom_modifier == 0)
				{
					if (actor->control.moving)
					{
						simple_control->pause_timer= 10;
					}

					done= done && simple_control->pause_timer == 0;
				}

				if (done && complex_control->destination_facing)
				{
					boolean facing_correct= TRUE;

					match_assert(THIS_FILE, 983, current_command->atom_type == _ai_atom_go_to_and_face);

					if (actor->state.flying)
					{
						real_vector3d direction_to_point;

						vector_from_points3d(&actor->input.position.body_position, &complex_control->destination_facing_point, &direction_to_point);
						if (normalize3d(&direction_to_point) > 0.f && dot_product3d(&direction_to_point, &actor->input.facing_vector) < 0.984f) facing_correct= FALSE;
					}
					else
					{
						real_vector2d direction_to_point;

						vector_from_points2d((real_point2d *)&actor->input.position.body_position,
							(real_point2d *)&complex_control->destination_facing_point, &direction_to_point);
						if (normalize2d(&direction_to_point) > 0.f && dot_product2d(&direction_to_point, (real_vector2d *)&actor->input.facing_vector) < 0.984f) facing_correct= FALSE;
					}

					if (!facing_correct)
					{
						done= FALSE;
					}
				}

				if (done)
				{
					actor_move_halt(actor_index);
				}
			}
			else
			{
				done= TRUE;
			}
			break;

		case _ai_atom_move_in_direction:
			{
				real_point3d position;
				real_vector3d delta;

				if (unit_index == actor->meta.unit_index)
				{
					position= actor->input.position.body_position;
				}
				else
				{
					object_get_origin(unit_index, &position);
				}

				vector_from_points3d(&simple_control->directmovement.start_position, &position, &delta);
				done= dot_product3d(&simple_control->directmovement.vector, &delta) > current_command->parameter1;
			}
			break;

		case _ai_atom_shoot:
			if (unit_index == actor->meta.unit_index && complex_control)
			{
				if (!(actor->control.current_fire_target_type == 2 &&
					distance_squared3d(&complex_control->shoot_target, &actor->control.current_fire_target_manual_point) < 0.25f))
				{
					struct actor_variant_definition *variant= actor_variant_definition_get(actor->meta.variant_definition_index);
					short ticks= (short)(variant->ranged_combat.first_burst_delay_upper_bound * 30.f);

					simple_control->pause_timer= MAX(ticks, 60);
				}

				done= simple_control->pause_timer == 0;
			}
			else
			{
				done= TRUE;
			}
			break;

		case _ai_atom_running_jump:
		case _ai_atom_targeted_jump:
			if (TEST_FLAG(simple_control->simple_control_flags, 2))
			{
				boolean in_midair;

				if (unit_index == actor->meta.unit_index)
				{
					in_midair= actor->input.in_midair;
				}
				else
				{
					in_midair= unit_flying_through_air(unit_index);
				}

				if (TEST_FLAG(simple_control->simple_control_flags, 3) && in_midair)
				{
					simple_control->pause_timer= 0;
				}

				done= simple_control->pause_timer == 0;
			}
			else
			{
				done= TRUE;
			}
			break;

		case _ai_atom_grenade:
			if (unit_index == actor->meta.unit_index && complex_control)
			{
				if (complex_control->grenade_throw_started)
				{
					struct unit_datum *unit= (struct unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

					simple_control->pause_timer= unit->unit.grenade_throw_state ? 30 : 0;
				}
				else if (!unit_is_busy(unit_index))
				{
					real_point3d target= complex_control->grenade_target;

					if (actor_combat_plan_grenade_trajectory(actor_index, (word)complex_control->grenade_throw_trajectory_type, &target, NONE, NONE))
					{
						complex_control->grenade_throw_depress_trigger= TRUE;
					}
				}

				done= simple_control->pause_timer == 0;
			}
			else
			{
				done= TRUE;
			}
			break;

		case _ai_atom_animate:
			{
				struct unit_datum *unit= (struct unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

				done= unit->unit.animation.state != 0x1c;
			}
			break;

		case _ai_atom_recording:
			done= !recorded_animation_controlling_unit(unit_index);
			break;

		case _ai_atom_action:
			if (complex_control && complex_control->play_action)
			{
				done= FALSE;
			}
			else
			{
				done= TRUE;
			}
			break;

		case _ai_atom_wait:
			switch (current_command->atom_modifier)
			{
			case 2:
				if (TEST_FLAG(simple_control->metadata_flags, 3))
				{
					simple_control->metadata_flags&= ~0x18;
					done= TRUE;
				}
				else
				{
					simple_control->metadata_flags|= 0x10;
					done= FALSE;
				}
				break;

			case 1:
				done= actor->state.combat_status >= 7;
				break;

			case 0:
				done= actor->state.combat_status > 0;
				break;

			default:
				done= TRUE;
				break;
			}
			break;

		case _ai_atom_vocalize:
			{
				struct unit_datum *unit= (struct unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

				done= unit->unit.speech.current.priority != 6;
			}
			break;

		case _ai_atom_animation_mode:
		case _ai_atom_crouch:
		case _ai_atom_targeting:
		case _ai_atom_initiative:
		case _ai_atom_vehicle:
		case _ai_atom_script:
		case _ai_atom_set_radius:
		case _ai_atom_loop:
		case _ai_atom_die:
		case _ai_atom_teleport:
			done= TRUE;
			break;
		}
	}

	return done;
}

static void action_obey_individual_perform(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control,
	void *data)
{
	boolean *finished_reference= (boolean *)data;
	struct actor_datum *actor= actor_get(actor_index);
	struct ai_command_list *command_list= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, command_list_index, struct ai_command_list);

	if (!TEST_FLAG(simple_control->metadata_flags, 1))
	{
		boolean in_progress= FALSE;

		if (simple_control->current_command_index < command_list->commands.count)
		{
			in_progress= TRUE;
		}
		simple_control->loop_counter= 0;

		for (;;)
		{
			byte next_command_index;

			if (in_progress)
			{
				if (!action_obey_command_perform(actor_index, unit_index, command_list_index, simple_control, complex_control))
				{
					break;
				}
			}

			next_command_index= simple_control->current_command_index == NONE ? 0 : simple_control->current_command_index + 1;

			if (in_progress)
			{
				action_obey_command_end(actor_index, unit_index, command_list_index, simple_control, complex_control, &next_command_index);
			}

			if (next_command_index >= command_list->commands.count)
			{
				simple_control->metadata_flags|= 2;
				break;
			}

			simple_control->current_command_index= next_command_index;
			in_progress= action_obey_command_begin(actor_index, unit_index, command_list_index, simple_control, complex_control);

			if (TEST_FLAG(simple_control->metadata_flags, 2))
			{
				break;
			}
		}
	}

	if (!TEST_FLAG(simple_control->metadata_flags, 1))
	{
		match_assert(THIS_FILE, 1429, finished_reference);
		*finished_reference= FALSE;
	}

	return;
}

static void action_obey_individual_update(
	long actor_index,
	long unit_index,
	short command_list_index,
	struct obey_individual_simple_control *simple_control,
	struct obey_individual_complex_control *complex_control,
	void *data)
{
	if (simple_control->pause_timer > 0)
	{
		simple_control->pause_timer--;
	}

	if (TEST_FLAG(simple_control->simple_control_flags, 2) && simple_control->jump.delay_ticks > 0)
	{
		simple_control->jump.delay_ticks--;
	}

	if (TEST_FLAG(simple_control->simple_control_flags, 0) && TEST_FLAG(simple_control->simple_control_flags, 1))
	{
		action_obey_directmovement_update_facing(actor_index, unit_index, simple_control);
	}

	return;
}

/* ---------- public code */

void action_obey_update(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);

	action_obey_individuals_iterate(actor_index, FALSE, &actor->state.action_data.obey, action_obey_individual_update, NULL);

	return;
}

boolean action_obey_perform(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct obey_state_data *state_data= &actor->state.action_data.obey;
	boolean finished= TRUE;

	action_obey_individuals_iterate(actor_index, FALSE, state_data, action_obey_individual_perform, &finished);

	if (finished && !state_data->finished)
	{
		struct ai_command_list *command_list= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, state_data->command_list_index, struct ai_command_list);

		if (!(command_list->flags & 0x10) || !actor->input.in_midair ||
			((struct actor_definition *)tag_get('actr', actor->meta.definition_index))->flags & 0x200000)
		{
			actor->state.last_command_list_time= game_time_get();
			state_data->finished= TRUE;
		}
	}

	return actor->state.action == _actor_action_obey && state_data->finished;
}

void action_obey_control(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct obey_state_data *state_data;
	struct obey_individual_complex_control *complex_control;
	struct obey_individual_simple_control *simple_control;

	match_assert(THIS_FILE, 1777, !actor->meta.swarm);

	state_data= &actor->state.action_data.obey;
	simple_control= &state_data->simple_control;
	complex_control= &state_data->complex_control;

	if (complex_control->shoot_at_target)
	{
		actor->orders.look.primary_priority= 7;
		actor->orders.look.primary_direction.type= 2;
		actor->orders.look.idle_look_type= 4;
		actor->orders.combat.shoot_at_target= TRUE;
		actor->orders.combat.override_firing_restrictions= TRUE;
		actor->orders.combat.use_manual_target_point= TRUE;
		actor->orders.combat.target_point= complex_control->shoot_target;
		actor->orders.combat.override_burst_duration= complex_control->shoot_burst_length;
	}
	else if (complex_control->destination_facing && actor_path_at_destination(actor_index))
	{
		actor->orders.look.primary_priority= 4;
		actor->orders.look.primary_direction.type= 3;
		actor->orders.look.primary_direction.point= complex_control->destination_facing_point;
		if (!actor->state.flying)
		{
			actor->orders.look.primary_direction.point.z= actor->input.position.head_position.z;
		}
		actor->orders.look.idle_look_type= actor->state.mode >= 3 ? 4 : 1;
	}
	else if (complex_control->override_movement_type != 3 && complex_control->override_movement_type != 1)
	{
		if (actor->state.combat_status >= 5 && TEST_FLAG(simple_control->metadata_flags, 0))
		{
			actor->orders.look.primary_priority= 7;
			actor->orders.look.primary_direction.type= 2;
			actor->orders.look.idle_look_type= 4;
			actor->orders.combat.shoot_at_target= TRUE;
		}
		else
		{
			actor->orders.look.primary_priority= 0;
			if (state_data->allow_looking)
			{
				actor->orders.look.idle_look_type= actor->state.mode >= 3 ? 4 : 1;
			}
			else
			{
				actor->orders.look.idle_look_type= 0;
			}
		}
	}
	else
	{
		actor->orders.look.primary_priority= 7;
		actor->orders.look.primary_direction.type= 0;
		actor->orders.look.idle_look_type= 0;
	}

	if (complex_control->grenade_throw_depress_trigger)
	{
		actor->orders.combat.throw_grenade= TRUE;
		complex_control->grenade_throw_depress_trigger= FALSE;
	}

	actor->orders.move.stationary_crouch= complex_control->override_crouch;
	actor->orders.move.moving_crouch= complex_control->override_crouch;
	actor->orders.move.override_movement_type= complex_control->override_movement_type;

	if (complex_control->play_action && !actor_move_animation_busy(actor_index))
	{
		if (complex_control->action_animation_impulse != NONE)
		{
			real_vector2d direction= *(real_vector2d *)&actor->control.desired_facing_vector;

			normalize2d(&direction);
			actor_move_animation_impulse(actor_index, complex_control->action_animation_impulse, &direction);
		}

		if (complex_control->action_communication_type != NONE)
		{
			ai_communication_event(complex_control->action_communication_type, actor->meta.unit_index, NONE, NONE, NONE, NONE, 0);
		}

		complex_control->play_action= FALSE;
	}

	if (TEST_FLAG(simple_control->simple_control_flags, 0))
	{
		actor->orders.move.override_movement_direction= TRUE;
		actor->orders.move.override_movement_direction_vector= simple_control->directmovement.vector;
		actor->orders.move.override_movement_facing= simple_control->directmovement.facing;
	}

	if (TEST_FLAG(simple_control->simple_control_flags, 2))
	{
		boolean move_forward= TRUE;

		if (TEST_FLAG(simple_control->simple_control_flags, 3))
		{
			move_forward= simple_control->jump.delay_ticks > 0;
		}
		else if (simple_control->jump.delay_ticks == 0 && !actor->input.in_midair && !unit_is_busy(actor->meta.unit_index))
		{
			real_vector2d direction= *(real_vector2d *)&actor->input.facing_vector;

			if (normalize2d(&direction) == 0.f)
			{
				direction= *global_forward2d;
			}

			actor->orders.move.jump= TRUE;
			actor->orders.move.jump_leap= simple_control->jump.target_horizontal_vel * 0.7f > simple_control->jump.target_vertical_vel;
			actor->orders.move.jump_targeted= TEST_FLAG(simple_control->simple_control_flags, 4);
			actor->orders.move.jump_alignment_vector= direction;
			actor->orders.move.jump_target_horizontal_vel= simple_control->jump.target_horizontal_vel;
			actor->orders.move.jump_target_vertical_vel= simple_control->jump.target_vertical_vel;
			simple_control->simple_control_flags|= 8;

			if (!TEST_FLAG(simple_control->simple_control_flags, 4))
			{
				simple_control->jump.delay_ticks= 15;
			}

			move_forward= FALSE;
		}

		if (move_forward)
		{
			actor->orders.move.override_movement_direction= TRUE;
			actor->orders.move.override_movement_direction_vector= actor->input.facing_vector;
			actor->orders.move.override_movement_facing= 0;
		}
	}

	return;
}
