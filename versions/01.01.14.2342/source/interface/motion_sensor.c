/*
MOTION_SENSOR.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/motion_sensor.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <math.h>

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\motion_sensor.c"

/* ---------- constants */

enum
{
	MAX_SENSOR_HISTORY = 10,
	MAX_CUSTOM_BLIPS = 16,
	MAX_BLIPS_ON_SCREEN = 16,
	SENSOR_UPDATE_TICKS = 15
};

enum
{
	_blip_type_self = 0,
	_blip_type_friend,
	_blip_type_enemy,
	_blip_type_vehicle_friend,
	_blip_type_vehicle_enemy,
	_blip_type_custom,
	_blip_type_none,
	NUMBER_OF_BLIP_TYPES
};

enum
{
	_hud_blip_type_medium = 0,
	_hud_blip_type_small,
	_hud_blip_type_large,
	NUMBER_OF_HUD_BLIP_TYPES
};

/* ---------- types */

struct tiny_point2d
{
	char x;
	char y;
};

struct motion_sensor_blip
{
	struct tiny_point2d pt;
	char type;
	char size;
};

struct motion_sensor_datum
{
	struct motion_sensor_blip blips[MAX_BLIPS_ON_SCREEN];
	struct tiny_point2d custom_blips[MAX_CUSTOM_BLIPS];
	char custom_blip_goal_indices[MAX_CUSTOM_BLIPS];
	real_point2d reference_point;
	long num_blips_active;
	real yaw;
	byte custom_blips_active;
};

struct motion_sensor_player_datum
{
	struct motion_sensor_datum sensor_data[MAX_SENSOR_HISTORY];
	long current_unit_indices[MAX_BLIPS_ON_SCREEN];
};

struct motion_sensor_globals_definition
{
	struct motion_sensor_player_datum motion_sensors[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	long last_update_time;
	short sensor_active_index;
	boolean update;
};

/* ---------- prototypes */

static void tiny_point2d_set(struct tiny_point2d *tiny_position, real_point2d const *position);
static void tiny_point2d_get(struct tiny_point2d const *tiny_position, real_point2d *position);
static char blip_type_get(long local_player_index, long object_index);
static void motion_sensor_blip_set_type_and_size(long local_player_index, long unit_index, struct motion_sensor_blip *blip);
static real blip_size_get(char size_type);
static struct motion_sensor_player_datum *get_motion_sensor_data(short local_player_index);
static boolean should_track_object(long object_index, real range);
static void blip_begin(short num_blips, real_point2d const *reference, boolean in_multiplayer, short local_player_index);
static boolean should_draw_object(long object_index);
static void render_blip(struct motion_sensor_datum const *sensor_datum, char blip_type, char blip_size_type, real_point2d const *point, real relative_scale, real fade, real radius);
static void motion_sensor_update(void);
static void update_motion_sensor(short local_player_index);
static void render_motion_sensor(short local_player_index, boolean in_multiplayer, point2d const *reference);

/* ---------- globals */

real_rgb_color const blip_colors[NUMBER_OF_BLIP_TYPES] =
{
	{ 1.0f, 0.5f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 0.5f, 0.5f, 1.0f },
	{ 0.0f, 0.0f, 0.0f }
};

real scale = 1.0f;

static struct motion_sensor_globals_definition *motion_sensor_globals;
static real sweep_theta;

short blip_player_index;
real_point2d center_point;

long next_vertex_index = 0;
boolean debug_motion_sensor_draw_all_units = FALSE;

/* ---------- code */

static void tiny_point2d_set(struct tiny_point2d *tiny_position, real_point2d const *position)
{
	match_assert(THIS_FILE, 105, fabs(position->x) < hud_globals->defaults.motion_sensor_range);
	match_assert(THIS_FILE, 106, fabs(position->y) < hud_globals->defaults.motion_sensor_range);

	tiny_position->x = (char)(position->x / hud_globals->defaults.motion_sensor_range * 127.0f);
	tiny_position->y = (char)(position->y / hud_globals->defaults.motion_sensor_range * 127.0f);
}

static void tiny_point2d_get(struct tiny_point2d const *tiny_position, real_point2d *position)
{
	position->x = tiny_position->x * hud_globals->defaults.motion_sensor_range * (1.0f / 127.0f);
	position->y = tiny_position->y * hud_globals->defaults.motion_sensor_range * (1.0f / 127.0f);
}

static char blip_type_get(long local_player_index, long object_index)
{
	long team_index = player_get(local_player_get_player_index(local_player_index))->team_index;

	if (object_index == NONE)
	{
		return _blip_type_custom;
	}
	else if ((player_index_from_unit_index(object_index) == NONE ? NONE : player_get(player_index_from_unit_index(object_index))->local_player_index) == local_player_index)
	{
		return _blip_type_self;
	}
	else if (!unit_try_and_get(object_index))
	{
		return _blip_type_enemy;
	}
	else
	{
		struct unit_datum *unit = unit_get(object_index);

		if (object_try_and_get_and_verify_type(object_index, _object_mask_vehicle))
		{
			struct unit_datum *vehicle = (struct unit_datum *)object_get_and_verify_type(object_index, _object_mask_vehicle);

			if (vehicle->unit.gunner_object_index != NONE)
			{
				struct unit_datum *gunner = unit_get(vehicle->unit.gunner_object_index);

				if (game_team_is_enemy(gunner->object.owner_team_index, team_index))
				{
					return _blip_type_vehicle_enemy;
				}
				else
				{
					return _blip_type_vehicle_friend;
				}
			}
			else if (vehicle->unit.driver_object_index != NONE)
			{
				struct unit_datum *driver = unit_get(vehicle->unit.driver_object_index);

				if (game_team_is_enemy(driver->object.owner_team_index, team_index))
				{
					return _blip_type_vehicle_enemy;
				}
				else
				{
					return _blip_type_vehicle_friend;
				}
			}
			else
			{
				struct unit_definition *definition = unit_definition_get(vehicle->definition_index);

				if (definition->unit.seats.count > 1)
				{
					struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&definition->unit.seats, 0, struct unit_seat);

					if (csstrncmp(seat->label, "c_dropship", 10) == 0)
					{
						return _blip_type_vehicle_enemy;
					}
				}

				return _blip_type_vehicle_friend;
			}
		}
		else
		{
			long other_team_index = player_get(local_player_get_player_index(local_player_index))->team_index;

			if (game_team_is_enemy(unit->object.owner_team_index, other_team_index))
			{
				return _blip_type_enemy;
			}
			else
			{
				return _blip_type_friend;
			}
		}
	}
}

static void motion_sensor_blip_set_type_and_size(long local_player_index, long unit_index, struct motion_sensor_blip *blip)
{
	char size_type;

	blip->type = blip_type_get(local_player_index, unit_index);

	if (unit_index != NONE && unit_try_and_get(unit_index))
	{
		struct unit_datum *unit = unit_get(unit_index);
		short blip_size = unit_definition_get(unit->definition_index)->unit.blip_type;

		if (blip_size < 0 || blip_size >= NUMBER_OF_HUD_BLIP_TYPES)
		{
			blip_size = _hud_blip_type_medium;
		}

		size_type = (char)blip_size;
	}
	else
	{
		size_type = _hud_blip_type_medium;
	}

	blip->size = size_type;
}

static real blip_size_get(char size_type)
{
	static real sizes[NUMBER_OF_HUD_BLIP_TYPES] = { 0.0f, -0.75f, 1.0f };
	real size = sizes[size_type];

	return size;
}

static struct motion_sensor_player_datum *get_motion_sensor_data(short local_player_index)
{
	match_assert(THIS_FILE, 287, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	return &motion_sensor_globals->motion_sensors[local_player_index];
}

void motion_sensor_initialize(void)
{
	motion_sensor_globals = (struct motion_sensor_globals_definition *)game_state_malloc("motion sensor (radar)", "sensor data", sizeof(*motion_sensor_globals));
	match_assert(THIS_FILE, 298, motion_sensor_globals);
}

void motion_sensor_dispose(void)
{
}

void motion_sensor_initialize_for_new_map(void)
{
	short local_player_index;

	csmemset(motion_sensor_globals, 0, sizeof(*motion_sensor_globals));

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		short sensor_index;

		for (sensor_index = 0; sensor_index < MAX_SENSOR_HISTORY; sensor_index++)
		{
			short blip_index;

			for (blip_index = 0; blip_index < MAX_BLIPS_ON_SCREEN; blip_index++)
			{
				motion_sensor_globals->motion_sensors[local_player_index].sensor_data[sensor_index].blips[blip_index].type = _blip_type_none;
			}
		}
	}
}

void motion_sensor_dispose_from_old_map(void)
{
}

static boolean should_track_object(long object_index, real range)
{
	struct unit_datum *unit = unit_try_and_get(object_index);
	boolean track = FALSE;

	if (unit && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		track = TRUE;
	}

	return track;
}

static void blip_begin(short num_blips, real_point2d const *reference, boolean in_multiplayer, short local_player_index)
{
	match_assert(THIS_FILE, 841, reference);

	blip_player_index = local_player_index;
	scale = in_multiplayer ? 0.75f : 1.0f;
	center_point = *reference;
	rasterizer_hud_motion_sensor_blip_begin();
}

static boolean should_draw_object(long object_index)
{
	boolean draw = FALSE;

	if (unit_try_and_get(object_index) && game_engine_draw_object_in_motion_sensor(object_index))
	{
		struct unit_datum *unit = unit_get(object_index);

		if (TEST_FLAG(unit->unit.control_flags, 11) ||
			(unit->unit.grenade_throw_state != 0 && unit->unit.grenade_throw_state != 3))
		{
			draw = TRUE;
		}
		else
		{
			boolean is_visible;
			boolean is_moving;
			real_vector3d velocity;

			object_get_velocities(object_index, &velocity, NULL);
			is_visible = game_engine_running() || !TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit);
			is_moving = magnitude_squared3d(&velocity) >= hud_globals->defaults.motion_sensor_velocity_sensitivity || debug_motion_sensor_draw_all_units;

			draw = is_visible && is_moving;
		}
	}

	return draw;
}

static void render_blip(struct motion_sensor_datum const *sensor_datum, char blip_type, char blip_size_type, real_point2d const *point, real relative_scale, real fade, real radius)
{
	real_vector2d relative_diff = *(real_vector2d const *)point;

	match_assert(THIS_FILE, 410, _blip_type_none != blip_type);

	rotate_vector2d(&relative_diff, sine(-sensor_datum->yaw), cosine(-sensor_datum->yaw), &relative_diff);

	if (magnitude_squared2d(&relative_diff) < SQR(hud_globals->defaults.motion_sensor_range))
	{
		real distance = magnitude2d(&relative_diff);
		real scaled_distance;
		real_rgb_color const *blip_color;
		real radius_multiplier;
		real blip_size;

		if (distance < 1.0f / 64.0f)
		{
			distance = 1.0f / 64.0f;
		}

		scale_vector2d(&relative_diff, 1.0f / distance, &relative_diff);
		scaled_distance = pow(distance / hud_globals->defaults.motion_sensor_range, 0.7);
		scale_vector2d(&relative_diff, scaled_distance * hud_globals->defaults.motion_sensor_range, &relative_diff);
		scale_vector2d(&relative_diff, relative_scale, &relative_diff);

		blip_color = &blip_colors[blip_type];
		radius_multiplier = 1.0f;
		blip_size = blip_size_get(blip_size_type);

		if (blip_type == _blip_type_custom)
		{
			real angle = game_time_get() * (3.141592f / 30.0f);

			radius_multiplier = (sin(angle) + 1.0) * (1.0 / 3.0) + 1.0;
		}

		rasterizer_hud_motion_sensor_blip_draw((real_point2d *)&relative_diff, fade, radius_multiplier * radius + blip_size, blip_color, blip_type == _blip_type_custom ? TRUE : FALSE);
	}
}

static void motion_sensor_update(void)
{
	long game_time;
	boolean in_multiplayer;
	boolean done;
	STACK_CHECK_DECLARE;

	STACK_CHECK_BEGIN();

	in_multiplayer = game_engine_running();
	game_time = game_time_get();

	motion_sensor_globals->update = TRUE;
	motion_sensor_globals->sensor_active_index = (short)(motion_sensor_globals->sensor_active_index + 1) % MAX_SENSOR_HISTORY;
	done = FALSE;
	motion_sensor_globals->last_update_time = game_time;

	if (game_time % SENSOR_UPDATE_TICKS != 0 && game_time != 0)
	{
		short active_index = motion_sensor_globals->sensor_active_index;
		short previous_index = (motion_sensor_globals->sensor_active_index + MAX_SENSOR_HISTORY - 1) % MAX_SENSOR_HISTORY;
		short count = local_player_count();
		short local_player_index = local_player_get_next(NONE);
		short i;

		for (i = 0; i < count; i++)
		{
			csmemcpy(
				&motion_sensor_globals->motion_sensors[local_player_index].sensor_data[active_index],
				&motion_sensor_globals->motion_sensors[local_player_index].sensor_data[previous_index],
				sizeof(struct motion_sensor_datum));
			local_player_index = local_player_get_next(local_player_index);
		}
	}
	else
	{
		short local_player_true_index[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
		short count = local_player_count();
		short num_recorded_blips[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS] = { 0 };
		real_point3d positions[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
		struct object_iterator iter;
		short local_player_index;
		short i;

		local_player_index = local_player_get_next(NONE);
		for (i = 0; i < count; i++, local_player_index = local_player_get_next(local_player_index))
		{
			struct motion_sensor_datum *sensor_datum = &motion_sensor_globals->motion_sensors[local_player_index].sensor_data[motion_sensor_globals->sensor_active_index];
			long unit_index = local_player_get_player_index(local_player_index) == NONE ? NONE : player_get(local_player_get_player_index(local_player_index))->unit_index;
			short blip_index;

			local_player_true_index[i] = local_player_index;
			if (unit_index != NONE)
			{
				unit_get_camera_position(unit_index, &positions[local_player_index]);
			}

			sensor_datum->num_blips_active = 0;
			for (blip_index = 0; blip_index < MAX_BLIPS_ON_SCREEN; blip_index++)
			{
				sensor_datum->blips[blip_index].type = _blip_type_none;
			}
		}

		object_iterator_new(&iter, _object_mask_unit, 1);
		while (object_iterator_next(&iter) && !done)
		{
			if (should_track_object(iter.index, hud_globals->defaults.motion_sensor_range) && should_draw_object(iter.index))
			{
				real dummy;
				real_point3d center;
				long num_full = 0;

				object_get_bounding_sphere(iter.index, &center, &dummy);
				for (i = 0; i < count; i++)
				{
					local_player_index = local_player_true_index[i];

					if (num_recorded_blips[local_player_index] < MAX_BLIPS_ON_SCREEN)
					{
						center.z = positions[local_player_index].z;

						if (game_engine_running() ||
							distance_squared3d(&positions[local_player_index], &center) <= SQR(hud_globals->defaults.motion_sensor_range))
						{
							struct motion_sensor_player_datum *motion_sensor = &motion_sensor_globals->motion_sensors[local_player_index];
							struct motion_sensor_datum *sensor_datum = &motion_sensor->sensor_data[motion_sensor_globals->sensor_active_index];
							short blip_index = num_recorded_blips[local_player_index];

							motion_sensor_blip_set_type_and_size(local_player_index, iter.index, &sensor_datum->blips[blip_index]);
							motion_sensor->current_unit_indices[blip_index] = iter.index;
							num_recorded_blips[local_player_index]++;
							sensor_datum->num_blips_active++;
						}
					}
					else
					{
						num_full++;
					}
				}

				if (num_full == count)
				{
					done = TRUE;
				}
			}
		}
	}

	STACK_CHECK_END(THIS_FILE, 642);
}

static void update_motion_sensor(short local_player_index)
{
	struct motion_sensor_player_datum *motion_sensor;
	long game_time;
	STACK_CHECK_DECLARE;

	STACK_CHECK_BEGIN();

	motion_sensor = get_motion_sensor_data(local_player_index);
	game_time = game_time_get();

	if (motion_sensor_globals->update)
	{
		short active_index = motion_sensor_globals->sensor_active_index;
		long unit_index = local_player_get_player_index(local_player_index) == NONE ? NONE : player_get(local_player_get_player_index(local_player_index))->unit_index;
		struct motion_sensor_datum *sensor_datum = &motion_sensor->sensor_data[active_index];

		if (unit_index != NONE)
		{
			short blip_index;

			{
				real_point3d reference_point;

				unit_get_camera_position(unit_index, &reference_point);
				sensor_datum->reference_point = *(real_point2d *)&reference_point;
			}

			for (blip_index = 0; blip_index < MAX_BLIPS_ON_SCREEN; blip_index++)
			{
				long object_index = motion_sensor->current_unit_indices[blip_index];

				if (unit_try_and_get(object_index))
				{
					boolean draw = should_draw_object(object_index);
					real_point3d unit_center;
					real_point3d player_center;
					real_point2d point;
					real dummy;

					object_get_bounding_sphere(object_index, &unit_center, &dummy);
					point.x = unit_center.x - sensor_datum->reference_point.x;
					point.y = unit_center.y - sensor_datum->reference_point.y;
					player_center.x = sensor_datum->reference_point.x;
					player_center.y = sensor_datum->reference_point.y;
					player_center.z = unit_center.z;

					if (draw && distance_squared3d(&player_center, &unit_center) <= SQR(hud_globals->defaults.motion_sensor_range))
					{
						tiny_point2d_set(&sensor_datum->blips[blip_index].pt, &point);
					}
					else
					{
						sensor_datum->blips[blip_index].type = _blip_type_none;
						motion_sensor->current_unit_indices[blip_index] = NONE;
					}
				}
			}

			sensor_datum->yaw = player_control_get_facing_angles(local_player_index)->yaw + 0.5f * _pi;

			{
				real_point2d customs[MAX_CUSTOM_BLIPS];
				real_point3d reference_point;
				long custom_index;
				long num_tossed = 0;

				sensor_datum->custom_blips_active = (byte)game_engine_player_get_custom_motion_sensor_positions(
					local_player_get_player_index(local_player_index), customs, sensor_datum->custom_blip_goal_indices, MAX_CUSTOM_BLIPS);
				unit_get_camera_position(unit_index, &reference_point);

				for (custom_index = 0; custom_index < sensor_datum->custom_blips_active; custom_index++)
				{
					real_point3d custom_point;

					custom_point.x = customs[custom_index].x;
					custom_point.y = customs[custom_index].y;
					custom_point.z = reference_point.z;
					customs[custom_index].x -= reference_point.x;
					customs[custom_index].y -= reference_point.y;

					if (distance_squared3d(&reference_point, &custom_point) <= SQR(hud_globals->defaults.motion_sensor_range))
					{
						tiny_point2d_set(&sensor_datum->custom_blips[custom_index - num_tossed], &customs[custom_index]);
					}
					else
					{
						num_tossed++;
					}
				}

				sensor_datum->custom_blips_active -= (byte)num_tossed;
			}
		}
	}

	STACK_CHECK_END(THIS_FILE, 756);
}

static void render_motion_sensor(short local_player_index, boolean in_multiplayer, point2d const *reference)
{
	short perspective;
	STACK_CHECK_DECLARE;

	STACK_CHECK_BEGIN();

	perspective = director_get_perspective(local_player_index);

	if (perspective != 3 && perspective != 2)
	{
		struct motion_sensor_player_datum *motion_sensor = get_motion_sensor_data(local_player_index);
		real relative_scale = hud_globals->defaults.motion_sensor_scale / hud_globals->defaults.motion_sensor_range;
		real_point2d sensor_center;
		short history_index;

		sensor_center.x = reference->x;
		sensor_center.y = reference->y;
		blip_begin(0, &sensor_center, in_multiplayer, local_player_index);

		for (history_index = 0; history_index < MAX_SENSOR_HISTORY; history_index++)
		{
			short sensor_index;
			struct motion_sensor_datum *sensor;
			real radius;
			real fade;
			short blip_index;

			sensor_index = (motion_sensor_globals->sensor_active_index + MAX_SENSOR_HISTORY - history_index) % MAX_SENSOR_HISTORY;
			sensor = &motion_sensor->sensor_data[sensor_index];
			radius = (MAX_SENSOR_HISTORY - history_index) * 0.1f;
			fade = SQR(radius);
			radius = pow(1.0f - radius, 3.5) * 7.0 + 1.0;

			for (blip_index = 0; blip_index < MAX_BLIPS_ON_SCREEN; blip_index++)
			{
				struct motion_sensor_blip *blip = &sensor->blips[blip_index];

				if (blip->type != _blip_type_none)
				{
					real_point2d blip_pos;

					tiny_point2d_get(&blip->pt, &blip_pos);
					render_blip(sensor, blip->type, blip->size, &blip_pos, relative_scale, fade, radius);
				}
			}

			for (blip_index = 0; blip_index < sensor->custom_blips_active; blip_index++)
			{
				match_assert(THIS_FILE, 815, blip_index<MAX_CUSTOM_BLIPS);

				if (game_engine_get_goal_in_use(sensor->custom_blip_goal_indices[blip_index]))
				{
					real_point2d blip_pos;

					tiny_point2d_get(&sensor->custom_blips[blip_index], &blip_pos);
					render_blip(sensor, _blip_type_custom, _hud_blip_type_medium, &blip_pos, relative_scale, fade, radius);
				}
			}
		}

		rasterizer_hud_motion_sensor_blip_end(&center_point, sweep_theta);
	}

	STACK_CHECK_END(THIS_FILE, 830);
}

void motion_sensor_draw_screen(short local_player_index, boolean in_multiplayer, point2d const *pt)
{
	match_assert(THIS_FILE, 476, pt);

	if (local_player_index != NONE)
	{
		update_motion_sensor(local_player_index);
		render_motion_sensor(local_player_index, in_multiplayer, pt);
	}
}

void motion_sensor_tick(void)
{
	static real test = 1.1f;
	real t = fmod(game_time_get() * (1.0f / 30.0f), 2.1f);

	if (t < 2.0375f)
	{
		t += 0.0625f;
		sweep_theta = 1.0f / (t * test);
	}
	else
	{
		sweep_theta = 0.4f;
	}

	motion_sensor_update();
}
