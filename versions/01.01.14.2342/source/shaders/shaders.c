/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\shaders\\shaders.c"

enum
{
	NUMBER_OF_OBJECT_FUNCTION_REFERENCES = 5,
	_object_function_reference_none = 0
};

enum
{
	MILLISECONDS_PER_SECOND = 1000,
	MINUTES_PER_HOUR = 60
};

/* ---------- globals */

long numeric_countdown_timer_milliseconds;
boolean numeric_countdown_timer_on;

/* ---------- public code */

short shader_get_vertex_shader_permutation(struct shader const *shader)
{
	short result;

	match_assert(THIS_FILE, 20, shader);

	if (shader != (struct shader const *)NONE)
	{
		switch (shader->base.type)
		{
		case _shader_type_model:
			if (((struct shader_model const *)shader_get_and_verify_type(shader, _shader_type_model))->model.translucency > 0.0f)
			{
				result = 1;
			}
			else
			{
				result = 0;
			}
			break;
		case _shader_type_effect:
			if (((struct shader_effect const *)shader_get_and_verify_type(shader, _shader_type_effect))->effect.secondary_map.index != NONE)
			{
				result = ((struct shader_effect const *)shader_get_and_verify_type(shader, _shader_type_effect))->effect.secondary_map_anchor + 1;
			}
			else
			{
				result = 0;
			}
			break;
		case _shader_type_transparent_generic:
			result = ((struct shader_transparent_generic const *)shader_get_and_verify_type(shader, _shader_type_transparent_generic))->generic.type + 1;
			if (result == 1 && !TEST_FLAG(((struct shader_transparent_generic const *)shader_get_and_verify_type(shader, _shader_type_transparent_generic))->generic.flags, _shader_transparent_first_map_in_screen_space_bit))
			{
				result = 0;
			}
			if (TEST_FLAG(shader->base.radiosity.flags, _shader_radiosity_properties_transparent_lit_bit))
			{
				result = 5;
			}
			break;
		case _shader_type_transparent_chicago:
			result = ((struct shader_transparent_chicago const *)shader_get_and_verify_type(shader, _shader_type_transparent_chicago))->chicago.type + 1;
			if (result == 1 && !TEST_FLAG(((struct shader_transparent_chicago const *)shader_get_and_verify_type(shader, _shader_type_transparent_chicago))->chicago.flags, _shader_transparent_first_map_in_screen_space_bit))
			{
				result = 0;
			}
			if (TEST_FLAG(shader->base.radiosity.flags, _shader_radiosity_properties_transparent_lit_bit))
			{
				result = 5;
			}
			break;
		default:
			result = 0;
			break;
		}
	}
	else
	{
		result = 0;
	}

	return result;
}

boolean shader_is_mirror(struct shader const *shader)
{
	boolean result = FALSE;

	if (shader)
	{
		switch (shader->base.type)
		{
		case _shader_type_environment:
			result = TEST_FLAG(((struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment))->environment.reflection.flags, _shader_environment_reflection_mirror_bit);
			break;
		case _shader_type_transparent_glass:
			result = ((struct shader_transparent_glass const *)shader_get_and_verify_type(shader, _shader_type_transparent_glass))->glass.reflection_type == _shader_transparent_glass_reflection_type_mirror;
			break;
		}
	}

	return result;
}

boolean shader_is_destructable(struct shader const *shader)
{
	return FALSE;
}

boolean shader_is_double_sided(struct shader const *shader)
{
	return FALSE;
}

boolean shader_is_decal(struct shader const *shader)
{
	boolean result = FALSE;

	if (shader)
	{
		switch (shader->base.type)
		{
		case _shader_type_transparent_generic:
			result = TEST_FLAG(((struct shader_transparent_generic const *)shader_get_and_verify_type(shader, _shader_type_transparent_generic))->generic.flags, _shader_transparent_decal_bit);
			break;
		case _shader_type_transparent_chicago:
			result = TEST_FLAG(((struct shader_transparent_chicago const *)shader_get_and_verify_type(shader, _shader_type_transparent_chicago))->chicago.flags, _shader_transparent_decal_bit);
			break;
		case _shader_type_transparent_glass:
			result = TEST_FLAG(((struct shader_transparent_glass const *)shader_get_and_verify_type(shader, _shader_type_transparent_glass))->glass.flags, _shader_transparent_glass_decal_bit);
			break;
		case _shader_type_transparent_meter:
			result = TEST_FLAG(((struct shader_transparent_meter const *)shader_get_and_verify_type(shader, _shader_type_transparent_meter))->meter.flags, _shader_transparent_meter_decal_bit);
			break;
		}
	}

	return result;
}

boolean shader_is_water_decal(struct shader const *shader)
{
	boolean result = FALSE;

	if (shader)
	{
		switch (shader->base.type)
		{
		case _shader_type_transparent_generic:
			result = TEST_FLAG(((struct shader_transparent_generic const *)shader_get_and_verify_type(shader, _shader_type_transparent_generic))->generic.flags, _shader_transparent_water_decal_bit);
			break;
		case _shader_type_transparent_chicago:
			result = TEST_FLAG(((struct shader_transparent_chicago const *)shader_get_and_verify_type(shader, _shader_type_transparent_chicago))->chicago.flags, _shader_transparent_water_decal_bit);
			break;
		}
	}

	return result;
}

boolean shader_ignores_effect(struct shader const *shader)
{
	boolean result = FALSE;

	if (shader)
	{
		switch (shader->base.type)
		{
		case _shader_type_transparent_generic:
			result = TEST_FLAG(((struct shader_transparent_generic const *)shader_get_and_verify_type(shader, _shader_type_transparent_generic))->generic.flags, _shader_transparent_ignore_effect_bit);
			break;
		case _shader_type_transparent_chicago:
			result = TEST_FLAG(((struct shader_transparent_chicago const *)shader_get_and_verify_type(shader, _shader_type_transparent_chicago))->chicago.flags, _shader_transparent_ignore_effect_bit);
			break;
		}
	}

	return result;
}

boolean shader_type_is_transparent(short shader_type)
{
	boolean result = FALSE;

	switch (shader_type)
	{
	case _shader_type_effect:
	case _shader_type_transparent_generic:
	case _shader_type_transparent_chicago:
	case _shader_type_transparent_water:
	case _shader_type_transparent_glass:
	case _shader_type_transparent_meter:
	case _shader_type_transparent_plasma:
		result = TRUE;
		break;
	}

	return result;
}

boolean shader_type_is_lightmapped(short shader_type)
{
	boolean result = FALSE;

	switch (shader_type)
	{
	case _shader_type_environment:
	case _shader_type_model:
	case _shader_type_transparent_glass:
		result = TRUE;
		break;
	}

	return result;
}

boolean shader_type_is_vertex_lit(short shader_type)
{
	boolean result = FALSE;

	switch (shader_type)
	{
	case _shader_type_model:
	case _shader_type_transparent_glass:
		result = TRUE;
		break;
	}

	return result;
}

boolean shader_type_is_valid_for_environment(short shader_type)
{
	boolean result = FALSE;

	switch (shader_type)
	{
	case _shader_type_environment:
	case _shader_type_transparent_generic:
	case _shader_type_transparent_chicago:
	case _shader_type_transparent_water:
	case _shader_type_transparent_glass:
	case _shader_type_transparent_meter:
		result = TRUE;
		break;
	}

	return result;
}

boolean shader_type_is_valid_for_model(short shader_type)
{
	boolean result = FALSE;

	switch (shader_type)
	{
	case _shader_type_environment:
	case _shader_type_model:
	case _shader_type_transparent_generic:
	case _shader_type_transparent_chicago:
	case _shader_type_transparent_water:
	case _shader_type_transparent_glass:
	case _shader_type_transparent_meter:
	case _shader_type_transparent_plasma:
		result = TRUE;
		break;
	}

	return result;
}

boolean shader_type_is_valid_for_modifier(short shader_type)
{
	boolean result = FALSE;

	switch (shader_type)
	{
	case _shader_type_effect:
	case _shader_type_transparent_generic:
	case _shader_type_transparent_chicago:
	case _shader_type_transparent_water:
	case _shader_type_transparent_glass:
	case _shader_type_transparent_meter:
	case _shader_type_transparent_plasma:
		result = TRUE;
		break;
	}

	return result;
}

void shader_environment_texture_animation_evaluate(struct shader const *shader, real time_value, real *u_offset, real *v_offset)
{
	struct shader_environment const *shader_environment;
	struct shader_environment_diffuse_properties const *diffuse;

	match_assert(THIS_FILE, 345, shader);
	match_assert(THIS_FILE, 346, u_offset);
	match_assert(THIS_FILE, 347, v_offset);

	shader_environment = (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);
	diffuse = &shader_environment->environment.diffuse;

	match_assert(THIS_FILE, 352, diffuse->u_animation_period!=0.0f);
	match_assert(THIS_FILE, 353, diffuse->v_animation_period!=0.0f);

	*u_offset = periodic_function_evaluate(diffuse->u_animation_function, time_value / diffuse->u_animation_period) * diffuse->u_animation_scale;
	*v_offset = periodic_function_evaluate(diffuse->v_animation_function, time_value / diffuse->v_animation_period) * diffuse->v_animation_scale;
}

void numeric_countdown_timer_set(long milliseconds, boolean auto_start)
{
	numeric_countdown_timer_milliseconds = milliseconds;
	numeric_countdown_timer_on = auto_start;
}

short numeric_countdown_timer_get(short digit_index)
{
	short digit = 0;

	switch (digit_index)
	{
	case NONE:
		digit = numeric_countdown_timer_milliseconds;
		break;
	case 0:
		digit = numeric_countdown_timer_milliseconds % 10;
		break;
	case 1:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND / 100) % 10;
		break;
	case 2:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND / 10) % 10;
		break;
	case 3:
		digit = numeric_countdown_timer_milliseconds / MILLISECONDS_PER_SECOND % 10;
		break;
	case 4:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * 10) % 6;
		break;
	case 5:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE) % 10;
		break;
	case 6:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE * 10) % 6;
		break;
	case 7:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE * MINUTES_PER_HOUR) % 10;
		break;
	case 8:
		digit = numeric_countdown_timer_milliseconds / (MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE * MINUTES_PER_HOUR * 10) % 10;
		break;
	}

	return digit;
}

void numeric_countdown_timer_stop(void)
{
	numeric_countdown_timer_on = FALSE;
}

void numeric_countdown_timer_restart(void)
{
	numeric_countdown_timer_on = TRUE;
}

void numeric_countdown_timer_update(void)
{
	static long last_milliseconds;

	if (numeric_countdown_timer_on)
	{
		long milliseconds = game_time_get() * MILLISECONDS_PER_SECOND / TICKS_PER_SECOND;

		if (milliseconds >= last_milliseconds)
		{
			numeric_countdown_timer_milliseconds += last_milliseconds - milliseconds;
			if (numeric_countdown_timer_milliseconds < 0)
			{
				numeric_countdown_timer_milliseconds = 0;
			}
		}
		last_milliseconds = milliseconds;
	}
}

void shader_texture_animation_evaluate(struct shader_texture_animation const *texture_animation, struct render_animation const *render_animation,
	real u_scale, real v_scale, real u_offset, real v_offset, real r_offset, real time_value, real_vector4d *u_transform_reference, real_vector4d *v_transform_reference)
{
	real u_period;
	real v_period;
	real r_period;
	real du;
	real dv;
	real dr;
	real cosine_theta;
	real sin_theta;

	match_assert(THIS_FILE, 275, texture_animation);
	match_assert(THIS_FILE, 276, texture_animation->u_source>=0 && texture_animation->u_source<NUMBER_OF_OBJECT_FUNCTION_REFERENCES);
	match_assert(THIS_FILE, 277, texture_animation->v_source>=0 && texture_animation->v_source<NUMBER_OF_OBJECT_FUNCTION_REFERENCES);
	match_assert(THIS_FILE, 278, texture_animation->r_source>=0 && texture_animation->r_source<NUMBER_OF_OBJECT_FUNCTION_REFERENCES);
	match_assert(THIS_FILE, 279, u_transform_reference);
	match_assert(THIS_FILE, 280, v_transform_reference);

	u_period = texture_animation->u_period == 0.0f ? 1.0f : texture_animation->u_period;
	v_period = texture_animation->v_period == 0.0f ? 1.0f : texture_animation->v_period;
	r_period = texture_animation->r_period == 0.0f ? 1.0f : texture_animation->r_period;

	if (render_animation)
	{
		real const *animation_values = render_animation->values;

		du = texture_animation->u_source == _object_function_reference_none ? 1.0f : animation_values[texture_animation->u_source - 1];
		dv = texture_animation->v_source == _object_function_reference_none ? 1.0f : animation_values[texture_animation->v_source - 1];
		dr = texture_animation->r_source == _object_function_reference_none ? 1.0f : animation_values[texture_animation->r_source - 1];
	}
	else
	{
		du = dv = dr = 1.0f;
	}

	du *= periodic_function_evaluate(texture_animation->u_function, (time_value + texture_animation->u_phase) / u_period) * texture_animation->u_scale;
	dv *= periodic_function_evaluate(texture_animation->v_function, (time_value + texture_animation->v_phase) / v_period) * texture_animation->v_scale;
	dr *= periodic_function_evaluate(texture_animation->r_function, (time_value + texture_animation->r_phase) / r_period) * texture_animation->r_scale;

	du = u_offset - texture_animation->r_center.x + du;
	dv = v_offset - texture_animation->r_center.y + dv;
	dr += r_offset;

	if (dr != 0.0f)
	{
		cosine_theta = cosine(dr * (_pi / 180.0f));
		sin_theta = sine(dr * (_pi / 180.0f));
	}
	else
	{
		cosine_theta = 1.0f;
		sin_theta = 0.0f;
	}

	u_transform_reference->i = cosine_theta * u_scale;
	u_transform_reference->j = -sin_theta * v_scale;
	u_transform_reference->k = 0.0f;
	u_transform_reference->l = cosine_theta * du - sin_theta * dv + texture_animation->r_center.x;
	v_transform_reference->i = sin_theta * u_scale;
	v_transform_reference->j = cosine_theta * v_scale;
	v_transform_reference->k = 0.0f;
	v_transform_reference->l = sin_theta * du + cosine_theta * dv + texture_animation->r_center.y;
}
