#ifndef __TAG_GROUPS_H__
#define __TAG_GROUPS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/data.h"

/* ---------- constants */

enum
{
	_field_string = 0,
	_field_char_integer,
	_field_short_integer,
	_field_long_integer,
	_field_angle,
	_field_tag,
	_field_enum,
	_field_flags,
	_field_word_flags,
	_field_byte_flags,
	_field_point2d,
	_field_rectangle2d,
	_field_rgb_pixel32,
	_field_argb_pixel32,
	_field_real,
	_field_real_fraction,
	_field_real_point2d,
	_field_real_point3d,
	_field_real_vector2d,
	_field_real_vector3d,
	_field_real_quaternion,
	_field_real_euler_angles2d,
	_field_real_euler_angles3d,
	_field_real_plane2d,
	_field_real_plane3d,
	_field_real_rgb_color,
	_field_real_argb_color,
	_field_real_hsv_color,
	_field_real_ahsv_color,
	_field_short_integer_bounds,
	_field_angle_bounds,
	_field_real_bounds,
	_field_real_fraction_bounds,
	_field_tag_reference,
	_field_block,
	_field_short_block_index,
	_field_long_block_index,
	_field_data,
	_field_start_array,
	_field_end_array,
	_field_pad,
	_field_skip,
	_field_explanation,
	_field_custom,
	_field_terminator,
	NUMBER_OF_TAG_FIELD_TYPES
};

enum
{
	MAXIMUM_CHILDREN_PER_TAG = 16
};

/* ---------- types */

struct tag_field
{
	short type;

	/* name:units#description, with ^ for the name of the element and * for a field that is only shown */
	char *name;
	void *definition;
};

struct enum_definition
{
	short count;
	char **strings;
	union real_rgb_color *colors;
};

struct flags_definition
{
	short count;
	char **strings;
};

struct tag_reference_definition
{
	unsigned long flags;
	tag group_tag;
	tag *group_tags;
};

struct tag_data_definition
{
	char *name;
	unsigned long flags;
	long maximum_size;
	void (*byte_swap_data)(void *block_element, void *address, long size);
};

struct tag_block;

struct tag_block_definition
{
	char *name;
	unsigned long flags;
	long maximum_element_count;
	long element_size;
	void *default_element;
	struct tag_field *fields;
	void (*byte_swap_block)(void *element);
	boolean (*postprocess_block)(void *element, boolean for_editing);
	char *(*format_block)(long tag_index, struct tag_block *block, long element_index, char *string);
	void (*delete_block)(struct tag_block *block, long element_index);
	long *byte_swap_codes;
};

struct tag_group
{
	char *name;
	unsigned long flags;
	tag group_tag;
	tag parent_group_tag;
	short version;
	void (*postprocess_tag)(long tag_index, boolean for_editing);
	struct tag_block_definition *header_block_definition;
	tag child_group_tags[MAXIMUM_CHILDREN_PER_TAG];
	short child_count;
};

struct tag_block
{
	long count;
	void *address;
	struct tag_block_definition *definition;
};

struct tag_data
{
	long size;
	unsigned long flags;
	long file_offset;
	void *address;
	struct tag_data_definition *definition;
};

struct tag_reference
{
	tag group_tag;
	char *name;
	long name_length;
	long index;
};

struct tag_iterator
{
	struct data_iterator iterator;
	tag group_tag;
};

/* ---------- prototypes */

void tag_groups_initialize(void);
void tag_groups_dispose(void);

long tag_load(tag group_tag, char const *name, unsigned long flags);
void tag_unload(long tag_index);
long tag_loaded(tag group_tag, char const *name);
#ifdef DEBUG
void *tag_get(tag group_tag, long tag_index);
#endif
char *tag_get_name(long tag_index);
tag tag_get_group_tag(long tag_index);
void tag_iterator_new(struct tag_iterator *iterator, tag group_tag);
long tag_iterator_next(struct tag_iterator *iterator);

long verify_tag_reference(struct tag_reference const *reference);
void *tag_data_get_pointer(struct tag_data const *data, long offset, long size);
void *tag_block_get_element_with_size(struct tag_block const *block, long index, long element_size);
long tag_block_add_element(struct tag_block *block);
void tag_reference_set(struct tag_reference *reference, tag group_tag, char const *name);
boolean tag_block_resize(struct tag_block *block, long new_count);
boolean tag_data_resize(struct tag_data *data, long new_size);

/* ---------- macros */

/* The builds without asserts index the block in line. */
#ifdef DEBUG
#define TAG_BLOCK_GET_ELEMENT(block, index, type) \
	((type *)tag_block_get_element_with_size(block, index, sizeof(type)))
#else
#define TAG_BLOCK_GET_ELEMENT(block, index, type) \
	(&((type *)(block)->address)[index])
#endif

#ifdef DEBUG
#define TAG_DATA_GET_POINTER(data, offset, size, type) \
	((type *)tag_data_get_pointer(data, offset, size))
#else
#define TAG_DATA_GET_POINTER(data, offset, size, type) \
	((type *)((char *)(data)->address + (offset)))
#define tag_get(group_tag, tag_index) \
	(global_tag_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)].base_address)
#endif

/*
The definitions of a tag group, in the order of the data they leave behind:

	TAG_REFERENCE_DEFINITION(global_fruit_reference, FRUIT_DEFINITION_TAG);

	TAG_ENUM(fruit_type_enum, NUMBER_OF_FRUIT_TYPES)
	{
		"apple",
		"pear"
	};

	TAG_BLOCK(fruit_block, MAXIMUM_FRUITS_PER_BASKET, sizeof(struct basket_fruit), NULL, NULL, NULL, NULL)
	{
		{ _field_enum, "type", &fruit_type_enum },
		FIELD_PAD(2),
		{ _field_tag_reference, "fruit^", &global_fruit_reference },
		FIELD_TERMINATOR
	};

	TAG_GROUP(basket, BASKET_DEFINITION_TAG, 1, sizeof(struct basket_definition), 0, NONE, NULL)
	{
		{ _field_block, "fruits", &fruit_block },
		FIELD_TERMINATOR
	};
*/

#define FIELD_PAD(size) { _field_pad, NULL, (void *)(size) }
#define FIELD_SKIP(size) { _field_skip, NULL, (void *)(size) }
#define FIELD_ARRAY_START(count) { _field_start_array, NULL, (void *)(count) }
#define FIELD_ARRAY_END { _field_end_array }
#define FIELD_EXPLANATION(name, text) { _field_explanation, name, text }
#define FIELD_CUSTOM(group_tag) { _field_custom, NULL, (void *)(group_tag) }
#define FIELD_TERMINATOR { _field_terminator }

#define TAG_STRINGS(type, name, count) \
	extern char *name##_strings[]; \
	static struct type name = { (count), name##_strings }; \
	static char *name##_strings[] =

#define TAG_ENUM(name, count) TAG_STRINGS(enum_definition, name, count)
#define TAG_FLAGS(name, count) TAG_STRINGS(flags_definition, name, count)

#define TAG_REFERENCE_DEFINITION(name, group_tag) \
	struct tag_reference_definition name = { 0, (group_tag), NULL }

#define TAG_DATA_DEFINITION(name, flags, maximum_size, byte_swap_data) \
	struct tag_data_definition name = { #name, (flags), (maximum_size), (byte_swap_data) }

#define TAG_BLOCK_WITH_FIELDS(name, string, fields, maximum_element_count, element_size, byte_swap_block, postprocess_block, format_block, delete_block) \
	extern struct tag_field fields[]; \
	static struct tag_block_definition name = \
	{ \
		string, \
		0, \
		(maximum_element_count), \
		(element_size), \
		NULL, \
		fields, \
		(byte_swap_block), \
		(postprocess_block), \
		(format_block), \
		(delete_block), \
		NULL \
	}; \
	static struct tag_field fields[] =

#define TAG_BLOCK(name, maximum_element_count, element_size, postprocess_block, format_block, delete_block, byte_swap_block) \
	TAG_BLOCK_WITH_FIELDS(name, #name, name##_fields, maximum_element_count, element_size, byte_swap_block, postprocess_block, format_block, delete_block)

#define TAG_GROUP(name, group_tag, version, element_size, flags, parent_group_tag, postprocess_tag) \
	extern struct tag_field name##_block_fields[]; \
	static struct tag_block_definition name##_block = { #name, 0, 1, (element_size), NULL, name##_block_fields }; \
	struct tag_group name##_group = \
	{ \
		#name, \
		(flags), \
		(group_tag), \
		(parent_group_tag), \
		(version), \
		(postprocess_tag), \
		&name##_block \
	}; \
	static struct tag_field name##_block_fields[] =

#endif
