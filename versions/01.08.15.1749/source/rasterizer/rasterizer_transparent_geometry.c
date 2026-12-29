/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_transparent_geometry.c"

enum
{
	_transparent_geometry_first_person_bit = 7
};

/* ---------- prototypes */

static void rasterizer_sort_internal(struct transparent_geometry_group *group);
static int __cdecl group_cmpfn(struct transparent_geometry_group const *group1, struct transparent_geometry_group const *group2);
static void rasterizer_sort_external(void);

/* ---------- globals */

static struct transparent_geometry_group *transparent_geometry_groups;
static long transparent_geometry_group_count;
static short current_group_index;

/* ---------- public code */

boolean rasterizer_transparent_geometry_initialize(void)
{
	boolean success = TRUE;

	transparent_geometry_groups = match_malloc(THIS_FILE, 26, MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS * sizeof(struct transparent_geometry_group));
	transparent_geometry_group_count = 0;

	if (!transparent_geometry_groups)
	{
		error(_error_silent, "### ERROR failed to allocate transparent geometry buffer");
		success = FALSE;
	}

	success = success && rasterizer_transparent_geometry_initialize_aux_buffer();

	return success;
}

void rasterizer_transparent_geometry_begin(void)
{
	transparent_geometry_group_count = 0;
}

struct transparent_geometry_group *rasterizer_transparent_geometry_new_group(void)
{
	struct transparent_geometry_group *group = NULL;

	if (transparent_geometry_group_count < MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS)
	{
		group = &transparent_geometry_groups[transparent_geometry_group_count];
		group->sorted_index = transparent_geometry_group_count++;
	}

	return group;
}

struct transparent_geometry_group const *rasterizer_transparent_geometry_next_group(struct transparent_geometry_group const *group)
{
	if (group)
	{
		group++;
		if (group >= transparent_geometry_groups + transparent_geometry_group_count)
		{
			group = NULL;
		}
	}

	return group;
}

short rasterizer_transparent_geometry_get_primary_vertex_type(struct transparent_geometry_group const *group)
{
	short vertex_type = NONE;

	match_assert(THIS_FILE, 86, group);

	if (group->vertex_buffers)
	{
		vertex_type = group->vertex_buffers->type;
	}
	else if (group->dynamic_vertex_buffer_index != NONE)
	{
		vertex_type = rasterizer_dynamic_vertices_get_type(group->dynamic_vertex_buffer_index);
	}
	else
	{
		error(_error_silent, "### ERROR transparent geometry group has no vertices");
	}

	return vertex_type;
}

void rasterizer_transparent_geometry_end(void)
{
}

void rasterizer_transparent_geometry_dispose(void)
{
	rasterizer_transparent_geometry_dispose_aux_buffer();

	if (transparent_geometry_groups)
	{
		match_free(THIS_FILE, 115, transparent_geometry_groups);
	}
	transparent_geometry_groups = NULL;
	transparent_geometry_group_count = 0;
}

void rasterizer_transparent_geometry_stop(void)
{
	rasterizer_set_stencil_mode(0);
}

static void rasterizer_sort_internal(struct transparent_geometry_group *group)
{
	match_assert(THIS_FILE, 209, group);
}

static int __cdecl group_cmpfn(struct transparent_geometry_group const *group1, struct transparent_geometry_group const *group2)
{
	int result = 0;

	match_assert(THIS_FILE, 230, group1);
	match_assert(THIS_FILE, 231, group2);

	if (shader_is_water_decal(group1->shader))
	{
		result = -1;
	}
	else if (shader_is_water_decal(group2->shader))
	{
		result = 1;
	}
	else if (group1->shader && group1->shader->base.type == _shader_type_transparent_water)
	{
		result = -1;
	}
	else if (group2->shader && group2->shader->base.type == _shader_type_transparent_water)
	{
		result = 1;
	}
	else if (TEST_FLAG(group1->geometry_flags, _transparent_geometry_first_person_bit))
	{
		result = 1;
	}
	else if (TEST_FLAG(group2->geometry_flags, _transparent_geometry_first_person_bit))
	{
		result = -1;
	}
	else if (group1->z_sort > group2->z_sort)
	{
		result = 1;
	}
	else if (group1->z_sort < group2->z_sort)
	{
		result = -1;
	}
	else if (group1->source_object_index > group2->source_object_index)
	{
		result = 1;
	}
	else if (group1->source_object_index < group2->source_object_index)
	{
		result = -1;
	}

	return result;
}

static void rasterizer_sort_external(void)
{
	short i;

	for (i = 0; i < transparent_geometry_group_count; i++)
	{
		rasterizer_sort_internal(&transparent_geometry_groups[i]);
	}

	qsort(transparent_geometry_groups, transparent_geometry_group_count, sizeof(struct transparent_geometry_group), (int (__cdecl *)(void const *, void const *))group_cmpfn);
}

void rasterizer_transparent_geometry_draw(boolean water)
{
	short profile_element_index = water ? 19 : 22;

	rasterizer_profile_begin(profile_element_index);

	if (transparent_geometry_group_count > 0)
	{
		boolean first_person_flag = FALSE;

		if (water)
		{
			rasterizer_sort_external();
			current_group_index = 0;
		}
		rasterizer_transparent_geometry_groups_begin();

		for (; current_group_index < transparent_geometry_group_count; current_group_index++)
		{
			struct transparent_geometry_group const *group = &transparent_geometry_groups[current_group_index];

			if (water && (!group->shader || (group->shader->base.type != _shader_type_transparent_water && !shader_is_water_decal(group->shader))))
			{
				break;
			}

			if (TEST_FLAG(group->geometry_flags, _transparent_geometry_first_person_bit))
			{
				match_assert(THIS_FILE, 162, !water);
				match_assert(THIS_FILE, 163, global_window_parameters.rasterizer_target==_rasterizer_target_render_primary);
				if (!first_person_flag)
				{
					rasterizer_set_stencil_mode(0);
					rasterizer_set_frustum_z(rasterizer_globals.z_near_first_person, rasterizer_globals.z_far_first_person);
					first_person_flag = TRUE;
				}
			}
			else
			{
				match_assert(THIS_FILE, 177, !first_person_flag);
			}

			rasterizer_transparent_geometry_group_draw(group);
		}

		rasterizer_transparent_geometry_groups_end();

		if (first_person_flag)
		{
			rasterizer_set_frustum_z(0.0f, 0.0f);
		}
	}

	rasterizer_profile_end(profile_element_index);
}
