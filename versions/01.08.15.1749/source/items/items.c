/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\items\\items.c"

enum
{
	_collision_test_item_flags =
		FLAG(_collision_test_front_facing_surfaces_bit)
		| FLAG(_collision_test_ignore_invisible_surfaces_bit)
		| FLAG(_collision_test_structure_bit)
		| FLAG(_collision_test_media_bit)
		| FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_bipeds_bit)
		| FLAG(_collision_test_objects_vehicles_bit)
		| FLAG(_collision_test_objects_garbage_bit)
		| FLAG(_collision_test_objects_projectiles_bit)
		| FLAG(_collision_test_objects_scenery_bit)
		| FLAG(_collision_test_objects_machines_bit)
		| FLAG(_collision_test_objects_controls_bit)
		| FLAG(_collision_test_objects_light_fixtures_bit)
		| FLAG(_collision_test_objects_placeholders_bit)
		| FLAG(_collision_test_objects_sound_scenery_bit)
		| FLAG(_collision_test_try_to_keep_location_valid_bit)
};

/* ---------- prototypes */

static void verify_item_location(long item_index);
static void item_adjust_for_angular_velocity_change(long item_index);
static void item_align_to_normal_and_point(long item_index, real_vector3d const *normal, real_point3d const *position, real_point3d *new_position);

/* ---------- code */

void items_initialize(void)
{
}

void items_initialize_for_new_map(void)
{
}

void items_dispose_from_old_map(void)
{
}

void items_dispose(void)
{
}

boolean item_new(long item_index)
{
	struct item_datum *item = item_get(item_index);

	SET_FLAG(item->object.flags, _object_dynamic_lighting_recompute_bit, TRUE);
	SET_FLAG(item->object.flags, _object_static_lighting_recompute_bit, TRUE);
	item->item.last_owned_time = game_time_get();
	item->item.ignore_object_index = NONE;

	return TRUE;
}

void item_delete(long item_index)
{
}

static void verify_item_location(long item_index)
{
}

boolean dangerous_items_near_player(void)
{
	struct object_iterator iterator;
	struct item_datum *item;

	object_iterator_new(&iterator, _object_mask_item, FLAG(_object_header_active_bit));

	while ((item = object_iterator_next(&iterator)) != NULL)
	{
		if (item->item.detonation_ticks > 0)
		{
			return TRUE;
		}
	}

	return FALSE;
}

void item_in_unit_inventory(long item_index, long owner_unit_index)
{
	struct item_datum *item = item_get(item_index);

	if (owner_unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(owner_unit_index);

		SET_FLAG(item->item.flags, _item_in_unit_inventory_bit, TRUE);
		SET_FLAG(item->item.flags, _item_belongs_to_player_bit, unit->unit.player_index != NONE);
		item->object.owner_player_index = unit->unit.player_index;
		object_set_garbage(item_index, FALSE);
		item->object.location.leaf_index = NONE;
		item->object.location.cluster_index = NONE;
		scenario_location_award_bonus(&item->object.location);
	}
	else
	{
		SET_FLAG(item->item.flags, _item_in_unit_inventory_bit, FALSE);
		SET_FLAG(item->item.flags, _item_belongs_to_player_bit, FALSE);
	}
}

void item_get_position_even_if_in_inventory(long item_index, real_point3d *position)
{
	struct item_datum *item = item_try_and_get(item_index);

	set_real_point3d(position, 0.0f, 0.0f, 0.0f);

	if (item)
	{
		if (TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit))
		{
			long player_index = item->object.owner_player_index;

			if (player_index != NONE)
			{
				long unit_index = player_get(player_index)->unit_index;

				if (unit_index != NONE)
				{
					struct unit_datum *unit = unit_get(unit_index);

					*position = unit->object.bounding_sphere_center;
				}
			}
		}
		else
		{
			*position = item->object.bounding_sphere_center;
		}
	}
}

void item_detonate(long item_index)
{
	struct item_datum *item = item_get(item_index);
	struct item_definition *definition = item_definition_get(item->definition_index);

	if (item->item.detonation_ticks == 0)
	{
		effect_new_from_object(definition->item.detonating_effect.index, item_index, item_index, NONE, 0.0f, 0.0f, NULL, NULL);
		item->item.detonation_ticks = (short)(real_random_range(definition->item.detonation_delay_timer_lower_bound, definition->item.detonation_delay_timer_upper_bound) * TICKS_PER_SECOND);
	}
}

static void item_adjust_for_angular_velocity_change(long item_index)
{
	struct item_datum *item = item_get(item_index);
	real magnitude = magnitude3d(&item->object.angular_velocity);

	if (magnitude != 0.0f)
	{
		SET_FLAG(item->item.flags, _item_has_nonzero_angular_velocity_bit, TRUE);

		if (!TEST_FLAG(item->object.flags, _object_at_rest_bit))
		{
			scale_vector3d(&item->object.angular_velocity, 1.0f / magnitude, &item->item.rotation_axis);
			item->item.rotation_sine = sine(magnitude);
			item->item.rotation_cosine = cosine(magnitude);
			return;
		}
	}

	SET_FLAG(item->item.flags, _item_has_nonzero_angular_velocity_bit, FALSE);
	item->item.rotation_sine = 0.0f;
	item->item.rotation_cosine = 1.0f;
}

void item_accelerate(long item_index, real_vector3d const *acceleration, boolean detonates_explosives)
{
	struct item_datum *item = item_get(item_index);
	struct item_definition *definition = item_definition_get(item->definition_index);

	if (item->object.parent_object_index == NONE)
	{
		if (detonates_explosives && !game_engine_running() && TEST_FLAG(definition->item.flags, _item_destroyed_by_explosions_bit))
		{
			item_detonate(item_index);
		}

		if (TEST_FLAG(item->item.flags, _item_on_structure_bit))
		{
			if (!(magnitude3d(acceleration) <= 0.001f))
			{
				struct collision_result collision;

				if (!collision_test_vector(0xff9f9, &item->object.position, acceleration, item->item.ignore_object_index, &collision) ||
					collision.type != 2)
				{
					struct object_marker marker;

					if (object_get_marker_by_name(item_index, "ground point", &marker, 1))
					{
						real_point3d new_position = marker.matrix.position;
						real offset = 0.0f;

						while (collision_test_point(0xff9f9, &new_position, item_index) && offset < 0.3f)
						{
							point_from_line3d(&marker.matrix.position, &item->item.rotation_axis, offset, &new_position);
							offset += 0.05f;
						}

						object_translate(item_index, &new_position, NULL);
					}

					SET_FLAG(item->object.flags, _object_at_rest_bit, FALSE);
					SET_FLAG(item->item.flags, _item_on_structure_bit, FALSE);
				}
			}
		}
		else
		{
			SET_FLAG(item->object.flags, _object_at_rest_bit, FALSE);
		}

		add_vectors3d(&item->object.translational_velocity, acceleration, &item->object.translational_velocity);

		if (item->item.ignore_object_index == NONE && TEST_FLAG(item->item.flags, _item_on_structure_bit) && magnitude3d(acceleration) <= 0.001f)
		{
			struct object_marker marker;
			real_vector3d up;
			real_vector3d rotation;

			if (object_get_marker_by_name(item_index, "ground point", &marker, 1))
			{
				up = marker.matrix.up;
			}
			else
			{
				up = *global_up3d;
			}

			scale_vector3d(&up, real_random_range(-_quarter_circle, _quarter_circle), &rotation);
			add_vectors3d(&item->object.angular_velocity, &rotation, &item->object.angular_velocity);
		}
		else
		{
			real_vector3d axis;

			cross_product3d(global_up3d, acceleration, &axis);

			if (!(normalize3d(&axis) > 0.0f))
			{
				random_direction3d(&axis);
			}

			scale_vector3d(&axis, real_random() * magnitude3d(acceleration) * _quarter_circle, &axis);
			add_vectors3d(&item->object.angular_velocity, &axis, &item->object.angular_velocity);
		}

		item_adjust_for_angular_velocity_change(item_index);
		object_set_garbage(item_index, FALSE);
	}
}

static void item_align_to_normal_and_point(long item_index, real_vector3d const *normal, real_point3d const *position, real_point3d *new_position)
{
	struct item_datum *item = item_get(item_index);
	struct object_marker marker;

	match_assert(THIS_FILE, 638, normal);

	if (object_get_marker_by_name(item_index, "ground point", &marker, 1))
	{
		real_matrix4x3 ground_point_matrix;
		real_vector3d forward;
		real scale;

		if (!new_position)
		{
			new_position = &marker.matrix.position;
		}

		scale = square_root((dot_product3d(&marker.matrix.up, normal) + 1.0f) * 2.0f);

		if (scale > 0.01)
		{
			real_quaternion rotation;

			match_assert(THIS_FILE, 657, scale>0);

			cross_product3d(&marker.matrix.up, normal, &rotation.v);
			scale_vector3d(&rotation.v, 1.0f / scale, &rotation.v);
			rotation.w = scale * 0.5f;
			quaternion_transform_point(&rotation, (real_point3d const *)&marker.matrix.forward, (real_point3d *)&forward);
		}
		else
		{
			real_vector3d left;

			cross_product3d(normal, &marker.matrix.forward, &left);
			cross_product3d(&left, normal, &forward);
		}

		normalize3d(&forward);

		matrix4x3_from_point_and_vectors(&ground_point_matrix, new_position, &forward, normal);
		match_assert(THIS_FILE, 680, valid_real_matrix4x3(&ground_point_matrix));
		object_align_marker_to_matrix(object_get(item_index), &marker, &ground_point_matrix);
		*new_position = item->object.position;
	}
}

boolean item_update(long item_index)
{
	static struct profile_section profile_section_item_update = { "item_update", NONE, TRUE };

	static real const item_maximum_speed = 0.1f;
	struct item_datum *item = item_get(item_index);
	struct item_definition *definition = item_definition_get(item->definition_index);

	profile_enter(profile_section_item_update);

	if (TEST_FLAG(item->object.flags, _object_connected_to_map_bit))
	{
		if (item->object.parent_object_index == NONE)
		{
			if (TEST_FLAG(definition->item.flags, _item_always_maintains_z_up_bit) &&
				!realcmp(item->object.up.k, 1.0f))
			{
				real_vector3d left;

				item->object.up = *global_up3d;
				cross_product3d(&item->object.up, &item->object.forward, &left);
				cross_product3d(&left, &item->object.up, &item->object.forward);

				if (normalize3d(&item->object.forward) == 0.0f)
				{
					item->object.forward = *global_forward3d;
				}
			}

			if (!TEST_FLAG(item->object.flags, _object_at_rest_bit))
			{
				real_vector3d new_velocity;
				real_point3d new_position;
				struct collision_result collision;

				new_velocity = item->object.translational_velocity;

				if (!TEST_FLAG(definition->item.flags, _item_antigravity_bit))
				{
					new_velocity.k -= global_gravity;
				}

				new_position.x = item->object.position.x + new_velocity.i;
				new_position.y = item->object.position.y + new_velocity.j;
				new_position.z = item->object.position.z + new_velocity.k;

				global_current_collision_user = _collision_user_items;

				if (collision_test_line(
					_collision_test_item_flags,
					&item->object.position,
					&new_position,
					item->item.ignore_object_index,
					&collision) &&
					(collision.type != _collision_result_object || collision.object_index != item_index))
				{
					point_from_line3d(&new_position, &collision.plane.n, 0.05f, &new_position);

					if (definition->item.material_effects.index != NONE && material_effect_visible(&collision.point))
					{
						real scale = magnitude3d(&new_velocity) / item_maximum_speed;

						scale = PIN(scale, 0.0f, 1.0f);
						material_effect_new(definition->item.material_effects.index, 8, collision.material_type, &collision.point, &collision.plane.n, &collision.location, scale);

						if (definition->item.collision_sound.index != NONE)
						{
							struct sound_location location;

							location.position = new_position;
							location.forward = collision.plane.n;
							location.translational_velocity = *global_zero_vector3d;
							unattached_impulse_sound_new(definition->item.collision_sound.index, &location, &item->object.location, scale);
						}
					}

					if (collision.type == _collision_result_structure &&
						collision.plane.n.k > 0.7071f &&
						-dot_product3d(&new_velocity, &collision.plane.n) < 0.05f)
					{
						new_position = collision.point;
						item_align_to_normal_and_point(item_index, &collision.plane.n, &collision.point, &new_position);
						scale_vector3d(&collision.plane.n, dot_product3d(&collision.plane.n, &item->object.angular_velocity), &item->object.angular_velocity);
						new_velocity.i = new_velocity.j = new_velocity.k = 0.0f;

						if (item->object.owner_player_index == NONE)
						{
							object_set_garbage(item_index, TRUE);
						}

						SET_FLAG(item->item.flags, _item_on_structure_bit, TRUE);
						SET_FLAG(item->object.flags, _object_at_rest_bit, TRUE);
						item->item.rotation_axis = collision.plane.n;
						item_adjust_for_angular_velocity_change(item_index);
						item->item.ignore_object_index = NONE;
					}
					else
					{
						point_from_line3d((real_point3d const *)&new_velocity, &collision.plane.n, dot_product3d(&new_velocity, &collision.plane.n) * -1.4f, (real_point3d *)&new_velocity);
						new_position = collision.point;

						if (collision_test_point(_collision_test_item_flags, &new_position, item_index))
						{
							point_from_line3d(&collision.point, &collision.plane.n, 0.05f, &new_position);

							if (collision_test_point(_collision_test_item_flags, &new_position, item_index))
							{
								verify_item_location(item_index);
							}
						}
					}
				}

				global_current_collision_user = _collision_user_unknown;

				item->object.translational_velocity = new_velocity;
				object_translate(item_index, &new_position, &collision.location);
			}
			else if (!TEST_FLAG(definition->item.flags, _item_antigravity_bit))
			{
				struct object_marker marker;
				real_point3d position;

				if (object_get_marker_by_name(item_index, "ground point", &marker, 1))
				{
					point_from_line3d(&marker.matrix.position, &item->item.rotation_axis, 0.25f, &position);
				}
				else
				{
					position = item->object.position;
				}

				if (TEST_FLAG(item->item.flags, _item_on_structure_bit))
				{
					struct collision_result collision;

					if (!collision_test_vector(_collision_test_item_flags, &position, global_down3d, item->item.ignore_object_index, &collision))
					{
						real_vector3d acceleration;

						scale_vector3d(global_down3d, global_gravity, &acceleration);
						SET_FLAG(item->item.flags, _item_on_structure_bit, FALSE);
						item_accelerate(item_index, &acceleration, FALSE);
					}
				}

				item->object.angular_velocity.i *= 0.9f;
				item->object.angular_velocity.j *= 0.9f;
				item->object.angular_velocity.k *= 0.9f;
				item_adjust_for_angular_velocity_change(item_index);
			}

			if (TEST_FLAG(item->item.flags, _item_has_nonzero_angular_velocity_bit))
			{
				struct object_marker marker;

				if (TEST_FLAG(item->object.flags, _object_at_rest_bit) &&
					object_get_marker_by_name(item_index, "ground point", &marker, 1))
				{
					real_matrix4x3 matrix = marker.matrix;

					rotate_vector_about_axis(&matrix.forward, &item->item.rotation_axis, item->item.rotation_sine, item->item.rotation_cosine);
					rotate_vector_about_axis(&matrix.up, &item->item.rotation_axis, item->item.rotation_sine, item->item.rotation_cosine);
					cross_product3d(&matrix.up, &matrix.forward, &matrix.left);
					cross_product3d(&matrix.left, &matrix.up, &matrix.forward);
					normalize3d(&matrix.forward);
					normalize3d(&matrix.left);
					normalize3d(&matrix.up);
					object_align_marker_to_matrix(object_get(item_index), &marker, &matrix);
				}
				else
				{
					real_vector3d left;

					rotate_vector_about_axis(&item->object.forward, &item->item.rotation_axis, item->item.rotation_sine, item->item.rotation_cosine);
					rotate_vector_about_axis(&item->object.up, &item->item.rotation_axis, item->item.rotation_sine, item->item.rotation_cosine);
					normalize3d(&item->object.up);
					cross_product3d(&item->object.up, &item->object.forward, &left);
					cross_product3d(&left, &item->object.up, &item->object.forward);
					normalize3d(&item->object.forward);
				}
			}
		}
		else
		{
			SET_FLAG(item->item.flags, _item_on_structure_bit, FALSE);
		}

		if (item->item.detonation_ticks > 0 && --item->item.detonation_ticks == 0)
		{
			effect_new_from_object(definition->item.detonation_effect.index, item_index, item_index, NONE, 0.0f, 0.0f, NULL, NULL);
			object_delete(item_index);
		}
	}

	if (TEST_FLAG(item->object.flags, _object_connected_to_map_bit) &&
		(TEST_FLAG(item->object.flags, _object_at_rest_bit) || TEST_FLAG(item->object.flags, _object_outside_of_map_bit)) &&
		item->object.parent_object_index == NONE)
	{
		item->object.idle_ticks++;
	}
	else
	{
		item->object.idle_ticks = 0;
	}

	if (TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit))
	{
		item->item.last_owned_time = game_time_get();
	}

	profile_exit(profile_section_item_update);

	return TRUE;
}
