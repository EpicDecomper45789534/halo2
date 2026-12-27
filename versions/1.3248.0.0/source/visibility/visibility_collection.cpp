#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "items/weapon_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_lod_new.h"
#include "render/render_sky.h"
#include "render/render_visibility.h"
#include "render/render_visible_geometry.h"
#include "render/shader_extern_info.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_portal_traversal.h"
#include "visibility/visibility_projections_and_volumes.h"

#ifdef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\visibility\\visibility_collection.cpp"

enum
{
	k_maximum_first_person_lights_per_window = 4
};

static real const k_mimimum_use_frustum_visibility_traversal_size = 3.0f;
static real const k_maximum_always_fully_contained_radius = 2.5f;

/* ---------- types */

/* What the sections of an object are made from. */
struct s_object_section_creation_data
{
	long object_index;
	render_lod_info info;
	real_point3d object_center;
	real object_radius;
	long unknown1A4;
	bool sky;
	/* what the item's flags and what the pass add to the flags of the sections */
	long item_section_flags;
	long section_flags;
	real screen_pixels;
	real lod_distance;
	byte model_alpha;
	short region_cluster_memory;
	/* sections with an effect that reads the frame buffer are drawn together, one group for an object and all it carries */
	long model_group_index;
	long model_group_type;
	long *next_model_group_index;
	bool model_group_allocated;
	long effect_shader_index;
	bool effect_is_active_camouflage;
	real active_camouflage_amount;
	real effect_amount;
	real zsort_key;
};

/* ---------- prototypes */

static bool object_is_multiplayer_weapon(long object_index);

/* ---------- globals */

bool g_region_memory_being_borrowed = false;
c_visibility_collection camera_visibility;
c_visibility_collection light_visibility;

static s_visibility_region *g_region_memory = NULL;

static profile_section profile_section_collect_objects_and_lights = { "visibility_collect_object_and_lights", NONE, true };
static profile_section profile_section_visibility_intersection = { "visibility_intersection", NONE, true };

bool visibility_debug_dof = false;

/* ---------- code */

void c_visibility_collection::create_render_visible_sections_from_items(bool render_attached_objects)
{
	bool render_clusters = true;
	bool render_objects = true;
	bool render_instances = true;

	render_clusters = render_environment_enabled;
	render_objects = render_objects_enabled;
	render_instances = render_instanced_geometry_enabled;

	render_visible_geometry_sections_reset();

	if (render_clusters)
	{
		create_render_visible_sections_from_clusters();
	}

	if (render_instances)
	{
		create_render_visible_sections_from_instances();
	}

	if (render_objects)
	{
		create_render_visible_sections_from_objects(render_attached_objects);
	}
}

short c_visibility_collection::get_region_cluster_index_from_cluster_index(short cluster_index)
{
	return m_cluster_to_region_cluster_table[cluster_index];
}

unsigned short c_visibility_collection::get_collection_flags(bool lit, bool shadow_casting, bool in_planar_fog, bool sky, bool fully_contained, bool in_near, bool in_far)
{
	short flags = 0;

	flags |= lit ? FLAG(_visible_item_lit_bit) : 0;
	flags |= shadow_casting ? FLAG(_visible_item_shadow_casting_bit) : 0;
	flags |= in_planar_fog ? FLAG(_visible_item_in_planar_fog_bit) : 0;
	flags |= fully_contained ? FLAG(_visible_item_fully_visible_bit) : 0;
	flags |= sky ? FLAG(_visible_item_sky_bit) : 0;
	flags |= in_near ? FLAG(_visible_item_in_near_bit) : 0;
	flags |= in_far ? FLAG(_visible_item_in_far_bit) : 0;

	return flags;
}

void c_visibility_collection::add_item_flag(c_index_collection *collection, long item, long flag)
{
	for (long index = 0; index < collection->get_count(); index++)
	{
		if (collection->get_item((short)index) == item)
		{
			unsigned short flags = collection->get_flags((short)index);

			collection->set_flags((short)index, (short)(flags | flag));
			break;
		}
	}
}

long c_visibility_collection::item_flags_to_section_visibility_flags(unsigned short item_flags) const
{
	long section_flags =
		(TEST_BIT(item_flags, _visible_item_lit_bit) ? FLAG(_render_visible_section_lit_bit) : 0) |
		(TEST_BIT(item_flags, _visible_item_shadow_casting_bit) ? FLAG(_render_visible_section_shadow_casting_bit) : 0) |
		(TEST_BIT(item_flags, _visible_item_in_far_bit) ? FLAG(_render_visible_section_first_pass_bit) : 0) |
		(TEST_BIT(item_flags, _visible_item_in_near_bit) ? FLAG(_render_visible_section_second_pass_bit) : 0) |
		(TEST_BIT(item_flags, _visible_item_sky_bit) ? FLAG(_render_visible_section_sky_bit) : 0);

	if (TEST_BIT(m_flags, _visibility_collection_use_pvs_visibility_bit))
	{
		section_flags |= FLAG(_render_visible_section_visible_bit);
	}

	if (render.fog.mode == _render_fog_mode_planar)
	{
		if (render.fog.planar_fog_definition_index != NONE)
		{
			s_planar_fog_definition const *planar_fog_definition = (s_planar_fog_definition const *)tag_get(PLANAR_FOG_DEFINITION_TAG, render.fog.planar_fog_definition_index);

			if (render.fog.planar_eye_density == 0.0f &&
				!TEST_BIT(item_flags, _visible_item_in_planar_fog_bit) &&
				!TEST_BIT(match_assert_return(THIS_FILE, 1072, planar_fog_definition)->flags, _planar_fog_extend_infinitely_while_visible_bit))
			{
				SET_BIT(section_flags, _render_visible_section_no_planar_fog_bit, true);
			}
		}

		if (!render.fog.planar_separate_mode || TEST_BIT(item_flags, _visible_item_in_planar_fog_bit))
		{
			SET_BIT(section_flags, _render_visible_section_planar_fog_bit, true);
		}
	}

	return section_flags;
}

void c_visibility_collection::create_render_visible_sections_from_clusters()
{
	for (long index = 0; index < m_clusters->get_count(); index++)
	{
		long visibility_flags = item_flags_to_section_visibility_flags(m_clusters->get_flags(index));
		long cluster_index = m_clusters->get_item(index);
		real size_in_pixels;
		real radius;
		real_point3d center;
		short region_cluster_index = get_region_cluster_index_from_cluster_index(cluster_index);

		match_assert(THIS_FILE, 1102, region_cluster_index>=0 && region_cluster_index<m_region->cluster_count);

		structure_cluster_get_bounding_sphere(cluster_index, &center, &radius);
		size_in_pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &center, radius);
		visibility_flags |= FLAG(_render_visible_section_has_subpart_visibilty_bit);

		render_visible_geometry_add_section(
			visibility_flags,
			NONE,
			cluster_index,
			NONE,
			0,
			NONE,
			0,
			NULL,
			region_cluster_index,
			UNSIGNED_CHAR_MAX,
			NULL,
			NONE,
			size_in_pixels,
			NONE,
			NONE,
			false,
			false,
			false,
			0.0f,
			0.0f,
			0.0f,
			0,
			global_origin3d,
			0.0f);
	}
}

void c_visibility_collection::create_render_visible_sections_from_instances()
{
	structure_bsp *structure_bsp = global_structure_bsp_get();

	for (long index = 0; index < m_instanced_geometries->get_count(); index++)
	{
		short instanced_geometry_index = m_instanced_geometries->get_item(index);
		structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, instanced_geometry_index, structure_instanced_geometry_instance);
		long visibility_flags = item_flags_to_section_visibility_flags(m_instanced_geometries->get_flags(index));
		match_assert(THIS_FILE, 1151, instance);
		real size_in_pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &instance->world_bounding_sphere_center, instance->world_bounding_sphere_radius);
		short region_cluster_memory_index = m_instanced_geometries->get_region_cluster_memory_index(index);

		if (instance->world_bounding_sphere_radius < 0.13f)
		{
			size_in_pixels *= 1.75f;
		}

		size_in_pixels *= render.split_screen_lod.object_screen_pixels_scale;

		if (!TEST_BIT(m_instanced_geometries->get_flags(index), _visible_item_fully_visible_bit))
		{
			visibility_flags |= FLAG(_render_visible_section_has_subpart_visibilty_bit);
		}
		else
		{
			visibility_flags |= FLAG(_render_visible_section_visible_bit);
		}

		visibility_flags |= FLAG(_render_visible_section_has_region_cluster_memory_bit);
		visibility_flags |= FLAG(_render_visible_section_instanced_geometry_bit);

		render_visible_geometry_add_section(
			visibility_flags,
			NONE,
			0,
			NONE,
			0,
			instanced_geometry_index,
			0,
			NULL,
			region_cluster_memory_index,
			1,
			&instance->world_transform,
			NONE,
			size_in_pixels,
			NONE,
			NONE,
			false,
			false,
			false,
			0.0f,
			0.0f,
			0.0f,
			0,
			&instance->world_bounding_sphere_center,
			instance->world_bounding_sphere_radius);
	}
}

void c_visibility_collection::create_render_visible_sections_from_objects(bool render_attached_objects)
{
	sort_prt_objects_to_front_of_the_list();

	bool first_person_shadow = false;
	long model_group_count = 0;

	for (long index = 0; index < m_objects->get_count(); index++)
	{
		bool first_person = create_render_visible_sections_from_object(index, first_person_shadow, &model_group_count, NONE, render_attached_objects);

		first_person_shadow = false;

		/* a light sees the first person object a second time, as the others see it */
		if (first_person && get_collection_type() == _visibility_collection_type_light)
		{
			first_person_shadow = true;
			index--;
		}
	}
}

bool c_visibility_collection::create_render_visible_sections_from_object(long index, bool first_person_shadow, long *next_model_group_index, long model_group_index, bool render_attached_objects)
{
	s_object_section_creation_data data;
	bool ignore_first_person = get_collection_type() == _visibility_collection_type_lightmap_shadow || first_person_shadow;

	data.object_index = m_objects->get_item(index);
	object_get_bounding_sphere(data.object_index, &data.object_center, &data.object_radius);
	data.screen_pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &data.object_center, data.object_radius);
	data.screen_pixels *= render.split_screen_lod.object_screen_pixels_scale;
	data.lod_distance = distance3d(&render.camera.position, &data.object_center);
	data.lod_distance *= render.camera.field_of_view_scale;
	{
		byte shadow_alpha;

		render_lod_new_compute_alpha_and_shadow_alpha(data.object_index, data.lod_distance, &data.model_alpha, &shadow_alpha);
	}
	data.item_section_flags = item_flags_to_section_visibility_flags(m_objects->get_flags(index));
	data.sky = TEST_BIT(m_objects->get_flags(index), _visible_item_sky_bit);
	data.zsort_key = 0.0f;
	data.model_group_allocated = false;
	data.next_model_group_index = next_model_group_index;
	data.model_group_index = model_group_index;
	data.effect_shader_index = NONE;
	data.effect_is_active_camouflage = false;
	data.active_camouflage_amount = 0.0f;
	data.effect_amount = 0.0f;
	data.unknown1A4 = 0;
	data.region_cluster_memory = NONE;

	if (!TEST_BIT(m_objects->get_flags(index), _visible_item_fully_visible_bit) && m_objects->get_region_cluster_memory_index(index) != NONE)
	{
		data.section_flags = FLAG(_render_visible_section_has_subpart_visibilty_bit);
		data.region_cluster_memory = m_objects->get_region_cluster_memory_index(index);
	}
	else
	{
		data.section_flags = FLAG(_render_visible_section_visible_bit);
	}

	render_lod_new_get_model_info(data.object_index, get_collection_type(), data.lod_distance, data.screen_pixels, &data.info, &data.object_center, ignore_first_person, data.sky);

	data.section_flags |= FLAG(_render_visible_section_has_region_cluster_memory_bit);
	data.section_flags |= FLAG(_render_visible_section_is_strip_bit);

	if (first_person_shadow)
	{
		data.info.first_person = false;
		SET_BIT(data.item_section_flags, _render_visible_section_lit_bit, false);
		SET_BIT(data.item_section_flags, _render_visible_section_shadow_casting_bit, true);
	}
	else if (data.info.first_person && get_collection_type() == _visibility_collection_type_light)
	{
		SET_BIT(data.item_section_flags, _render_visible_section_shadow_casting_bit, false);
	}

	if (data.model_alpha > 0)
	{
		if (!TEST_BIT(data.info.effect_flags, _render_object_effect_active_camouflage_bit) || get_collection_type() == _visibility_collection_type_camera)
		{
			create_render_visible_sections_for_attached_objects(&data, render_attached_objects, false, ignore_first_person);
		}
	}
	else
	{
		m_objects->set_flags(index, m_objects->get_flags(index) | FLAG(_visible_item_not_rendered_bit));
	}

	return data.info.first_person;
}

void c_visibility_collection::create_render_visible_sections_for_attached_objects(s_object_section_creation_data *data, bool render_attached_objects, bool effect_pass, bool ignore_first_person)
{
	match_assert(THIS_FILE, 1355, data);

	if (data->info.render_model_count > 0)
	{
		bool active_camouflage = false;

		if (!effect_pass)
		{
			if (TEST_BIT(data->info.effect_flags, _render_object_effect_hologram_bit))
			{
				real_vector3d camera_to_centroid;
				s_object_section_creation_data effect_data;

				vector_from_points3d(&m_sphere_center, &data->object_center, &camera_to_centroid);
				data->zsort_key = dot_product3d(&render.camera.forward, &camera_to_centroid);
				match_assert(THIS_FILE, 1371, valid_real(data->zsort_key));
				match_assert(THIS_FILE, 1372, valid_real_point3d(&data->object_center));

				active_camouflage = false;

				if (!data->model_group_allocated)
				{
					data->model_group_allocated = true;
					data->model_group_index = *data->next_model_group_index;
					*data->next_model_group_index = (*data->next_model_group_index)++;
					data->model_group_type = _model_group_type_hologram;
				}

				effect_data = *data;
				effect_data.item_section_flags = effect_data.section_flags;
				effect_data.section_flags = 0;
				effect_data.effect_shader_index = effect_data.info.effect_shader_indices[_render_object_effect_shader_hologram];
				effect_data.effect_amount = effect_data.info.effect_amounts[_render_object_effect_shader_hologram];
				create_render_visible_sections_for_attached_objects(&effect_data, true, true, ignore_first_person);
			}

			if (TEST_BIT(data->info.effect_flags, _render_object_effect_active_camouflage_bit))
			{
				real_vector3d camera_to_centroid;
				real zsort_key;
				s_object_section_creation_data effect_data;

				vector_from_points3d(&m_sphere_center, &data->object_center, &camera_to_centroid);
				zsort_key = dot_product3d(&render.camera.forward, &camera_to_centroid);
				match_assert(THIS_FILE, 1404, valid_real(data->zsort_key));
				match_assert(THIS_FILE, 1405, valid_real_point3d(&data->object_center));

				active_camouflage = true;

				if (!data->model_group_allocated)
				{
					data->model_group_allocated = true;
					data->model_group_index = *data->next_model_group_index;
					*data->next_model_group_index = (*data->next_model_group_index)++;
					data->model_group_type = _model_group_type_active_camouflage;
				}

				effect_data = *data;
				effect_data.item_section_flags = data->section_flags;
				effect_data.section_flags = 0;
				effect_data.effect_shader_index = effect_data.info.effect_shader_indices[_render_object_effect_shader_active_camouflage];
				effect_data.effect_is_active_camouflage = true;
				effect_data.active_camouflage_amount = effect_data.info.effect_amounts[_render_object_effect_shader_active_camouflage];
				effect_data.zsort_key = zsort_key;
				create_render_visible_sections_for_attached_objects(&effect_data, true, true, ignore_first_person);
			}

			if (TEST_BIT(data->info.effect_flags, _render_object_effect_shield_damage_bit))
			{
				s_object_section_creation_data effect_data = *data;

				match_assert(THIS_FILE, 1438, !(TEST_BIT(effect_data.info.effect_flags, _render_object_effect_prt_bit)));

				data->info.effect_flags &= ~FLAG(_render_object_effect_shield_damage_bit);
				SET_BIT(effect_data.item_section_flags, _render_visible_section_sort_as_transparent_bit, true);
				effect_data.effect_shader_index = effect_data.info.effect_shader_indices[_render_object_effect_shader_shield_damage];
				effect_data.effect_amount = effect_data.info.effect_amounts[_render_object_effect_shader_shield_damage];
				active_camouflage = TEST_BIT(data->info.effect_flags, _render_object_effect_active_camouflage_bit);
				create_render_visible_sections_for_attached_objects(&effect_data, false, true, ignore_first_person);
			}

			if (TEST_BIT(data->info.effect_flags, _render_object_effect_overshield_bit))
			{
				s_object_section_creation_data effect_data = *data;

				data->info.effect_flags &= ~FLAG(_render_object_effect_overshield_bit);
				SET_BIT(effect_data.item_section_flags, _render_visible_section_sort_as_transparent_bit, true);
				effect_data.effect_shader_index = effect_data.info.effect_shader_indices[_render_object_effect_shader_overshield];
				effect_data.effect_amount = effect_data.info.effect_amounts[_render_object_effect_shader_overshield];
				active_camouflage = TEST_BIT(data->info.effect_flags, _render_object_effect_active_camouflage_bit);
				create_render_visible_sections_for_attached_objects(&effect_data, false, true, ignore_first_person);
			}
		}

		if (!active_camouflage)
		{
			add_object_geometry_sections_to_be_rendered(data, !render_attached_objects);
		}
	}

	if (render_attached_objects && !data->info.first_person)
	{
		object_datum *object = object_get(data->object_index);
		s_object_section_creation_data child_data;
		long child_object_index = object->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			child_data = *data;
			child_data.object_index = child_object_index;

			if (child_data.model_group_type == _model_group_type_active_camouflage && object_is_multiplayer_weapon(child_object_index))
			{
				child_data.model_group_allocated = false;
				child_data.model_group_index = k_render_visible_section_model_group_none;
				child_data.model_group_type = NONE;
				child_data.effect_shader_index = NONE;
				child_data.effect_is_active_camouflage = false;
				child_data.active_camouflage_amount = 0.0f;
			}

			child_data.section_flags |= FLAG(_render_visible_section_visible_bit);
			child_data.section_flags &= ~FLAG(_render_visible_section_has_subpart_visibilty_bit);
			child_data.region_cluster_memory = NONE;

			render_lod_new_get_model_info(child_data.object_index, get_collection_type(), child_data.lod_distance, child_data.screen_pixels, &child_data.info, &child_data.object_center, ignore_first_person, child_data.sky);
			create_render_visible_sections_for_attached_objects(&child_data, true, effect_pass, ignore_first_person);

			object = object_get(child_object_index);
			child_object_index = object->object.next_object_index;
		}
	}
}

void c_visibility_collection::add_object_geometry_sections_to_be_rendered(s_object_section_creation_data *data, bool only_this_object)
{
	match_assert(THIS_FILE, 1532, data);
	match_assert(THIS_FILE, 1533, data->info.render_model_count>=0 && data->info.render_model_count<MAXIMUM_RENDER_MODELS_PER_OBJECT);

	s_object_section_creation_data temp_data;
	s_object_section_creation_data *source_data = data;

	for (long render_model_index_index = 0; render_model_index_index < data->info.render_model_count; render_model_index_index++)
	{
		data = source_data;

		if (render_model_index_index > 0 && only_this_object && data->info.render_info[render_model_index_index]->context != data->info.render_info[0]->context)
		{
			continue;
		}

		/* what is carried in multiplayer has to stay visible */
		if (data->model_group_type == _model_group_type_active_camouflage && object_is_multiplayer_weapon(data->info.render_info[render_model_index_index]->context))
		{
			temp_data = *data;
			temp_data.model_group_allocated = false;
			temp_data.model_group_index = k_render_visible_section_model_group_none;
			temp_data.model_group_type = NONE;
			temp_data.effect_shader_index = NONE;
			temp_data.effect_is_active_camouflage = false;
			temp_data.active_camouflage_amount = 0.0f;
			data = &temp_data;
		}

		long model_flags =
			(data->info.first_person_scale_hack[render_model_index_index] ? FLAG(_render_visible_section_first_person_scale_hack_bit) : 0) |
			(data->info.first_person ? FLAG(_render_visible_section_first_person_bit) : 0) |
			(TEST_BIT(data->info.effect_flags, _render_object_effect_prt_bit) ? FLAG(_render_visible_section_prt_bit) : 0) |
			(TEST_BIT(data->info.effect_flags, _render_object_effect_sort_as_transparent_bit) ? FLAG(_render_visible_section_sort_as_transparent_bit) : 0);
		long visibility_flags = data->item_section_flags | data->section_flags | model_flags;

		match_assert(THIS_FILE, 1567, data->info.first_person || !data->info.first_person_scale_hack[render_model_index_index]);
		match_assert(THIS_FILE, 1568, data->info.region_count[render_model_index_index]>=0 && data->info.region_count[render_model_index_index]<=MAXIMUM_REGIONS_PER_MODEL);

		for (long region_index = 0; region_index < data->info.region_count[render_model_index_index]; region_index++)
		{
			long section_index = data->info.region_section_indices[render_model_index_index][region_index] != UNSIGNED_CHAR_MAX ? data->info.region_section_indices[render_model_index_index][region_index] : NONE;
			bool model_group_merge_nothing = false;
			bool model_group_merge_everything = false;

			if (TEST_BIT(data->info.effect_flags, _render_object_effect_active_camouflage_bit))
			{
				model_group_merge_nothing = TEST_BIT(data->info.effect_flags, _render_object_effect_merge_nothing_bit);
				model_group_merge_everything = TEST_BIT(data->info.effect_flags, _render_object_effect_merge_everything_bit);
			}

			render_visible_geometry_add_section(
				visibility_flags,
				data->info.render_model_index[render_model_index_index],
				section_index,
				data->info.skinning_memory_index[render_model_index_index],
				data->info.skinning_matrix_count[render_model_index_index],
				data->info.lightmap_object_index,
				region_index,
				data->info.render_info[render_model_index_index],
				data->region_cluster_memory,
				data->model_alpha,
				NULL,
				data->effect_shader_index,
				data->screen_pixels,
				data->model_group_index,
				data->model_group_type,
				model_group_merge_nothing,
				model_group_merge_everything,
				data->effect_is_active_camouflage,
				data->active_camouflage_amount,
				data->effect_amount,
				data->zsort_key,
				data->info.region_zsort_offset_enums[render_model_index_index][region_index],
				&data->object_center,
				data->object_radius);
		}
	}
}

void c_visibility_collection::sort_prt_objects_to_front_of_the_list()
{
	long prt_object_count = 0;

	for (long index = 0; index < m_objects->get_count(); index++)
	{
		long object_index = m_objects->get_item(index);

		if (object_index != NONE)
		{
			object_datum *object = object_get(object_index);

			if (object && object->definition_index != NONE)
			{
				object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

				if (object_definition && object_definition->object.model.index != NONE)
				{
					s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

					if (model_definition && model_definition->render_model.index != NONE)
					{
						long render_model_index = model_definition->render_model.index;

						if (render_model_index != NONE)
						{
							render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);

							if (render_model->prt_info.count > 0)
							{
								if (index != prt_object_count)
								{
									m_objects->swap_item(index, prt_object_count);
								}

								prt_object_count++;
							}
						}
					}
				}
			}
		}
	}
}

void c_visibility_collection::deallocate_collection()
{
	delete m_clusters;
	m_clusters = NULL;
	delete m_lights;
	m_lights = NULL;
	delete m_objects;
	m_objects = NULL;
	delete m_instanced_geometries;
	m_instanced_geometries = NULL;
	delete[] m_intersections.m_traversal_intersection_storage;
	m_intersections.m_traversal_intersection_storage = NULL;
}

static bool object_is_multiplayer_weapon(long object_index)
{
	bool result = false;
	object_datum *object = object_get(object_index);

	if (object->object.object_identifier.get_type() == _object_type_weapon)
	{
		weapon_definition *weapon_def = weapon_definition_get(object->definition_index);
		match_assert(THIS_FILE, 1961, weapon_def);

		result = weapon_def->weapon.multiplayer_weapon_type != _weapon_multiplayer_type_none;
	}

	return result;
}

void visibility_collection_return_region_memory(void)
{
	match_assert(THIS_FILE, 109, g_region_memory_being_borrowed);

	g_region_memory_being_borrowed = false;
}

bool c_visibility_collection::get_cluster_visible(long index)
{
	match_assert(THIS_FILE, 215, index>=0 && index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	return BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 216, m_items.visible_cluster_bitvector), index);
}

void c_visibility_collection::intersect_light_region_with_camera_region(s_visibility_region *light_region, s_visibility_region *camera_region, s_visibility_projections_region_volume_intersections *intersections)
{
	match_assert(THIS_FILE, 434, light_region && camera_region && intersections);

	long light_cluster_remap_array_index = 0;
	long camera_cluster_remap_array_index = 0;
	bool any_volumes_intersect = false;

	while (light_cluster_remap_array_index < light_region->cluster_count && camera_cluster_remap_array_index < camera_region->cluster_count)
	{
		match_assert(THIS_FILE, 443, light_cluster_remap_array_index>=0 && light_cluster_remap_array_index<MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION);
		match_assert(THIS_FILE, 444, camera_cluster_remap_array_index>=0 && camera_cluster_remap_array_index<MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION);

		visibility_cluster const *light_visibility_cluster = visibility_region_get_cluster(light_region, light_region->cluster_remap_table[light_cluster_remap_array_index]);
		visibility_cluster const *camera_visibility_cluster = visibility_region_get_cluster(camera_region, camera_region->cluster_remap_table[camera_cluster_remap_array_index]);

		if (light_visibility_cluster->cluster_index < camera_visibility_cluster->cluster_index)
		{
			light_cluster_remap_array_index++;
		}
		else if (camera_visibility_cluster->cluster_index < light_visibility_cluster->cluster_index)
		{
			camera_cluster_remap_array_index++;
		}
		else
		{
			if (camera_visibility_cluster->volume_counts[0] > 0)
			{
				for (long projection_index = 0; projection_index < light_region->projection_count; projection_index++)
				{
					match_assert(THIS_FILE, 464, projection_index>=0 && projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

					if (light_visibility_cluster->volume_counts[projection_index] > 0)
					{
						any_volumes_intersect |= new_visibility_compute_volume_intersections(camera_region, light_region, camera_cluster_remap_array_index, light_cluster_remap_array_index, 0, projection_index, &m_intersections, m_maximums.k_collection_maximum_region_volume_intersections);
					}
				}
			}

			light_cluster_remap_array_index++;
			camera_cluster_remap_array_index++;
		}
	}
}

void c_visibility_collection::setup_pvs_region(visibility_projection const *useless_projection, long initial_cluster_reference)
{
	match_assert(THIS_FILE, 764, useless_projection);

	visibility_build_region_from_pvs(useless_projection, initial_cluster_reference, m_region);
}

void c_visibility_collection::region_cluster_bitvector_add_index(short array_index, short region_cluster_index)
{
	match_assert(THIS_FILE, 1657, array_index>=0 && array_index<k_maximum_region_memory_items);
	match_assert(THIS_FILE, 1658, region_cluster_index>=0 && region_cluster_index<MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION);

	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1660, &m_items.visibility_region_cluster_memory[array_index][0]), region_cluster_index, true);
}

unsigned long *c_visibility_collection::render_visible_geometry_region_cluster_bitvector_get(short array_index)
{
	match_assert(THIS_FILE, 1666, array_index>=0 && array_index<m_items.visiblity_region_cluster_memory_count && array_index<k_maximum_region_memory_items);

	return m_items.visibility_region_cluster_memory[array_index];
}

long c_visibility_collection::region_cluster_memory_new(short region_cluster_index)
{
	long array_index = m_items.visiblity_region_cluster_memory_count++;

	if (array_index >= 0 && array_index < k_maximum_region_memory_items)
	{
		m_items.visibility_region_cluster_memory[array_index][0] =
			m_items.visibility_region_cluster_memory[array_index][1] =
			m_items.visibility_region_cluster_memory[array_index][2] =
			m_items.visibility_region_cluster_memory[array_index][3] = 0;
		region_cluster_bitvector_add_index(array_index, region_cluster_index);
	}
	else
	{
		static bool warned = false;

		if (!warned)
		{
			error(_error_silent, "overflowed render visible geometry region cluster array memory");
			warned = true;
		}
		m_items.visiblity_region_cluster_memory_count = k_maximum_region_memory_items;
		array_index = 0;
	}

	match_assert(THIS_FILE, 1701, array_index>=0 && array_index<k_maximum_region_memory_items);

	return array_index;
}

void c_visibility_collection::allocate_collection(collection_maximums *maximums, s_visibility_region *region)
{
	m_region = region;
	m_maximums = *maximums;

	match_assert(THIS_FILE, 1914, m_maximums.k_collection_maximum_clusters>=0 && m_maximums.k_collection_maximum_clusters<=CHAR_MAX+1);

	m_clusters = new c_index_collection(m_maximums.k_collection_maximum_clusters);
	m_objects = new c_index_collection(m_maximums.k_collection_maximum_objects);
	m_instanced_geometries = new c_index_collection(m_maximums.k_collection_maximum_geometry_instances);
	m_lights = NULL;
	if (m_maximums.k_collection_maximum_lights)
	{
		m_lights = new c_index_collection(m_maximums.k_collection_maximum_lights);
	}

	m_items.visible_subpart_bitvector_count = 0;
	m_items.visiblity_region_cluster_memory_count = 0;
	m_reusable = false;
	m_valid = false;

	m_intersections.m_traversal_intersection_storage = NULL;
	if (m_maximums.k_collection_maximum_region_volume_intersections)
	{
		m_intersections.m_traversal_intersection_storage = new visibility_volume_intersection[m_maximums.k_collection_maximum_region_volume_intersections];
	}
}




bool visibility_collection_is_available(void)
{
	return !g_region_memory_being_borrowed;
}

__declspec(noinline) bool new_visibility_compute_volume_intersections(s_visibility_region *region_one, s_visibility_region *region_two, long region_one_visibility_cluster_index, long region_two_visibility_cluster_index, long region_one_projection_index, long region_two_projection_index, s_visibility_projections_region_volume_intersections *projections_intersection, long k_maximum_region_volume_intersections)
{
	visibility_cluster const *region_one_visibility_cluster = visibility_region_get_cluster(region_one, region_one->cluster_remap_table[region_one_visibility_cluster_index]);
	visibility_cluster const *region_two_visibility_cluster = visibility_region_get_cluster(region_two, region_two->cluster_remap_table[region_two_visibility_cluster_index]);
	bool any_volumes_intersect = false;

	match_assert(THIS_FILE, 373, region_one_projection_index>=0 && region_one_projection_index<region_one->projection_count && region_one_projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);
	match_assert(THIS_FILE, 374, region_two_projection_index>=0 && region_two_projection_index<region_two->projection_count && region_two_projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

	for (long region_two_volume_index = 0; region_two_volume_index < region_two_visibility_cluster->volume_counts[region_two_projection_index]; region_two_volume_index++)
	{
		visibility_volume const *region_two_volume = visibility_region_get_cluster_volume(region_two, region_two_visibility_cluster, region_two_projection_index, region_two_volume_index);

		for (long region_one_volume_index = 0; region_one_volume_index < region_one_visibility_cluster->volume_counts[region_one_projection_index]; region_one_volume_index++)
		{
			visibility_volume const *region_one_volume = visibility_region_get_cluster_volume(region_one, region_one_visibility_cluster, 0, region_one_volume_index);

			if (projections_intersection->m_intersection_count < k_maximum_region_volume_intersections)
			{
				match_assert(THIS_FILE, 386, projections_intersection->m_intersection_count>=0);

				visibility_volume_intersection *intersection = &projections_intersection->m_traversal_intersection_storage[projections_intersection->m_intersection_count];

				match_assert(THIS_FILE, 390, region_two_volume->projection_index>= 0 && region_two_volume->projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

				bool volumes_intersect = visibility_volumes_intersect(&region_two->projections[region_two_volume->projection_index], region_two_volume, &region_one->projections[region_one_volume->projection_index], region_one_volume, intersection, false);

				if (volumes_intersect)
				{
					long intersection_index = projections_intersection->m_intersection_count++;

					match_assert(THIS_FILE, 402, region_two_projection_index>= 0 && region_two_projection_index<MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION);

					intersection->light_volume_index = region_two_visibility_cluster->first_volume_indices[region_two_projection_index] + region_two_volume_index;
					intersection->light_projection_index = region_two_projection_index;

					if (projections_intersection->m_first_intersection_indices[region_two_projection_index] == NONE)
					{
						projections_intersection->m_first_intersection_indices[region_two_projection_index] = intersection_index;
					}

					projections_intersection->m_intersection_counts[region_two_projection_index]++;

					any_volumes_intersect = true;
				}
			}
			else
			{
				match_vwarn(THIS_FILE, 418, false, "exceeded MAXIMUM_INTERSECTIONS_PER_VISIBILITY_REGION");

				return false;
			}
		}
	}

	return any_volumes_intersect;
}
