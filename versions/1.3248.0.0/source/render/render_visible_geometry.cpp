#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "data_mining/data_mining.h"
#include "geometry/geometry_definitions_new.h"
#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_section_visibility.h"
#include "render/render_visible_geometry.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_visible_geometry.cpp"

unsigned long const k_render_visible_section_lightmap_instance_none = MASK(k_packed_lightmap_instance_bit_count);
unsigned long const k_render_visible_section_model_group_none = MASK(k_packed_model_group_bit_count);
unsigned long const k_render_visible_section_section_index_none = MASK(k_packed_section_bit_count);

/* ---------- prototypes */

unsigned long render_visible_geometry_get_lighting_model(long render_model_index, long lightmap_instance_index, long object_index);

/* ---------- globals */

s_render_visible_globals g_render_visible_globals;
bool debug_visible_section_info = false;
bool g_debug_model_groups_merge_nothing = false;
bool g_debug_model_groups_merge_everything = false;

/* ---------- code */

void render_visible_geometry_visibility_frame_begin(c_visibility_collection *collection)
{
	g_render_visible_globals.visibility_collection = collection;
}

void render_visible_geometry_sections_reset(void)
{
	match_assert(THIS_FILE, 67, g_render_visible_globals.visibility_collection!=NULL);

	if (g_render_visible_globals.visibility_collection->get_collection_type() == _visibility_collection_type_camera)
	{
		s_render_visible_model_group_info group_info;

		g_render_visible_globals.camera_section_count = 0;
		g_render_visible_globals.render_visible_section_count = 0;
		g_render_visible_globals.section_extern_shader_count = 0;
		memset(&group_info, 0, sizeof(group_info));
		g_render_visible_globals.model_group_info.set_all(group_info);
		g_render_visible_globals.model_group_count = 0;
	}
	else
	{
		g_render_visible_globals.render_visible_section_count = g_render_visible_globals.camera_section_count;
	}

	if (debug_visible_section_info)
	{
		char text[256];

		sprintf_s(
			text,
			sizeof(text),
			"cleared %s",
			g_render_visible_globals.visibility_collection->get_collection_type() == _visibility_collection_type_camera ? "camera" :
				g_render_visible_globals.visibility_collection->get_collection_type() == _visibility_collection_type_light ? "dynamic light" : "lightmap shadow");
		display_debug_string(text);
	}
}

void render_visible_geometry_create_sections_from_visibility(bool render_attached_objects)
{
	match_assert(THIS_FILE, 99, g_render_visible_globals.visibility_collection);

	g_render_visible_globals.visibility_collection->create_render_visible_sections_from_items(render_attached_objects);
}

void render_section_visibility_get_model_group_info(long model_group_index, real *zsort_key, real_point3d *center, real_rectangle2d *screen_extents)
{
	s_render_visible_model_group_info const *info = &g_render_visible_globals.model_group_info[model_group_index];

	match_assert(THIS_FILE, 360, model_group_index>=0 && model_group_index<g_render_visible_globals.model_group_count);
	match_assert(THIS_FILE, 361, g_render_visible_globals.model_group_count<=NUMBEROF(g_render_visible_globals.model_group_info));

	if (zsort_key)
	{
		*zsort_key = info->zsort_key;
	}

	if (center)
	{
		*center = info->center;
	}

	if (screen_extents)
	{
		*screen_extents = info->screen_extents;
	}
}

structure_cluster *render_visible_section_is_structure(short array_index)
{
	s_render_visible_section *section = render_visible_geometry_get_section(array_index);

	if (section->geometry_index == NONE && !TEST_BIT(section->flags, _render_visible_section_instanced_geometry_bit))
	{
		return TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 388, global_structure_bsp_get())->clusters, section->section_index, structure_cluster);
	}

	return NULL;
}

unsigned long render_visible_geometry_get_lighting_model(long render_model_index, long lightmap_instance_index, long object_index)
{
	long lighting_model = _lighting_model_dynamic;

	if (rasterizer_lightmaps_available())
	{
		structure_lightmap *lightmap = global_structure_lightmap_get();
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

		if (render_model_index != NONE)
		{
			if (lightmap_instance_index != k_render_visible_section_lightmap_instance_none)
			{
				render_model_definition *model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
				match_assert(THIS_FILE, 414, model);
				lightmap_scenery_object_info *object_info = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_infos, lightmap_instance_index, lightmap_scenery_object_info);

				if (model->runtime_import_info_checksum == object_info->render_model_checksum)
				{
					lightmap_bucket_reference *bucket_reference = NULL;
					lightmap_vertex_buffer_bucket *bucket;

					bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_bucket_references, lightmap_instance_index, lightmap_bucket_reference);
					bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, lightmap_vertex_buffer_bucket);

					if (geometry_cache_block_load(&bucket->block_info))
					{
						lighting_model = _lighting_model_vertex;
					}
				}
			}
			else
			{
				lighting_model = _lighting_model_light_probe;
			}
		}
		else
		{
			if (lightmap_instance_index != k_render_visible_section_lightmap_instance_none)
			{
				lightmap_bucket_reference *bucket_reference = NULL;
				lightmap_vertex_buffer_bucket *bucket;

				bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->instance_bucket_references, lightmap_instance_index, lightmap_bucket_reference);
				bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, lightmap_vertex_buffer_bucket);

				if (geometry_cache_block_load(&bucket->block_info))
				{
					structure_bsp *bsp = global_structure_bsp_get();
					structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&bsp->instanced_geometry_instances, lightmap_instance_index, structure_instanced_geometry_instance);

					if (instance->lightmapping_policy)
					{
						lighting_model = _lighting_model_vertex;
					}
					else
					{
						lighting_model = _lighting_model_lightmap;
					}
				}
			}
			else
			{
				lighting_model = _lighting_model_lightmap;
			}
		}
	}
	else if (render_model_index != NONE && object_index != NONE)
	{
		object_datum *object = object_try_and_get(object_index);

		if (object && object->object.flags.test(_object_uses_cinematic_lighting_bit))
		{
			lighting_model = _lighting_model_light_probe;
		}
	}

	return lighting_model;
}

unsigned short render_visible_geometry_get_section_count_private(e_collection_type collection_type)
{
	if (collection_type == _visibility_collection_type_camera)
	{
		return g_render_visible_globals.camera_section_count;
	}
	else
	{
		return g_render_visible_globals.render_visible_section_count;
	}
}

c_visibility_collection *render_visible_geometry_get_visibility_collection_private(void)
{
	return g_render_visible_globals.visibility_collection;
}

unsigned long *render_visible_geometry_region_cluster_bitvector_get_private(short array_index)
{
	s_render_visible_section *section = render_visible_geometry_get_section(array_index);

	return g_render_visible_globals.visibility_collection->render_visible_geometry_region_cluster_bitvector_get(section->visibility_region_cluster_memory);
}

long render_visible_geometry_get_section_effect_private(short array_index)
{
	long shader_index = NONE;
	byte shader_index_index;

	match_assert(THIS_FILE, 504, array_index>=0 && array_index<g_render_visible_globals.render_visible_section_count);

	shader_index_index = g_render_visible_globals.section_extern_shader_index_indices[array_index];

	if (shader_index_index != (byte)NONE)
	{
		match_assert(THIS_FILE, 510, shader_index_index>=0 && shader_index_index<g_render_visible_globals.section_extern_shader_count);
		shader_index = g_render_visible_globals.section_extern_shader_indices[shader_index_index];
	}

	return shader_index;
}

unsigned short render_visible_geometry_get_light_section_start_private(void)
{
	return g_render_visible_globals.camera_section_count;
}

byte render_visible_geometry_get_section_screen_pixels_div_4_private(long array_index)
{
	match_assert(THIS_FILE, 526, array_index>=0 && array_index<g_render_visible_globals.render_visible_section_count);

	return g_render_visible_globals.section_screen_pixels_div_4[array_index];
}

void render_section_visibility_append_lit_sections(s_render_visible_section const *sections, long section_count)
{
	g_render_visible_globals.render_visible_section_count = g_render_visible_globals.camera_section_count;
	memcpy(&g_render_visible_globals.render_visible_sections[g_render_visible_globals.camera_section_count], sections, section_count * sizeof(s_render_visible_section));
	g_render_visible_globals.render_visible_section_count += section_count;
}

long render_section_visibility_get_camera_sections_last_count(void)
{
	return g_render_visible_globals.camera_section_count;
}
