/* ---------- headers */

#include "cseries/cseries.h"
#include <math.h>
#include "camera/observer.h"
#include "effects/player_effects.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/objects.h"
#include "render/render_screen_flash.h"
#include "saved_games/game_state.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\effects\\player_effects.c"

enum
{
	_screen_flash_just_started_bit = 0,
	_camera_impulse_just_started_bit,
	_camera_shake_just_started_bit
};

enum
{
	_scripted_effect_running_bit = 0,
	_scripted_effect_ending_bit
};

enum
{
	_damage_indicator_top = 0,
	_damage_indicator_left,
	_damage_indicator_bottom,
	_damage_indicator_right,
	NUMBER_OF_DAMAGE_INDICATOR_DIRECTIONS
};

enum
{
	_screen_flash_type_lighten = 1,
	_screen_flash_priority_high = 2,
	NUMBER_OF_SCREEN_FLASH_TYPES = 7
};

/* ---------- macros */

#define continuous_damage_effect_definition_get(index) ((struct continuous_damage_effect_definition *)tag_get('cdmg', index))

/* ---------- types */

struct continuous_damage_effect_definition
{
	real falloff_radius;
	real cutoff_radius;
	long unused0[7];
	real rumble_frequencies[2];
	long unused1[4];
	struct camera_shake_definition camera_shake;
};

struct continuous_player_effect
{
	real rumble_frequencies[2];
	real translational_shake;
	real rotational_shake;
};

struct player_effect_datum
{
	real_vector3d direction;
	real_vector3d jitter;
	struct screen_flash_definition screen_flash;
	struct camera_impulse_definition camera_impulse;
	struct camera_shake_definition camera_shake;
	struct continuous_player_effect continuous_effect;
	short continuous_effect_timer;
	short screen_flash_time_left;
	short camera_impulse_time_left;
	short camera_shake_time_left;
	byte damage_indicator_ticks[NUMBER_OF_DAMAGE_INDICATOR_DIRECTIONS];
	byte flags;
};

struct screen_fade
{
	real_rgb_color color;
	long start_time;
	short ticks;
	boolean fading_out;
};

struct scripted_player_effect
{
	real_point3d max_translation;
	real_euler_angles3d max_rotation;
	real max_intensity;
	short timer;
	short total_time;
};

struct player_effect_globals_definition
{
	struct player_effect_datum player_effects[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	struct screen_fade screen_fade;
	struct scripted_player_effect scripted_effect;
	unsigned long global_flags;
	long reference_time;
};

/* ---------- prototypes */

static real effect_scale_factor(real zero_scale_factor, real scale);
static void player_effect_update_screen_flash(short local_player_index, struct player_effect_datum *datum, struct screen_flash_definition const *screen_flash, real scale, real time_scale);
static void player_effect_update_camera_shake(short local_player_index, struct player_effect_datum *datum, struct camera_shake_definition const *camera_shake, real scale, real time_scale);
static real effect_scale_value(short transition, real scale, real dt, real duration);
static void get_shake_matrix(real translation_magnitude, real rotation_magnitude, real_matrix4x3 *shake_matrix);
static void player_effect_update_camera_impulse(short local_player_index, struct player_effect_datum *datum, struct camera_impulse_definition const *camera_impulse, real_vector3d const *direction, real scale, real time_scale);

/* ---------- globals */

static short render_screen_flash_type_map[NUMBER_OF_SCREEN_FLASH_TYPES] =
{
	0, 1, 2, 3, 4, 5, 6
};

static struct player_effect_globals_definition *player_effect_globals;

/* ---------- public code */

struct player_effect_datum *player_effect_get(short local_player_index)
{
	match_assert(THIS_FILE, 115, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	match_assert(THIS_FILE, 116, player_effect_globals);

	return &player_effect_globals->player_effects[local_player_index];
}

void player_effect_initialize(void)
{
	player_effect_globals = (struct player_effect_globals_definition *)game_state_malloc("player effects", NULL, sizeof(struct player_effect_globals_definition));
	match_assert(THIS_FILE, 127, player_effect_globals);
}

void player_effect_dispose(void)
{
}

void player_effect_initialize_for_new_map(void)
{
	csmemset(player_effect_globals, 0, sizeof(struct player_effect_globals_definition));
	player_effect_globals->screen_fade.ticks = NONE;
	player_effect_globals->reference_time = game_time_get();
}

void player_effect_dispose_from_old_map(void)
{
}

void player_effect_add_continuous_effect(short local_player_index, long effect_index, real distance)
{
	struct continuous_damage_effect_definition const *definition = continuous_damage_effect_definition_get(effect_index);

	if (distance < definition->cutoff_radius)
	{
		struct player_effect_datum *datum = player_effect_get(local_player_index);
		struct continuous_player_effect *effect = &datum->continuous_effect;
		real effect_scale = PIN(1.0f - (distance - definition->falloff_radius) / (definition->falloff_radius - definition->cutoff_radius), 0.0f, 1.0f);
		real wobble = periodic_function_evaluate(definition->camera_shake.periodic_function, (real)game_time_get() / definition->camera_shake.periodic_period);
		real scale = (1.0f - definition->camera_shake.periodic_weight) * effect_scale + effect_scale * wobble * definition->camera_shake.periodic_weight;

		if (datum->continuous_effect_timer > 0)
		{
			datum->continuous_effect_timer = 0;
			csmemset(effect, 0, sizeof(struct continuous_player_effect));
		}

		effect->translational_shake += MAX(scale * definition->camera_shake.random_translation_magnitude, 0.0f);
		effect->rotational_shake += MAX(scale * definition->camera_shake.random_rotation_magnitude, 0.0f);
		effect->rumble_frequencies[0] += effect_scale * definition->rumble_frequencies[0];
		effect->rumble_frequencies[1] += effect_scale * definition->rumble_frequencies[1];
	}
}

void scripted_player_effect_set_rotation(real yaw, real pitch, real roll)
{
	player_effect_globals->scripted_effect.max_rotation.yaw = yaw * (_pi / 180.0f);
	player_effect_globals->scripted_effect.max_rotation.pitch = pitch * (_pi / 180.0f);
	player_effect_globals->scripted_effect.max_rotation.roll = roll * (_pi / 180.0f);
}

void scripted_player_effect_set_rumble(real left_frequency, real right_frequency)
{
	rumble_player_set_scripted_values(left_frequency, right_frequency);
}

void player_telefrag_effect_stop(long player_index)
{
	long local_player_index = player_get(player_index)->local_player_index;

	if (local_player_index != NONE)
	{
		player_effect_get(local_player_index);
		rumble_player_continuous(local_player_index, 0.0f, 0.0f);
	}
}

void player_effect_screen_fade_in(real red, real green, real blue, short ticks)
{
	player_effect_globals->screen_fade.color.red = red;
	player_effect_globals->screen_fade.color.green = green;
	player_effect_globals->screen_fade.color.blue = blue;
	player_effect_globals->screen_fade.ticks = ticks;
	player_effect_globals->screen_fade.fading_out = FALSE;
	player_effect_globals->screen_fade.start_time = game_time_get();
}

void player_effect_screen_fade_out(real red, real green, real blue, short ticks)
{
	player_effect_globals->screen_fade.color.red = red;
	player_effect_globals->screen_fade.color.green = green;
	player_effect_globals->screen_fade.color.blue = blue;
	player_effect_globals->screen_fade.ticks = ticks;
	player_effect_globals->screen_fade.fading_out = TRUE;
	player_effect_globals->screen_fade.start_time = game_time_get();
}

void player_effect_get_damage_indicators(short local_player_index, byte *damage_indicators)
{
	struct player_effect_datum *datum = player_effect_get(local_player_index);
	short direction_index;

	csmemcpy(damage_indicators, datum->damage_indicator_ticks, sizeof(datum->damage_indicator_ticks));

	for (direction_index = 0; direction_index < NUMBER_OF_DAMAGE_INDICATOR_DIRECTIONS; direction_index++)
	{
		if (datum->damage_indicator_ticks[direction_index])
		{
			datum->damage_indicator_ticks[direction_index] = game_time_get_elapsed() + datum->damage_indicator_ticks[direction_index] < UNSIGNED_CHAR_MAX ? game_time_get_elapsed() + datum->damage_indicator_ticks[direction_index] : UNSIGNED_CHAR_MAX;
		}
	}
}

void player_effect_clear_damage_indicators(short local_player_index)
{
	struct player_effect_datum *datum = player_effect_get(local_player_index);

	csmemset(datum->damage_indicator_ticks, 0, sizeof(datum->damage_indicator_ticks));
}

static real effect_scale_factor(real zero_scale_factor, real scale)
{
	return (1.0f - zero_scale_factor) * scale + zero_scale_factor;
}

static void player_effect_update_screen_flash(short local_player_index, struct player_effect_datum *datum, struct screen_flash_definition const *screen_flash, real scale, real time_scale)
{
	real true_time_scale = TICKS_PER_SECOND * time_scale;

	if (!(datum->screen_flash.priority > screen_flash->priority && (real)datum->screen_flash_time_left > true_time_scale * screen_flash->duration)
		&& render_screen_flash_type_map[screen_flash->type])
	{
		datum->screen_flash = *screen_flash;
		datum->screen_flash.duration = true_time_scale * datum->screen_flash.duration;
		datum->screen_flash_time_left = (short)datum->screen_flash.duration;
		datum->screen_flash.zero_scale_factor = PIN(effect_scale_factor(screen_flash->zero_scale_factor, scale), 0.0f, screen_flash->max_intensity);
		SET_FLAG(datum->flags, _screen_flash_just_started_bit, TRUE);
	}
}

static void player_effect_update_camera_shake(short local_player_index, struct player_effect_datum *datum, struct camera_shake_definition const *camera_shake, real scale, real time_scale)
{
	long time = game_time_get();
	real true_time_scale = TICKS_PER_SECOND * time_scale;
	real camera_shake_scale = effect_scale_factor(camera_shake->zero_scale_factor, scale);

	if ((real)datum->camera_shake_time_left < true_time_scale * camera_shake->duration
		|| camera_shake_scale > datum->camera_shake.zero_scale_factor
		|| (camera_shake_scale >= datum->camera_shake.zero_scale_factor && (real)datum->camera_shake_time_left < true_time_scale * camera_shake->duration))
	{
		datum->camera_shake = *camera_shake;
		datum->camera_shake.zero_scale_factor = camera_shake_scale;
		datum->camera_shake.duration = true_time_scale * datum->camera_shake.duration;
		datum->camera_shake_time_left = (short)datum->camera_shake.duration;
		datum->camera_shake.periodic_period = true_time_scale * datum->camera_shake.periodic_period;
		SET_FLAG(datum->flags, _camera_shake_just_started_bit, TRUE);
	}
}

static real effect_scale_value(short transition, real scale, real dt, real duration)
{
	return transition_function_evaluate(transition, 1.0f - dt / duration) * scale;
}

void player_effect_update(void)
{
	short local_player_index;

	for (local_player_index = local_player_get_next(NONE); local_player_index != NONE; local_player_index = local_player_get_next(local_player_index))
	{
		if (local_player_get_player_index(local_player_index) == NONE
			|| player_get(local_player_get_player_index(local_player_index))->unit_index == NONE)
		{
			player_effect_clear_damage_indicators(local_player_index);
			csmemset(player_effect_get(local_player_index), 0, sizeof(struct player_effect_datum));
			rumble_player_clear(local_player_index);
		}
	}
}

void player_effect_continuous_refresh(long effect_index, real_point3d const *origin)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		long unit_index = local_player_get_player_index(local_player_index) == NONE ? NONE : player_get(local_player_get_player_index(local_player_index))->unit_index;

		if (unit_index != NONE)
		{
			real_point3d object_origin;

			object_get_origin(unit_index, &object_origin);
			player_effect_add_continuous_effect(local_player_index, effect_index, distance3d(&object_origin, origin));
		}
	}
}

void scripted_player_effect_set_translation(real x, real y, real z)
{
	set_real_point3d(&player_effect_globals->scripted_effect.max_translation, x, y, z);
}

void scripted_player_effect_start(real max_intensity, real attack)
{
	player_effect_globals->scripted_effect.max_intensity = max_intensity;
	player_effect_globals->scripted_effect.timer = (short)fast_ftol(attack * TICKS_PER_SECOND);
	player_effect_globals->scripted_effect.total_time = player_effect_globals->scripted_effect.timer;
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_ending_bit, FALSE);
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_running_bit, TRUE);
}

void scripted_player_effect_stop(real decay)
{
	player_effect_globals->scripted_effect.timer = (short)fast_ftol(decay * TICKS_PER_SECOND);
	player_effect_globals->scripted_effect.total_time = player_effect_globals->scripted_effect.timer;
	SET_FLAG(player_effect_globals->global_flags, _scripted_effect_ending_bit, TRUE);
}

void player_effect_screen_flash(long player_index, struct screen_flash_definition const *screen_flash, real scale)
{
	if (player_index != NONE)
	{
		long local_player_index = player_get(player_index)->local_player_index;

		if (local_player_index != NONE)
		{
			struct player_effect_datum *datum = player_effect_get(local_player_index);

			player_effect_update_screen_flash(local_player_index, datum, screen_flash, scale, 1.0f);
		}
	}
}

void player_telefrag_effect_start(long player_index, real scale)
{
	struct screen_flash_definition screen_flash = { 0 };
	struct camera_shake_definition camera_shake = { 0.0f };
	long local_player_index = player_get(player_index)->local_player_index;

	if (local_player_index != NONE)
	{
		struct player_effect_datum *datum = player_effect_get(local_player_index);

		camera_shake.duration = 1.0f;
		camera_shake.random_translation_magnitude = scale * 0.01;

		screen_flash.type = _screen_flash_type_lighten;
		screen_flash.priority = _screen_flash_priority_high;
		screen_flash.duration = 1.0f;
		screen_flash.max_intensity = scale;
		screen_flash.zero_scale_factor = 0.0f;
		screen_flash.screen_flash_color = *global_real_argb_white;

		rumble_player_continuous(local_player_index, scale, scale);
		player_effect_update_screen_flash(local_player_index, datum, &screen_flash, scale, 1.0f);
		player_effect_update_camera_shake(local_player_index, datum, &camera_shake, scale, 1.0f);
	}
}

void player_effect_get_screen_flash(short local_player_index, struct render_screen_flash *screen_flash)
{
	match_assert(THIS_FILE, 484, screen_flash);

	if (!console_is_active())
	{
		if (player_effect_globals->screen_fade.ticks != NONE
			&& (player_effect_globals->screen_fade.fading_out
				|| game_time_get() - player_effect_globals->screen_fade.start_time <= player_effect_globals->screen_fade.ticks))
		{
			screen_flash->type = _screen_flash_type_lighten;
			screen_flash->color.rgb = player_effect_globals->screen_fade.color;
			screen_flash->color.alpha = 1.0f;
			screen_flash->intensity = player_effect_globals->screen_fade.ticks > 0
				? transition_function_evaluate(5, PIN((real)(game_time_get() - player_effect_globals->screen_fade.start_time) / (real)player_effect_globals->screen_fade.ticks, 0.0f, 1.0f))
				: 1.0f;

			if (!player_effect_globals->screen_fade.fading_out)
			{
				screen_flash->intensity = 1.0f - screen_flash->intensity;
			}

			screen_flash->intensity = PIN(screen_flash->intensity, 0.0f, 1.0f);
		}
		else if (local_player_index != NONE)
		{
			struct player_effect_datum *datum = player_effect_get(local_player_index);

			player_effect_globals->screen_fade.ticks = NONE;

			if (datum->screen_flash_time_left > 0 || TEST_FLAG(datum->flags, _screen_flash_just_started_bit))
			{
				struct screen_flash_definition const *screen_flash_effect = &datum->screen_flash;

				SET_FLAG(datum->flags, _screen_flash_just_started_bit, FALSE);
				screen_flash->type = render_screen_flash_type_map[screen_flash_effect->type];
				screen_flash->color = screen_flash_effect->screen_flash_color;

				if (screen_flash_effect->duration > 0.0f)
				{
					screen_flash->intensity = transition_function_evaluate(screen_flash_effect->fade_function,
						((real)datum->screen_flash_time_left / screen_flash_effect->duration) * screen_flash_effect->zero_scale_factor);
				}
				else
				{
					screen_flash->intensity = screen_flash_effect->zero_scale_factor;
				}

				datum->screen_flash_time_left -= game_time_get_elapsed();

				match_assert(THIS_FILE, 530, screen_flash->intensity>=0.0f && screen_flash->intensity<=1.0f);
			}
		}
	}

	match_assert_valid_real(THIS_FILE, 535, screen_flash->intensity);
}

void player_effect_get_camera_effect_matrix(short local_player_index, real_matrix4x3 *matrix)
{
	match_assert(THIS_FILE, 601, matrix);

	if (local_player_index != NONE)
	{
		long time = game_time_get();

		if (TEST_FLAG(player_effect_globals->global_flags, _scripted_effect_running_bit))
		{
			struct scripted_player_effect *scripted_effect = &player_effect_globals->scripted_effect;
			real scale = scripted_effect->max_intensity;

			*matrix = *global_identity4x3;

			if (scripted_effect->timer > 0)
			{
				if (TEST_FLAG(player_effect_globals->global_flags, _scripted_effect_ending_bit))
				{
					scale *= (real)scripted_effect->timer / (real)scripted_effect->total_time;
				}
				else
				{
					scale *= 1.0f - (real)scripted_effect->timer / (real)scripted_effect->total_time;
				}

				scripted_effect->timer -= game_time_get_elapsed();
			}
			else if (TEST_FLAG(player_effect_globals->global_flags, _scripted_effect_ending_bit))
			{
				SET_FLAG(player_effect_globals->global_flags, _scripted_effect_running_bit, FALSE);
				rumble_player_set_scale(0.0f);
			}

			if (TEST_FLAG(player_effect_globals->global_flags, _scripted_effect_running_bit))
			{
				scale = PIN(scale, 0.0f, 1.0f);
				rumble_player_set_scale(scale);

				matrix4x3_rotation_from_angles(
					matrix,
					real_local_random_range(-1.0f, 1.0f) * scale * scripted_effect->max_rotation.yaw,
					real_local_random_range(-1.0f, 1.0f) * scale * scripted_effect->max_rotation.pitch,
					real_local_random_range(-1.0f, 1.0f) * scale * scripted_effect->max_rotation.roll);
				set_real_point3d(
					&matrix->position,
					real_local_random_range(-1.0f, 1.0f) * scale * scripted_effect->max_translation.y,
					real_local_random_range(-1.0f, 1.0f) * scale * scripted_effect->max_translation.x,
					real_local_random_range(-1.0f, 1.0f) * scale * scripted_effect->max_translation.z);
			}
		}
		else
		{
			struct player_effect_datum *datum = player_effect_get(local_player_index);

			if (datum->camera_impulse_time_left > 0 || TEST_FLAG(datum->flags, _camera_impulse_just_started_bit))
			{
				struct camera_impulse_definition const *impulse = &datum->camera_impulse;
				real_matrix4x3 impulse_matrix;
				real scale = TEST_FLAG(datum->flags, _camera_impulse_just_started_bit)
					? 1.0f
					: effect_scale_value(impulse->temporary_transition, impulse->temporary_zero_scale_factor, impulse->temporary_duration - (real)datum->camera_impulse_time_left, impulse->temporary_duration);
				real_vector3d axis;

				SET_FLAG(datum->flags, _camera_impulse_just_started_bit, FALSE);
				cross_product3d(global_up3d, &datum->direction, &axis);
				matrix4x3_rotation_from_axis_and_angle(&impulse_matrix, &axis, sine(scale * impulse->temporary_rotation), cosine(scale * impulse->temporary_rotation));
				scale_vector3d(&datum->direction, scale * impulse->temporary_translation, (real_vector3d *)&impulse_matrix.position);
				point_from_line3d(&impulse_matrix.position, &datum->jitter, scale, &impulse_matrix.position);
				datum->camera_impulse_time_left -= game_time_get_elapsed();

				*matrix = impulse_matrix;
			}
			else
			{
				*matrix = *global_identity4x3;
			}

			if (datum->camera_shake_time_left > 0 || TEST_FLAG(datum->flags, _camera_shake_just_started_bit))
			{
				struct camera_shake_definition const *shake = &datum->camera_shake;
				real_matrix4x3 shake_matrix = *global_identity4x3;
				real effect_scale = TEST_FLAG(datum->flags, _camera_shake_just_started_bit)
					? 1.0f
					: effect_scale_value(shake->falloff_transition_function, shake->zero_scale_factor, shake->duration - (real)datum->camera_shake_time_left, shake->duration);
				real wobble = periodic_function_evaluate(shake->periodic_function, (shake->duration - (real)datum->camera_shake_time_left) / shake->periodic_period);
				real scale = (1.0f - shake->periodic_weight) * effect_scale + effect_scale * wobble * shake->periodic_weight;
				real translation_magnitude = MAX(scale * shake->random_translation_magnitude, 0.0f);
				real rotation_magnitude = MAX(scale * shake->random_rotation_magnitude, 0.0f);
				struct continuous_player_effect *continuous_effect = &datum->continuous_effect;

				SET_FLAG(datum->flags, _camera_shake_just_started_bit, FALSE);
				get_shake_matrix(translation_magnitude + continuous_effect->translational_shake, rotation_magnitude + continuous_effect->rotational_shake, &shake_matrix);
				rumble_player_continuous(local_player_index, continuous_effect->rumble_frequencies[0], continuous_effect->rumble_frequencies[1]);

				datum->continuous_effect_timer += game_time_get_elapsed();
				if (datum->continuous_effect_timer > 0)
				{
					datum->continuous_effect_timer = 0;
					csmemset(continuous_effect, 0, sizeof(struct continuous_player_effect));
				}

				get_shake_matrix(translation_magnitude, rotation_magnitude, &shake_matrix);
				datum->camera_shake_time_left -= game_time_get_elapsed();
				matrix4x3_multiply(matrix, &shake_matrix, matrix);
			}
		}
	}
}

static void get_shake_matrix(real translation_magnitude, real rotation_magnitude, real_matrix4x3 *shake_matrix)
{
	if (rotation_magnitude != 0.0f)
	{
		real_vector3d rotation_direction;

		local_random_direction3d(&rotation_direction);
		matrix4x3_rotation_from_axis_and_angle(shake_matrix, &rotation_direction, sine(rotation_magnitude), cosine(rotation_magnitude));
	}

	if (translation_magnitude != 0.0f)
	{
		real_vector3d translation_direction;

		local_random_direction3d(&translation_direction);
		scale_vector3d(&translation_direction, translation_magnitude, (real_vector3d *)&shake_matrix->position);
	}
}

static void player_effect_update_camera_impulse(short local_player_index, struct player_effect_datum *datum, struct camera_impulse_definition const *camera_impulse, real_vector3d const *direction, real scale, real time_scale)
{
	long time = game_time_get();
	real true_time_scale = TICKS_PER_SECOND * time_scale;
	real temporary_scale = effect_scale_factor(camera_impulse->temporary_zero_scale_factor, scale);

	if (datum->camera_impulse.temporary_duration > (real)datum->camera_impulse_time_left
		|| temporary_scale > datum->camera_impulse.temporary_zero_scale_factor
		|| (temporary_scale >= datum->camera_impulse.temporary_zero_scale_factor && (real)datum->camera_impulse_time_left < true_time_scale * camera_impulse->temporary_duration))
	{
		real_vector3d normalized_direction = *direction;
		real_vector3d normalized_facing;
		real_euler_angles2d facing;

		normalized_direction.k = 0.0f;
		normalize3d(&normalized_direction);

		facing = *player_control_get_facing_angles(local_player_index);
		vector3d_from_euler_angles2d(&normalized_facing, &facing);
		normalized_facing.k = 0.0f;
		normalize3d(&normalized_facing);

		if (fabs(magnitude_squared3d(&normalized_direction) - 1.0f) < _real_epsilon && fabs(magnitude_squared3d(&normalized_facing) - 1.0f) < _real_epsilon)
		{
			real angle = signed_angle_between_vectors2d((real_vector2d const *)&normalized_facing, (real_vector2d const *)&normalized_direction);

			datum->camera_impulse = *camera_impulse;
			datum->camera_impulse.temporary_zero_scale_factor = temporary_scale;
			datum->camera_impulse.temporary_duration = true_time_scale * datum->camera_impulse.temporary_duration;
			datum->camera_impulse_time_left = (short)datum->camera_impulse.temporary_duration;
			datum->direction.i = cosine(angle);
			datum->direction.j = sine(angle);
			datum->direction.k = 0.0f;

			{
				real jitter_scale = real_local_random_range(datum->camera_impulse.temporary_jitter_lower_bound, datum->camera_impulse.temporary_jitter_upper_bound);
				real jitter_angle = real_local_random_range(0.0f, 2.0f * _pi);

				cross_product3d(&datum->direction, global_up3d, &datum->jitter);
				normalize3d(&datum->jitter);
				rotate_vector_about_axis(&datum->jitter, &datum->direction, sine(jitter_angle), cosine(jitter_angle));
				scale_vector3d(&datum->jitter, jitter_scale, &datum->jitter);
			}

			SET_FLAG(datum->flags, _camera_impulse_just_started_bit, TRUE);
		}
	}

	{
		real permanent_scale = effect_scale_factor(camera_impulse->permanent_zero_scale_factor, scale);
		real_vector3d facing;
		real_vector3d perpendicular;
		real_euler_angles2d permanent_impulse;

		player_control_get_facing_direction(local_player_index, &facing);
		cross_product3d(global_up3d, &facing, &perpendicular);
		permanent_impulse.yaw = dot_product3d(&perpendicular, direction) * camera_impulse->permanent_angle * permanent_scale;
		permanent_impulse.pitch = dot_product3d(&facing, direction) * camera_impulse->permanent_angle * permanent_scale;
		player_control_permanent_impulse(local_player_index, &permanent_impulse);
	}
}

void player_effect_start(long player_index, struct damage_data const *damage, real_vector3d const *direction, real scale, real total_damage)
{
	short local_player_index = player_get(player_index)->local_player_index;

	match_assert(THIS_FILE, 342, direction);

	lock_global_random_seed();

	if (local_player_index != NONE)
	{
		struct damage_effect_definition const *definition = damage_effect_definition_get(damage->definition_index);
		struct player_effect_datum *datum = player_effect_get(local_player_index);

		player_effect_update_screen_flash(local_player_index, datum, &definition->screen_flash, scale, 1.0f);
		player_effect_update_camera_impulse(local_player_index, datum, &definition->camera_impulse, direction, scale, 1.0f);
		player_effect_update_camera_shake(local_player_index, datum, &definition->camera_shake, scale, 1.0f);
		rumble_player_impulse(local_player_index, &definition->vibrate, scale, 1.0f);

		if (definition->sound.index != NONE)
		{
			unspatialized_impulse_sound_new(definition->sound.index, 1.0f);
		}

		if (total_damage > 0.0f && damage->owner_object_index != NONE)
		{
			if (TEST_FLAG(definition->damage.flags, _damage_draw_indicators_down_bit))
			{
				datum->damage_indicator_ticks[_damage_indicator_bottom] = 1;
			}
			else
			{
				long unit_index = local_player_get_player_index(local_player_index) == NONE ? NONE : player_get(local_player_get_player_index(local_player_index))->unit_index;
				struct unit_datum const *unit = unit_try_and_get(unit_index);
				void const *source_object = object_try_and_get_and_verify_type(damage->owner_object_index, NONE);

				if (unit && source_object)
				{
					struct observer_result const *camera = observer_get_camera(local_player_index);

					if (camera)
					{
						real_vector3d right;
						real_vector3d local_direction;
						real_vector3d line_of_sight_direction;
						real_point3d source_object_position;
						real_point3d position;

						unit_get_head_position(unit_index, &position);
						object_get_origin(damage->owner_object_index, &source_object_position);
						vector_from_points3d(&position, &source_object_position, &line_of_sight_direction);
						cross_product3d(&camera->forward, &camera->up, &right);
						set_real_vector3d(
							&local_direction,
							dot_product3d(&line_of_sight_direction, &right),
							dot_product3d(&line_of_sight_direction, &camera->forward),
							dot_product3d(&line_of_sight_direction, &camera->up));

						if (normalize3d(&local_direction) != 0.0f)
						{
							if (fabs(local_direction.k) > 0.5f)
							{
								if (local_direction.k > 0.0f)
								{
									datum->damage_indicator_ticks[_damage_indicator_top] = 1;
								}
								else
								{
									datum->damage_indicator_ticks[_damage_indicator_bottom] = 1;
								}
							}

							{
								real yaw = arctangent(local_direction.j, local_direction.i);
								real absolute_yaw = (real)fabs(yaw);

								if (yaw < _pi / 4.0f || yaw > 3.0f * _pi / 4.0f)
								{
									if (absolute_yaw > _pi / 2.0f)
									{
										datum->damage_indicator_ticks[_damage_indicator_left] = 1;
									}
									else
									{
										datum->damage_indicator_ticks[_damage_indicator_right] = 1;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	unlock_global_random_seed();
}
