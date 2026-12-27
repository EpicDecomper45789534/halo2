#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_flocks.h"
#include "ai/ai_information.h"
#include "ai/ai_player.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/joint_behavior.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\event_handling.cpp"

#define k_information_transfer_distance 30.0f
#define k_sound_transfer_distance 40.0f

/* ---------- prototypes */

bool test_actor_audibility(long actor_index, long actor_source_index, unsigned long *pas, real_point3d *source_position, location *source_location, ai_sound_data *sound);
bool actor_handle_speech(long actor_index, long source_actor_index, ai_information_data *comm);

/* ---------- globals */

static profile_section ai_general_handle_sound_section = { "ai_general_handle_sound", NONE, true };
static unsigned long g_cached_pas[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
static short g_cached_pas_cluster_index;

/* ---------- public code */

void event_handling_initialize(void)
{
	g_cached_pas_cluster_index = NONE;
}

bool actor_say(short dialogue_type, long subject_actor_index, long cause_object_index, short damage_type, ai_information_data *information_data)
{
	bool result = false;
	actor_datum *actor = actor_get(subject_actor_index);
	long subject_unit_index = actor->meta.unit_index;

	if (subject_unit_index != NONE)
	{
		if (dialogue_type != NONE)
		{
			result = ai_dialogue_event(dialogue_type, subject_unit_index, cause_object_index, NONE, damage_type, information_data);
		}
		else
		{
			unit_datum *unit = unit_get(subject_unit_index);
			ai_sound_data sound;

			sound.type = _sound_type_speech;
			sound.volume = _ai_sound_volume_medium;
			sound.comm = *information_data;
			handle_sound(unit->unit.actor_index, subject_unit_index, _recipients_clump, false, &sound);
			result = true;
		}
	}

	return result;
}

bool squad_say(short dialogue_index, long squad_index)
{
	bool result = false;
	squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum);

	if ((dialogue_index != _dialogue_new_order_fllplr && dialogue_index != _dialogue_new_order_leaveplr)
		|| !game_team_is_enemy(squad->team_index, _campaign_team_player))
	{
		result = ai_dialogue_event(dialogue_index, NONE, NONE, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), NONE, NULL);
	}
	return result;
}

bool squad_group_say(short dialogue_index, long group_index)
{
	bool result = ai_dialogue_event(dialogue_index, NONE, NONE, DATUM_INDEX_TO_ABSOLUTE_INDEX(group_index) | FLAG(30), NONE, NULL);
	return result;
}

bool test_actor_audibility(long actor_index, long actor_source_index, unsigned long *pas, real_point3d *source_position, location *source_location, ai_sound_data *sound)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor_index != actor_source_index &&
		actor->meta.active &&
		actor->input.position.body_location.cluster_index != NONE &&
		actor->meta.structure_bsp_index == global_structure_bsp_index_get() &&
		(pas == NULL || BIT_VECTOR_TEST_FLAG(pas, actor->input.position.body_location.cluster_index)))
	{
		actor_position_data sense_position;

		if (actor_perception_find_sense_position(actor_index, source_position, &sense_position))
		{
			result = actor_audibility_at_point(actor_index, &sense_position, source_position, source_location, sound->volume, 1.0f, 0) >= _actor_perception_partial;
		}
	}

	return result;
}

void handle_sound(long actor_source_index, long object_source_index, short recipients, bool test_audibility, ai_sound_data *sound);

bool actor_handle_speech(long actor_index, long source_actor_index, ai_information_data *comm)
{
	actor_datum *actor = actor_get(actor_index);
	actor_datum *source_actor = actor_get(actor_index);		/* an original bug: this is the listener, so speech of an enemy is not ignored */
	bool result = false;

	if (game_team_is_enemy(actor->meta.team_index, source_actor->meta.team_index))
	{
	}
	else
	{
		switch (comm->information_type)
		{
		case _ai_information_allegiance:
			result = false;
			break;
		case _ai_information_combat_stimulus:
			result = true;
			break;
		case _ai_information_target_knowledge:
			prop_perceive(actor_index, comm->target_knowledge.object_index, NONE, NONE, NONE, NONE);
			result = true;
			break;
		case _ai_information_flee:
			actor_stimulus_prop_fleeing(actor_index, source_actor_index);
			result = true;
			break;
		case _ai_information_joint_invitation:
			joint_submit_invitation(actor_index, &comm->invitation);
			result = true;
			break;
		case _ai_information_death_scream:
			actor_stimulus_prop_just_killed(actor_index, NONE, source_actor_index);
			result = true;
			break;
		}
	}

	return result;
}

void actor_handle_magic_sight(long actor_index, long pref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);

	pref->stimulus = _prop_stimulus_magic_sight;
	pref->stimulus_decay_ticks = (short)game_seconds_to_ticks_round(5.0f);
}
