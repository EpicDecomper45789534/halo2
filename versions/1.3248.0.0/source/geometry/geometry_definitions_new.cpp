#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"

#include "cseries/system_headers.h"

#include "architect/h2alang/h2alang.h"

#include <float.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\geometry\\geometry_definitions_new.cpp"

/* ---------- public code */

long geometry_classification_get_max_nodes_per_vertex(long classification)
{
	long max_nodes_per_vertex = NONE;

	switch (classification)
	{
	case _geometry_classification_world:
		max_nodes_per_vertex = 0;
		break;

	case _geometry_classification_rigid:
	case _geometry_classification_rigid_boned:
		max_nodes_per_vertex = 1;
		break;

	case _geometry_classification_skinned:
		max_nodes_per_vertex = MAXIMUM_NODES_PER_GEOMETRY_VERTEX;
		break;

	default:
		match_unreachable(THIS_FILE, 2388);
		break;
	}

	return max_nodes_per_vertex;
}

bool geometry_part_type_is_opaque(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
	case _geometry_part_type_opaque_shadow_casting:
	case _geometry_part_type_opaque_non_shadowing:
		result = true;
		break;

	case _geometry_part_type_transparent:
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		result = true;
		break;
	}

	return result;
}

bool geometry_part_type_is_shadow_casting(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
	case _geometry_part_type_opaque_shadow_casting:
		result = true;
		break;

	case _geometry_part_type_opaque_non_shadowing:
	case _geometry_part_type_transparent:
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 2464);
		break;
	}

	return result;
}

bool geometry_part_type_is_shadow_only(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
		result = true;
		break;

	case _geometry_part_type_opaque_shadow_casting:
	case _geometry_part_type_opaque_non_shadowing:
	case _geometry_part_type_transparent:
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		match_unreachable(THIS_FILE, 2487);
		break;
	}

	return result;
}

bool geometry_part_type_is_renderable(long part_type)
{
	return part_type != _geometry_part_type_not_drawn && part_type != _geometry_part_type_lightmap_only;
}

bool geometry_part_type_is_transparent(long part_type)
{
	return !geometry_part_type_is_opaque(part_type);
}

geometry_material_property const *geometry_material_get_property_by_type(geometry_material const *material, word property_type)
{
	geometry_material_property const *result = NULL;

	if (material)
	{
		for (long property_index = 0; property_index < material->properties.count; property_index++)
		{
			geometry_material_property const *property = TAG_BLOCK_GET_ELEMENT(&material->properties, property_index, geometry_material_property);

			if (property->type == property_type)
			{
				result = property;
				break;
			}
		}
	}

	return result;
}

bool geometry_section_has_subpart_mopp(geometry_section *geometry_section)
{
	match_assert(THIS_FILE, 2840, geometry_section);

	return geometry_section->mopp_reorder_table.count > 0;
}

bool geometry_section_has_part_mopp(geometry_section *geometry_section)
{
	match_assert(THIS_FILE, 2847, geometry_section);

	return geometry_section->mopp_reorder_table.count > 2 * geometry_section->subparts.count;
}

word *geometry_section_get_mopp_subpart_order_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 2855, reorder_element_index>=0 && reorder_element_index<geometry_section->subparts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index, word);
}

word *geometry_section_get_mopp_subpart_reorder_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 2863, reorder_element_index>=0 && reorder_element_index<geometry_section->subparts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + geometry_section->subparts.count, word);
}

word *geometry_section_get_mopp_part_order_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 2871, reorder_element_index>=0 && reorder_element_index<geometry_section->parts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + 2 * geometry_section->subparts.count, word);
}

word *geometry_section_get_mopp_part_reorder_element(geometry_section *geometry_section, short reorder_element_index)
{
	match_assert(THIS_FILE, 2880, reorder_element_index>=0 && reorder_element_index<geometry_section->parts.count);

	return TAG_BLOCK_GET_ELEMENT(&geometry_section->mopp_reorder_table, reorder_element_index + 2 * geometry_section->subparts.count + geometry_section->parts.count, word);
}
