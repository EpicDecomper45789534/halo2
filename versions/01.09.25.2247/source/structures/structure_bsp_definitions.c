/*
STRUCTURE_BSP_DEFINITIONS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\structures\\structure_bsp_definitions.c"

/* ---------- public code */

unsigned long *structure_bsp_get_cluster_pvs(
	struct structure_bsp const *structure_bsp,
	short cluster_index)
{
	match_assert(THIS_FILE, 36, cluster_index>=0 && cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 37, (cluster_index+1)*BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count)<=structure_bsp->cluster_data.size);

	return (unsigned long *)structure_bsp->cluster_data.address + BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count)*cluster_index;
}

void structure_bsp_find_material_for_surface(
	struct structure_bsp const *structure_bsp,
	long surface_index,
	short *lightmap_index,
	short *material_index)
{
	short low;
	short high;

	low= 0;
	*lightmap_index= low;
	high= (short)structure_bsp->lightmaps.count-1;
	while (high>low)
	{
		struct structure_lightmap *lightmap;

		*lightmap_index= low + (high-low)/2;
		lightmap= TAG_BLOCK_GET_ELEMENT(&structure_bsp->lightmaps, *lightmap_index, struct structure_lightmap);
		if (surface_index<TAG_BLOCK_GET_ELEMENT(&lightmap->materials, 0, struct structure_material)->first_surface_index)
		{
			high= *lightmap_index-1;
			*lightmap_index= high;
		}
		else if (surface_index>=TAG_BLOCK_GET_ELEMENT(&lightmap->materials, lightmap->materials.count-1, struct structure_material)->first_surface_index+
			TAG_BLOCK_GET_ELEMENT(&lightmap->materials, lightmap->materials.count-1, struct structure_material)->surface_count)
		{
			low= *lightmap_index+1;
			*lightmap_index= low;
		}
		else
		{
			break;
		}
	}

	{
		struct structure_lightmap *lightmap= TAG_BLOCK_GET_ELEMENT(&structure_bsp->lightmaps, *lightmap_index, struct structure_lightmap);
		struct structure_material *material;

		low= 0;
		*material_index= low;
		high= (short)lightmap->materials.count;
		while (low<high)
		{
			*material_index= low + (high-low)/2;
			material= TAG_BLOCK_GET_ELEMENT(&lightmap->materials, *material_index, struct structure_material);
			if (surface_index<material->first_surface_index)
			{
				high= *material_index-1;
			*material_index= high;
			}
			else if (surface_index>=material->first_surface_index+material->surface_count)
			{
				low= *material_index+1;
			*material_index= low;
			}
			else
			{
				break;
			}
		}

		material= TAG_BLOCK_GET_ELEMENT(&lightmap->materials, *material_index, struct structure_material);
		match_assert(THIS_FILE, 102, surface_index>=material->first_surface_index);
		match_assert(THIS_FILE, 103, surface_index<material->first_surface_index+material->surface_count);
	}

	return;
}

void vertex_type_from_shader_tag(
	long shader_tag_index,
	short *vertex_type,
	short *lightmap_vertex_type,
	boolean compressed)
{
	if (compressed)
	{
		*vertex_type= 1;
		*lightmap_vertex_type= 3;
	}
	else
	{
		*vertex_type= 0;
		*lightmap_vertex_type= 2;
	}

	return;
}

byte *structure_bsp_get_cluster_encoded_sound_data(
	struct structure_bsp const *structure_bsp,
	short row_index,
	short column_index)
{
	short offset= ((short)structure_bsp->clusters.count-1)*row_index - row_index*(row_index+1)/2 + column_index - 1;

	match_assert(THIS_FILE, 1202, row_index<column_index);
	match_assert(THIS_FILE, 1203, offset>=0 && offset<structure_bsp->sound_cluster_data.size);

	return (byte *)structure_bsp->sound_cluster_data.address + offset;
}

byte structure_bsp_get_cluster_encoded_sound_distance(
	struct structure_bsp const *structure_bsp,
	short from_cluster_index,
	short to_cluster_index)
{
	byte distance;

	match_assert(THIS_FILE, 1215, from_cluster_index>=0 && from_cluster_index<structure_bsp->clusters.count);
	match_assert(THIS_FILE, 1216, to_cluster_index>=0 && to_cluster_index<structure_bsp->clusters.count);

	if (from_cluster_index!=to_cluster_index)
	{
		if (from_cluster_index>to_cluster_index)
		{
			short swap= from_cluster_index;

			from_cluster_index= to_cluster_index;
			to_cluster_index= swap;
		}
		distance= *structure_bsp_get_cluster_encoded_sound_data(structure_bsp, from_cluster_index, to_cluster_index);
	}
	else
	{
		distance= 0;
	}

	return distance;
}
