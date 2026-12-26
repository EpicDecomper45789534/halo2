/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "memory/byte_swapping.h"
#include "memory/data.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\hs\\hs_scenario_definitions.c"

#define SIZEOF_HS_SYNTAX_DATA (sizeof(struct data_array) + MAXIMUM_HS_SYNTAX_NODES_PER_SCENARIO * sizeof(struct hs_syntax_node))

/* ---------- prototypes */

static void byte_swap_script_syntax_data(void *block_element, void *address, long size);

/* ---------- globals */

struct enum_definition hs_script_types_enum =
{
	NUMBER_OF_HS_SCRIPT_TYPES,
	hs_script_type_names
};

struct enum_definition hs_types_enum =
{
	NUMBER_OF_HS_NODE_TYPES,
	hs_type_names
};

static struct tag_field hs_scripts_block_fields[] =
{
	{ _field_string, "name*" },
	{ _field_enum, "script type*", &hs_script_types_enum },
	{ _field_enum, "return type*", &hs_types_enum },
	{ _field_long_integer, "root expression index*" },
	FIELD_PAD(13 * sizeof(long)),
	FIELD_TERMINATOR
};

struct tag_block_definition hs_scripts_block =
{
	"hs_scripts_block",
	0,
	MAXIMUM_HS_SCRIPTS_PER_SCENARIO,
	sizeof(struct hs_script),
	NULL,
	hs_scripts_block_fields
};

static struct tag_field hs_globals_block_fields[] =
{
	{ _field_string, "name*" },
	{ _field_enum, "type*", &hs_types_enum },
	FIELD_PAD(sizeof(word)),
	FIELD_PAD(sizeof(long)),
	{ _field_long_integer, "initialization expression index*" },
	FIELD_PAD(12 * sizeof(long)),
	FIELD_TERMINATOR
};

struct tag_block_definition hs_globals_block =
{
	"hs_globals_block",
	0,
	MAXIMUM_HS_GLOBALS_PER_SCENARIO,
	sizeof(struct hs_global_internal),
	NULL,
	hs_globals_block_fields
};

static TAG_REFERENCE_DEFINITION(hs_tag_reference_definition, NONE);

static struct tag_field hs_references_block_fields[] =
{
	FIELD_PAD(6 * sizeof(long)),
	{ _field_tag_reference, "reference*^", &hs_tag_reference_definition },
	FIELD_TERMINATOR
};

struct tag_block_definition hs_references_block =
{
	"hs_references_block",
	0,
	MAXIMUM_HS_REFERENCES_PER_SCENARIO,
	sizeof(struct hs_tag_reference),
	NULL,
	hs_references_block_fields
};

TAG_DATA_DEFINITION(hs_source_data_definition, 0, MAXIMUM_HS_SOURCE_DATA_PER_FILE, NULL);

static struct tag_field hs_source_files_block_fields[] =
{
	{ _field_string, "name*" },
	{ _field_data, "source", &hs_source_data_definition },
	FIELD_TERMINATOR
};

struct tag_block_definition hs_source_files_block =
{
	"hs_source_files_block",
	0,
	MAXIMUM_HS_SOURCE_FILES_PER_SCENARIO,
	sizeof(struct hs_source_file),
	NULL,
	hs_source_files_block_fields
};

static byte_swap_code data_array_header_byte_swap_codes[] =
{
	_begin_bs_array, 1,
		32,
		_2byte,
		_2byte,
		_1byte,
		3,
		_4byte,
		_2byte,
		_2byte,
		_2byte,
		_2byte,
		_4byte,
	_end_bs_array
};

static struct byte_swap_definition data_array_header_byte_swap_definition =
{
	"data_array_header",
	sizeof(struct data_array),
	data_array_header_byte_swap_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	FALSE
};

static byte_swap_code syntax_node_byte_swap_codes[] =
{
	_begin_bs_array, 1,
		_2byte,
		_2byte,
		_2byte,
		_2byte,
		_4byte,
		_4byte,
		_4byte,
	_end_bs_array
};

static struct byte_swap_definition syntax_node_byte_swap_definition =
{
	"syntax_node",
	sizeof(struct hs_syntax_node),
	syntax_node_byte_swap_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE,
	FALSE
};

TAG_DATA_DEFINITION(hs_syntax_data_definition, 0, SIZEOF_HS_SYNTAX_DATA, byte_swap_script_syntax_data);

TAG_DATA_DEFINITION(hs_string_data_definition, 0, MAXIMUM_HS_STRING_DATA_PER_SCENARIO, NULL);

/* ---------- private code */

static void byte_swap_script_syntax_data(
	void *block_element,
	void *address,
	long size)
{
	if (size)
	{
		match_assert(THIS_FILE, 109, size>=sizeof(struct data_array));

		if (!csmemcmp(address, "csirtpn \0edo", 12))
		{
			byte_swap_data(&data_array_header_byte_swap_definition, address, 1);
			byte_swap_data(&syntax_node_byte_swap_definition, address, 0x4000);
		}
		else
		{
			long data_size = size - sizeof(struct data_array);

			match_assert(THIS_FILE, 121, data_size>=0 && (data_size%sizeof(struct hs_syntax_node))==0);

			if (data_size >= 0 && data_size % sizeof(struct hs_syntax_node) == 0)
			{
				byte_swap_data(&data_array_header_byte_swap_definition, address, 1);
				byte_swap_data(&syntax_node_byte_swap_definition, (byte *)address + sizeof(struct data_array), data_size / sizeof(struct hs_syntax_node));
			}
		}
	}

	return;
}
