/* ---------- headers */

#include "cseries/cseries.h"
#include "items/projectile_definitions.h"

/* ---------- globals */

struct projectile_material_response_definition default_projectile_material_response =
{
	0,
	_projectile_response_disappear,
	{ 'effe', "", 0, NONE },
	{ 0 },
	_projectile_response_disappear,
	0,
	0.0f,
	0.0f,
	0.0f,
	0.0f,
	0.0f,
	{ 'effe', "", 0, NONE },
	{ 0 },
	0,
	0,
	0.0f,
	0.0f,
	{ 'effe', "", 0, NONE }
};
