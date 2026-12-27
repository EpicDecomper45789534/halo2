#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actors.h"
#include "ai/ai_reference_frame.h"
#include "ai/firing_positions.h"
#include "ai/pathfinding_utilities.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cache/cache_files.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collisions.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_dynamic_firing_position.cpp"

enum
{
	k_maximum_dynamic_firing_sets = 15
};

/* ---------- types */

struct dynamic_firing_set_iterator
{
	c_data_iterator<dynamic_firing_set_datum> iterator;
	long index;
};

/* ---------- prototypes */

void dynamic_firing_set_iterator_new(dynamic_firing_set_iterator *iterator);
dynamic_firing_set_datum *dynamic_firing_set_iterator_next(dynamic_firing_set_iterator *iterator);

bool firing_set_update(long firing_set_index);

/* ---------- globals */

s_data_array *dynamic_firing_set_data;

static real const k_forward_cornering_firing_position_offset = 0.15f;
static real const k_sideways_cornering_firing_position_offset = 0.25f;

/* ---------- code */

void dynamic_firing_sets_initialize(void)
{
	dynamic_firing_set_data = data_new(
		"dynamic firing points",
		k_maximum_dynamic_firing_sets,
		sizeof(dynamic_firing_set_datum),
		0,
		THIS_FILE,
		50,
		g_gamestate_allocation);
	match_assert(THIS_FILE, 51, dynamic_firing_set_data);
}

long dynamic_firing_set_find(long object_index, short type)
{
	long result = NONE;
	dynamic_firing_set_iterator iterator;
	dynamic_firing_set_datum const *firing_set;

	dynamic_firing_set_iterator_new(&iterator);

	while ((firing_set = dynamic_firing_set_iterator_next(&iterator)) != NULL)
	{
		if (firing_set->support_object_index == object_index && firing_set->type == type)
		{
			result = iterator.index;
			break;
		}
	}

	return result;
}

void dynamic_firing_set_attach(long actor_index, long firing_set_index)
{
	dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);
	actor_datum *actor = actor_get(actor_index);

	if (actor->firing_positions.dynamic_firing_set_index != firing_set_index)
	{
		actor->firing_positions.dynamic_firing_set_index = firing_set_index;
		firing_set->num_members++;
	}
}

void dynamic_firing_set_handle_detach(long firing_set_index)
{
	dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);

	firing_set->num_members--;

	if (firing_set->num_members == 0)
	{
		datum_delete(dynamic_firing_set_data, firing_set_index);
	}
}

void dynamic_firing_set_discard(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long firing_set_index = actor->firing_positions.dynamic_firing_set_index;

	actor_flush_position_indices(actor_index, true);
	actor->firing_positions.dynamic_firing_set_index = NONE;
	dynamic_firing_set_handle_detach(firing_set_index);
}

bool firing_set_update(long firing_set_index)
{
	dynamic_firing_set_datum *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);
	bool result = true;

	if (game_time_get() > firing_set->last_update_time)
	{
		firing_set->state_valid = false;

		if (firing_set->support_object_index != NONE)
		{
			real_vector3d forward;
			real_vector3d up;

			object_get_orientation(firing_set->support_object_index, &forward, &up);

			if (firing_set->type == _dynamic_set_cover_markers)
			{
				real dot_up_threshold = 0.9f;
				real dot_forward_threshold = 0.99f;

				if (dot_product3d(&up, &firing_set->up) < dot_up_threshold)
				{
					result = false;
				}
				else if (dot_product3d(&forward, &firing_set->forward) < dot_forward_threshold)
				{
					result = false;
				}
			}

			if (result)
			{
				real distance_threshold_sq = firing_set->type == _dynamic_set_cover_markers ? 0.05f * 0.05f : 0.2f * 0.2f;
				long sector_index;
				ai_point3d position;

				object_get_pathfinding_location(firing_set->support_object_index, &sector_index, &position);

				if (sector_index != NONE)
				{
					if (ai_distance_squared3d(&position, &firing_set->position) <= distance_threshold_sq)
					{
						firing_set->state_valid = true;
						result = true;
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
		}
		else
		{
			result = false;
		}

		firing_set->last_update_time = game_time_get();
	}
	else
	{
		result = firing_set->state_valid;
	}

	return result;
}

void actor_dynamic_firing_set_support_object(long actor_index, long object_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->firing_positions.dynamic_firing_set_support_object_index != object_index)
	{
		if (actor->firing_positions.dynamic_firing_set_index != NONE)
		{
			dynamic_firing_set_discard(actor_index);
		}

		actor->firing_positions.dynamic_firing_set_support_object_index = object_index;
		actor->firing_positions.dynamic_firing_set_support_object_inaccessible_ticks = 0;
	}
}

firing_position_definition *dynamic_firing_position_ref_get_definition(firing_position_ref ref)
{
	firing_position_definition *result = NULL;
	long position_index = ref.firing_position_index;

	match_assert(THIS_FILE, 677, FIRING_POSITION_REF_DYNAMIC(ref));

	dynamic_firing_set_datum *firing_set = DATUM_GET_ABSOLUTE(dynamic_firing_set_data, FIRING_POSITION_REF_SET_INDEX(ref), dynamic_firing_set_datum);

	if (position_index >= 0
		&& position_index < firing_set->position_count
		&& firing_set->initialized.test(position_index))
	{
		result = &firing_set->firing_positions[position_index];
	}

	return result;
}

void dynamic_firing_set_handle_deleted_object(long deleted_object_index)
{
	dynamic_firing_set_iterator iterator;
	dynamic_firing_set_datum *firing_set;

	dynamic_firing_set_iterator_new(&iterator);

	while ((firing_set = dynamic_firing_set_iterator_next(&iterator)) != NULL)
	{
		if (firing_set->support_object_index == deleted_object_index)
		{
			firing_set->support_object_index = NONE;
		}
	}
}

void dynamic_firing_set_iterator_new(dynamic_firing_set_iterator *iterator)
{
	iterator->iterator.begin(dynamic_firing_set_data);
}

dynamic_firing_set_datum *dynamic_firing_set_iterator_next(dynamic_firing_set_iterator *iterator)
{
	dynamic_firing_set_datum *firing_set = NULL;

	if (iterator->iterator.next())
	{
		firing_set = iterator->iterator.get_datum();
	}

	iterator->index = iterator->iterator.get_index();

	return firing_set;
}

bool dynamic_firing_position_find_test_point(
	long actor_index,
	long firing_set_index,
	short position_index,
	short type,
	object_marker *marker,
	real_point3d *position_out,
	ai_point3d *ai_position_out,
	long *sector_out)
{
	bool result = false;
	dynamic_firing_set_datum const *firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum const);

	if (firing_set->type == _dynamic_set_cover_markers)
	{
		real_vector3d left = marker->matrix.left;
		real_point3d position;

		left.k = 0.0f;

		if (normalize3d(&left) > 0.0f)
		{
			switch (type)
			{
			case _action_corner_left:
				point_from_line3d(&marker->matrix.position, &left, k_sideways_cornering_firing_position_offset, &position);
				break;

			case _action_corner_right:
				point_from_line3d(&marker->matrix.position, &left, -k_sideways_cornering_firing_position_offset, &position);
				break;

			case _action_bunker:
				position = marker->matrix.position;
				break;

			default:
				type = NONE;
				break;
			}

			if (type != NONE)
			{
				real_vector3d alignment = marker->matrix.up;

				alignment.k = 0.0f;
				point_from_line3d(&position, &alignment, k_forward_cornering_firing_position_offset, &position);

				if (ai_point_from_world_position(firing_set->position.reference_frame, &position, ai_position_out)
					&& sector_index_from_point_and_sector(&firing_set->position.point, firing_set->sector_index, &ai_position_out->point, sector_out))
				{
					if (position_out != NULL)
					{
						*position_out = position;
					}

					result = true;
				}
			}
		}
	}

	return result;
}
