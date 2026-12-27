#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "ai/ai.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/cl_engine.h"
#include "ai/cs_scenario_definitions.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "cseries/debug_memory.h"
#include "cutscene/recorded_animation_definitions.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "hs/hs.h"
#include "hs/hs_compile.h"
#include "hs/hs_library_internal.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/hs_unit_seats.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/interface.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "tag_files/tag_groups_list.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs_compile.cpp"
#define HS_LIBRARY_INTERNAL_COMPILE_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs_library_internal_compile.h"

enum
{
	HS_MAXIMUM_NAME_SIZE = 32,
	k_tag_string_length = 32
};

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

/* ---------- types */

struct hs_tokenizer
{
	char *cursor;
};

struct s_hs_compile_state
{
	long script_count;
	long global_count;
	long reference_count;
	long unit_seat_count;
	long script_root_expression_indices[k_maximum_hs_scripts_per_scenario];
	unsigned long allocated_syntax_nodes[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_hs_syntax_nodes_per_scenario)];
};

/* ---------- prototypes */

long hs_parse_cond_recursive(long root_expression_index, long expression_index);
bool hs_get_parameter_indices(char const *function_name, unsigned short count, long result_indices[], long expression_index);

bool hs_verify_source_offset(long source_offset);
bool hs_parse(long expression_index, short expected_type);

bool hs_parse_variable(long expression_index);
short hs_count_children(long expression_index);
bool hs_add_global(long expression_index);
bool hs_parse_ai_behavior(long expression_index);
bool hs_parse_ai_orders(long expression_index);
__declspec(noinline) short string_list_find(char const *string, short list_count, char const *string_list[]);

/* ---------- globals */

static struct
{
	bool initialized;
	long compiled_source_size;
	char *compiled_source;
	char *string_constant_buffer;
	long string_constant_buffer_offset;
	long string_constant_buffer_size;
	bool error_since_initialize;
	char const *error_message;
	long error_offset;
	char error_buffer[1024];
	bool malloced;
	bool permanent;
	bool disallow_blocks;
	bool disallow_sets;
	bool variables_predetermined;
	long indent;
} hs_compile_globals;

/* ---------- code */

bool hs_parse_begin(short function_index, long expression_index)
{
	bool success = true;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	short actual_parameter_count;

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
			hs_compile_globals.error_message = csnzprintf(
				hs_compile_globals.error_buffer,
				sizeof(hs_compile_globals.error_buffer),
				"a statement block must contain at least one argument.",
				hs_function_get(function_index)->name);
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
			success = false;
		}
		else if (actual_parameter_count>LONG_BITS && function_index==_hs_function_begin_random)
		{
			hs_compile_globals.error_message = "begin_random can take a maximum of 32 arguments (matt can increase this.)";
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
			success = false;
		}
	}

	return success;
}

bool hs_parse_if(short function_index, long expression_index)
{
	bool success = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	long condition_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	long then_index;
	long else_index;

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
			else if (!hs_compile_globals.error_message &&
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
		hs_compile_globals.error_message = "i expected (if <condition> <then> [<else>]).";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

bool hs_parse_cond(short function_index, long expression_index)
{
	bool success = false;
	long reformatted_expression_index = hs_parse_cond_recursive(
		expression_index,
		hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index);

	if (reformatted_expression_index!=NONE)
	{
		hs_syntax_node *cond_node = hs_syntax_get(expression_index);
		hs_syntax_node *reformatted_node = hs_syntax_get(reformatted_expression_index);
		short identifier = cond_node->identifier;
		short type = cond_node->type;

		reformatted_node->next_node_index = cond_node->next_node_index;
		*cond_node = *reformatted_node;
		cond_node->identifier = identifier;
		success = hs_parse(expression_index, type);
	}

	return success;
}

long hs_parse_cond_recursive(long root_expression_index, long expression_index)
{
	long result_index = datum_new(g_hs_syntax_data);

	if (result_index!=NONE)
	{
		hs_syntax_node *result_node = hs_syntax_get(result_index);

		result_node->source_offset = hs_syntax_get(root_expression_index)->source_offset;
		result_node->flags = 0;
		result_node->next_node_index = NONE;

		if (expression_index==NONE)
		{
			SET_FLAG(result_node->flags, _hs_syntax_node_primitive_bit, true);
			result_node->constant_type = hs_syntax_get(root_expression_index)->type;
			result_node->type = result_node->constant_type;
			result_node->data = 0;
		}
		else
		{
			long condition_result_pair_index = expression_index;

			if (!TEST_BIT(hs_syntax_get(condition_result_pair_index)->flags, _hs_syntax_node_primitive_bit))
			{
				long link_index = hs_syntax_get(condition_result_pair_index)->data;
				hs_syntax_node *link_node = hs_syntax_get(link_index);

				if (link_node->next_node_index!=NONE)
				{
					long implicit_begin_index = datum_new(g_hs_syntax_data);
					long implicit_begin_name_index = datum_new(g_hs_syntax_data);

					if (implicit_begin_index!=NONE && implicit_begin_name_index!=NONE)
					{
						hs_syntax_node *implicit_begin_node = hs_syntax_get(implicit_begin_index);
						hs_syntax_node *implicit_begin_name_node = hs_syntax_get(implicit_begin_name_index);
						hs_syntax_node *condition_result_pair_node = hs_syntax_get(condition_result_pair_index);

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
						hs_compile_globals.error_message = "i couldn't allocate a syntax node.";
						hs_compile_globals.error_offset = hs_syntax_get(root_expression_index)->source_offset;
						result_index = NONE;
					}
				}
				else
				{
					hs_compile_globals.error_message = "this argument to cond needs a result.";
					hs_compile_globals.error_offset = hs_syntax_get(link_index)->source_offset;
					result_index = NONE;
				}
			}
			else
			{
				hs_compile_globals.error_message = "this argument to cond should be a condition/result pair";
				hs_compile_globals.error_offset = hs_syntax_get(condition_result_pair_index)->source_offset;
				result_index = NONE;
			}
		}
	}
	else
	{
		hs_compile_globals.error_message = "i couldn't allocate a syntax node.";
		hs_compile_globals.error_offset = hs_syntax_get(root_expression_index)->source_offset;
	}

	return result_index;
}

bool hs_parse_set(short function_index, long expression_index)
{
	bool success = false;
	long variable_reference_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	hs_syntax_node *expression = hs_syntax_get(expression_index);

	if (variable_reference_index!=NONE)
	{
		long value_expression_index = hs_syntax_get(variable_reference_index)->next_node_index;

		if (value_expression_index!=NONE)
		{
			if (hs_syntax_get(value_expression_index)->next_node_index==NONE)
			{
				hs_syntax_node *variable_reference = hs_syntax_get(variable_reference_index);
				short global_index = hs_find_global_by_name(hs_compile_globals.compiled_source + variable_reference->source_offset);

				if (global_index!=NONE)
				{
					variable_reference->type = hs_global_get_type(global_index);

					if (!expression->type || hs_can_cast(variable_reference->type, expression->type))
					{
						bool asserted = hs_parse_variable(variable_reference_index);

						match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 294, asserted);

						if (!expression->type)
						{
							expression->type = variable_reference->type;
						}

						if (hs_parse(value_expression_index, variable_reference->type))
						{
							success = true;
						}
					}
					else
					{
						hs_compile_globals.error_message = csnzprintf(
							hs_compile_globals.error_buffer,
							sizeof(hs_compile_globals.error_buffer),
							"you cannot pass the result of this set (type %s) to a function that expects type %s.",
							hs_type_names[variable_reference->type],
							hs_type_names[hs_syntax_get(expression_index)->type]);
						hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
					}
				}
				else
				{
					hs_compile_globals.error_message = "this is not a valid global variable.";
					hs_compile_globals.error_offset = variable_reference->source_offset;
				}
			}
			else
			{
				hs_compile_globals.error_message = "i didn't expect this argument.";
				hs_compile_globals.error_offset = hs_syntax_get(hs_syntax_get(value_expression_index)->next_node_index)->source_offset;
			}
		}
		else
		{
			hs_compile_globals.error_message = "i expected an assignment value.";
			hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error_message = "i expected a variable to set and a value.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

bool hs_parse_logical(short function_index, long expression_index)
{
	bool success = true;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	short actual_parameter_count;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 354, function_index==_hs_function_and || function_index==_hs_function_or);

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		success = hs_parse(parameters_index, _hs_type_boolean);
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (success && actual_parameter_count<2)
	{
		hs_compile_globals.error_message = csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"the %s call requires at least 2 arguments.",
			hs_function_get(function_index)->name);
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_arithmetic(short function_index, long expression_index)
{
	bool success = true;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	short actual_parameter_count;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 386, function_index>=_hs_function_plus && function_index<=_hs_function_max);

	for (actual_parameter_count = 0; success && parameters_index!=NONE; actual_parameter_count++)
	{
		success = hs_parse(parameters_index, _hs_type_real);
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (success && actual_parameter_count<2 || function_index==_hs_function_divide && actual_parameter_count>2)
	{
		hs_compile_globals.error_message = csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"the %s call requires %s2 arguments.",
			hs_function_get(function_index)->name,
			function_index==_hs_function_divide ? "" : "at least ");
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_equality(short function_index, long expression_index)
{
	bool success = false;
	long parameter_indices[2];

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 449, function_index==_hs_function_equal || function_index==_hs_function_not_equal);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, NUMBEROF(parameter_indices), parameter_indices, expression_index))
	{
		if (hs_parse(parameter_indices[0], _hs_unparsed))
		{
			if (hs_parse(parameter_indices[1], hs_syntax_get(parameter_indices[0])->type))
			{
				success = true;
			}
		}
		else if (!hs_compile_globals.error_message && hs_parse(parameter_indices[1], _hs_unparsed))
		{
			if (hs_parse(parameter_indices[0], hs_syntax_get(parameter_indices[1])->type))
			{
				success = true;
			}
		}
		else if (!hs_compile_globals.error_message &&
			hs_parse(parameter_indices[0], _hs_type_real) &&
			hs_parse(parameter_indices[1], _hs_type_real))
		{
			success = true;
		}
	}

	return success;
}

bool hs_get_parameter_indices(char const *function_name, unsigned short count, long result_indices[], long expression_index)
{
	bool success = true;
	short parameter_index;
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	for (parameter_index = 0; parameters_index!=NONE && parameter_index<count; parameter_index++)
	{
		result_indices[parameter_index] = parameters_index;
		parameters_index = hs_syntax_get(parameters_index)->next_node_index;
	}

	if (parameter_index!=count || parameters_index!=NONE)
	{
		hs_compile_globals.error_message = csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"the %s call requires %d arguments.",
			function_name,
			count);
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = false;
	}

	return success;
}

bool hs_parse_inequality(short function_index, long expression_index)
{
	bool success = false;
	long parameter_indices[2];

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 488, function_index>=_hs_function_gt && function_index<=_hs_function_lte);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, NUMBEROF(parameter_indices), parameter_indices, expression_index))
	{
		if (hs_parse(parameter_indices[0], _hs_unparsed) &&
			(HS_TYPE_IS_ENUM(hs_syntax_get(parameter_indices[0])->type) || HS_TYPE_IS_NUMBER(hs_syntax_get(parameter_indices[0])->type)))
		{
			if (hs_parse(parameter_indices[1], hs_syntax_get(parameter_indices[0])->type))
			{
				success = true;
			}
		}
		else if (!hs_compile_globals.error_message &&
			hs_parse(parameter_indices[1], _hs_unparsed) &&
			(HS_TYPE_IS_ENUM(hs_syntax_get(parameter_indices[1])->type) || HS_TYPE_IS_NUMBER(hs_syntax_get(parameter_indices[1])->type)))
		{
			if (hs_parse(parameter_indices[0], hs_syntax_get(parameter_indices[1])->type))
			{
				success = true;
			}
		}
		else if (!hs_compile_globals.error_message &&
			hs_parse(parameter_indices[0], _hs_type_real) &&
			hs_parse(parameter_indices[1], _hs_type_real))
		{
			success = true;
		}
	}

	return success;
}

bool hs_parse_sleep_forever(short function_index, long expression_index)
{
	bool success = false;
	long script_name_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	if (script_name_index!=NONE)
	{
		if (hs_parse(script_name_index, _hs_type_script))
		{
			success = true;
		}
	}
	else
	{
		success = true;
	}

	return success;
}

bool hs_parse_sleep(short function_index, long expression_index)
{
	bool success = false;
	long time_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 554, function_index==_hs_function_sleep);

	if (time_index!=NONE)
	{
		if (hs_parse(time_index, _hs_type_short_integer))
		{
			long script_name_index = hs_syntax_get(time_index)->next_node_index;

			if (script_name_index!=NONE)
			{
				if (hs_parse(script_name_index, _hs_type_script))
				{
					success = true;
				}
			}
			else
			{
				success = true;
			}
		}
	}
	else
	{
		hs_compile_globals.error_message = "the sleep call requires a time and, optionally, a script name.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

bool hs_parse_sleep_until(short function_index, long expression_index)
{
	bool success = false;
	long condition_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 593, function_index==_hs_function_sleep_until);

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
		hs_compile_globals.error_message = "the sleep_until call requires a condition and, optionally, a period.";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

bool hs_parse_inspect(short function_index, long expression_index)
{
	bool success = false;
	long argument_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 669, function_index==_hs_function_inspect);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &argument_index, expression_index))
	{
		hs_syntax_node *argument = hs_syntax_get(argument_index);

		if (hs_parse(argument_index, _hs_unparsed))
		{
			success = true;
		}
		else if (!hs_compile_globals.error_message)
		{
			hs_compile_globals.error_message = "this is not a global variable reference, function call, or script call.";
			hs_compile_globals.error_offset = argument->source_offset;
		}
	}

	return success;
}

bool hs_parse_object_cast_up(short function_index, long expression_index)
{
	bool success = false;
	long object_reference_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 696, function_index>=_hs_function_object_to_unit && function_index<=_hs_function_object_to_unit);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &object_reference_index, expression_index))
	{
		success = hs_parse(object_reference_index, _hs_type_object);
	}

	return success;
}

bool hs_verify_source_offset(long source_offset)
{
	bool success = true;

	if (source_offset<0 || source_offset>=hs_compile_globals.compiled_source_size)
	{
		hs_compile_globals.error_message = "bad source offset (you need to recompile.)";
		success = false;
	}

	return success;
}

bool hs_add_global(long expression_index)
{
	bool success = false;
	long type_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;
	long name_index;
	long initialization_index;

	if (type_index!=NONE &&
		(name_index = hs_syntax_get(type_index)->next_node_index)!=NONE &&
		(initialization_index = hs_syntax_get(name_index)->next_node_index)!=NONE &&
		hs_syntax_get(initialization_index)->next_node_index==NONE)
	{
		hs_syntax_node *type_node = hs_syntax_get(type_index);
		short type = string_list_find(
			hs_compile_globals.compiled_source + type_node->source_offset,
			NUMBER_OF_HS_NODE_TYPES,
			hs_type_names);

		if (hs_type_valid(type))
		{
			hs_syntax_node *name_node = hs_syntax_get(name_index);
			char const *global_name = hs_compile_globals.compiled_source + name_node->source_offset;

			if (strlen(global_name)>0 && strlen(global_name)<HS_MAXIMUM_NAME_SIZE)
			{
				if (hs_find_global_by_name(global_name)==NONE)
				{
					hs_compile_globals.disallow_blocks = true;
					hs_compile_globals.disallow_sets = true;

					if (hs_parse(initialization_index, type))
					{
						/* tag block elements can only be added in editor builds */
#ifdef TAG_BUILD
						scenario *scenario = global_scenario_get();
						short global_index = (short)tag_block_add_element(&scenario->hs_globals);

						if (global_index!=NONE)
						{
							hs_global_internal *global = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, global_index, hs_global_internal);

							csstrnzcpy(global->name, global_name, sizeof(global->name));
							global->type = type;
							global->initialization_expression_index = initialization_index;
							success = true;
						}
						else
						{
							hs_compile_globals.error_message = "i couldn't allocate space for this global.";
							hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
						}
#endif
					}

					hs_compile_globals.disallow_blocks = false;
					hs_compile_globals.disallow_sets = false;
				}
				else
				{
					hs_compile_globals.error_message = "there is already a variable by this name.";
					hs_compile_globals.error_offset = hs_syntax_get(name_index)->source_offset;
				}
			}
			else
			{
				hs_compile_globals.error_message = "i expected a global variable name less than 32 characters.";
				hs_compile_globals.error_offset = hs_syntax_get(name_index)->source_offset;
			}
		}
		else
		{
			hs_compile_globals.error_message = "this is not a valid type.";
			hs_compile_globals.error_offset = hs_syntax_get(type_index)->source_offset;
		}
	}
	else
	{
		hs_compile_globals.error_message = "i expected (global<type> <name> <initial value>)";
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
	}

	return success;
}

short hs_count_children(long expression_index)
{
	hs_syntax_node *child;
	short result = 0;
	long child_index;

	child_index = hs_syntax_get(expression_index)->data;

	while (child_index!=NONE)
	{
		result++;
		child = hs_syntax_get(child_index);
		child_index = child->next_node_index;
	}

	return result;
}

bool hs_parse_ai_behavior(long expression_index)
{
#ifdef TAG_BUILD
	return true;
#else
	bool result = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	short bindex = behavior_index_by_name(hs_compile_globals.compiled_source + expression->source_offset);

	if (bindex!=NONE)
	{
		expression->data = bindex;
		result = true;
	}
	else
	{
		hs_compile_globals.error_message = "not a valid behavior";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return result;
#endif
}

bool hs_parse_ai_orders(long expression_index)
{
#ifdef TAG_BUILD
	return true;
#else
	bool result = false;
	hs_syntax_node *expression = hs_syntax_get(expression_index);
	char const *string = hs_compile_globals.compiled_source + expression->source_offset;
	short orders_index = orders_get_by_name(string);

	if (orders_index!=NONE)
	{
		expression->data = orders_index;
		result = true;
	}
	else
	{
		hs_compile_globals.error_message = "not a valid order";
		hs_compile_globals.error_offset = expression->source_offset;
	}

	return result;
#endif
}

__declspec(noinline) short string_list_find(char const *string, short list_count, char const *string_list[])
{
	short list_index;

	for (list_index = 0; list_index<list_count; list_index++)
	{
		if (!strcmp(string, string_list[list_index]))
		{
			return list_index;
		}
	}

	return NONE;
}


#include "hs_scenario_section.h"

bool hs_parse_wake(short function_index, long expression_index)
{
	bool success = false;
	long script_name_index;

	match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 633, function_index==_hs_function_wake);

	if (hs_get_parameter_indices(hs_function_get(function_index)->name, 1, &script_name_index, expression_index))
	{
		hs_syntax_node *script_name_node = hs_syntax_get(script_name_index);

		if (hs_parse(script_name_index, _hs_type_script))
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(
				&reinterpret_cast<s_hs_scenario_section *>(global_scenario_get())->hs_scripts,
				*(short *)&script_name_node->data,
				hs_script);

			match_assert(HS_LIBRARY_INTERNAL_COMPILE_H, 643, script);

			if (script->script_type!=_hs_script_static &&
				script->script_type!=_hs_script_stub &&
				script->script_type!=_hs_script_command_script)
			{
				success = true;
			}
			else
			{
				hs_compile_globals.error_message = "this static script cannot be awakened.";
				hs_compile_globals.error_offset = script_name_node->source_offset;
			}
		}
	}

	return success;
}

bool hs_macro_function_parse(short function_index, long expression_index)
{
	bool success = true;
	short parameter_index;
	hs_function_definition const *definition = hs_function_get(function_index);
	long parameters_index = hs_syntax_get(hs_syntax_get(expression_index)->data)->next_node_index;

	match_assert(THIS_FILE, 2960, hs_type_valid(definition->return_type));

	for (parameter_index = 0;
		success && parameter_index<definition->formal_parameter_count && parameters_index!=NONE;
		parameter_index++)
	{
		hs_syntax_node const *parameter = hs_syntax_get(parameters_index);

		if (hs_parse(parameters_index, definition->formal_parameters[parameter_index]))
		{
			parameters_index = parameter->next_node_index;
		}
		else
		{
			if (parameter->type==_hs_type_string_id && TEST_BIT(hs_syntax_get(parameters_index)->flags, _hs_syntax_node_primitive_bit))
			{
				csnzprintf(
					hs_compile_globals.error_buffer,
					sizeof(hs_compile_globals.error_buffer),
					"this is not a valid string for '%s'",
					definition->name);
				hs_compile_globals.error_message = hs_compile_globals.error_buffer;
				hs_compile_globals.error_offset = parameter->source_offset;
			}

			success = false;
		}
	}

	if (success && (parameter_index!=definition->formal_parameter_count || parameters_index!=NONE))
	{
		csnzprintf(
			hs_compile_globals.error_buffer,
			sizeof(hs_compile_globals.error_buffer),
			"the \"%s\" call requires exactly %d arguments.",
			definition->name,
			definition->formal_parameter_count);
		hs_compile_globals.error_message = hs_compile_globals.error_buffer;
		hs_compile_globals.error_offset = hs_syntax_get(expression_index)->source_offset;
		success = false;
	}

	return success;
}

// HS string slots are offsets into the source currently being compiled,
// or into the script string data stored immediately before the script block.
__declspec(noinline) void *tag_data_get_address(tag_data const *data);

char const *hs_string_argument(long const *value)
{
	char const *base = hs_compile_globals.compiled_source;
	if (!base)
	{
		s_hs_scenario_section const *scenario_data = reinterpret_cast<s_hs_scenario_section const *>(global_scenario_get());
		base = static_cast<char const *>(tag_data_get_address(&scenario_data->hs_string_data));
	}
	return base + *value;
}
