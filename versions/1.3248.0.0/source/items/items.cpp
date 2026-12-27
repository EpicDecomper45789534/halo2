#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_utilities.h"
#include "physics/physics_constants.h"
#include "game/game_time.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\items\\items.cpp"

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

static real const k_item_maximum_speed = 3.0f;
static real const k_minimum_item_scale = 0.5f;
static real const k_maximum_item_scale = 3.0f;
static real const k_item_drop_garbage_time = 30.0f;
static real const k_item_at_rest_garbage_time = 15.0f;

/* ---------- prototypes */

void item_set_in_motion(long item_index);
void item_adjust_for_angular_velocity_change(long item_index);
void item_align_to_normal_and_point(long item_index, real_vector3d const *normal, real_point3d const *position, real_point3d *new_position);
void item_adjust_scale(long item_index);

/* ---------- globals */

static profile_section item_move_section = { "item_move", NONE, true };

/* ---------- code */

void item_initialize_for_new_structure_bsp(long item_index)
{
	item_datum *item = item_get(item_index);

	if (item->object.parent_object_index == NONE &&
		item->object.physics_flags.test(_object_at_rest_bit) &&
		item->item.flags.test(_item_on_structure_bit) &&
		item->item.bsp_index != global_structure_bsp_index_get())
	{
		real_vector3d down;
		collision_result collision;

		scale_vector3d(global_down3d, 0.1f, &down);

		if (collision_test_vector(
			_collision_test_for_items_flags,
			&item->object.relative_position,
			&down,
			item->item.ignore_object_index,
			NONE,
			&collision) &&
			(collision.type == _collision_result_structure || collision.type == _collision_result_instanced_geometry))
		{
			item->item.bsp_index = global_structure_bsp_index_get();
			item->item.rested_instanced_geometry_instance_index = (short)collision.instanced_geometry_instance_index;
			item->item.rested_surface_index = (short)collision.surface_index;
			item->item.rested_surface_flags = collision.flags;
			item->item.rested_breakable_surface_index = collision.breakable_surface_index;
		}
		else
		{
			item_set_in_motion(item_index);
		}
	}
}

bool item_new(long item_index, object_placement_data *data, bool *out_of_memory)
{
	item_datum *item = item_get(item_index);

	item->object.flags.set(_object_static_lighting_recompute_bit, true);
	item->item.ignore_object_index = NONE;
	item->item.inventory_unit_index = NONE;
	item->item.rotation_sine = 0.0f;
	item->item.rotation_cosine = 1.0f;
	item->item.rotation_axis = *global_up3d;
	item_mark_relevance(item_index);
	item_adjust_scale(item_index);

	return true;
}

void item_set_in_motion(long item_index)
{
	item_datum *item = item_get(item_index);

	object_set_at_rest(item_index, false);
	item->item.slow_collision_count = 0;
	item->item.flags.set(_item_on_structure_bit, false);
}

bool dangerous_items_near_player(long *dangerous_object_index)
{
	c_object_iterator<item_datum> iterator;
	bool dangerous = false;

	iterator.begin(_object_mask_item, FLAG(_object_header_active_bit));

	while (iterator.next())
	{
		item_datum const *item = iterator.get_datum();

		if (item->item.detonation_ticks > 0)
		{
			*dangerous_object_index = iterator.get_index();
			dangerous = true;
			break;
		}
	}

	return dangerous;
}

void item_hide_inventory(long item_index)
{
	item_datum *item = item_get(item_index);

	match_assert(THIS_FILE, 973, TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit));
	match_assert(THIS_FILE, 974, !TEST_FLAG(item->item.flags, _item_hidden_in_unit_inventory_bit));
	match_assert(THIS_FILE, 975, !TEST_FLAG(item->object.flags, _object_hidden_bit) || unit_does_not_show_readied_weapon(item->item.inventory_unit_index));

	if (item->object.parent_object_index != NONE)
	{
		object_detach(item_index);
	}

	item->item.flags.set(_item_hidden_in_unit_inventory_bit, true);
	object_set_hidden(item_index, true);
	object_set_in_limbo(item_index, true);
	object_activate(item_index);
}

void item_show_inventory_unattached(long item_index, long owner_unit_index)
{
	item_datum *item = item_get(item_index);

	match_assert(THIS_FILE, 1003, TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit));
	match_assert(THIS_FILE, 1004, TEST_FLAG(item->item.flags, _item_hidden_in_unit_inventory_bit));
	match_assert(THIS_FILE, 1005, TEST_FLAG(item->object.flags, _object_hidden_bit));
	match_assert(THIS_FILE, 1006, item->object.parent_object_index==NONE);

	object_definition_predict_low(item->definition_index);

	item->item.flags.set(_item_hidden_in_unit_inventory_bit, false);
	object_set_in_limbo(item_index, false);
	object_set_hidden(item_index, false);
}

void item_show_inventory(long item_index, long owner_unit_index, string_id parent_marker_name, string_id child_marker_name)
{
	item_show_inventory_unattached(item_index, owner_unit_index);
	object_attach_to_marker(owner_unit_index, parent_marker_name, item_index, child_marker_name);

	if (unit_does_not_show_readied_weapon(owner_unit_index))
	{
		object_set_hidden(item_index, true);
	}
}

bool item_in_hand(long item_index)
{
	bool in_hand = false;
	item_datum const *item = item_get(item_index);

	if (item->item.flags.test(_item_in_unit_inventory_bit) && !item->item.flags.test(_item_hidden_in_unit_inventory_bit))
	{
		match_assert(THIS_FILE, 1046, item->item.inventory_unit_index!=NONE);
		match_assert(THIS_FILE, 1047, !TEST_FLAG(item->object.flags, _object_hidden_bit) || unit_does_not_show_readied_weapon(item->item.inventory_unit_index));

		in_hand = true;
	}

	return in_hand;
}

/* nothing in the tools calls it: the name is made up */
void item_clear_resting_flags(long item_index)
{
	item_datum *item = item_get(item_index);

	item->item.flags.set(_item_on_structure_bit, false);
	item->item.flags.set(_item_on_object_bit, false);
}

void item_adjust_for_angular_velocity_change(long item_index)
{
	item_datum *item = item_get(item_index);
	real_vector3d angular_velocity_axis = item->object.angular_velocity;
	real angular_speed = normalize3d(&angular_velocity_axis);

	if (angular_speed > 0.001f && !item->object.physics_flags.test(_object_at_rest_bit))
	{
		real theta = game_tick_length() * angular_speed;

		item->item.flags.set(_item_has_nonzero_angular_velocity_bit, true);
		item->item.rotation_axis = angular_velocity_axis;
		item->item.rotation_sine = sine(theta);
		item->item.rotation_cosine = cosine(theta);
	}
	else
	{
		item->item.flags.set(_item_has_nonzero_angular_velocity_bit, false);
		item->item.rotation_sine = 0.0f;
		item->item.rotation_cosine = 1.0f;
	}
}

void item_align_to_normal_and_point(long item_index, real_vector3d const *normal, real_point3d const *position, real_point3d *new_position)
{
	object_marker marker;
	item_datum *item = item_get(item_index);

	match_assert(THIS_FILE, 1245, normal);

	if (item->object.parent_object_index == NONE
		&& !item->item.flags.test(_item_in_unit_inventory_bit)
		&& object_get_markers_by_string_id(item_index, _string_id_ground_point, &marker, 1))
	{
		real scale_squared;
		real_vector3d forward;
		real_matrix4x3 ground_point_matrix;

		if (!position)
		{
			position = &marker.matrix.position;
		}

		if (!new_position)
		{
			new_position = &marker.matrix.position;
		}

		scale_squared = 2.0f * (1.0f + dot_product3d(normal, &marker.matrix.up));

		if (scale_squared > k_real_epsilon)
		{
			real scale = square_root(scale_squared);
			real_quaternion q;

			cross_product3d(&marker.matrix.up, normal, &q.v);
			scale_vector3d(&q.v, 1.0f / scale, &q.v);
			q.w = scale / 2.0f;
			quaternion_transform_point(&q, (real_point3d const *)&marker.matrix.forward, (real_point3d *)&forward);
		}
		else
		{
			real_vector3d left;

			cross_product3d(normal, &marker.matrix.forward, &left);
			cross_product3d(&left, normal, &forward);
		}

		normalize3d(&forward);
		matrix4x3_from_point_and_vectors(&ground_point_matrix, position, &forward, normal);
		ground_point_matrix.scale = item->object.scale;
		match_assert_valid_real_matrix4x3(THIS_FILE, 1289, &ground_point_matrix);

		object_align_marker_to_matrix(item_index, &marker, &ground_point_matrix);
		*new_position = item->object.relative_position;
	}
}

void item_get_position_even_if_in_inventory(long item_index, real_point3d *position)
{
	item_datum const *item = item_get(item_index);

	if (item->item.flags.test(_item_in_unit_inventory_bit))
	{
		unit_get_head_position(item->item.inventory_unit_index, position);
	}
	else
	{
		object_get_origin(item_index, position);
	}
}

void item_mark_relevance(long item_index)
{
	item_datum *item = item_get(item_index);

	item->item.last_relevant_time = game_time_get();
}
