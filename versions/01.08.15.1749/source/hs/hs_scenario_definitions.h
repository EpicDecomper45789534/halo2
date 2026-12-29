#ifndef __HS_SCENARIO_DEFINITIONS_H__
#define __HS_SCENARIO_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_HS_SCRIPTS_PER_SCENARIO = 512,
	MAXIMUM_HS_GLOBALS_PER_SCENARIO = 128,
	MAXIMUM_HS_REFERENCES_PER_SCENARIO = 256,
	MAXIMUM_HS_SYNTAX_NODES_PER_SCENARIO = 0x4000,
	MAXIMUM_HS_STRING_DATA_PER_SCENARIO = 0x40000,
	MAXIMUM_HS_SOURCE_FILES_PER_SCENARIO = 8,
	MAXIMUM_HS_SOURCE_DATA_PER_FILE = 0x40000
};

/* ---------- types */

struct hs_script
{
	char name[32];
	short script_type;
	short return_type;
	long root_expression_index;
	long unused[13];
};

struct hs_tag_reference
{
	long runtime_instance_index;
	long runtime_timestamp;
	long unused[4];
	struct tag_reference reference;
};

struct hs_source_file
{
	char name[32];
	struct tag_data source;
};

#endif
