#ifndef __TEXT_GROUP_H__
#define __TEXT_GROUP_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define STRING_LIST_TAG 'str#'
#define UNICODE_STRING_LIST_TAG 'ustr'

/* ---------- types */

struct string_list_string
{
	struct tag_data string;
};

struct string_list
{
	struct tag_block strings;
};

struct unicode_string_list_group_header
{
	struct tag_block string_references;
};

/* ---------- prototypes */

char *string_list_get_string(long tag_index, short string_index);
unsigned short *unicode_string_list_get_string(long tag_index, short string_index);

#endif
