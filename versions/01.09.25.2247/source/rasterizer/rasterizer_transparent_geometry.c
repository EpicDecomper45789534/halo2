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
static int __cdecl group_sorted_indices_cmpfn(short const *group_index1, short const *group_index2);
static void rasterizer_sort_external(void);

/* ---------- globals */

static unsigned long pending_status_flags[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS)];
static struct transparent_geometry_group *transparent_geometry_groups;
static struct transparent_geometry_group *transparent_geometry_groups2;
static long transparent_geometry_group_count;
static long transparent_geometry_group_count2;
static short *transparent_geometry_group_sorted_indices;
static short transparent_geometry_unknown;
static short current_group_index;

/* ---------- public code */

boolean rasterizer_transparent_geometry_initialize(void)
{
	boolean success = TRUE;

	transparent_geometry_groups = match_malloc(THIS_FILE, 41, MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS * sizeof(struct transparent_geometry_group));
	transparent_geometry_group_sorted_indices = match_malloc(THIS_FILE, 43, MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS * sizeof(short));
	transparent_geometry_groups2 = match_malloc(THIS_FILE, 46, MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS2 * sizeof(struct transparent_geometry_group));
	transparent_geometry_group_count2 = 0;
	transparent_geometry_group_count = 0;

	if (!transparent_geometry_groups || !transparent_geometry_group_sorted_indices || !transparent_geometry_groups2)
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
	transparent_geometry_unknown = 0;
	csmemset(pending_status_flags, 0, sizeof(pending_status_flags));
	transparent_geometry_group_count2 = 0;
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

struct transparent_geometry_group *rasterizer_transparent_geometry_new_group2(void)
{
	struct transparent_geometry_group *group = NULL;

	if (transparent_geometry_group_count2 < MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS2)
	{
		group = &transparent_geometry_groups2[transparent_geometry_group_count2];
		group->sorted_index = transparent_geometry_group_count2++;
	}

	return group;
}

struct transparent_geometry_group *rasterizer_transparent_geometry_get_groups2(short *group_count)
{
	if (group_count)
	{
		*group_count = transparent_geometry_group_count2;
	}

	return transparent_geometry_groups2;
}

struct transparent_geometry_group const *rasterizer_transparent_geometry_next_group(struct transparent_geometry_group const *group)
{
	if (group)
	{
		short next_group_sorted_index = group->sorted_index + 1;

		match_assert(THIS_FILE, 137, group->sorted_index>=0 && group->sorted_index<transparent_geometry_group_count);
		if (next_group_sorted_index < transparent_geometry_group_count)
		{
			match_assert(THIS_FILE, 141, next_group_sorted_index>=0);
			group = &transparent_geometry_groups[transparent_geometry_group_sorted_indices[next_group_sorted_index]];
		}
		else
		{
			group = NULL;
		}
	}

	return group;
}

struct transparent_geometry_group *rasterizer_transparent_geometry_get_groups(void)
{
	return transparent_geometry_groups;
}

struct transparent_geometry_group *rasterizer_transparent_geometry_get_group_from_presorted_index(short group_presorted_index)
{
	match_assert(THIS_FILE, 188, group_presorted_index>=0 && group_presorted_index<transparent_geometry_group_count);

	return &transparent_geometry_groups[group_presorted_index];
}

short rasterizer_transparent_geometry_get_group_presorted_index(struct transparent_geometry_group const *group)
{
	short group_presorted_index = NONE;

	if (group >= transparent_geometry_groups && group < transparent_geometry_groups + transparent_geometry_group_count)
	{
		group_presorted_index = group - transparent_geometry_groups;
		match_assert(THIS_FILE, 203, group_presorted_index>=0 && group_presorted_index<transparent_geometry_group_count);
		match_assert(THIS_FILE, 204, ((unsigned long)group-(unsigned long)transparent_geometry_groups)%sizeof(struct transparent_geometry_group)==0);
	}

	return group_presorted_index;
}

boolean rasterizer_transparent_geometry_get_group_pending_status(struct transparent_geometry_group const *group)
{
	short group_presorted_index = rasterizer_transparent_geometry_get_group_presorted_index(group);
	boolean pending = TRUE;

	if (group_presorted_index != NONE)
	{
		pending = !BIT_VECTOR_TEST_FLAG(pending_status_flags, group_presorted_index);
	}

	return pending;
}

void rasterizer_transparent_geometry_set_group_pending_status(struct transparent_geometry_group const *group, boolean pending)
{
	short group_presorted_index = rasterizer_transparent_geometry_get_group_presorted_index(group);

	if (group_presorted_index != NONE)
	{
		BIT_VECTOR_SET_FLAG(pending_status_flags, group_presorted_index, !pending);
	}
}

short rasterizer_transparent_geometry_get_primary_vertex_type(struct transparent_geometry_group const *group)
{
	short vertex_type = NONE;

	match_assert(THIS_FILE, 244, group);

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
		match_free(THIS_FILE, 273, transparent_geometry_groups);
	}
	transparent_geometry_groups = NULL;
	if (transparent_geometry_group_sorted_indices)
	{
		match_free(THIS_FILE, 276, transparent_geometry_group_sorted_indices);
	}
	transparent_geometry_group_sorted_indices = NULL;
	if (transparent_geometry_groups2)
	{
		match_free(THIS_FILE, 280, transparent_geometry_groups2);
	}
	transparent_geometry_groups2 = NULL;
	transparent_geometry_group_count2 = 0;
	transparent_geometry_group_count = 0;
}

void rasterizer_transparent_geometry_stop(void)
{
	rasterizer_set_stencil_mode(0);
}

static void rasterizer_sort_internal(struct transparent_geometry_group *group)
{
	match_assert(THIS_FILE, 402, group);
}

static int __cdecl group_sorted_indices_cmpfn(short const *group_index1, short const *group_index2)
{
	int result = 0;
	struct transparent_geometry_group const *group1;
	struct transparent_geometry_group const *group2;

	match_assert(THIS_FILE, 426, group_index1 && (*group_index1)>=0 && (*group_index1)<transparent_geometry_group_count);
	match_assert(THIS_FILE, 427, group_index2 && (*group_index2)>=0 && (*group_index2)<transparent_geometry_group_count);

	group1 = &transparent_geometry_groups[*group_index1];
	group2 = &transparent_geometry_groups[*group_index2];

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
	else if (TEST_FLAG(group1->geometry_flags, _transparent_geometry_first_person_bit) && !TEST_FLAG(group2->geometry_flags, _transparent_geometry_first_person_bit))
	{
		result = 1;
	}
	else if (TEST_FLAG(group2->geometry_flags, _transparent_geometry_first_person_bit) && !TEST_FLAG(group1->geometry_flags, _transparent_geometry_first_person_bit))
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

	if (group1->cortana_hack && !group2->cortana_hack)
	{
		return 1;
	}
	if (group2->cortana_hack && !group1->cortana_hack)
	{
		return -1;
	}

	return result;
}

static void rasterizer_sort_external(void)
{
	short i;

	for (i = 0; i < transparent_geometry_group_count; i++)
	{
		rasterizer_sort_internal(&transparent_geometry_groups[i]);
		transparent_geometry_group_sorted_indices[i] = i;
	}

	qsort(transparent_geometry_group_sorted_indices, transparent_geometry_group_count, sizeof(short), (int (__cdecl *)(void const *, void const *))group_sorted_indices_cmpfn);

	for (i = 0; i < transparent_geometry_group_count; i++)
	{
		transparent_geometry_groups[transparent_geometry_group_sorted_indices[i]].sorted_index = i;
	}
}

void rasterizer_transparent_geometry_draw(boolean water)
{
	rasterizer_profile_begin(water ? 19 : 22);

	if (transparent_geometry_group_count > 0)
	{
		boolean first_person_flag = FALSE;

		if (water)
		{
			rasterizer_sort_external();
			current_group_index = 0;
		}
#ifdef DEBUG
		if (water && global_window_parameters.window_index != NONE)
		{
			rasterizer_debug_options.unknown_88 = TRUE;
		}
#endif
		rasterizer_transparent_geometry_groups_begin();
#ifdef DEBUG
		rasterizer_debug_options.unknown_88 = FALSE;
#endif

		for (; current_group_index < transparent_geometry_group_count; current_group_index++)
		{
			struct transparent_geometry_group const *group = &transparent_geometry_groups[transparent_geometry_group_sorted_indices[current_group_index]];

			if (water && (!group->shader || (group->shader->base.type != _shader_type_transparent_water && !shader_is_water_decal(group->shader))))
			{
				break;
			}

			if (TEST_FLAG(group->geometry_flags, _transparent_geometry_first_person_bit))
			{
				match_assert(THIS_FILE, 340, !water);
				match_assert(THIS_FILE, 341, global_window_parameters.rasterizer_target==_rasterizer_target_render_primary);
				if (!first_person_flag)
				{
					rasterizer_set_stencil_mode(0);
					rasterizer_set_frustum_z(rasterizer_globals.z_near_first_person, rasterizer_globals.z_far_first_person);
					first_person_flag = TRUE;
				}
			}
			else
			{
				match_assert(THIS_FILE, 355, !first_person_flag);
			}

			rasterizer_transparent_geometry_group_draw(group, FALSE);
		}

#ifdef DEBUG
		if (!water && global_window_parameters.window_index != NONE)
		{
			rasterizer_debug_options.unknown_88 = TRUE;
		}
#endif
		rasterizer_transparent_geometry_groups_end();
#ifdef DEBUG
		rasterizer_debug_options.unknown_88 = FALSE;
#endif

		if (first_person_flag)
		{
			rasterizer_set_frustum_z(0.0f, 0.0f);
		}
	}

	rasterizer_profile_end(water ? 19 : 22);
}
