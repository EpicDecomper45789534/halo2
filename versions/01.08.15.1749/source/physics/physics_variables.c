/*
PHYSICS_VARIABLES.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/physics_variables.h"

/* ---------- prototypes */

static real physics_variable_position_get_seek_direction(real position, struct physics_variable_position const *definition, boolean cyclical_position, real desired_position);

/* ---------- public code */

void physics_variable_position_update(
	real *position,
	struct physics_variable_position const *definition,
	boolean cyclical_position,
	real speed)
{
	*position += speed;

	if (*position < definition->minimum_position)
	{
		if (cyclical_position)
		{
			*position += definition->maximum_position - definition->minimum_position;
		}
		else
		{
			*position = definition->minimum_position;
		}
	}
	else if (*position > definition->maximum_position)
	{
		if (cyclical_position)
		{
			*position -= definition->maximum_position - definition->minimum_position;
		}
		else
		{
			*position = definition->maximum_position;
		}
	}
}

boolean physics_variable_position_update_seek(
	real *position,
	struct physics_variable_position const *definition,
	boolean cyclical_position,
	real desired_position,
	real speed)
{
	boolean success = TRUE;
	real direction = physics_variable_position_get_seek_direction(*position, definition, cyclical_position, desired_position);

	if (direction != 0.0f)
	{
		physics_variable_position_update(position, definition, cyclical_position, direction * speed);
		if (direction == physics_variable_position_get_seek_direction(*position, definition, cyclical_position, desired_position))
		{
			success = FALSE;
		}
	}
	if (success)
	{
		*position = desired_position;
	}

	return success;
}

void physics_variable_speed_update(
	real *speed,
	struct physics_variable_speed const *definition,
	real magnitude)
{
	real absolute_magnitude = fabs(magnitude);
	real acceleration = absolute_magnitude * definition->acceleration;
	real deceleration = absolute_magnitude * definition->deceleration;

	if (magnitude > 0.0f)
	{
		if (-deceleration >= *speed)
		{
			*speed += deceleration;
		}
		else if (*speed >= 0.0f)
		{
			*speed += acceleration;
		}
		else
		{
			*speed = (*speed / deceleration + 1.0f) * acceleration;
		}
		*speed = MIN(*speed, absolute_magnitude * definition->maximum_forward_speed);
	}
	else if (magnitude < 0.0f)
	{
		if (*speed >= deceleration)
		{
			*speed -= deceleration;
		}
		else if (*speed <= 0.0f)
		{
			*speed -= acceleration;
		}
		else
		{
			*speed = (*speed / deceleration - 1.0f) * acceleration;
		}
		*speed = FLOOR(*speed, -(absolute_magnitude * definition->maximum_reverse_speed));
	}

	return;
}

boolean physics_variable_speed_update_seek(
	real *speed,
	struct physics_variable_speed const *definition,
	real desired_speed,
	real magnitude)
{
	boolean success = FALSE;

	if (*speed > desired_speed)
	{
		physics_variable_speed_update(speed, definition, -magnitude);
		if (*speed <= desired_speed)
		{
			*speed = desired_speed;
			success = TRUE;
		}
	}
	else if (*speed < desired_speed)
	{
		physics_variable_speed_update(speed, definition, magnitude);
		if (*speed >= desired_speed)
		{
			*speed = desired_speed;
			success = TRUE;
		}
	}
	else
	{
		success = TRUE;
	}

	return success;
}

void physics_variable_update(
	real *position,
	real *speed,
	struct physics_variable const *definition,
	boolean cyclical_position,
	real magnitude)
{
	struct physics_variable_position const *position_definition = &definition->position;
	struct physics_variable_speed const *speed_definition = &definition->speed;

	physics_variable_speed_update(speed, speed_definition, magnitude);
	physics_variable_position_update(position, position_definition, cyclical_position, *speed);
}

boolean physics_variable_update_seek(
	real *position,
	real *speed,
	struct physics_variable const *definition,
	boolean cyclical_position,
	real desired_position,
	real magnitude)
{
	struct physics_variable_position const *position_definition = &definition->position;
	struct physics_variable_speed const *speed_definition = &definition->speed;
	boolean success = TRUE;
	real direction = physics_variable_position_get_seek_direction(*position, position_definition, cyclical_position, desired_position);

	if (direction != 0.0f)
	{
		physics_variable_speed_update(speed, speed_definition, direction * magnitude);
		physics_variable_position_update(position, position_definition, cyclical_position, *speed);
		if (direction == physics_variable_position_get_seek_direction(*position, position_definition, cyclical_position, desired_position))
		{
			success = FALSE;
		}
	}
	if (success)
	{
		*position = desired_position;
		*speed = 0.0f;
	}

	return success;
}

static real physics_variable_position_get_seek_direction(
	real position,
	struct physics_variable_position const *definition,
	boolean cyclical_position,
	real desired_position)
{
	real delta = desired_position - position;

	if (delta != 0.0f)
	{
		if (cyclical_position && fabs(delta) > (definition->maximum_position - definition->minimum_position) * 0.5f)
		{
			delta = -delta;
		}
		delta = delta > 0.0f ? 1.0f : -1.0f;
	}

	return delta;
}
