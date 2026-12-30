/*
HS_COMPILE.C
*/

/* ---------- headers */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cseries/cseries.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "cseries/debug_memory.h"
#include "cutscene/recorded_animation_definitions.h"
#include "hs/hs.h"
#include "hs/hs_compile.h"
#include "hs/hs_library_internal.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/interface.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\hs\\hs_compile.c"
#define HS_LIBRARY_INTERNAL_COMPILE_H "c:\\halo\\source\\hs\\hs_library_internal_compile.h"

enum
{
	_begin_delimiter = '(',
	_end_delimiter = ')',
	_string_delimiter = '"',
	_comment_delimiter = ';',
	_block_comment_delimiter = '*'
};

enum
{
	_skip_whitespace_state_no_comment = 0,
	_skip_whitespace_state_comment,
	_skip_whitespace_state_block_comment,
	_skip_whitespace_state_done,
	NUMBER_OF_SKIP_WHITESPACE_STATES
};

/* ---------- macros */

#define hs_syntax_get(index) DATUM_GET(hs_syntax_data, index, struct hs_syntax_node)

/* ---------- types */

struct hs_tokenizer
{
	char *cursor;
};

/* ---------- prototypes */

static long hs_parse_cond_recursive(long root_expression_index, long expression_index);
static boolean hs_get_parameter_indices(char const *function_name, short count, long result_indices[], long expression_index);
static char *hs_compile_add_source(long source_size, char const *source_data);
static long hs_find_string_constant(char const *string);
static boolean character_in_list(char c, short list_count, char const *list);
static boolean hs_parse_variable(long expression_index);
static void hs_parse_call_predicate(long expression_index);
static boolean hs_parse_boolean(long expression_index);
static boolean hs_parse_real(long expression_index);
static boolean hs_parse_integer(long expression_index);
static boolean hs_parse_string(long expression_index);
static boolean hs_parse_script(long expression_index);
static boolean hs_parse_tag_reference(long expression_index);
static boolean hs_parse_enum(long expression_index);
static boolean hs_parse_scenario_datum(long expression_index, short offset, struct tag_block *block, long element_size);
static boolean hs_parse_trigger_volume(long expression_index);
static boolean hs_parse_cutscene_flag(long expression_index);
static boolean hs_parse_cutscene_camera_point(long expression_index);
static boolean hs_parse_cutscene_title(long expression_index);
static boolean hs_parse_cutscene_recording(long expression_index);
static boolean hs_parse_device_group(long expression_index);
static boolean hs_parse_ai(long expression_index);
static boolean hs_parse_ai_command_list(long expression_index);
static boolean hs_parse_starting_profile(long expression_index);
static boolean hs_parse_conversation(long expression_index);
static boolean hs_parse_object_name(long expression_index);
static boolean hs_parse_object(long expression_index);
static boolean hs_parse_navpoint(long expression_index);
static boolean hs_parse_hud_message(long expression_index);
static boolean hs_parse_object_list(long expression_index);
static short string_list_find(char const *string, short list_count, char const *string_list[]);
static long hs_concatenate_string_constant(char const *string);
static boolean hs_add_global(long expression_index);
static boolean hs_add_script(long expression_index);
static void hs_tokenize_primitive(struct hs_tokenizer *state, long expression_index);
static void skip_whitespace(char **c);
static boolean hs_parse_primitive(long expression_index);
static boolean hs_parse_nonprimitive(long expression_index);
static void hs_concatenate_expression(long expression_index);
static long hs_tokenize(struct hs_tokenizer *state);
static void hs_tokenize_nonprimitive(struct hs_tokenizer *state, long expression_index);
static void hs_compile_finish(void);

/* ---------- globals */

static struct
{
	boolean initialized;
	long compiled_source_size;
	char *compiled_source;
	char *string_constant_buffer;
	long string_constant_buffer_offset;
	long string_constant_buffer_size;
	boolean error_since_initialize;
	char const *error;
	long error_offset;
	char error_buffer[256];
	boolean malloced;
	boolean permanent;
	boolean disallow_blocks;
	boolean disallow_sets;
	boolean variables_predetermined;
} hs_compile_globals;

char const whitespace_characters[] = { ' ', '\t' };
char const eol_characters[] = { '\n', '\r' };

boolean (*const hs_type_primitive_parsers[NUMBER_OF_HS_NODE_TYPES])(long expression_index) =
{
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	hs_parse_boolean,
	hs_parse_real,
	hs_parse_integer,
	hs_parse_integer,
	hs_parse_string,
	hs_parse_script,
	hs_parse_trigger_volume,
	hs_parse_cutscene_flag,
	hs_parse_cutscene_camera_point,
	hs_parse_cutscene_title,
	hs_parse_cutscene_recording,
	hs_parse_device_group,
	hs_parse_ai,
	hs_parse_ai_command_list,
	hs_parse_starting_profile,
	hs_parse_conversation,
	hs_parse_navpoint,
	hs_parse_hud_message,
	hs_parse_object_list,
	hs_parse_tag_reference,
	hs_parse_tag_reference,
	hs_parse_tag_reference,
	hs_parse_tag_reference,
	hs_parse_tag_reference,
	hs_parse_tag_reference,
	hs_parse_tag_reference,
	hs_parse_tag_reference,
	hs_parse_enum,
	hs_parse_enum,
	hs_parse_enum,
	hs_parse_enum,
	hs_parse_enum,
	hs_parse_object,
	hs_parse_object,
	hs_parse_object,
	hs_parse_object,
	hs_parse_object,
	hs_parse_object,
	hs_parse_object_name,
	hs_parse_object_name,
	hs_parse_object_name,
	hs_parse_object_name,
	hs_parse_object_name,
	hs_parse_object_name
};

/* ---------- code */

static long hs_parse_cond_recursive(long root_expression_index, long expression_index)
{
	long result_index = datum_new(hs_syntax_data);

	if (result_index!=NONE)
	{
		struct hs_syntax_node *result_node = hs_syntax_get(result_index);

		result_node->source_offset = hs_syntax_get(root_expression_index)->source_offset;
		result_node->flags = 0;
		result_node->next_node_index = NONE;

		if (expression_index==NONE)
		{
			SET_FLAG(result_node->flags, _hs_syntax_node_primitive_bit, TRUE);
			result_node->constant_type = hs_syntax_get(root_expression_index)->type;
			result_node->type = result_node->constant_type;
			result_node->data = 0;
		}
		else
		{
			long condition_result_pair_index = expression_index;

			if (!TEST_FLAG(hs_syntax_get(condition_result_pair_index)->flags, _hs_syntax_node_primitive_bit))
			{
				long link_index = hs_syntax_get(condition_result_pair_index)->data;
				struct hs_syntax_node *link_node = hs_syntax_get(link_index);

				/* always true: the negation applies to the index alone */
				if (!link_node->next_node_index!=NONE)
				{
					long implicit_begin_index = datum_new(hs_syntax_data);
					long implicit_begin_name_index = datum_new(hs_syntax_data);

					if (implicit_begin_index!=NONE && implicit_begin_name_index!=NONE)
					{
						struct hs_syntax_node *implicit_begin_node = hs_syntax_get(implicit_begin_index);
						struct hs_syntax_node *implicit_begin_name_node = hs_syntax_get(implicit_begin_name_index);
						struct hs_syntax_node *condition_result_pair_node = hs_syntax_get(condition_result_pair_index);

						implicit_begin_node->next_node_index = hs_parse_cond_recursive(
							root_expression_index,
							hs_syntax_get(expression_index)->next_node_index);

						if (implicit_begin_node->next_node_index!=NONE)
						{
							result_node->function_index = _hs_function_if;
							result_node->data = condition_result_pair_index;
							condition_result_pair_node->data = 0;
							condition_result_pair_node->function_index = _hs_function_if;
							condition_result_pair_node->flags = FLAG(_hs_syntax_node_primitive_bit);
							condition_result_pair_node->next_node_index = link_index;
							condition_result_pair_node->source_offset = NONE;
							condition_result_pair_node->type = _hs_function_name;
							implicit_begin_node->data = implicit_begin_name_index;
							implicit_begin_node->flags = 0;
							implicit_begin_node->source_offset = result_node->source_offset;
							implicit_begin_name_node->data = 0;
							implicit_begin_name_node->function_index = _hs_function_begin;
							implicit_begin_name_node->flags = FLAG(_hs_syntax_node_primitive_bit);
							implicit_begin_name_node->next_node_index = hs_syntax_get(link_index)->next_node_index;
							implicit_begin_name_node->source_offset = NONE;
							implicit_begin_name_node->type = _hs_function_name;
							link_node->next_node_index = implicit_begin_index;
						}
						else
						{
							result_index = NONE;
						}
					}
					else
					{
						hs_compile_globals.error = "i couldn't allocate a syntax node.";
						hs_compile_globals.error_offset = hs_syntax_get(root_expression_index)->source_offset;
						result_index = NONE;
					}
				}
				else
				{
					hs_compile_globals.error = "this argument to cond needs a result.";
					hs_compile_globals.error_offset = hs_syntax_get(link_index)->source_offset;
					result_index = NONE;
				}
			}
			else
			{
				hs_compile_globals.error = "this argument to cond should be a condition/result pair";
				hs_compile_globals.error_offset = hs_syntax_get(condition_result_pair_index)->source_offset;
				result_index = NONE;
			}
		}
	}
	else
	{
		hs_compile_globals.error = "i couldn't allocate a syntax node.";
		hs_compile_globals.error_offset = hs_syntax_get(root_expression_index)->source_offset;
	}

	return result_index;
}

static boolean hs_get_parameter_indices(char const *function_name, short count, long result_indices[], long expression_index)
{
	boolean success = TRUE;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	short parameter_index;

	for (parameter_index = 0; parameters_index!=NONE && parameter_index<count; parameter_index++)
	{
		result_indices[parameter_index] = parameters_index;
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (parameter_index!=count || parameters_index!=NONE)
	{
		sprintf(
			hs_compile_globals.error_buffer,
			"the %s call requires %d arguments.",
			function_name,
			count);
		hs_compile_globals.error = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = FALSE;
	}

	return success;
}

void hs_compile_initialize(boolean permanent)
{
	match_assert(THIS_FILE, 91, !hs_compile_globals.initialized);

	hs_compile_globals.initialized = TRUE;
	hs_compile_globals.compiled_source = NULL;
	hs_compile_globals.compiled_source_size = 0;
	hs_compile_globals.permanent = permanent;
	hs_compile_globals.error_since_initialize = FALSE;
	hs_compile_globals.error = NULL;

	if (permanent)
	{
		struct scenario *scenario = global_scenario_get();

		tag_block_resize(&scenario->hs_scripts, 0);
		tag_block_resize(&scenario->hs_globals, 0);
		tag_block_resize(&scenario->hs_references, 0);
		tag_data_resize(&scenario->hs_string_constants, 0);
		data_delete_all(hs_syntax_data);
	}
}

static char *hs_compile_add_source(long source_size, char const *source_data)
{
	char *compiled_new_source = NULL;
	char *compiled_source = (char *)match_realloc(THIS_FILE, 253, hs_compile_globals.compiled_source, hs_compile_globals.compiled_source_size + source_size + 1);

	if (compiled_source)
	{
		hs_compile_globals.compiled_source = compiled_source;
		compiled_new_source = hs_compile_globals.compiled_source + hs_compile_globals.compiled_source_size;
		csmemcpy(compiled_new_source, source_data, source_size);
		hs_compile_globals.compiled_source_size += source_size;
		hs_compile_globals.compiled_source[hs_compile_globals.compiled_source_size] = '\0';
	}

	return compiled_new_source;
}

boolean hs_verify_source_offset(long source_offset)
{
	boolean success = TRUE;

	if (source_offset<0 || source_offset>=hs_compile_globals.compiled_source_size)
	{
		hs_compile_globals.error = "bad source offset (you need to recompile.)";
		success = FALSE;
	}

	return success;
}

static long hs_find_string_constant(char const *string)
{
	long offset = 0;

	while (offset<hs_compile_globals.string_constant_buffer_offset)
	{
		char const *string_constant = hs_compile_globals.string_constant_buffer + offset;

		if (!csstrcmp(string, string_constant))
		{
			return offset;
		}

		offset += csstrlen(string_constant) + 1;
	}

	return NONE;
}

static boolean character_in_list(char c, short list_count, char const *list)
{
	short list_index;

	for (list_index = 0; list_index<list_count; list_index++)
	{
		if (c==list[list_index])
		{
			return TRUE;
		}
	}

	return FALSE;
}

static boolean hs_parse_variable(long expression_index)
{
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	boolean success = FALSE;

	match_assert(THIS_FILE, 1252, hs_type_valid(expression->type) || expression->type==_hs_unparsed);

	expression->data = hs_find_global_by_name(hs_compile_globals.compiled_source + expression->source_offset);

	if (expression->data!=NONE)
	{
		short type = hs_global_get_type((short)expression->data);

		if (!expression->type || hs_can_cast(type, expression->type))
		{
			if (!expression->type)
			{
				expression->type = type;
			}

			SET_FLAG(expression->flags, _hs_syntax_node_variable_bit, TRUE);
			success = TRUE;
		}
		else
		{
			sprintf(
				hs_compile_globals.error_buffer,
				"i expected a value of type %s, but the variable %s has type %s",
				hs_type_names[expression->type],
				hs_global_get_name((short)expression->data),
				hs_type_names[type]);
			hs_compile_globals.error = hs_compile_globals.error_buffer;
			hs_compile_globals.error_offset = expression->source_offset;
		}
	}
	else if (hs_compile_globals.variables_predetermined)
	{
		hs_compile_globals.error = "this is not a valid variable name.";
		hs_compile_globals.error_offset = expression->source_offset;
		success = FALSE;
	}

	return success;
}

static void hs_parse_call_predicate(long expression_index)
{
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	long predicate_index = hs_syntax_get(expression_index)->data;
	struct hs_syntax_node *predicate = hs_syntax_get(predicate_index);

	if (predicate->type!=_hs_function_name)
	{
		expression->function_index = hs_find_function_by_name(hs_compile_globals.compiled_source + predicate->source_offset);
		predicate->type = _hs_function_name;

		if (expression->function_index==NONE)
		{
			expression->script_index = hs_find_script_by_name(hs_compile_globals.compiled_source + predicate->source_offset);

			if (expression->script_index!=NONE)
			{
				SET_FLAG(expression->flags, _hs_syntax_node_script_bit, TRUE);
			}
		}

		predicate->function_index = expression->function_index;
	}
	else
	{
		match_assert(THIS_FILE, 1312, predicate->function_index!=NONE);
		expression->function_index = predicate->function_index;
	}
}

static boolean hs_parse_boolean(long expression_index)
{
	boolean result;
	boolean success = TRUE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	char const *source = hs_compile_globals.compiled_source + expression->source_offset;

	match_assert(THIS_FILE, 1459, expression->type==_hs_type_boolean);
	match_assert(THIS_FILE, 1460, expression->constant_type==expression->type);

	if (!csstrcmp(source, "false") || !csstrcmp(source, "off") || !csstrcmp(source, "0"))
	{
		result = FALSE;
	}
	else if (!csstrcmp(source, "true") || !csstrcmp(source, "on") || !csstrcmp(source, "1"))
	{
		result = TRUE;
	}
	else
	{
		hs_compile_globals.error = "i expected \"true\" or \"false\".";
		hs_compile_globals.error_offset = expression->source_offset;
		success = FALSE;
	}

	*(boolean *)&expression->data = result;

	return success;
}

static boolean hs_parse_real(long expression_index)
{
	boolean success = TRUE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	char const *c = hs_compile_globals.compiled_source + expression->source_offset;
	boolean decimal = FALSE;

	match_assert(THIS_FILE, 1494, expression->type==_hs_type_real);
	match_assert(THIS_FILE, 1495, expression->constant_type==expression->type);

	if (*c=='-')
	{
		c++;
	}

	for (; *c; c++)
	{
		if (!isdigit(*c))
		{
			/* the first decimal point is accepted by setting the flag inside the test */
			if (decimal || *c!='.' || !(decimal = TRUE))
			{
				hs_compile_globals.error = "this is not a valid real number.";
				hs_compile_globals.error_offset = expression->source_offset;
				success = FALSE;
				break;
			}
		}
	}

	*(real *)&expression->data = (real)atof(hs_compile_globals.compiled_source + expression->source_offset);

	return success;
}

static boolean hs_parse_integer(long expression_index)
{
	long result;
	boolean success = TRUE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	char const *c = hs_compile_globals.compiled_source + expression->source_offset;

	match_assert(THIS_FILE, 1527, expression->type==_hs_type_short_integer || expression->type==_hs_type_long_integer);
	match_assert(THIS_FILE, 1528, expression->constant_type==expression->type);

	if (*c=='-')
	{
		c++;
	}

	for (; *c; c++)
	{
		if (!isdigit(*c))
		{
			hs_compile_globals.error = "this is not a valid integer.";
			hs_compile_globals.error_offset = expression->source_offset;
			success = FALSE;
			break;
		}
	}

	result = atoi(hs_compile_globals.compiled_source + expression->source_offset);

	if (success && expression->type!=_hs_type_long_integer && (result>SHORT_MAX || result<SHORT_MIN))
	{
		hs_compile_globals.error = "shorts must be in the range [-32767, 32768].";
		hs_compile_globals.error_offset = expression->source_offset;
		success = FALSE;
	}

	if (expression->type==_hs_type_long_integer)
	{
		expression->data = result;
	}
	else
	{
		*(short *)&expression->data = (short)result;
	}

	return success;
}

static boolean hs_parse_string(long expression_index)
{
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 1566, expression->type==_hs_type_string);
	match_assert(THIS_FILE, 1567, expression->constant_type==expression->type);

	expression->data = (long)(hs_compile_globals.compiled_source + expression->source_offset);

	return TRUE;
}

static boolean hs_parse_script(long expression_index)
{
	short script_index;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	boolean success = FALSE;

	match_assert(THIS_FILE, 1581, expression->type==_hs_type_script);
	match_assert(THIS_FILE, 1582, expression->constant_type==expression->type);

	script_index = hs_find_script_by_name(hs_compile_globals.compiled_source + expression->source_offset);

	if (script_index!=NONE)
	{
		*(short *)&expression->data = script_index;
		success = TRUE;
	}
	else
	{
		hs_compile_globals.error = "this is not a valid script name.";
		hs_compile_globals.error_offset = expression->source_offset;
		success = FALSE;
	}

	return success;
}

static boolean hs_parse_tag_reference(long expression_index)
{
	unsigned long group_tag;
	short reference_index;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	struct scenario *scenario = global_scenario_get();

	match_assert(THIS_FILE, 1694, HS_TYPE_IS_TAG_REFERENCE(expression->type));

	group_tag = hs_tag_reference_type_group_tags[expression->type - FIRST_HS_TAG_REFERENCE_TYPE];

	for (reference_index = 0; reference_index<scenario->hs_references.count; reference_index++)
	{
		struct hs_tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->hs_references, reference_index, struct hs_tag_reference);

		if (!csstrcmp(reference->reference.name, hs_compile_globals.compiled_source + expression->source_offset) && reference->reference.group_tag==group_tag)
		{
			expression->data = reference->reference.index;
			break;
		}
	}

	return TRUE;
}

static boolean hs_parse_enum(long expression_index)
{
	boolean success = TRUE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	struct hs_enum_definition const *enum_definition = &hs_enum_table[expression->type - FIRST_HS_ENUM_TYPE];
	short enum_index;

	match_assert(THIS_FILE, 1724, HS_TYPE_IS_ENUM(expression->type));
	match_assert(THIS_FILE, 1725, expression->constant_type==expression->type);
	match_assert(THIS_FILE, 1726, enum_definition->count);

	for (enum_index = 0; enum_index<enum_definition->count; enum_index++)
	{
		if (!_stricmp(hs_compile_globals.compiled_source + expression->source_offset, enum_definition->identifiers[enum_index]))
		{
			break;
		}
	}

	if (enum_index==enum_definition->count)
	{
		sprintf(hs_compile_globals.error_buffer, "%s must be ", hs_type_names[expression->type]);

		for (enum_index = 0; enum_index<enum_definition->count - 1; enum_index++)
		{
			csstrcat(hs_compile_globals.error_buffer, "\"");
			csstrcat(hs_compile_globals.error_buffer, enum_definition->identifiers[enum_index]);
			csstrcat(hs_compile_globals.error_buffer, "\", ");
		}

		if (enum_definition->count>1)
		{
			csstrcat(hs_compile_globals.error_buffer, "or ");
		}

		csstrcat(hs_compile_globals.error_buffer, "\"");
		csstrcat(hs_compile_globals.error_buffer, enum_definition->identifiers[enum_index]);
		csstrcat(hs_compile_globals.error_buffer, "\".");
		hs_compile_globals.error = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = expression->source_offset;
		success = FALSE;
	}

	*(short *)&expression->data = enum_index;

	return success;
}

static boolean hs_parse_scenario_datum(long expression_index, short offset, struct tag_block *block, long element_size)
{
	boolean success = FALSE;
	short block_index;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 1777, element_size<=SHORT_MAX);
	match_assert(THIS_FILE, 1778, offset+TAG_STRING_LENGTH<element_size);

	for (block_index = 0; block_index<block->count; block_index++)
	{
		char *element = (char *)tag_block_get_element_with_size(block, block_index, element_size);

		if (!_stricmp(element + offset, hs_compile_globals.compiled_source + expression->source_offset))
		{
			expression->data = block_index;
			success = TRUE;
			break;
		}
	}

	if (!success)
	{
		sprintf(hs_compile_globals.error_buffer, "this is not a valid %s name", hs_type_names[expression->type]);
		hs_compile_globals.error = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

static boolean hs_parse_trigger_volume(long expression_index)
{
	match_assert(THIS_FILE, 1809, hs_syntax_get(expression_index)->type==_hs_type_trigger_volume);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct scenario_trigger_volume, name),
		&global_scenario_get()->trigger_volumes,
		sizeof(struct scenario_trigger_volume));
}

static boolean hs_parse_cutscene_flag(long expression_index)
{
	match_assert(THIS_FILE, 1817, hs_syntax_get(expression_index)->type==_hs_type_cutscene_flag);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct scenario_cutscene_flag, name),
		&global_scenario_get()->cutscene_flags,
		sizeof(struct scenario_cutscene_flag));
}

static boolean hs_parse_cutscene_camera_point(long expression_index)
{
	match_assert(THIS_FILE, 1825, hs_syntax_get(expression_index)->type==_hs_type_cutscene_camera_point);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct scenario_cutscene_camera_point, name),
		&global_scenario_get()->cutscene_camera_points,
		sizeof(struct scenario_cutscene_camera_point));
}

static boolean hs_parse_cutscene_title(long expression_index)
{
	match_assert(THIS_FILE, 1833, hs_syntax_get(expression_index)->type==_hs_type_cutscene_title);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct scenario_cutscene_title, name),
		&global_scenario_get()->cutscene_chapter_titles,
		sizeof(struct scenario_cutscene_title));
}

static boolean hs_parse_cutscene_recording(long expression_index)
{
	match_assert(THIS_FILE, 1841, hs_syntax_get(expression_index)->type==_hs_type_cutscene_recording);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct recorded_animation_definition, name),
		&global_scenario_get()->recorded_animations,
		sizeof(struct recorded_animation_definition));
}

static boolean hs_parse_device_group(long expression_index)
{
	match_assert(THIS_FILE, 1849, hs_syntax_get(expression_index)->type==_hs_type_device_group);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct scenario_device_group, name),
		&global_scenario_get()->device_groups,
		sizeof(struct scenario_device_group));
}

static boolean hs_parse_ai(long expression_index)
{
	boolean success = TRUE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 1860, hs_syntax_get(expression_index)->type==_hs_type_ai);
	match_assert(THIS_FILE, 1861, expression->constant_type==expression->type);

	success = ai_index_from_string(
		global_scenario_get(),
		hs_compile_globals.compiled_source + expression->source_offset,
		(long *)&expression->data);

	if (!success)
	{
		hs_compile_globals.error = "this is not a valid ai encounter or squad.";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

static boolean hs_parse_ai_command_list(long expression_index)
{
	match_assert(THIS_FILE, 1877, hs_syntax_get(expression_index)->type==_hs_type_ai_command_list);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct ai_command_list, name),
		&global_scenario_get()->ai_command_lists,
		sizeof(struct ai_command_list));
}

static boolean hs_parse_starting_profile(long expression_index)
{
	match_assert(THIS_FILE, 1885, hs_syntax_get(expression_index)->type==_hs_type_starting_profile);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct scenario_starting_profile, name),
		&global_scenario_get()->starting_profiles,
		sizeof(struct scenario_starting_profile));
}

static boolean hs_parse_conversation(long expression_index)
{
	match_assert(THIS_FILE, 1893, hs_syntax_get(expression_index)->type==_hs_type_conversation);

	return hs_parse_scenario_datum(
		expression_index,
		offsetof(struct ai_conversation, name),
		&global_scenario_get()->ai_conversations,
		sizeof(struct ai_conversation));
}

static boolean hs_parse_object_name(long expression_index)
{
	boolean success = FALSE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	short name_index;

	match_assert(THIS_FILE, 1905, HS_TYPE_IS_OBJECT_NAME(expression->type));

	name_index = scenario_object_name_index_from_string(
		global_scenario_get(),
		hs_compile_globals.compiled_source + expression->source_offset);

	if (name_index!=NONE)
	{
		struct scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, name_index, struct scenario_object_name);

		match_assert(THIS_FILE, 1914, object_name->runtime_object_type!=NONE);

		if (FLAG(object_name->runtime_object_type) & hs_object_type_masks[expression->type - FIRST_HS_OBJECT_NAME_TYPE])
		{
			*(short *)&expression->data = name_index;
			success = TRUE;
		}
		else
		{
			sprintf(
				hs_compile_globals.error_buffer,
				"this is not an object of type %s.",
				hs_type_names[expression->type]);
			hs_compile_globals.error = hs_compile_globals.error_buffer;
			hs_compile_globals.error_offset = expression->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error = "this is not a valid object name.";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return success;
}

static boolean hs_parse_object(long expression_index)
{
	boolean success = TRUE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 1946, HS_TYPE_IS_OBJECT(expression->type));

	if (!csstrcmp(hs_compile_globals.compiled_source + expression->source_offset, "none"))
	{
		expression->data = NONE;
	}
	else
	{
		expression->type += NUMBER_OF_HS_OBJECT_TYPES;
		expression->constant_type = expression->type;
		success = hs_parse_object_name(expression_index);
		expression->type -= NUMBER_OF_HS_OBJECT_TYPES;
	}

	return success;
}

static boolean hs_parse_navpoint(long expression_index)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 1969, hs_syntax_get(expression_index)->type==_hs_type_navpoint);

	if (interface_get_tag_index(_interface_hud_globals)!=NONE)
	{
		struct hud_globals_definition *hud_globals = tag_get(HUD_GLOBALS_DEFINITION_TAG, interface_get_tag_index(_interface_hud_globals));

		success = hs_parse_scenario_datum(
			expression_index,
			offsetof(struct hud_waypoint_arrow, name),
			&hud_globals->waypoint.arrows,
			sizeof(struct hud_waypoint_arrow));
	}

	return success;
}

static boolean hs_parse_hud_message(long expression_index)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 1983, hs_syntax_get(expression_index)->type==_hs_type_hud_message);

	if (global_scenario_get()->hud_messages.index!=NONE)
	{
		struct hud_state_messages *hud_messages = (struct hud_state_messages *)tag_get(HUD_STATE_MESSAGES_TAG, global_scenario_get()->hud_messages.index);

		success = hs_parse_scenario_datum(
			expression_index,
			offsetof(struct hud_state_message_definition, name),
			&hud_messages->messages,
			sizeof(struct hud_state_message_definition));
	}

	return success;
}

static boolean hs_parse_object_list(long expression_index)
{
	boolean success;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 1999, expression->type==_hs_type_object_list);

	expression->constant_type = _hs_type_object_name;
	expression->type = _hs_type_object_name;
	success = hs_parse_object_name(expression_index);
	expression->type = _hs_type_object_list;

	return success;
}

static short string_list_find(char const *string, short list_count, char const *string_list[])
{
	short list_index;

	for (list_index = 0; list_index<list_count; list_index++)
	{
		if (!csstrcmp(string, string_list[list_index]))
		{
			return list_index;
		}
	}

	return NONE;
}

static long hs_concatenate_string_constant(char const *string)
{
	long offset = hs_find_string_constant(string);

	if (offset==NONE)
	{
		short length = csstrlen(string) + 1;

		if (length<hs_compile_globals.string_constant_buffer_size)
		{
			csmemcpy(hs_compile_globals.string_constant_buffer + hs_compile_globals.string_constant_buffer_offset, string, length);
			offset = hs_compile_globals.string_constant_buffer_offset;
			hs_compile_globals.string_constant_buffer_offset += length;
			hs_compile_globals.string_constant_buffer_size -= length;
		}
		else
		{
			match_vassert(THIS_FILE, 612, FALSE, "ran out of script string constant memory");
		}
	}

	return offset;
}

static boolean hs_add_global(long expression_index)
{
	long name_index;
	long initialization_index;
	boolean success = FALSE;
	long type_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	if (type_index!=NONE &&
		(name_index = hs_syntax_get(type_index)->next_node_index)!=NONE &&
		(initialization_index = hs_syntax_get(name_index)->next_node_index)!=NONE &&
		hs_syntax_get(initialization_index)->next_node_index==NONE)
	{
		struct hs_syntax_node *type_node = hs_syntax_get(type_index);
		short type = string_list_find(
			hs_compile_globals.compiled_source + type_node->source_offset,
			NUMBER_OF_HS_NODE_TYPES,
			hs_type_names);

		if (hs_type_valid(type))
		{
			struct hs_syntax_node *name_node = hs_syntax_get(name_index);
			char const *global_name = hs_compile_globals.compiled_source + name_node->source_offset;

			if (csstrlen(global_name)>0 && csstrlen(global_name)<=TAG_STRING_LENGTH)
			{
				if (hs_find_global_by_name(global_name)==NONE)
				{
					hs_compile_globals.disallow_blocks = TRUE;
					hs_compile_globals.disallow_sets = TRUE;

					if (hs_parse(initialization_index, type))
					{
						struct scenario *scenario = global_scenario_get();
						short global_index = tag_block_add_element(&scenario->hs_globals);

						if (global_index!=NONE)
						{
							struct hs_global_internal *global = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, global_index, struct hs_global_internal);

							csstrcpy(global->name, global_name);
							global->type = type;
							global->initialization_expression_index = initialization_index;
							success = TRUE;
						}
						else
						{
							hs_compile_globals.error = "i couldn't allocate space for this global.";
							hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
						}
					}

					hs_compile_globals.disallow_blocks = FALSE;
					hs_compile_globals.disallow_sets = FALSE;
				}
				else
				{
					hs_compile_globals.error = "there is already a variable by this name.";
					hs_compile_globals.error_offset = hs_syntax_get(name_index)->source_offset;
				}
			}
			else
			{
				hs_compile_globals.error = "i expected a global variable name less than 32 characters.";
				hs_compile_globals.error_offset = hs_syntax_get(name_index)->source_offset;
			}
		}
		else
		{
			hs_compile_globals.error = "this is not a valid type.";
			hs_compile_globals.error_offset = hs_syntax_get(type_index)->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error = "i expected (global<type> <name> <initial value>)";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

static boolean hs_add_script(long expression_index)
{
	boolean success = FALSE;
	long type_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	if (type_index!=NONE)
	{
		struct hs_syntax_node *type_node = hs_syntax_get(type_index);
		short type = string_list_find(
			hs_compile_globals.compiled_source + type_node->source_offset,
			NUMBER_OF_HS_SCRIPT_TYPES,
			hs_script_type_names);

		if (type!=NONE)
		{
			long root_expression_index;
			short return_type;
			long name_index = NONE;

			if (type==_hs_script_static || type==_hs_script_stub)
			{
				long return_type_index = hs_syntax_get(type_index)->next_node_index;

				if (return_type_index!=NONE)
				{
					struct hs_syntax_node *return_type_node = hs_syntax_get(return_type_index);

					return_type = string_list_find(
						hs_compile_globals.compiled_source + return_type_node->source_offset,
						NUMBER_OF_HS_NODE_TYPES,
						hs_type_names);
					name_index = hs_syntax_get(return_type_index)->next_node_index;

					if (hs_type_valid(return_type))
					{
						success = TRUE;
					}
					else
					{
						hs_compile_globals.error = "this is not a valid return type.";
						hs_compile_globals.error_offset = hs_syntax_get(return_type_index)->source_offset;
					}
				}
				else
				{
					hs_compile_globals.error = "i expected (script local <type> <name> <expression(s)>).";
					hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
				}
			}
			else
			{
				return_type = _hs_type_void;
				name_index = hs_syntax_get(type_index)->next_node_index;
				success = TRUE;
			}

			if (success==TRUE)
			{
				success = FALSE;

				if (name_index!=NONE && (root_expression_index = hs_syntax_get(name_index)->next_node_index)!=NONE)
				{
					struct hs_syntax_node *name_node = hs_syntax_get(name_index);
					char const *script_name = hs_compile_globals.compiled_source + name_node->source_offset;

					if (csstrlen(script_name)>0 && csstrlen(script_name)<=TAG_STRING_LENGTH)
					{
						struct scenario *scenario = global_scenario_get();
						long script_index = hs_find_script_by_name(script_name);

						if (script_index==NONE)
						{
							script_index = tag_block_add_element(&scenario->hs_scripts);

							if (script_index==NONE)
							{
								hs_compile_globals.error = "i couldn't allocate a script.";
								hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
							}
						}
						else
						{
							struct hs_script *script = TAG_BLOCK_GET_ELEMENT(
								&scenario->hs_scripts,
								script_index,
								struct hs_script);

							if (script->script_type==_hs_script_stub
								&& script->return_type==return_type
								&& type==_hs_script_static)
							{
								// a static script replaces the stub
							}
							else if (script->script_type==_hs_script_static
								&& script->return_type==return_type
								&& type==_hs_script_stub)
							{
								script_index = NONE;
								success = TRUE;
							}
							else
							{
								script_index = NONE;
								hs_compile_globals.error = "only static scripts of the same type can override stub scripts.";
								hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
							}
						}

						if (script_index!=NONE)
						{
							struct hs_script *script = TAG_BLOCK_GET_ELEMENT(
								&scenario->hs_scripts,
								script_index,
								struct hs_script);
							long implicit_begin_index = datum_new(hs_syntax_data);
							long implicit_begin_name_index = datum_new(hs_syntax_data);

							if (implicit_begin_index!=NONE && implicit_begin_name_index!=NONE)
							{
								struct hs_syntax_node *implicit_begin = hs_syntax_get(implicit_begin_index);
								struct hs_syntax_node *implicit_begin_name = hs_syntax_get(implicit_begin_name_index);

								implicit_begin->data = implicit_begin_name_index;
								implicit_begin->next_node_index = NONE;
								implicit_begin->source_offset = hs_syntax_get(expression_index)->source_offset;
								implicit_begin->flags = 0;
								implicit_begin_name->next_node_index = root_expression_index;
								implicit_begin_name->source_offset = NONE;
								implicit_begin_name->function_index = _hs_function_begin;
								implicit_begin_name->flags = FLAG(_hs_syntax_node_primitive_bit);
								implicit_begin_name->type = _hs_function_name;

								if (hs_parse(implicit_begin_index, return_type))
								{
									csstrcpy(script->name, script_name);
									script->script_type = type;
									script->return_type = return_type;
									script->root_expression_index = implicit_begin_index;
									success = TRUE;
								}
							}
							else
							{
								hs_compile_globals.error = "i couldn't allocate a syntax node.";
							}
						}
					}
					else
					{
						hs_compile_globals.error = "i expected a script name less than 32 characters.";
						hs_compile_globals.error_offset = hs_syntax_get(name_index)->source_offset;
					}
				}
				else
				{
					if (type==_hs_script_static)
					{
						hs_compile_globals.error = "i expected (script static <type> <name> <expression(s)>)";
					}
					else if (type==_hs_script_stub)
					{
						hs_compile_globals.error = "i expected (script stub <type> <name> <expression(s)>)";
					}
					else
					{
						hs_compile_globals.error = "i expected (script <type> <name> <expression(s)>)";
					}

					hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
				}
			}
		}
		else
		{
			hs_compile_globals.error = "script type must be \"startup\", \"dormant\", \"continuous\", or \"static\".";
			hs_compile_globals.error_offset = hs_syntax_get(type_index)->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error = "i expected (script <type> <name> <expression(s)>)";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

static void hs_tokenize_primitive(struct hs_tokenizer *state, long expression_index)
{
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	if (*state->cursor==_string_delimiter)
	{
		state->cursor++;
		expression->source_offset = state->cursor - hs_compile_globals.compiled_source;

		while (*state->cursor && *state->cursor!=_string_delimiter)
		{
			state->cursor++;
		}

		if (!*state->cursor)
		{
			hs_compile_globals.error = "this quoted constant is unterminated.";
			hs_compile_globals.error_offset = expression->source_offset - 1;
		}

		*state->cursor++ = '\0';
	}
	else
	{
		expression->source_offset = state->cursor - hs_compile_globals.compiled_source;

		while (*state->cursor &&
			*state->cursor!=_end_delimiter &&
			*state->cursor!=_comment_delimiter &&
			!character_in_list(*state->cursor, NUMBEROF(whitespace_characters), whitespace_characters) &&
			!character_in_list(*state->cursor, NUMBEROF(eol_characters), eol_characters))
		{
			state->cursor++;
		}
	}

	strlwr(hs_compile_globals.compiled_source + expression->source_offset);
}

static void skip_whitespace(char **c)
{
	short state = _skip_whitespace_state_no_comment;

	while (state!=_skip_whitespace_state_done)
	{
		switch (state)
		{
		case _skip_whitespace_state_no_comment:
			if (**c==_comment_delimiter)
			{
				state = _skip_whitespace_state_comment;

				if (*++*c==_block_comment_delimiter)
				{
					state = _skip_whitespace_state_block_comment;
					++*c;
				}
			}
			else if (character_in_list(**c, NUMBEROF(whitespace_characters), whitespace_characters)
				|| character_in_list(**c, NUMBEROF(eol_characters), eol_characters))
			{
				++*c;
			}
			else
			{
				state = _skip_whitespace_state_done;
			}
			break;
		case _skip_whitespace_state_comment:
			if (!**c)
			{
				state = _skip_whitespace_state_done;
			}
			else
			{
				if (character_in_list(**c, NUMBEROF(eol_characters), eol_characters))
				{
					state = _skip_whitespace_state_no_comment;
				}

				++*c;
			}
			break;
		case _skip_whitespace_state_block_comment:
			if (!**c)
			{
				state = _skip_whitespace_state_done;
				hs_compile_globals.error = "unterminated comment.";
			}
			else
			{
				if (**c==_block_comment_delimiter && (*c)[1]==_comment_delimiter)
				{
					state = _skip_whitespace_state_no_comment;
					++*c;
				}

				++*c;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 1132);
		}
	}
}

static boolean hs_parse_primitive(long expression_index)
{
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	boolean success = FALSE;

	match_assert(THIS_FILE, 1199, hs_type_valid(expression->type) || expression->type==_hs_special_form || expression->type==_hs_unparsed);

	if (expression->type==_hs_special_form)
	{
		hs_compile_globals.error = "i expected a script or variable definition.";
		hs_compile_globals.error_offset = expression->source_offset;
	}
	else if (expression->type==_hs_type_void)
	{
		hs_compile_globals.error = "the value of this expression (in a <void> slot) can never be used.";
		hs_compile_globals.error_offset = expression->source_offset;
	}
	else
	{
		if (!hs_compile_globals.variables_predetermined || TEST_FLAG(expression->flags, _hs_syntax_node_variable_bit))
		{
			success = hs_parse_variable(expression_index);
		}

		if (!success
			&& expression->type
			&& !hs_compile_globals.error
			&& (!hs_compile_globals.variables_predetermined || !TEST_FLAG(expression->flags, _hs_syntax_node_variable_bit)))
		{
			if (hs_type_primitive_parsers[expression->type])
			{
				success = hs_type_primitive_parsers[expression->type](expression_index);
			}
			else
			{
				sprintf(
					hs_compile_globals.error_buffer,
					"expressions of type %s are currently unsupported.",
					hs_type_names[expression->type]);
				hs_compile_globals.error = hs_compile_globals.error_buffer;
				hs_compile_globals.error_offset = expression->source_offset;
				success = FALSE;
			}
		}
	}

	return success;
}

static boolean hs_parse_nonprimitive(long expression_index)
{
	boolean success = FALSE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	long predicate_index = hs_syntax_get(expression_index)->data;
	struct hs_syntax_node *predicate = hs_syntax_get(predicate_index);

	match_assert(THIS_FILE, 1332, hs_type_valid(expression->type) || expression->type==_hs_special_form || expression->type==_hs_unparsed);

	if (TEST_FLAG(hs_syntax_get(predicate_index)->flags, _hs_syntax_node_primitive_bit))
	{
		if (expression->type==_hs_special_form)
		{
			if (!csstrcmp(hs_compile_globals.compiled_source + predicate->source_offset, "global"))
			{
				success = hs_add_global(expression_index);
			}
			else if (!csstrcmp(hs_compile_globals.compiled_source + predicate->source_offset, "script"))
			{
				success = hs_add_script(expression_index);
			}
			else
			{
				hs_compile_globals.error = "i expected \"script\" or \"global\".";
				hs_compile_globals.error_offset = predicate->source_offset;
			}
		}
		else
		{
			hs_parse_call_predicate(expression_index);

			if (expression->function_index!=NONE)
			{
				if (TEST_FLAG(expression->flags, _hs_syntax_node_script_bit))
				{
					struct hs_script *script = TAG_BLOCK_GET_ELEMENT(
						&global_scenario_get()->hs_scripts,
						expression->script_index,
						struct hs_script);

					if (script->script_type==_hs_script_static || script->script_type==_hs_script_stub)
					{
						if (!expression->type || hs_can_cast(script->return_type, expression->type))
						{
							if (!expression->type)
							{
								expression->type = script->return_type;
							}

							success = TRUE;
						}
						else
						{
							sprintf(
								hs_compile_globals.error_buffer,
								"i expected a %s, but this script returns a %s.",
								hs_type_names[expression->type],
								hs_type_names[script->return_type]);
							hs_compile_globals.error = hs_compile_globals.error_buffer;
							hs_compile_globals.error_offset = expression->source_offset;
						}
					}
					else
					{
						hs_compile_globals.error = "this is not a static script.";
						hs_compile_globals.error_offset = expression->source_offset;
					}
				}
				else
				{
					struct hs_function_definition const *function = hs_function_get(expression->function_index);

					if (!expression->type || hs_can_cast(function->return_type, expression->type))
					{
						if (hs_compile_globals.disallow_blocks
							&& (expression->function_index==_hs_function_sleep || expression->function_index==_hs_function_sleep_until))
						{
							hs_compile_globals.error = "it is illegal to block in this context.";
							hs_compile_globals.error_offset = expression->source_offset;
						}
						else if (hs_compile_globals.disallow_sets && expression->function_index==_hs_function_set)
						{
							hs_compile_globals.error = "it is illegal to set the value of variables in this context.";
							hs_compile_globals.error_offset = expression->source_offset;
						}
						else
						{
							if (!expression->type && function->return_type!=_hs_passthrough)
							{
								expression->type = function->return_type;
							}

							match_assert(THIS_FILE, 1420, function->parse);
							success = function->parse(expression->function_index, expression_index);
						}
					}
					else
					{
						sprintf(
							hs_compile_globals.error_buffer,
							"i expected a %s, but this function returns a %s.",
							hs_type_names[expression->type],
							hs_type_names[function->return_type]);
						hs_compile_globals.error = hs_compile_globals.error_buffer;
						hs_compile_globals.error_offset = expression->source_offset;
					}
				}
			}
			else
			{
				hs_compile_globals.error = "this is not a valid function or script name.";
				hs_compile_globals.error_offset = predicate->source_offset;
			}
		}
	}
	else
	{
		sprintf(
			hs_compile_globals.error_buffer,
			"i expected %s, but i got an expression.",
			expression->type==_hs_special_form ? "\"script\" or \"global\"" : "a function name");
		hs_compile_globals.error = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = predicate->source_offset;
	}

	return success;
}

boolean hs_compile_postprocess(char const **error_message_pointer, char const **error_source_pointer)
{
	boolean success = TRUE;
	long node_index;
	short value_type;

	hs_compile_globals.compiled_source = (char *)global_scenario_get()->hs_string_constants.address;
	hs_compile_globals.compiled_source_size = global_scenario_get()->hs_string_constants.size - HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES;
	hs_compile_globals.error = NULL;
	hs_compile_globals.variables_predetermined = TRUE;
	*error_message_pointer = NULL;
	*error_source_pointer = NULL;

	for (node_index = data_next_index(hs_syntax_data, NONE);
		success && node_index!=NONE;
		node_index = data_next_index(hs_syntax_data, node_index))
	{
		struct hs_syntax_node *node = hs_syntax_get(node_index);

		if (hs_type_valid(node->type))
		{
			if (TEST_FLAG(hs_syntax_get(node_index)->flags, _hs_syntax_node_primitive_bit))
			{
				if (node->type>=_hs_type_string || TEST_FLAG(node->flags, _hs_syntax_node_variable_bit))
				{
					success = hs_verify_source_offset(node->source_offset);

					if (success)
					{
						success = hs_parse_primitive(node_index);
					}
				}

				if (success && TEST_FLAG(node->flags, _hs_syntax_node_variable_bit))
				{
					value_type = hs_global_get_type((short)node->data);
				}
				else
				{
					value_type = node->constant_type;
				}
			}
			else
			{
				char const *name = NULL;

				if (TEST_FLAG(node->flags, _hs_syntax_node_script_bit))
				{
					struct hs_script *script;

					/* without parentheses around the two types, an index that is out of range still tests the uninitialized script */
					if (node->script_index>=0
						&& node->script_index<global_scenario_get()->hs_scripts.count
						&& (script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, node->script_index, struct hs_script))->script_type==_hs_script_static
						|| script->script_type==_hs_script_stub)
					{
						value_type = script->return_type;
						name = script->name;
					}
					else
					{
						hs_compile_globals.error = "bad script index (you need to recompile.)";
						success = FALSE;
					}
				}
				else
				{
					long predicate_index = hs_syntax_get(node_index)->data;

					if (predicate_index!=NONE)
					{
						struct hs_syntax_node *predicate = hs_syntax_get(predicate_index);

						if (predicate->type==_hs_function_name)
						{
							if (hs_verify_source_offset(predicate->source_offset))
							{
								short function_index = hs_find_function_by_name(hs_compile_globals.compiled_source + predicate->source_offset);

								if (function_index!=NONE)
								{
									node->function_index = function_index;
									name = hs_function_get(node->function_index)->name;
									value_type = hs_function_get(node->function_index)->return_type;
								}
								else
								{
									hs_compile_globals.error = "missing function (you need to recompile scripts.)";
									success = FALSE;
								}
							}
							else
							{
								success = FALSE;
							}
						}
						else
						{
							hs_compile_globals.error = "corrupt syntax tree (you need to recompile scripts.)";
							success = FALSE;
						}
					}
					else
					{
						hs_compile_globals.error = "corrupt syntax tree (you need to recompile scripts.)";
						success = FALSE;
					}
				}
			}

			if (success)
			{
				if ((hs_type_valid(value_type) || value_type==_hs_passthrough)
					&& hs_can_cast(value_type, node->type))
				{
					success = TRUE;
				}
				else
				{
					hs_compile_globals.error = "type is inconsistent with usage (you need to recompile scripts.)";
					success = FALSE;
				}
			}
		}
		else if (node->type==_hs_function_name)
		{
			/* function names are typed by the expression that calls them */
		}
		else
		{
			hs_compile_globals.error = "missing type (you need to recompile scripts.)";
			success = FALSE;
		}
	}

	if (!success)
	{
		*error_message_pointer = hs_compile_globals.error;

		if (hs_compile_globals.error_offset!=NONE)
		{
			*error_source_pointer = hs_compile_globals.compiled_source + hs_compile_globals.error_offset;
		}
	}

	hs_compile_globals.compiled_source = NULL;
	hs_compile_globals.error = NULL;
	hs_compile_globals.variables_predetermined = FALSE;

	return success;
}

static void hs_concatenate_expression(long expression_index)
{
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	SET_FLAG(expression->flags, _hs_syntax_node_permanent_bit, TRUE);

	if (TEST_FLAG(hs_syntax_get(expression_index)->flags, _hs_syntax_node_primitive_bit))
	{
		if (expression->type==_hs_function_name)
		{
			if (expression->source_offset!=NONE)
			{
				expression->source_offset = hs_concatenate_string_constant(hs_compile_globals.compiled_source + expression->source_offset);
			}
			else
			{
				expression->source_offset = hs_concatenate_string_constant(hs_function_get(expression->function_index)->name);
			}
		}
		else if (TEST_FLAG(expression->flags, _hs_syntax_node_variable_bit) || expression->type>=_hs_type_string)
		{
			expression->source_offset = hs_concatenate_string_constant(hs_compile_globals.compiled_source + expression->source_offset);
		}
	}
	else
	{
		long argument_index;

		for (argument_index = expression->data; argument_index!=NONE; argument_index = hs_syntax_get(argument_index)->next_node_index)
		{
			hs_concatenate_expression(argument_index);
		}
	}
}

static long hs_tokenize(struct hs_tokenizer *state)
{
	long syntax_index = datum_new(hs_syntax_data);

	match_assert(THIS_FILE, 926, !hs_compile_globals.error);
	
	if (syntax_index!=NONE)
	{
		struct hs_syntax_node *node = hs_syntax_get(syntax_index);

		node->flags = 0;
		node->constant_type = NONE;
		node->type = _hs_unparsed;
		node->next_node_index = NONE;
		SET_FLAG(node->flags, _hs_syntax_node_primitive_bit, *state->cursor!=_begin_delimiter);

		if (TEST_FLAG(hs_syntax_get(syntax_index)->flags, _hs_syntax_node_primitive_bit))
		{
			hs_tokenize_primitive(state, syntax_index);
		}
		else
		{
			hs_tokenize_nonprimitive(state, syntax_index);
		}
	}
	else
	{
		hs_compile_globals.error = "i couldn't allocate a syntax node.";
	}

	return syntax_index;
}

boolean hs_parse(long expression_index, short expected_type)
{
	boolean success = TRUE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	match_assert(THIS_FILE, 1166, !hs_compile_globals.error);
	match_assert(THIS_FILE, 1169, hs_type_valid(expected_type) || expected_type==_hs_special_form || expected_type==_hs_unparsed);

	if (expression->type==_hs_unparsed)
	{
		expression->type = expected_type;

		if (TEST_FLAG(hs_syntax_get(expression_index)->flags, _hs_syntax_node_primitive_bit))
		{
			expression->constant_type = expected_type;
			success = hs_parse_primitive(expression_index);
		}
		else
		{
			success = hs_parse_nonprimitive(expression_index);
		}
	}

	return success;
}

boolean hs_macro_function_parse(short function_index, long expression_index)
{
	short parameter_index;
	boolean success = TRUE;
	struct hs_function_definition const *definition = hs_function_get(function_index);
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(THIS_FILE, 2073, hs_type_valid(definition->return_type));

	for (parameter_index = 0;
		success && parameter_index<definition->formal_parameter_count && parameters_index!=NONE;
		parameter_index++)
	{
		if (hs_parse(parameters_index, definition->formal_parameters[parameter_index]))
		{
			struct hs_syntax_node *parameter = hs_syntax_get(parameters_index);

			parameters_index = parameter->next_node_index;
		}
		else
		{
			success = FALSE;
		}
	}

	if (success && (parameter_index!=definition->formal_parameter_count || parameters_index!=NONE))
	{
		sprintf(
			hs_compile_globals.error_buffer,
			"the \"%s\" call requires exactly %d arguments.",
			definition->name,
			definition->formal_parameter_count);
		hs_compile_globals.error = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = FALSE;
	}

	return success;
}

boolean hs_parse_begin(short function_index, long expression_index)
{
	short actual_parameter_count;
	boolean success = TRUE;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 21, function_index==_hs_function_begin || function_index==_hs_function_begin_random);

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		long next_parameter_index = hs_syntax_get(parameters_index)->next_node_index;

		if (function_index==_hs_function_begin)
		{
			short expected_type = next_parameter_index==NONE ? expression->type : _hs_type_void;

			success = hs_parse(parameters_index, expected_type);

			if (next_parameter_index==NONE && !expression->type && success)
			{
				expression->type = hs_syntax_get(parameters_index)->type;
			}
		}
		else
		{
			success = hs_parse(parameters_index, expression->type);

			if (!expression->type && success)
			{
				expression->type = hs_syntax_get(parameters_index)->type;
			}
		}

		parameters_index = next_parameter_index;
	}

	if (success)
	{
		if (actual_parameter_count<1)
		{
			sprintf(
				hs_compile_globals.error_buffer,
				"a statement block must contain at least one argument.",
				hs_function_get(function_index)->name);
			hs_compile_globals.error = hs_compile_globals.error_buffer;
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
			success = FALSE;
		}
		else if (actual_parameter_count>LONG_BITS && function_index==_hs_function_begin_random)
		{
			hs_compile_globals.error = "begin_random can take a maximum of 32 arguments (matt can increase this.)";
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
			success = FALSE;
		}
	}

	return success;
}

boolean hs_parse_if(short function_index, long expression_index)
{
	long then_index;
	boolean success = FALSE;
	long else_index;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	long condition_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 91, function_index==_hs_function_if);

	if (condition_index!=NONE &&
		(then_index = hs_syntax_get(condition_index)->next_node_index)!=NONE &&
		((else_index = hs_syntax_get(then_index)->next_node_index)==NONE || hs_syntax_get(else_index)->next_node_index==NONE))
	{
		if (hs_parse(condition_index, _hs_type_boolean))
		{
			if (hs_parse(then_index, expression->type))
			{
				if (!expression->type)
				{
					expression->type = hs_syntax_get(then_index)->type;
				}

				success = else_index==NONE || hs_parse(else_index, expression->type);
			}
			else if (!hs_compile_globals.error &&
				!expression->type &&
				else_index!=NONE &&
				hs_parse(else_index, expression->type))
			{
				expression->type = hs_syntax_get(else_index)->type;
				success = hs_parse(then_index, expression->type);
			}
		}
	}
	else
	{
		hs_compile_globals.error = "i expected (if <condition> <then> [<else>]).";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

boolean hs_parse_cond(short function_index, long expression_index)
{
	boolean success = FALSE;
	long reformatted_expression_index = hs_parse_cond_recursive(
		expression_index,
		hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index);

	if (reformatted_expression_index!=NONE)
	{
		struct hs_syntax_node *cond_node = hs_syntax_get(expression_index);
		struct hs_syntax_node *reformatted_node = hs_syntax_get(reformatted_expression_index);
		short identifier = cond_node->identifier;
		short type = cond_node->type;

		reformatted_node->next_node_index = cond_node->next_node_index;
		*cond_node = *reformatted_node;
		cond_node->identifier = identifier;
		success = hs_parse(expression_index, type);
	}

	return success;
}

boolean hs_parse_set(short function_index, long expression_index)
{
	boolean success = FALSE;
	long variable_reference_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);

	if (variable_reference_index!=NONE)
	{
		long value_expression_index = hs_syntax_get(variable_reference_index)->next_node_index;

		if (value_expression_index!=NONE)
		{
			if (hs_syntax_get(value_expression_index)->next_node_index==NONE)
			{
				struct hs_syntax_node *variable_reference = hs_syntax_get(variable_reference_index);
				short global_index = hs_find_global_by_name(hs_compile_globals.compiled_source + variable_reference->source_offset);

				if (global_index!=NONE)
				{
					variable_reference->type = hs_global_get_type(global_index);

					if (!expression->type || hs_can_cast(variable_reference->type, expression->type))
					{
						boolean asserted = hs_parse_variable(variable_reference_index);

						match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 294, asserted);

						if (!expression->type)
						{
							expression->type = variable_reference->type;
						}

						if (hs_parse(value_expression_index, variable_reference->type))
						{
							success = TRUE;
						}
					}
					else
					{
						sprintf(
							hs_compile_globals.error_buffer,
							"you cannot pass the result of this set (type %s) to a function that expects type %s.",
							variable_reference->type,
							hs_syntax_get(expression_index)->type);
						hs_compile_globals.error = hs_compile_globals.error_buffer;
						hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
					}
				}
				else
				{
					hs_compile_globals.error = "this is not a valid global variable.";
					hs_compile_globals.error_offset = variable_reference->source_offset;
				}
			}
			else
			{
				hs_compile_globals.error = "i didn't expect this argument.";
				hs_compile_globals.error_offset = hs_syntax_get(hs_syntax_get(value_expression_index)->next_node_index)->source_offset;
			}
		}
		else
		{
			hs_compile_globals.error = "i expected an assignment value.";
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error = "i expected a variable to set and a value.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

boolean hs_parse_logical(short function_index, long expression_index)
{
	short actual_parameter_count;
	boolean success = TRUE;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 349, function_index==_hs_function_and || function_index==_hs_function_or);

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		success = hs_parse(parameters_index, _hs_type_boolean);
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (success && actual_parameter_count<2)
	{
		sprintf(
			hs_compile_globals.error_buffer,
			"the %s call requires at least 2 arguments.",
			hs_function_get(function_index)->name);
		hs_compile_globals.error = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = FALSE;
	}

	return success;
}

boolean hs_parse_arithmetic(short function_index, long expression_index)
{
	short actual_parameter_count;
	boolean success = TRUE;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 381, function_index>=_hs_function_plus && function_index<=_hs_function_max);

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		success = hs_parse(parameters_index, _hs_type_real);
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (success && actual_parameter_count<2 || function_index==_hs_function_divide && actual_parameter_count>2)
	{
		sprintf(
			hs_compile_globals.error_buffer,
			"the %s call requires %s2 arguments.",
			hs_function_get(function_index)->name,
			function_index==_hs_function_divide ? "" : "at least ");
		hs_compile_globals.error = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = FALSE;
	}

	return success;
}

boolean hs_parse_equality(short function_index, long expression_index)
{
	long parameter_indices[2];
	boolean success = FALSE;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 444, function_index==_hs_function_equal || function_index==_hs_function_not_equal);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, NUMBEROF(parameter_indices), parameter_indices, expression_index))
	{
		if (hs_parse(parameter_indices[0], _hs_unparsed))
		{
			if (hs_parse(parameter_indices[1], hs_syntax_get(parameter_indices[0])->type))
			{
				success = TRUE;
			}
		}
		else if (!hs_compile_globals.error && hs_parse(parameter_indices[1], _hs_unparsed))
		{
			if (hs_parse(parameter_indices[0], hs_syntax_get(parameter_indices[1])->type))
			{
				success = TRUE;
			}
		}
		else if (!hs_compile_globals.error &&
			hs_parse(parameter_indices[0], _hs_type_real) &&
			hs_parse(parameter_indices[1], _hs_type_real))
		{
			success = TRUE;
		}
	}

	return success;
}

boolean hs_parse_inequality(short function_index, long expression_index)
{
	long parameter_indices[2];
	boolean success = FALSE;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 483, function_index>=_hs_function_gt && function_index<=_hs_function_lte);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, NUMBEROF(parameter_indices), parameter_indices, expression_index))
	{
		if (hs_parse(parameter_indices[0], _hs_unparsed) &&
			(HS_TYPE_IS_ENUM(hs_syntax_get(parameter_indices[0])->type) || HS_TYPE_IS_NUMBER(hs_syntax_get(parameter_indices[0])->type)))
		{
			if (hs_parse(parameter_indices[1], hs_syntax_get(parameter_indices[0])->type))
			{
				success = TRUE;
			}
		}
		else if (!hs_compile_globals.error &&
			hs_parse(parameter_indices[1], _hs_unparsed) &&
			(HS_TYPE_IS_ENUM(hs_syntax_get(parameter_indices[1])->type) || HS_TYPE_IS_NUMBER(hs_syntax_get(parameter_indices[1])->type)))
		{
			if (hs_parse(parameter_indices[0], hs_syntax_get(parameter_indices[1])->type))
			{
				success = TRUE;
			}
		}
		else if (!hs_compile_globals.error &&
			hs_parse(parameter_indices[0], _hs_type_real) &&
			hs_parse(parameter_indices[1], _hs_type_real))
		{
			success = TRUE;
		}
	}

	return success;
}

boolean hs_parse_sleep(short function_index, long expression_index)
{
	boolean success = FALSE;
	long time_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 526, function_index==_hs_function_sleep);

	if (time_index!=NONE)
	{
		if (hs_parse(time_index, _hs_type_short_integer))
		{
			long script_name_index = hs_syntax_get(time_index)->next_node_index;

			if (script_name_index!=NONE)
			{
				if (hs_parse(script_name_index, _hs_type_script))
				{
					success = TRUE;
				}
			}
			else
			{
				success = TRUE;
			}
		}
	}
	else
	{
		hs_compile_globals.error = "the sleep call requires a time and, optionally, a script name.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

boolean hs_parse_sleep_until(short function_index, long expression_index)
{
	long condition_index;
	boolean success = FALSE;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 565, function_index==_hs_function_sleep_until);

	condition_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	if (condition_index!=NONE)
	{
		long period_index = hs_syntax_get(condition_index)->next_node_index;

		success = hs_parse(condition_index, _hs_type_boolean);

		if (success && period_index!=NONE)
		{
			long expiration_index = hs_syntax_get(period_index)->next_node_index;

			success = hs_parse(period_index, _hs_type_short_integer);

			if (success && expiration_index!=NONE)
			{
				success = hs_parse(expiration_index, _hs_type_long_integer);
			}
		}
	}
	else
	{
		hs_compile_globals.error = "the sleep_until call requires a condition and, optionally, a period.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

boolean hs_parse_wake(short function_index, long expression_index)
{
	long script_name_index;
	boolean success = FALSE;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 605, function_index==_hs_function_wake);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &script_name_index, expression_index))
	{
		struct hs_syntax_node *script_name_node = hs_syntax_get(script_name_index);

		if (hs_parse(script_name_index, _hs_type_script))
		{
			struct hs_script *script = TAG_BLOCK_GET_ELEMENT(
				&global_scenario_get()->hs_scripts,
				*(short *)&script_name_node->data,
				struct hs_script);

			if (script->script_type!=_hs_script_static && script->script_type!=_hs_script_stub)
			{
				success = TRUE;
			}
			else
			{
				hs_compile_globals.error = "this static script cannot be awakened.";
				hs_compile_globals.error_offset = script_name_node->source_offset;
			}
		}
	}

	return success;
}

boolean hs_parse_inspect(short function_index, long expression_index)
{
	long argument_index;
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	boolean success = FALSE;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 639, function_index==_hs_function_inspect);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &argument_index, expression_index))
	{
		struct hs_syntax_node *argument = hs_syntax_get(argument_index);

		if (hs_parse(argument_index, _hs_unparsed))
		{
			success = TRUE;
		}
		else if (!hs_compile_globals.error)
		{
			hs_compile_globals.error = "this is not a global variable reference, function call, or script call.";
			hs_compile_globals.error_offset = argument->source_offset;
		}
	}

	return success;
}

boolean hs_parse_object_cast_up(short function_index, long expression_index)
{
	long object_reference_index;
	boolean success = FALSE;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 666, function_index>=_hs_function_object_to_unit && function_index<=_hs_function_object_to_unit);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &object_reference_index, expression_index))
	{
		success = hs_parse(object_reference_index, _hs_type_object);
	}

	return success;
}

boolean hs_parse_debug_string(short function_index, long expression_index)
{
	short actual_parameter_count;
	boolean success = TRUE;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 686, (function_index>=_hs_function_debug_string__first) && (function_index<=_hs_function_debug_string__last));

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		success = hs_parse(parameters_index, _hs_type_string);
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	return success;
}

long hs_compile_expression(long source_size, char const *source_data, char const **error_message_pointer, char const **error_source_pointer)
{
	struct hs_tokenizer tokenizer;
	long result_expression_index = NONE;

	if (source_size<HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES)
	{
		long old_size;
		long root_expression_index;

		if (global_scenario_index!=NONE)
		{
			match_assert(THIS_FILE, 166, global_scenario_get()->hs_string_constants.size>=HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES);
			old_size = global_scenario_get()->hs_string_constants.size - HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES;
			hs_compile_globals.compiled_source = (char *)global_scenario_get()->hs_string_constants.address;
		}
		else
		{
			old_size = 0;
			hs_compile_globals.compiled_source = (char *)match_malloc(THIS_FILE, 175, source_size + 1);
			hs_compile_globals.malloced = TRUE;

			match_assert(THIS_FILE, 178, hs_compile_globals.compiled_source);
		}

		csmemcpy(hs_compile_globals.compiled_source + old_size, source_data, source_size);
		hs_compile_globals.compiled_source_size = old_size + source_size;
		hs_compile_globals.compiled_source[hs_compile_globals.compiled_source_size] = '\0';
		tokenizer.cursor = hs_compile_globals.compiled_source + old_size;
		*error_message_pointer = hs_compile_globals.error = NULL;
		*error_source_pointer = NULL;
		hs_compile_globals.error_offset = NONE;
		skip_whitespace(&tokenizer.cursor);

		if (*tokenizer.cursor)
		{
			root_expression_index = hs_tokenize(&tokenizer);

			if (!hs_compile_globals.error)
			{
				long implicit_inspect_index = datum_new(hs_syntax_data);
				long implicit_inspect_name_index = datum_new(hs_syntax_data);

				if (implicit_inspect_index!=NONE && implicit_inspect_name_index!=NONE)
				{
					struct hs_syntax_node *implicit_inspect = hs_syntax_get(implicit_inspect_index);
					struct hs_syntax_node *implicit_inspect_name = hs_syntax_get(implicit_inspect_name_index);

					implicit_inspect->data = implicit_inspect_name_index;
					implicit_inspect->next_node_index = NONE;
					implicit_inspect->source_offset = hs_syntax_get(root_expression_index)->source_offset;
					implicit_inspect->flags = 0;
					implicit_inspect_name->next_node_index = root_expression_index;
					implicit_inspect_name->source_offset = NONE;
					implicit_inspect_name->function_index = _hs_function_inspect;
					implicit_inspect_name->flags = FLAG(_hs_syntax_node_primitive_bit);
					implicit_inspect_name->type = _hs_function_name;

					if (hs_parse(implicit_inspect_index, _hs_type_void))
					{
						result_expression_index = implicit_inspect_index;
					}
				}
			}

			if (result_expression_index==NONE)
			{
				*error_message_pointer = hs_compile_globals.error;

				if (hs_compile_globals.error_offset!=NONE)
				{
					hs_compile_globals.error_offset -= old_size;
					match_assert(THIS_FILE, 235, hs_compile_globals.error_offset>=0 && hs_compile_globals.error_offset<source_size);
					*error_source_pointer = source_data + hs_compile_globals.error_offset;
				}
			}
		}
	}

	return result_expression_index;
}

void hs_compile(long source_file_size, char const *source_file_data, char const **error_message_pointer, char const **error_source_pointer)
{
	struct hs_tokenizer tokenizer;

	tokenizer.cursor = hs_compile_add_source(source_file_size, source_file_data);

	if (tokenizer.cursor)
	{
		boolean success = TRUE;

		*error_message_pointer = hs_compile_globals.error = NULL;
		*error_source_pointer = NULL;
		hs_compile_globals.error_offset = NONE;
		skip_whitespace(&tokenizer.cursor);

		while (success && *tokenizer.cursor)
		{
			long expression_index = hs_tokenize(&tokenizer);

			skip_whitespace(&tokenizer.cursor);
			success = !hs_compile_globals.error;

			if (success)
			{
				success = hs_parse(expression_index, _hs_special_form);
			}
		}

		if (!success)
		{
			match_vassert(THIS_FILE, 305, hs_compile_globals.error, "tell matt that somebody failed to correctly report a parsing error.");
			*error_message_pointer = hs_compile_globals.error;
			hs_compile_globals.error_since_initialize = TRUE;

			if (hs_compile_globals.error_offset!=NONE)
			{
				hs_compile_globals.error_offset -= hs_compile_globals.compiled_source_size - source_file_size;
				match_assert(THIS_FILE, 315, hs_compile_globals.error_offset>=0 && hs_compile_globals.error_offset<source_file_size);
				*error_source_pointer = source_file_data + hs_compile_globals.error_offset;
			}
		}
	}
	else
	{
		*error_message_pointer = "couldn't allocate memory for compiled source.";
	}
}

static void hs_compile_finish(void)
{
	struct scenario *scenario = global_scenario_get();
	boolean success = tag_data_resize(&scenario->hs_string_constants, hs_compile_globals.compiled_source_size);

	if (success)
	{
		short global_index;
		short script_index;

		hs_compile_globals.string_constant_buffer = (char *)scenario->hs_string_constants.address;
		hs_compile_globals.string_constant_buffer_offset = 0;
		hs_compile_globals.string_constant_buffer_size = hs_compile_globals.compiled_source_size;

		for (global_index = 0; global_index<scenario->hs_globals.count; global_index++)
		{
			hs_concatenate_expression(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, global_index, struct hs_global_internal)->initialization_expression_index);
		}

		for (script_index = 0; script_index<scenario->hs_scripts.count; script_index++)
		{
			hs_concatenate_expression(TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, script_index, struct hs_script)->root_expression_index);
		}

		hs_node_gc();
		success = tag_data_resize(&scenario->hs_string_constants, hs_compile_globals.string_constant_buffer_offset + HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES);
	}

	match_vassert(THIS_FILE, 365, success, "increase MAXIMUM_HS_STRING_DATA_PER_SCENARIO");
}

void hs_compile_dispose(void)
{
	match_assert(THIS_FILE, 117, hs_compile_globals.initialized);

	if (hs_compile_globals.permanent)
	{
		if (!hs_compile_globals.error_since_initialize)
		{
			hs_compile_finish();
		}
		else
		{
			struct scenario *scenario = global_scenario_get();

			tag_block_resize(&scenario->hs_scripts, 0);
			tag_block_resize(&scenario->hs_globals, 0);
			tag_data_resize(&scenario->hs_string_constants, 0);
			data_delete_all(hs_syntax_data);
		}

		if (hs_compile_globals.compiled_source)
		{
			match_free(THIS_FILE, 135, hs_compile_globals.compiled_source);
		}
	}

	if (hs_compile_globals.malloced)
	{
		match_free(THIS_FILE, 140, hs_compile_globals.compiled_source);
		hs_compile_globals.compiled_source = NULL;
		hs_compile_globals.malloced = FALSE;
	}

	hs_compile_globals.initialized = FALSE;
}

static void hs_tokenize_nonprimitive(struct hs_tokenizer *state, long expression_index)
{
	struct hs_syntax_node *expression = hs_syntax_get(expression_index);
	long *tail = (long *)&expression->data;

	expression->source_offset = state->cursor - hs_compile_globals.compiled_source;
	state->cursor++;

	while (!hs_compile_globals.error)
	{
		char *last_expression_end = state->cursor;

		skip_whitespace(&state->cursor);

		if (state->cursor!=last_expression_end)
		{
			*last_expression_end = '\0';
		}

		if (!*state->cursor)
		{
			hs_compile_globals.error = "this left parenthesis is unmatched.";
			hs_compile_globals.error_offset = expression->source_offset;
		}
		else if (*state->cursor==_end_delimiter)
		{
			*state->cursor++ = '\0';
			break;
		}
		else
		{
			*tail = hs_tokenize(state);

			if (*tail!=NONE)
			{
				tail = &hs_syntax_get(*tail)->next_node_index;
			}
		}
	}

	if (tail==(long *)&expression->data && !hs_compile_globals.error)
	{
		hs_compile_globals.error = "this expression is empty.";
		hs_compile_globals.error_offset = expression->source_offset;
	}
}
