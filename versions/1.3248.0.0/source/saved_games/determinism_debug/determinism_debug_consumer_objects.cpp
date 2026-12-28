#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_manager.h"
#include "memory/static_arrays.h"
#include "models/models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_objects.h"
#include "saved_games/determinism_debug/determinism_debug_log.h"
#include "cache/cache_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_animation.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* the C library's own functions, not those of cseries */
#undef memcmp
#undef memcpy
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\determinism_debug\\determinism_debug_consumer_objects.cpp"

/* The warning of a report in compare_items. Every report mentions one more string that the compiler drops: with one for each (22 stand in front of the speech) the order
   of base and index in the loop over the speech is the original's, without it is not. What the string said is not known; a third line of the report, switched off, is our guess. */
#define report_warning(line, string) \
	do \
	{ \
		if (false) \
		{ \
			display_assert(string " (" #line ")", THIS_FILE, line, false); \
		} \
		match_vwarn(THIS_FILE, line, false, string); \
	} while (0)

enum
{
	k_maximum_determinism_item_size = 0x7800
};

/* ---------- types */

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_mcc_profile_section_scoped
{
public:
	c_mcc_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_mcc_profile_section_scoped()
	{
		profile_exit();
	}
};

/* What get_item writes: the header of the object, its datum, then the blocks that belong to it. */

struct s_determinism_havok_component
{
	long heap_memory_usage[4];
	long unknown10;
	short shape_index;
	short unknown16;
	bool has_dynamic_rigid_bodies;
	bool has_dynamic_object_position_controlling_rigid_body;
	bool is_connected_to_world;
	bool records_contact_points;
	bool flag17;
	bool flag7;
	bool flag8;
	bool flag10;
	bool flag9;
	bool flag11;
	bool flag14;
	bool flag20;
	long rigid_body_count;
	long maximum_rigid_body_size;
	long body_in_phantom_count;
	long contact_point_count;
	long constraint_count;
};
static_assert(sizeof(s_determinism_havok_component) == 0x38, "s_determinism_havok_component");

struct s_determinism_rigid_body
{
	byte data[0x1B8];
};

struct s_determinism_body_in_phantom
{
	long data[3];
};

struct s_determinism_contact_point
{
	byte data[0x4C];
};

struct s_determinism_constraint
{
	byte data[0x24];
};

struct s_determinism_node_orientations
{
	real_orientation root_orientation;
	unsigned long checksum;
};
static_assert(sizeof(s_determinism_node_orientations) == 0x24, "s_determinism_node_orientations");

struct s_determinism_node_matrices
{
	real_matrix4x3 root_matrix;
	unsigned long checksum;
};
static_assert(sizeof(s_determinism_node_matrices) == 0x38, "s_determinism_node_matrices");

/* ---------- prototypes */

void *determinism_debug_manager_get_item_buffer(void);
long determinism_debug_manager_get_item_buffer_size(void);

long determinism_debug_get_object_data(long object_index, void *data_out, long max_size);
void determinism_debug_describe_objects_size_mismatch(s_determinism_log_item const *item_1, s_determinism_log_item const *item_2);

/* no other function in this file uses these yet */
template void c_static_flags<k_max_nodes_per_animation>::copy(c_static_flags<k_max_nodes_per_animation> const *vector_a);
template void c_static_flags<k_max_nodes_per_animation>::invert_bits();
template void c_static_flags<k_max_nodes_per_animation>::keep_range(long count);
template bool c_static_flags<k_max_nodes_per_animation>::is_clear() const;

/* ---------- globals */

c_game_state_consumer_objects g_objects_consumer;

/* ---------- code */

/* no other function in this file uses these yet */
template void c_static_flags<k_max_nodes_per_animation>::copy(c_static_flags<k_max_nodes_per_animation> const *vector_a);
template void c_static_flags<k_max_nodes_per_animation>::invert_bits();
template void c_static_flags<k_max_nodes_per_animation>::keep_range(long count);
template bool c_static_flags<k_max_nodes_per_animation>::is_clear() const;

unsigned long c_game_state_consumer_objects::checksum_object(unsigned long initial_checksum, long object_index)
{
	long max_size = determinism_debug_manager_get_item_buffer_size();
	void *data = determinism_debug_manager_get_item_buffer();
	long size = determinism_debug_get_object_data(object_index, data, max_size);

	return checksum_buffer(initial_checksum, data, size);
}

void determinism_debug_describe_objects_size_mismatch(s_determinism_log_item const *item_1, s_determinism_log_item const *item_2)
{
	/* the object as it is now, for the debugger */
	byte current_data[k_maximum_determinism_item_size];

	datum_get(object_header_data, item_1->index);
	determinism_debug_get_object_data(item_1->index, current_data, sizeof(current_data));

	g_objects_consumer.compare_items(item_1->index, item_1->size, item_1 + 1, item_2->index, item_2->size, item_2 + 1);
}

unsigned long c_game_state_consumer_objects::checksum(unsigned long initial_checksum, long index, void *game_state_base_address)
{
	long max_size = determinism_debug_manager_get_item_buffer_size();
	void *data = determinism_debug_manager_get_item_buffer();
	long size = determinism_debug_get_object_data(index, data, max_size);

	return checksum_buffer(initial_checksum, data, size);
}

long c_game_state_consumer_objects::get_item_size(void *iterator)
{
	match_assert(THIS_FILE, 828, iterator);

	return object_type_get_datum_size((e_object_type)get_iterator(iterator)->m_datum->type);
}

void c_game_state_consumer_objects::describe(void *iterator, c_static_string<128> *description_out)
{
	match_assert(THIS_FILE, 844, iterator);
	match_assert(THIS_FILE, 845, description_out);

	description_out->set(object_describe(get_iterator(iterator)->get_index()));
}

void c_game_state_consumer_objects::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	c_mcc_profile_section_scoped profile_scope(L"objects_get_det_item_data");

	match_assert(THIS_FILE, 874, index != NONE);
	match_assert(THIS_FILE, 875, game_state_base_address);
	match_assert(THIS_FILE, 876, data_out);
	match_assert(THIS_FILE, 877, size_out);

	*size_out = determinism_debug_get_object_data(index, data_out, max_size);
}

bool c_game_state_consumer_objects::compare_items(long item_1_index, long item_1_size, void const *item_1_data, long item_2_index, long item_2_size, void const *item_2_data)
{
	object_header_datum const *item_header_2 = (object_header_datum const *)item_2_data;
	object_header_datum const *item_header_1 = (object_header_datum const *)item_1_data;

	match_assert(THIS_FILE, 899, item_1_index != NONE);
	match_assert(THIS_FILE, 900, item_1_size > 0);
	match_assert(THIS_FILE, 901, item_1_data);
	match_assert(THIS_FILE, 902, item_2_index != NONE);
	match_assert(THIS_FILE, 903, item_2_size > 0);
	match_assert(THIS_FILE, 904, item_2_data);
	match_assert(THIS_FILE, 905, item_1_size == item_2_size);

	bool equal = memcmp(item_1_data, item_2_data, item_1_size) == 0;

	if (!equal)
	{
		static object_header_datum const *header_1 = (object_header_datum const *)item_1_data;
		static object_header_datum const *header_2 = (object_header_datum const *)item_2_data;

		if (header_1->type != header_2->type)
		{
			determinism_log_printf(_determinism_log_failure, "object header compare: types differ [%d != %d]", header_1->type, header_2->type);
			report_warning(947, "object header compare: types differ");
			goto done;
		}

		for (long offset = 0; offset < sizeof(object_header_datum); offset++)
		{
			if (((byte const *)item_header_1)[offset] != ((byte const *)item_header_2)[offset])
			{
				determinism_log_printf(_determinism_log_failure, "object header compare: byte index %d address %p", offset, &((byte const *)item_header_1)[offset]);
				report_warning(958, "object header compare: offset");
				goto done;
			}
		}

		item_1_data = (byte const *)item_1_data + sizeof(object_header_datum);
		item_2_data = (byte const *)item_2_data + sizeof(object_header_datum);

		object_datum const *object_2 = (object_datum const *)item_2_data;
		object_datum const *object_1 = (object_datum const *)item_1_data;
		long compared_size = sizeof(object_header_datum);
		long type_1 = object_1->object.object_identifier.get_type();
		long type_2 = object_2->object.object_identifier.get_type();

		if (type_1 != type_2)
		{
			determinism_log_printf(_determinism_log_failure, "object compare: object types differ [%d != %d]", type_1, type_2);
			report_warning(978, "object compare: object types differ");
			goto done;
		}

		long datum_size = object_type_get_datum_size((e_object_type)type_1);
		static object_datum const *object_datum_1 = object_1;
		static object_datum const *object_datum_2 = object_2;

		for (long offset = 0; offset < datum_size; offset++)
		{
			if (((byte const *)object_1)[offset] != ((byte const *)object_2)[offset])
			{
				determinism_log_printf(_determinism_log_failure, "object (type %d) compare: byte index %d address %p", type_1, offset, &((byte const *)object_1)[offset]);
				report_warning(997, "object compare: offset");
			}
		}

		if (type_1 == _object_type_biped)
		{
			match_assert(THIS_FILE, 1002, sizeof(biped_datum) == datum_size);
		}

		compared_size = sizeof(object_header_datum) + datum_size;
		item_1_data = (byte const *)item_1_data + (size_t)datum_size;
		item_2_data = (byte const *)item_2_data + (size_t)datum_size;

		if (object_1->object.animation_manager.size > 0)
		{
			c_animation_manager const *manager_1 = (c_animation_manager const *)item_1_data;
			c_animation_manager const *manager_2 = (c_animation_manager const *)item_2_data;

			for (long offset = 0; offset < sizeof(c_animation_manager); offset++)
			{
				if (((byte const *)manager_1)[offset] != ((byte const *)manager_2)[offset])
				{
					determinism_log_printf(_determinism_log_failure, "object animation managers differ: byte index %d address %p", offset, &((byte const *)manager_1)[offset]);
					report_warning(1021, "object animation managers differ: offset");
				}
			}

			compared_size += sizeof(c_animation_manager);
			item_1_data = (byte const *)item_1_data + sizeof(c_animation_manager);
			item_2_data = (byte const *)item_2_data + sizeof(c_animation_manager);
		}

		if (object_1->object.damage_sections.size > 0)
		{
			byte const *sections_1 = (byte const *)item_1_data;
			byte const *sections_2 = (byte const *)item_2_data;

			for (long offset = 0; offset < object_1->object.damage_sections.size; offset++)
			{
				if (sections_1[offset] != sections_2[offset])
				{
					determinism_log_printf(_determinism_log_failure, "object damage sections differ: byte index %d address %p", offset, &sections_1[offset]);
					report_warning(1041, "object damage sections differ: offset");
				}
			}

			compared_size += object_1->object.damage_sections.size;
			item_1_data = (byte const *)item_1_data + object_1->object.damage_sections.size;
			item_2_data = (byte const *)item_2_data + object_2->object.damage_sections.size;
		}

		if (object_1->object.region_information.size > 0)
		{
			long const *region_count_1 = (long const *)item_1_data;
			long const *region_count_2 = (long const *)item_2_data;

			if (*region_count_1 != *region_count_2)
			{
				determinism_log_printf(_determinism_log_failure, "object region count differ: %d != %d", *region_count_1, *region_count_2);
				report_warning(1061, "object region count differ: offset");
			}

			compared_size += sizeof(long);
			item_1_data = (byte const *)item_1_data + sizeof(long);
			item_2_data = (byte const *)item_2_data + sizeof(long);

			char const *permutation_indices_1 = (char const *)item_1_data;
			char const *permutation_indices_2 = (char const *)item_2_data;

			for (long region_index = 0; region_index < *region_count_1; region_index++)
			{
				if (permutation_indices_1[region_index] != permutation_indices_2[region_index])
				{
					determinism_log_printf(_determinism_log_failure, "object region permutation index %d differs: %d != %d", region_index, permutation_indices_1[region_index], permutation_indices_2[region_index]);
					report_warning(1079, "object region permutation indices: offset");
				}
			}

			unsigned long permutation_indices_size = (*region_count_1 + 3) & ~3;

			compared_size += permutation_indices_size;
			item_1_data = (byte const *)item_1_data + permutation_indices_size;
			item_2_data = (byte const *)item_2_data + permutation_indices_size;

			for (long region_index = 0; region_index < *region_count_1; region_index++)
			{
				if (memcmp(item_1_data, item_2_data, sizeof(object_region_information)))
				{
					determinism_log_printf(_determinism_log_failure, "object region information index %d differs", region_index);
					report_warning(1099, "object region information: offset");
				}

				compared_size += sizeof(object_region_information);
				item_1_data = (byte const *)item_1_data + sizeof(object_region_information);
				item_2_data = (byte const *)item_2_data + sizeof(object_region_information);
			}
		}

		if (object_1->object.havok_component_index != NONE)
		{
			s_determinism_havok_component const *havok_component_1 = (s_determinism_havok_component const *)item_1_data;
			s_determinism_havok_component const *havok_component_2 = (s_determinism_havok_component const *)item_2_data;

			for (long offset = 0; offset < sizeof(s_determinism_havok_component); offset++)
			{
				if (((byte const *)havok_component_1)[offset] != ((byte const *)havok_component_2)[offset])
				{
					determinism_log_printf(_determinism_log_failure, "object havok component data differ: byte index %d address %p", offset, &((byte const *)havok_component_1)[offset]);
					report_warning(1119, "object havok component data differ");
				}
			}

			compared_size += sizeof(s_determinism_havok_component);
			item_1_data = (byte const *)item_1_data + sizeof(s_determinism_havok_component);
			item_2_data = (byte const *)item_2_data + sizeof(s_determinism_havok_component);

			for (long rigid_body_index = 0; rigid_body_index < havok_component_1->rigid_body_count; rigid_body_index++)
			{
				static s_determinism_rigid_body const *rigid_body_1;
				static s_determinism_rigid_body const *rigid_body_2;

				rigid_body_1 = (s_determinism_rigid_body const *)item_1_data;
				rigid_body_2 = (s_determinism_rigid_body const *)item_2_data;

				for (long offset = 0; offset < sizeof(s_determinism_rigid_body); offset++)
				{
					if (((byte const *)rigid_body_1)[offset] != ((byte const *)rigid_body_2)[offset])
					{
						determinism_log_printf(_determinism_log_failure, "object havok component data differ (rigid body %d): byte index %d address %p", rigid_body_index, offset, &((byte const *)rigid_body_1)[offset]);
						report_warning(1138, "object havok component data differ (rigid body)");
					}
				}

				compared_size += sizeof(s_determinism_rigid_body);
				item_1_data = (byte const *)item_1_data + sizeof(s_determinism_rigid_body);
				item_2_data = (byte const *)item_2_data + sizeof(s_determinism_rigid_body);
			}

			for (long body_index = 0; body_index < havok_component_1->body_in_phantom_count; body_index++)
			{
				s_determinism_body_in_phantom const *body_in_phantom_1 = (s_determinism_body_in_phantom const *)item_1_data;
				s_determinism_body_in_phantom const *body_in_phantom_2 = (s_determinism_body_in_phantom const *)item_2_data;

				for (long offset = 0; offset < sizeof(s_determinism_body_in_phantom); offset++)
				{
					if (((byte const *)body_in_phantom_1)[offset] != ((byte const *)body_in_phantom_2)[offset])
					{
						determinism_log_printf(_determinism_log_failure, "object havok component data differ (body in phantom %d): byte index %d address %p", body_index, offset, &((byte const *)body_in_phantom_1)[offset]);
						report_warning(1158, "object havok component data differ (body in phantom)");
					}
				}

				compared_size += sizeof(s_determinism_body_in_phantom);
				item_1_data = (byte const *)item_1_data + sizeof(s_determinism_body_in_phantom);
				item_2_data = (byte const *)item_2_data + sizeof(s_determinism_body_in_phantom);
			}

			for (long contact_point_index = 0; contact_point_index < havok_component_1->contact_point_count; contact_point_index++)
			{
				s_determinism_contact_point const *contact_point_1 = (s_determinism_contact_point const *)item_1_data;
				s_determinism_contact_point const *contact_point_2 = (s_determinism_contact_point const *)item_2_data;

				for (long offset = 0; offset < sizeof(s_determinism_contact_point); offset++)
				{
					if (((byte const *)contact_point_1)[offset] != ((byte const *)contact_point_2)[offset])
					{
						determinism_log_printf(_determinism_log_failure, "havok_component_index=%d; object havok component data differ (contact points %d): byte index %d address %p", object_1->object.havok_component_index, contact_point_index, offset, &((byte const *)contact_point_2)[offset]);
						report_warning(1180, "object havok component data differ (contact point)");
					}
				}

				compared_size += sizeof(s_determinism_contact_point);
				item_1_data = (byte const *)item_1_data + sizeof(s_determinism_contact_point);
				item_2_data = (byte const *)item_2_data + sizeof(s_determinism_contact_point);
			}

			for (long constraint_index = 0; constraint_index < havok_component_1->constraint_count; constraint_index++)
			{
				s_determinism_constraint const *constraint_1 = (s_determinism_constraint const *)item_1_data;
				s_determinism_constraint const *constraint_2 = (s_determinism_constraint const *)item_2_data;

				for (long offset = 0; offset < sizeof(s_determinism_constraint); offset++)
				{
					if (((byte const *)constraint_1)[offset] != ((byte const *)constraint_2)[offset])
					{
						determinism_log_printf(_determinism_log_failure, "object havok component data differ (constraint %d): byte index %d address %p", constraint_index, offset, &((byte const *)constraint_1)[offset]);
						report_warning(1200, "object havok component data differ (constraint)");
					}
				}

				compared_size += sizeof(s_determinism_constraint);
				item_1_data = (byte const *)item_1_data + sizeof(s_determinism_constraint);
				item_2_data = (byte const *)item_2_data + sizeof(s_determinism_constraint);
			}
		}

		if (object_1->object.original_node_orientations.size > 0)
		{
			real_orientation const *root_1 = (real_orientation const *)item_1_data;
			real_orientation const *root_2 = (real_orientation const *)item_2_data;

			if (memcmp(root_1, root_2, sizeof(real_orientation)))
			{
				determinism_log_printf(_determinism_log_failure, "object root original node orientation differs");
				report_warning(1294, "object root original node orientation differs");
			}

			compared_size += sizeof(real_orientation);
			item_1_data = (byte const *)item_1_data + sizeof(real_orientation);
			item_2_data = (byte const *)item_2_data + sizeof(real_orientation);

			unsigned long checksum_1 = *(unsigned long const *)item_1_data;
			unsigned long checksum_2 = *(unsigned long const *)item_2_data;

			if (checksum_1 != checksum_2)
			{
				determinism_log_printf(_determinism_log_failure, "original node matrices crc differs");
				report_warning(1307, "original node matrices crc differs");
			}

			compared_size += sizeof(unsigned long);
			item_1_data = (byte const *)item_1_data + sizeof(unsigned long);
			item_2_data = (byte const *)item_2_data + sizeof(unsigned long);
		}

		if (object_1->object.node_orientations.size > 0)
		{
			real_orientation const *root_1 = (real_orientation const *)item_1_data;
			real_orientation const *root_2 = (real_orientation const *)item_2_data;

			if (memcmp(root_1, root_2, sizeof(real_orientation)))
			{
				determinism_log_printf(_determinism_log_failure, "object root node orientation differs");
				report_warning(1323, "object root node orientation differs");
			}

			compared_size += sizeof(real_orientation);
			item_1_data = (byte const *)item_1_data + sizeof(real_orientation);
			item_2_data = (byte const *)item_2_data + sizeof(real_orientation);

			unsigned long checksum_1 = *(unsigned long const *)item_1_data;
			unsigned long checksum_2 = *(unsigned long const *)item_2_data;

			if (checksum_1 != checksum_2)
			{
				determinism_log_printf(_determinism_log_failure, "object node orientations crc differs");
				report_warning(1336, "object node orientations crc differs");
			}

			compared_size += sizeof(unsigned long);
			item_1_data = (byte const *)item_1_data + sizeof(unsigned long);
			item_2_data = (byte const *)item_2_data + sizeof(unsigned long);
		}

		if (object_1->object.node_matrices.size > 0)
		{
			real_matrix4x3 const *root_1 = (real_matrix4x3 const *)item_1_data;
			real_matrix4x3 const *root_2 = (real_matrix4x3 const *)item_2_data;

			if (memcmp(root_1, root_2, sizeof(real_matrix4x3)))
			{
				determinism_log_printf(_determinism_log_failure, "object root node matrix differs");
				report_warning(1352, "object root node matrix differs");
			}

			compared_size += sizeof(real_matrix4x3);
			item_1_data = (byte const *)item_1_data + sizeof(real_matrix4x3);
			item_2_data = (byte const *)item_2_data + sizeof(real_matrix4x3);

			unsigned long checksum_1 = *(unsigned long const *)item_1_data;
			unsigned long checksum_2 = *(unsigned long const *)item_2_data;

			if (checksum_1 != checksum_2)
			{
				determinism_log_printf(_determinism_log_failure, "object node matrices crc differs");
				report_warning(1365, "object node matrices crc differs");
			}

			compared_size += sizeof(unsigned long);
			item_1_data = (byte const *)item_1_data + sizeof(unsigned long);
			item_2_data = (byte const *)item_2_data + sizeof(unsigned long);
		}

		if (type_1 == _object_type_biped || type_1 == _object_type_vehicle)
		{
			unit_datum const *unit_1 = (unit_datum const *)object_1;

			if (unit_1->unit.action_storage.size > 0)
			{
				byte const *action_1 = (byte const *)item_1_data;
				byte const *action_2 = (byte const *)item_2_data;
				long offset = 0;
				byte const *byte_1 = action_1;
				byte const *byte_2 = action_2;

				for (; offset < unit_1->unit.action_storage.size; offset++, byte_1++, byte_2++)
				{
					byte value_2 = *byte_2;
					byte value_1 = *byte_1;

					if (value_1 != value_2)
					{
						determinism_log_printf(_determinism_log_failure, "mover action states differ: byte index %d address %p", offset, &action_1[offset]);
						report_warning(1388, "mover action states differ: offset");
					}
				}

				compared_size += unit_1->unit.action_storage.size;
				item_1_data = (byte const *)item_1_data + unit_1->unit.action_storage.size;
				item_2_data = (byte const *)item_2_data + unit_1->unit.action_storage.size;
			}
		}

		if (type_1 == _object_type_biped || type_1 == _object_type_vehicle)
		{
			unit_datum const *unit_1 = (unit_datum const *)object_1;

			if (unit_1->unit.animation_storage.size > 0)
			{
				static s_unit_animation const *animation_1 = (s_unit_animation const *)item_1_data;
				static s_unit_animation const *animation_2 = (s_unit_animation const *)item_2_data;

				animation_1 = (s_unit_animation const *)item_1_data;
				animation_2 = (s_unit_animation const *)item_2_data;

				char const *name = tag_get_name(object_header_get_datum((object_header_datum const *)datum_get(object_header_data, item_1_index))->definition_index);
				unit_datum *unit = unit_get(item_1_index);

				match_assert(THIS_FILE, 1421, unit);

				s_unit_animation const *current_animation = (s_unit_animation const *)object_header_block_get(item_1_index, &unit->unit.animation_storage);

				for (long offset = 0; offset < sizeof(s_unit_animation); offset++)
				{
					if (((byte const *)animation_1)[offset] != ((byte const *)animation_2)[offset])
					{
						determinism_log_printf(_determinism_log_failure, "unit animations differ: byte index %d address %p", offset, &((byte const *)animation_1)[offset]);
						report_warning(1432, "unit animations differ: offset");
					}
				}

				compared_size += sizeof(s_unit_animation);
				item_1_data = (byte const *)item_1_data + sizeof(s_unit_animation);
				item_2_data = (byte const *)item_2_data + sizeof(s_unit_animation);
			}

			if (unit_1->unit.speech_storage.size > 0)
			{
				static s_unit_speech const *speech_1 = (s_unit_speech const *)item_1_data;
				static s_unit_speech const *speech_2 = (s_unit_speech const *)item_2_data;

				speech_1 = (s_unit_speech const *)item_1_data;
				speech_2 = (s_unit_speech const *)item_2_data;

				for (long offset = 0; offset < sizeof(s_unit_speech); offset++)
				{
					if (((byte const *)speech_1)[offset] != ((byte const *)speech_2)[offset])
					{
						determinism_log_printf(_determinism_log_failure, "unit speech differ: byte index %d address %p", offset, &((byte const *)speech_1)[offset]);
						report_warning(1454, "unit speech differ: offset");
					}
				}

				compared_size += sizeof(s_unit_speech);
				item_1_data = (byte const *)item_1_data + sizeof(s_unit_speech);
				item_2_data = (byte const *)item_2_data + sizeof(s_unit_speech);
			}
		}

		if (compared_size != item_1_size)
		{
			determinism_log_printf(_determinism_log_failure, "object compare: mismatch compared byte count, looks like a bug");
			report_warning(1487, "object compare: mismatch compared byte count, looks like a bug");
		}
	}

done:
	return equal;
}
