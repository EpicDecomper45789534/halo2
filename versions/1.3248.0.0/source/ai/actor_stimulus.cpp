#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_player.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "units/unit_action_system.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_stimulus.cpp"

/* ---------- macros */

#define squad_get_absolute(index) (DATUM_GET_ABSOLUTE(squad_data, index, squad_datum))

/* ---------- prototypes */

void actor_stimulus_acknowledged_danger_zone(long actor_index, long pref_index);

/* ---------- code */

void actor_stimulus_prop_sound(long actor_index, long pref_index, bool first_acknowledgement)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);

		if (!clump->enemy_sighted_vocalized)
		{
			if (first_acknowledgement)
			{
				actor_say(_dialogue_heard_new, actor_index, pref->object_index, NONE, NULL);
			}
			else
			{
				actor_say(_dialogue_heard_old, actor_index, pref->object_index, NONE, NULL);
			}
		}
	}
}

void actor_stimulus_acknowledged_danger_zone(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	long object_index = pref->object_index;
	object_datum *object = object_get(object_index);

	if (object->object.object_identifier.get_type() == _object_type_projectile && pref->visibility > _actor_perception_none)
	{
		actor_say(_dialogue_sighted_new, actor_index, object_index, NONE, NULL);
	}

	if (object->object.object_identifier.get_type() == _object_type_projectile
		&& object->object.owner_object_index != NONE
		&& object_try_and_get(object->object.owner_object_index) != NULL)
	{
		object_datum *projectile_obj = object;
		long owner_object_index = projectile_obj->object.owner_object_index;

		if (game_team_is_enemy(actor->meta.team_index, projectile_obj->object.owner_team_index))
		{
			long owner_pref_index = prop_ref_get_by_object_index(actor_index, owner_object_index, false);

			if (owner_pref_index != NONE)
			{
				bool update_owner = false;
				prop_ref_datum *owner_pref = PROP_REF_GET(owner_pref_index);
				prop_view *owner_view = prop_view_get(owner_pref);

				if (owner_pref->status < _prop_status_acknowledged)
				{
					update_owner = true;
				}
				else
				{
					if (owner_view != NULL)
					{
						update_owner = game_seconds_integer_to_ticks(3) + owner_view->last_perceived_time < game_time_get();
					}
				}

				if (update_owner && prop_perceive(actor_index, owner_object_index, _perception_modality_intuition, owner_pref_index, NONE, NONE))
				{
					prop_state *owner_state = prop_state_get(owner_pref);

					if (owner_state != NULL)
					{
						real_point3d bomb_position;
						ai_point3d ai_bomb_position;

						object_get_origin(object_index, &bomb_position);
						owner_state->head_position = bomb_position;
						owner_state->body_position = bomb_position;
						owner_state->body_location = object_get(object_get_ultimate_parent(object_index))->object.location;
						owner_state->pathfinding_sector_index = sector_index_from_point(global_pathfinding_data_get(), &bomb_position, &ai_bomb_position);
						owner_state->pathfinding_point = ai_bomb_position;
					}

					if (owner_view != NULL && object->object.parent_object_index == NONE)
					{
						scale_vector3d(&object->object.translational_velocity, -1.0f, &owner_view->orphan_hint_vector);
						owner_view->orphan_hint_vector.k = 0.0f;
						normalize3d(&owner_view->orphan_hint_vector);
					}
				}
			}
		}
	}
}
