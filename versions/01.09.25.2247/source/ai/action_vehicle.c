/*
ACTION_VEHICLE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "game/game_time.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_bsp.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/path.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_vehicle.c"

/* ---------- prototypes */

static boolean action_vehicle_desirable(long actor_index, long vehicle_index, boolean ignore_range, real attempt_distance, real continue_distance, boolean forced, boolean attempting);
static boolean action_vehicle_evaluate_seat(long actor_index, long vehicle_index, short seat_index, boolean specific, real_point3d *entrance_point_out, real_vector3d *entrance_facing_out, real_point3d *hint_point_out, real *score_out, boolean *within_range_out, boolean *facing_correct_out, boolean *fake_entry_out);
static boolean action_vehicle_find_destination(long actor_index, long vehicle_index, real_point3d *entrance_point, real_vector3d *entrance_facing, real_point3d *hint_point, boolean *ignore_hint, real_point3d *destination_out, long *surface_index_out);
static short action_vehicle_find_impromptu_seat(long actor_index, long vehicle_index, real_point3d *entrance_point_out, real_vector3d *entrance_facing_out, real_point3d *hint_point_out);

/* ---------- public code */

void action_vehicle_begin(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct vehicle_state_data *state_data= &actor->state.action_data.vehicle;

	state_data->stuck_detection_counter= 0;
	state_data->stuck_detection_time= game_time_get();
	state_data->stuck_detection_point= actor->input.position.body_position;

	return;
}

void action_vehicle_update(
	long actor_index)
{
	return;
}

void action_vehicle_flush_structure_indices(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);

	actor->state.action_data.vehicle.destination_surface_index= NONE;

	return;
}

void action_vehicle_control(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);

	if (actor->state.action_data.vehicle.lock_facing)
	{
		real_vector3d *destination_facing= &actor->state.action_data.vehicle.destination_facing;

		actor->orders.look.primary_priority= 4;
		actor->orders.look.primary_direction.type= 4;
		actor->orders.look.primary_direction.vector= *destination_facing;
	}
	else if (actor_path_has_path(actor_index))
	{
		actor->orders.look.primary_priority= 3;
		actor->orders.look.primary_direction.type= 0;
	}
	else
	{
		actor->orders.look.primary_priority= 0;
	}

	actor->orders.combat.shoot_at_target= FALSE;
	actor->orders.move.stationary_crouch= FALSE;
	actor->orders.move.moving_crouch= FALSE;
	actor->orders.move.panicked= FALSE;
	actor->orders.move.dive_into_cover= FALSE;
	actor->orders.move.emerge_from_cover= FALSE;
	actor->orders.look.idle_look_type= 4;

	return;
}

/* ---------- private code */

static boolean action_vehicle_desirable(
	long actor_index,
	long vehicle_index,
	boolean ignore_range,
	real attempt_distance,
	real continue_distance,
	boolean forced,
	boolean attempting)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct unit_datum *vehicle= (struct unit_datum *)object_get_and_verify_type(vehicle_index, _object_mask_unit);
	boolean desirable= FALSE;

	if (TEST_FLAG(vehicle->object.damage_flags, 2))
	{
		desirable= FALSE;
	}
	else if (ignore_range)
	{
		desirable= TRUE;
	}
	else
	{
		real range= attempting ? attempt_distance : continue_distance;
		real_point3d origin;

		object_get_origin(vehicle_index, &origin);
		if (forced || distance_squared3d(&actor->input.position.body_position, &origin) < range * range)
		{
			desirable= TRUE;

			if (!forced && !attempting &&
				magnitude_squared3d(&vehicle->object.translational_velocity) > 0.000277777785f)
			{
				desirable= FALSE;
			}
		}
	}

	if (!forced && vehicle->object.up.k < 0.5f)
	{
		desirable= FALSE;
	}

	return desirable;
}

static boolean action_vehicle_evaluate_seat(
	long actor_index,
	long vehicle_index,
	short seat_index,
	boolean specific,
	real_point3d *entrance_point_out,
	real_vector3d *entrance_facing_out,
	real_point3d *hint_point_out,
	real *score_out,
	boolean *within_range_out,
	boolean *facing_correct_out,
	boolean *fake_entry_out)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct actor_definition *definition= (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct actor_variant_definition *variant= actor_variant_definition_get(actor->meta.variant_definition_index);
	boolean result= FALSE;

	if (!unit_seat_filled(vehicle_index, seat_index))
	{
		real_point3d entrance_point;
		real_point3d seat_point;
		real_point3d hint_point;

		if ((!TEST_FLAG(definition->flags2, 3) || unit_seat_allow_noncombatants(vehicle_index, seat_index)) &&
			unit_get_seat_entrance_point(actor->meta.unit_index, vehicle_index, seat_index, &entrance_point, &seat_point, &hint_point))
		{
			real_point3d origin;
			real_vector3d entrance_facing;
			real distance;
			struct unit_datum *vehicle;
			real_vector2d direction;
			real facing_cosine;
			boolean within_range;
			boolean facing_correct;
			boolean fake_entry;
			real score;

			result= TRUE;

			object_get_origin(vehicle_index, &origin);

			entrance_facing.i= seat_point.x - entrance_point.x;
			entrance_facing.j= seat_point.y - entrance_point.y;
			entrance_facing.k= 0.f;
			if (normalize2d((real_vector2d *)&entrance_facing) == 0.f)
			{
				entrance_facing= actor->input.facing_vector;
			}

			distance= MIN(distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&entrance_point),
				distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&seat_point));

			{
				struct prop_iterator iterator;
				struct prop_datum *prop;

				prop_iterator_new(&iterator, actor_index);
				while ((prop= prop_iterator_next(&iterator)) != NULL)
				{
					if (!prop->enemy && prop->actor_index != NONE)
					{
						struct actor_datum *other= (struct actor_datum *)datum_try_and_get(actor_data, prop->actor_index);

						if (other->state.action == _actor_action_vehicle &&
							other->state.action_data.vehicle.vehicle_index == vehicle_index)
						{
							if (other->state.action_data.vehicle.seat_index == seat_index)
							{
								if (distance_squared2d((real_point2d *)&other->input.position.body_position,
									(real_point2d *)&other->state.action_data.vehicle.destination_point) < distance * distance)
								{
									result= FALSE;
									break;
								}
							}
							else if (unit_seat_is_driver(vehicle_index, other->state.action_data.vehicle.seat_index))
							{
							}
						}
					}
			}

			}

			if (result)
			{
				vehicle= (struct unit_datum *)object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
				if (!specific)
				{
					tag_get('vehi', vehicle->definition_index);
					unit_seat_is_driver(vehicle_index, seat_index);
			}

			vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&seat_point, &direction);
			normalize2d(&direction);
			facing_cosine= dot_product2d(&direction, (real_vector2d *)&actor->input.facing_vector);

			within_range= distance < 0.7f;
			facing_correct= facing_cosine > 0.6f;
			fake_entry= distance < 1.1f && facing_cosine > 0.f;

			score= 10.f / (distance + 1.f);
			if (variant->flags & 0x80)
			{
				if (!unit_seat_is_gunner(vehicle_index, seat_index))
				{
					score+= 3.5f;
				}
			}
			else if (unit_seat_is_gunner(vehicle_index, seat_index))
			{
				score+= 3.5f;
			}

			if (entrance_point_out)
			{
				*entrance_point_out= entrance_point;
			}
			if (entrance_facing_out)
			{
				*entrance_facing_out= entrance_facing;
			}
			if (hint_point_out)
			{
				*hint_point_out= hint_point;
			}
			if (score_out)
			{
				*score_out= score;
			}
			if (within_range_out)
			{
				*within_range_out= within_range;
			}
			if (facing_correct_out)
			{
				*facing_correct_out= facing_correct;
			}
			if (fake_entry_out)
			{
				*fake_entry_out= fake_entry;
			}

			}
		}
	}

	return result;
}

static boolean action_vehicle_find_destination(
	long actor_index,
	long vehicle_index,
	real_point3d *entrance_point,
	real_vector3d *entrance_facing,
	real_point3d *hint_point,
	boolean *ignore_hint,
	real_point3d *destination_out,
	long *surface_index_out)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct unit_datum *vehicle= (struct unit_datum *)object_get_and_verify_type(vehicle_index, _object_mask_unit);
	struct unit_definition *definition= (struct unit_definition *)tag_get('unit', vehicle->definition_index);
#ifdef DEBUG
	struct actor_debug_info *debug_info= &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	real_point3d destination= *entrance_point;
	boolean ignore;
	boolean result = FALSE;

	ignore= ignore_hint ? *ignore_hint : FALSE;

	if (!(definition->unit.flags & 0x10))
	{
		real_vector2d to_center;
		real_vector2d to_target;
		real_vector2d from_target;
		real_point3d target;
		real length_squared;
		real_point3d center;
		real radius;

		object_get_bounding_sphere(vehicle_index, &center, &radius);
		if (definition->unit.ai_vehicle_avoidance_radius > 0.f)
		{
			radius= definition->unit.ai_vehicle_avoidance_radius;
		}

		if (!ignore)
		{
			real distance= distance3d(&center, hint_point);

			if (distance < 0.5f)
			{
				ignore= TRUE;
			}
			else
			{
				radius= MAX(radius, distance + 0.3f);
			}
		}

		target= ignore ? *entrance_point : *hint_point;

		vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&center, &to_center);
		vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&target, &to_target);
		vector_from_points2d((real_point2d *)&target, (real_point2d *)&center, &from_target);

		if (!ignore)
		{
			real_vector2d entrance_vector;
			real_point2d rejection;

			vector_from_points2d((real_point2d *)entrance_point, (real_point2d *)hint_point, &entrance_vector);
			point_from_line2d((real_point2d *)&to_target, &entrance_vector,
				-dot_product2d(&to_target, &entrance_vector), &rejection);
			if (magnitude_squared2d((real_vector2d *)&rejection) < 0.35f * 0.35f)
			{
				ignore= TRUE;
			}
		}

#ifdef DEBUG
		debug_info->vehicle_avoidance_time= game_time_get();
		debug_info->vehicle_avoidance_point= actor->input.position.body_position;
		debug_info->vehicle_center= center;
		debug_info->vehicle_radius= radius;
		debug_info->vehicle_intended_entry_point= target;
		debug_info->vehicle_intersect_t= REAL_MAX;
		debug_info->vehicle_modified= FALSE;
#endif

		length_squared= magnitude_squared2d(&to_target);
		if (length_squared > 0.f)
		{
			real t= dot_product2d(&to_target, &to_center) / length_squared;
			boolean modify= FALSE;
			real_vector2d avoidance;

#ifdef DEBUG
			debug_info->vehicle_intersect_t= t;
#endif
			if (t > 0.f && t < 1.2f)
			{
				perpendicular2d(&to_target, &avoidance);
				if (dot_product2d(&avoidance, &to_center) > 0.f)
				{
					negate_vector2d(&avoidance, &avoidance);
				}
				modify= TRUE;
			}
			else if (!ignore)
			{
				negate_vector2d(&from_target, &avoidance);
				modify= TRUE;
			}

			if (modify && normalize2d(&avoidance) > 0.f)
			{
				real_vector3d delta;
				real distance_squared;

				point_from_line2d((real_point2d *)&center, &avoidance, radius * 1.1f, (real_point2d *)&destination);
				vector_from_points3d(&actor->input.position.body_position, &destination, &delta);
				distance_squared= magnitude_squared3d(&delta);
				if (distance_squared > 0.0001f && distance_squared < 4.f)
				{
					real distance= square_root(distance_squared);
					real_vector3d side;

					perpendicular2d(&from_target, (real_vector2d *)&side);
					if (dot_product2d((real_vector2d *)&side, (real_vector2d *)&delta) < 0.f)
					{
						negate_vector2d((real_vector2d *)&side, (real_vector2d *)&side);
					}
					side.k= 0.f;
					if (normalize2d((real_vector2d *)&side) > 0.f)
					{
						point_from_line3d(&destination, &side, 2.f - distance, &destination);
					}
				}

#ifdef DEBUG
				debug_info->vehicle_modified= TRUE;
				debug_info->vehicle_modified_point= destination;
#endif
			}
		}
	}

	if (ignore_hint)
	{
		*ignore_hint= ignore;
	}

	{
		real_point3d start;
		real_vector3d down;
		struct collision_bsp_test_vector_result collision;
		struct collision_bsp *bsp= global_collision_bsp_get();

		point_from_line3d(&destination, (real_vector3d *)global_up3d, 1.f, &start);
		scale_vector3d(global_down3d, 4.f, &down);

		if (collision_bsp_test_vector(1, bsp, 0, NULL, &start, &down, REAL_MAX, &collision))
		{
			*surface_index_out= collision.surface_index;
			point_from_line3d(&start, &down, collision.t, destination_out);
			result = TRUE;
		}
	}

	return result;
}

/* ---------- public code */

boolean action_vehicle_setup_specific(
	long actor_index,
	long vehicle_index,
	short seat_index,
	struct vehicle_state_data *state_data)
{
	struct actor_datum *actor= actor_get(actor_index);
	boolean result= FALSE;

	match_assert(THIS_FILE, 104, state_data);
	csmemset(state_data, 0, sizeof(struct vehicle_state_data));

	if (actor->input.vehicle_index == NONE && !actor->meta.swarm &&
		action_vehicle_desirable(actor_index, vehicle_index, TRUE, 0.f, 0.f, FALSE, FALSE))
	{
		real_point3d entrance_point;
		real_vector3d entrance_facing;
		real_point3d hint_point;

		state_data->vehicle_index= vehicle_index;
		state_data->seat_index= seat_index;
		state_data->impromptu= FALSE;

		if (unit_has_animation_to_enter_seat(actor->meta.unit_index, vehicle_index, seat_index) &&
			action_vehicle_evaluate_seat(actor_index, vehicle_index, seat_index, TRUE, &entrance_point, &entrance_facing, &hint_point, NULL, NULL, NULL, NULL) &&
			action_vehicle_find_destination(actor_index, vehicle_index, &entrance_point, &entrance_facing, &hint_point, NULL,
				&state_data->destination_point, &state_data->destination_surface_index) &&
			actor_move_to_point(actor_index, &state_data->destination_point, state_data->destination_surface_index, vehicle_index))
		{
			result= TRUE;
		}
	}

	return result;
}

boolean action_vehicle_perform(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct unit_datum *vehicle= (struct unit_datum *)object_try_and_get_and_verify_type(actor->state.action_data.vehicle.vehicle_index, _object_mask_vehicle);
	struct vehicle_state_data *state_data= &actor->state.action_data.vehicle;

	match_assert(THIS_FILE, 161, !actor->meta.swarm);

	if (actor->input.vehicle_index != NONE)
	{
		state_data->vehicle_entry_done= TRUE;
	}
	else if (!state_data->started_entry)
	{
		if (!vehicle)
		{
			state_data->vehicle_entry_failed= TRUE;
			state_data->vehicle_index= NONE;
		}
		else if (!action_vehicle_desirable(actor_index, state_data->vehicle_index, !state_data->impromptu,
				state_data->attempt_distance, state_data->continue_distance, FALSE, TRUE))
		{
			state_data->vehicle_entry_failed= TRUE;
		}
		else
		{
			long time= game_time_get();
			real_point3d entrance_point;
			real_vector3d entrance_facing;
			real_point3d hint_point;
			boolean within_range;
			boolean facing_correct;
			boolean fake_entry;

			if (time >= state_data->stuck_detection_time + 150)
			{
				state_data->stuck_detection_time= time;
				if (distance_squared3d(&state_data->stuck_detection_point, &actor->input.position.body_position) < 25.f)
				{
					state_data->stuck_detection_counter++;
				}
				else
				{
					state_data->stuck_detection_counter= 0;
					state_data->stuck_detection_point= actor->input.position.body_position;
				}
			}

			if (state_data->stuck_detection_counter < 8 &&
				action_vehicle_evaluate_seat(actor_index, state_data->vehicle_index, state_data->seat_index, !state_data->impromptu,
					&entrance_point, &entrance_facing, &hint_point, NULL, &within_range, &facing_correct, &fake_entry))
			{
				if (fake_entry)
				{
					if (++state_data->fake_entry_potential_timer >= 30)
					{
						facing_correct= TRUE;
						within_range= TRUE;
					}
				}
				else
				{
					state_data->fake_entry_potential_timer= 0;
				}

				if (within_range)
				{
					if (facing_correct)
					{
						unit_enter_seat(actor->meta.unit_index, state_data->vehicle_index, state_data->seat_index);
						state_data->started_entry= TRUE;
					}
					else
					{
						actor_move_halt(actor_index);
					}
				}
				else if (actor->meta.timeslice)
				{
					if (action_vehicle_find_destination(actor_index, state_data->vehicle_index, &entrance_point, &entrance_facing, &hint_point,
							&state_data->ignore_hint, &state_data->destination_point, &state_data->destination_surface_index) &&
						actor_move_to_point(actor_index, &state_data->destination_point, state_data->destination_surface_index, state_data->vehicle_index))
					{
						state_data->pathfinding_failures= 0;
					}
					else
					{
						short maximum_failures= state_data->impromptu ? 5 : 50;

						if (++state_data->pathfinding_failures > maximum_failures)
						{
							state_data->vehicle_entry_failed= TRUE;
						}
					}
				}

				state_data->lock_facing= distance_squared3d(&actor->input.position.body_position, &entrance_point) < 1.f;
				state_data->destination_facing= entrance_facing;
				state_data->currently_correct_facing= facing_correct;
				state_data->currently_within_range= within_range;
			}
			else
			{
				state_data->vehicle_entry_failed= TRUE;
			}
		}
	}

	return state_data->vehicle_entry_done || state_data->vehicle_entry_failed;
}

/* ---------- private code */

static short action_vehicle_find_impromptu_seat(
	long actor_index,
	long vehicle_index,
	real_point3d *entrance_point_out,
	real_vector3d *entrance_facing_out,
	real_point3d *hint_point_out)
{
	struct unit_datum *vehicle= (struct unit_datum *)object_get_and_verify_type(vehicle_index, _object_mask_unit);
	struct unit_definition *definition= (struct unit_definition *)tag_get('unit', vehicle->definition_index);
	short best_seat_index= NONE;
	real best_score= 0.f;
	real_point3d best_entrance_point;
	real_vector3d best_entrance_facing;
	real_point3d best_hint_point;
	short seat_index;

	for (seat_index= 0; seat_index < definition->unit.seats.count; seat_index++)
	{
		real_point3d entrance_point;
		real_vector3d entrance_facing;
		real_point3d hint_point;
		real score;

		if (action_vehicle_evaluate_seat(actor_index, vehicle_index, seat_index, FALSE, &entrance_point, &entrance_facing, &hint_point, &score, NULL, NULL, NULL) &&
			score > best_score)
		{
			best_score= score;
			best_entrance_point= entrance_point;
			best_entrance_facing= entrance_facing;
			best_seat_index= seat_index;
			best_hint_point= hint_point;
		}
	}

	if (entrance_point_out)
	{
		*entrance_point_out= best_entrance_point;
	}
	if (entrance_facing_out)
	{
		*entrance_facing_out= best_entrance_facing;
	}
	if (hint_point_out)
	{
		*hint_point_out= best_hint_point;
	}

	return best_seat_index;
}

/* ---------- public code */

boolean action_vehicle_setup_impromptu(
	long actor_index,
	long vehicle_index,
	real attempt_distance,
	real continue_distance,
	struct vehicle_state_data *state_data)
{
	struct actor_datum *actor= actor_get(actor_index);
	boolean result= FALSE;

	match_assert(THIS_FILE, 56, state_data);
	csmemset(state_data, 0, sizeof(struct vehicle_state_data));
	state_data->attempt_distance= attempt_distance;
	state_data->continue_distance= continue_distance;

	if (actor->input.vehicle_index == NONE && !actor->meta.swarm && actor->state.action != _actor_action_vehicle &&
		action_vehicle_desirable(actor_index, vehicle_index, FALSE, attempt_distance, continue_distance, FALSE, FALSE))
	{
		real_point3d entrance_point;
		real_vector3d entrance_facing;
		real_point3d hint_point;

		state_data->vehicle_index= vehicle_index;
		state_data->seat_index= action_vehicle_find_impromptu_seat(actor_index, vehicle_index, &entrance_point, &entrance_facing, &hint_point);

		if (state_data->seat_index != NONE)
		{
			state_data->impromptu= TRUE;

			if (unit_has_animation_to_enter_seat(actor->meta.unit_index, vehicle_index, state_data->seat_index) &&
				action_vehicle_find_destination(actor_index, vehicle_index, &entrance_point, &entrance_facing, &hint_point, NULL,
					&state_data->destination_point, &state_data->destination_surface_index) &&
				actor_move_to_point(actor_index, &state_data->destination_point, state_data->destination_surface_index, vehicle_index))
			{
				result= TRUE;
			}
		}
	}

	return result;
}
