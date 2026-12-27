#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "effects/colonies.h"
#include "effects/colony_definitions.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "rasterizer/rasterizer_widgets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_visibility_collection.h"
#include "scenario/scenario.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\colonies.cpp"

enum
{
	k_maximum_colonies_per_map = 64,
	k_maximum_spores_per_map = 4096,
	k_maximum_cells_per_map = 1024,
	k_maximum_colonized_objects_per_map = 64,
	k_maximum_floaters_per_map = 256,
	k_maximum_cell_buckets_per_map = 128,
	k_maximum_spores_per_colony = 1024,
	k_maximum_fruiting_bodies_per_colony = 2
};

enum
{
	_spore_anchored_bit = 0,
	_spore_biomass_bit,
	_spore_in_cell_bit = 3,
	_spore_dead_bit
};

enum
{
	_fruiting_body_type_none = 0,
	_fruiting_body_type_spore_pod
};

/* What a colony can spend its growth on. */
enum
{
	_colony_priority_spread = 0,
	_colony_priority_contract,
	_colony_priority_reclaim,
	_colony_priority_fruit,
	k_colony_priority_count
};

enum e_growth_action
{
	_growth_action_none = 0,
	_growth_action_grow,
	_growth_action_die,
	_growth_action_reclaim,
	_growth_action_contribute_fruit
};

enum
{
	_floater_ignore_gravity_bit = 0,
	_floater_spore_pod_bit,
	_floater_delete_on_collision_bit,
	_floater_short_lived_bit
};

enum
{
	_collision_test_for_colonies_flags = _collision_test_for_projectiles_flags,
	_collision_test_for_colony_floater_slide_flags =
		_collision_test_for_projectiles_flags |
		FLAG(_collision_test_allow_early_out_bit),
	_collision_test_for_colony_spore_offset_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_scenery_bit)
};

/* ---------- types */

struct fruiting_body
{
	short type;
	real_point3d position;
	real radius;
	long size;
	real maximum_resources;
	real resources;
	real last_contribution_time;
};

struct colony_datum : s_datum_header
{
	long definition_index;
	location location;
	real_point3d origin;
	real radius;
	bool has_growth_target;
	real_point3d growth_target;
	real time;
	real growth_amount;
	real vigor;
	real total_biomass;
	real biomass;
	real last_biomass_time;
	long unit_count;
	long available_unit_count;
	long spore_count;
	long biomass_spore_count;
	long dead_spore_count;
	long first_spore_index;
	fruiting_body fruiting_bodies[k_maximum_fruiting_bodies_per_colony];
	real priorities[k_colony_priority_count];
};

struct spore_datum : s_datum_header
{
	word flags;
	real_point3d position;
	char quantized_radius;
	byte unknown11;
	union
	{
		char quantized_normal[3];
		char midair_chain_count;
	};
	real birth_time;
	real death_time;
	long colonized_object_index;
	long colony_prev_spore_index;
	long colony_next_spore_index;
	long cell_prev_spore_index;
	long cell_next_spore_index;
};

struct cell_datum : s_datum_header
{
	short spore_count;
	long first_spore_index;
	long coordinates[3];
	long next_cell_index;
};

struct colonized_object_datum : s_datum_header
{
	long object_index;
	long colony_index;
	short spore_count;
	short biomass_spore_count;
	long unit_count;
	real consumed_amount;
};

struct floater_datum : s_datum_header
{
	word flags;
	long definition_index;
	real_point3d position;
	real_vector3d velocity;
	real radius;
	real lifetime;
};

struct s_colony_globals
{
	long cell_buckets[k_maximum_cell_buckets_per_map];
	s_data_array *colonies;
	s_data_array *spores;
	s_data_array *cells;
	s_data_array *colonized_objects;
	s_data_array *floaters;
};

struct spore_growth_info
{
	long spore_index;
	word spore_flags;
	real_point3d position;
	real age;
	real dead_age;
	long cell_coordinates[3];
	long cell_index;
	real growth_desire[k_colony_priority_count];
	real colony_weighted_desire_total;
};

struct growth_action
{
	long type;
	long spore_index;
	union
	{
		long new_spore_flags;
		long fruiting_body_index;
	};
	real_point3d position;
	real_vector3d anchor_normal;
	long anchor_object_index;
	long midair_chain_count;
};

struct growth_candidate
{
	long spore_num;
	long colony_priority_index;
	real weighted_desire;
};

/* ---------- prototypes */

void colony_render(long colony_index);
void colony_render_immediate(long object_index, long widget_index);
real linear_ramp_pinned(real x, real x0, real y0, real x1, real y1);
real linear_ramp(real x, real x0, real y0, real x1, real y1);
long colony_find(long definition_index, real_point3d const *search_center, real search_radius);
void spore_delete(long colony_index, long spore_index);
long spore_grow(long colony_index, long spore_flags, real_point3d const *spore_position, real_vector3d const *spore_anchor_normal, long spore_anchor_object_index, long spore_midair_chain_count);
void spore_die(long colony_index, long spore_index);
void spore_build_growth_info(long colony_index, long spore_index, spore_growth_info *spore_info);
void spore_generate_growth_desires(long colony_index, long spore_index, spore_growth_info *spore_info);
long cell_find(long const *cell_coordinates);
void cell_get_coordinates(real_point3d const *position, long *cell_coordinates, real *intra_cell_coordinates);
void floater_render_immediate(long object_index, long widget_index);
bool colony_render_begin(long definition_index);
void colony_render_ball(unsigned long *seed, real_point3d const *position, real_vector3d const *normal, real_vector3d const *size, real alpha);
static void colony_render_end(void);

/* ---------- globals */

static real const k_cell_size = 0.25f;
static real const k_spore_radius_quantum = 0.01f;
static real const k_spore_normal_quantum = 1.0f / 127.0f;

real colonies_time_scale = 1.0f;
long debug_colonies_spore_desires = NONE;

static s_colony_globals *colony_globals = NULL;

bool debug_colonies_spore_pods = false;
bool debug_colonies_change = false;
bool debug_colonies_spread = false;
bool debug_colonies_spores = false;
bool debug_colonies_cells = false;
bool debug_colonies = false;
bool colonies_enable = false;

/* ---------- code */

void colonies_dispose(void)
{
	if (colony_globals)
	{
		if (colony_globals->colonies)
		{
			data_dispose(colony_globals->colonies, THIS_FILE, 457);
			colony_globals->colonies = NULL;
		}
		if (colony_globals->spores)
		{
			data_dispose(colony_globals->spores, THIS_FILE, 462);
			colony_globals->spores = NULL;
		}
		if (colony_globals->cells)
		{
			data_dispose(colony_globals->cells, THIS_FILE, 467);
			colony_globals->cells = NULL;
		}
		if (colony_globals->colonized_objects)
		{
			data_dispose(colony_globals->colonized_objects, THIS_FILE, 472);
			colony_globals->colonized_objects = NULL;
		}
		if (colony_globals->floaters)
		{
			data_dispose(colony_globals->floaters, THIS_FILE, 477);
			colony_globals->floaters = NULL;
		}

		debug_free(colony_globals, THIS_FILE, 481);
		colony_globals = NULL;
	}
}

void colonies_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 508, colony_globals);

	data_make_invalid(colony_globals->colonies);
	data_make_invalid(colony_globals->spores);
	data_make_invalid(colony_globals->cells);
	data_make_invalid(colony_globals->colonized_objects);
	data_make_invalid(colony_globals->floaters);
}

long colony_new(long definition_index, real_point3d const *origin, real scale)
{
	long colony_index = NONE;

	if (colonies_enable)
	{
		location colony_location;

		match_assert(THIS_FILE, 660, origin);
		match_assert(THIS_FILE, 661, colony_globals);

		scenario_location_from_point(&colony_location, origin);
		if (definition_index != NONE && colony_location.leaf_index != NONE)
		{
			real search_radius = 0.2f;

			colony_index = colony_find(definition_index, origin, search_radius);
			if (colony_index == NONE)
			{
				colony_index = datum_new(colony_globals->colonies);
				if (colony_index != NONE)
				{
					colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

					colony->definition_index = definition_index;
					colony->location = colony_location;
					colony->origin = *origin;
					colony->first_spore_index = NONE;
				}
			}
		}

		if (colony_index != NONE)
		{
			colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

			if (scale == 0.0f)
			{
				scale = 1.0f;
			}

			real base_growth_rate = 2.0f;
			real initial_resources = scale * 20.0f;

			colony->vigor = MAX(colony->vigor, base_growth_rate);
			colony->total_biomass += initial_resources;
			colony->biomass += initial_resources;
			colony->last_biomass_time = colony->time;
			colony->unit_count++;
			colony->available_unit_count++;

			spore_grow(colony_index, 0, &colony->origin, NULL, NONE, 1);
		}
	}

	return colony_index;
}

void colony_delete(long colony_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

	while (colony->first_spore_index != NONE)
	{
		spore_delete(colony_index, colony->first_spore_index);
	}
	match_assert(THIS_FILE, 726, colony->spore_count==0);

	datum_delete(colony_globals->colonies, colony_index);
}

void colony_render(long colony_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);

	if (debug_colonies)
	{
		real_argb_color colony_color;
		char colony_string[256];
		real_point3d string_point;

		render_debug_unique_color(colony_index, &colony_color);
		render_debug_sphere(false, &colony->origin, colony->radius, &colony_color);
		csnzprintf(colony_string, sizeof(colony_string), "colony %d units %d/%d age %.2f growth %.2f|nbiomass %.1f/%.1f vigor %.2f|nspread %.2f contract %.2f fruit %.2f",
			DATUM_INDEX_TO_ABSOLUTE_INDEX(colony_index),
			colony->unit_count,
			colony->available_unit_count,
			colony->time,
			colony->growth_amount,
			colony->total_biomass,
			colony->biomass,
			colony->vigor,
			colony->priorities[_colony_priority_spread],
			colony->priorities[_colony_priority_contract],
			colony->priorities[_colony_priority_reclaim],
			colony->priorities[_colony_priority_fruit]);
		point_from_line3d(&colony->origin, global_up3d, (colony->radius), &string_point);
		render_debug_string_at_point(&string_point, colony_string, &colony_color);

		if (colony->has_growth_target)
		{
			render_debug_line(false, &colony->origin, &colony->growth_target, global_real_argb_yellow);
		}

		for (long fruiting_body_index = 0; fruiting_body_index < k_maximum_fruiting_bodies_per_colony; fruiting_body_index++)
		{
			fruiting_body *body = &colony->fruiting_bodies[fruiting_body_index];

			if (body->type != _fruiting_body_type_none)
			{
				real target_volume = body->size * 0.01f;
				real current_volume = target_volume * body->resources / body->maximum_resources;

				render_debug_point(false, &body->position, 2.0f * powf(target_volume, 1.0f / 3.0f), global_real_argb_pink);
				render_debug_sphere(false, &body->position, powf(current_volume, 1.0f / 3.0f), global_real_argb_pink);
			}
		}
	}

	rasterizer_widget_submit(NONE, colony_index, &colony->origin, colony_render_immediate, "colony");
}

real linear_ramp_pinned(real x, real x0, real y0, real x1, real y1)
{
	real y = linear_ramp(x, x0, y0, x1, y1);

	if (y0 < y1)
	{
		return PIN(y, y0, y1);
	}
	else
	{
		return PIN(y, y1, y0);
	}
}

real linear_ramp(real x, real x0, real y0, real x1, real y1)
{
	match_assert(THIS_FILE, 393, x1>x0);

	real t = (x - x0) / (x1 - x0);

	return (y1 - y0) * t + y0;
}

static void colony_render_end(void)
{
	rasterizer_widget_end();
}

long spore_grow(
	long colony_index,
	long spore_flags,
	real_point3d const *spore_position,
	real_vector3d const *spore_anchor_normal,
	long spore_anchor_object_index,
	long spore_midair_chain_count);

void spore_die(long colony_index, long spore_index)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

	if (!TEST_BIT(spore->flags, _spore_dead_bit))
	{
		spore->death_time = colony->time;
		colony->dead_spore_count++;
		SET_BIT(spore->flags, _spore_dead_bit, true);
	}
}

void spore_build_growth_info(long colony_index, long spore_index, spore_growth_info *spore_info)
{
	colony_datum *colony = DATUM_GET(colony_globals->colonies, colony_index, colony_datum);
	spore_datum *spore = DATUM_GET(colony_globals->spores, spore_index, spore_datum);

	spore_info->spore_index = spore_index;
	spore_info->spore_flags = spore->flags;
	spore_info->position = spore->position;
	spore_info->age = (colony->time - spore->birth_time) / 0.5f;
	spore_info->dead_age = TEST_BIT(spore_info->spore_flags, _spore_dead_bit) ? (colony->time - spore->death_time) / 1.0f : 0.0f;
	cell_get_coordinates(&spore_info->position, spore_info->cell_coordinates, NULL);
	spore_info->cell_index = cell_find(spore_info->cell_coordinates);
	spore_generate_growth_desires(colony_index, spore_index, spore_info);
}

void floater_render_immediate(long object_index, long widget_index)
{
	long floater_index = widget_index;
	floater_datum *floater = DATUM_GET(colony_globals->floaters, floater_index, floater_datum);

	if (colony_render_begin(floater->definition_index))
	{
		unsigned long random_seed = floater_index;
		real_vector3d floater_size;
		real brightness;

		floater_size.i = floater_size.j = floater_size.k = floater->radius;
		if (floater->lifetime == 0.0f)
		{
			brightness = 1.0f;
		}
		else
		{
			brightness = linear_ramp_pinned(floater->lifetime, 0.0f, 0.0f, 0.5f, 0.6f);
		}

		colony_render_ball(&random_seed, &floater->position, NULL, &floater_size, brightness);
	}

	colony_render_end();
}
