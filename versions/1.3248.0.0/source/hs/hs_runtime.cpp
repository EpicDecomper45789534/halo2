#include "mcc/vista.h"
#include <string.h>

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_script.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "cutscene/cinematics.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_time.h"
#include "hs/hs.h"
#include "hs/hs_compile.h"
#include "hs/hs_globals_external.h"
#include "hs/hs_library_internal.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/object_lists.h"
#include "main/console.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state_reference.h"
#include "scenario/scenario.h"
#include "hs_scenario_section.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

// The script evaluator uses the CRT calls directly.
#undef memcmp
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs_runtime.cpp"
#define HS_LIBRARY_INTERNAL_RUNTIME_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs_library_internal_runtime.h"

enum
{
	MAXIMUM_NUMBER_OF_DEBUG_STRINGS = 32
};

/* ---------- macros */

#define match_script_assert(file, line, thread_index, expression, message) \
	match_vassert(file, line, expression, csnzprintf(temporary, sizeof(temporary), "a problem occurred while executing the script %s: %s (%s)", \
		hs_thread_format(thread_index), (message) ? (message) : "no reason given.", #expression))

#define hs_thread_get(thread_index) (DATUM_GET(hs_thread_data, (thread_index), hs_thread))
#define script_demand(thread_index, expression, message) ((expression) || script_error((thread_index), (message), #expression))
#define hs_global_runtime_get(designator) (DATUM_GET_ABSOLUTE(hs_global_data, hs_runtime_index_from_global_designator(designator), hs_global_runtime))

#define HS_GLOBAL_RECONCILE_READ(type, c_type, default_value) case type: *(c_type *)&runtime_global->value = external_global->pointer ? *(c_type *)external_global->pointer : default_value; break
#define HS_GLOBAL_RECONCILE_WRITE(type, c_type) case type: if (external_global->pointer) *(c_type *)external_global->pointer = (c_type)(*(c_type *)&runtime_global->value); break

/* ---------- types */

struct hs_global_runtime
{
	short identifier;
	word pad;
	long value;
};

struct s_hs_runtime_globals
{
	bool initialized;
	bool require_gc;
	long executing_thread_index;
};

/* ---------- prototypes */

char const *hs_thread_format(long thread_index);
void hs_thread_main(long thread_index);
static long hs_global_evaluate(short global_designator);
static long *hs_arguments_evaluate(long thread_index, short formal_parameter_count, short const *formal_parameters, bool initialize);
static bool script_error(long thread_index, char const *message, char const *condition);
long hs_find_thread_by_script(short script_index);
long hs_long_to_boolean(long n);
long hs_short_to_boolean(long s);
long hs_short_to_real(long s);
long hs_long_to_real(long l);
long hs_enum_to_real(long e);
long hs_real_to_short(long r);
long hs_real_to_long(long r);
long hs_short_to_long(long s);
long hs_long_to_short(long l);
long hs_object_name_to_object_list(long object_name_index);
long hs_object_to_object_list(long object_index);
static long hs_runtime_index_from_global_designator(long designator)
{
	return TEST_BIT(designator, HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT) ? HS_GLOBAL_INDEX(designator) : HS_GLOBAL_INDEX(designator) + k_hs_external_global_count;
}
void hs_global_reconcile_read(short global_designator);
void hs_global_reconcile_write(short global_designator);

/* ---------- globals */

bool g_run_game_scripts = true;
bool debug_trigger_volumes = false;
bool debug_scripting = false;
#ifdef DEBUG
hs_debug_data_definition hs_debug_data = { 0 };
#endif
long (*g_typecasting_procedures[NUMBER_OF_HS_NODE_TYPES][NUMBER_OF_HS_NODE_TYPES])(long value) = { 0 };
s_data_array *hs_global_data = NULL;
s_data_array *hs_thread_data = NULL;

static s_hs_runtime_globals hs_runtime_globals = { 0 };

/* ---------- code */

__declspec(noinline) void hs_runtime_dispose_from_old_map(void)
{
	c_data_iterator<hs_global_runtime> hs_global_runtime_iterator;

	data_make_invalid(hs_thread_data);

	hs_global_runtime_iterator.begin(hs_global_data);
	while (hs_global_runtime_iterator.next())
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(hs_global_runtime_iterator.get_index()) < k_hs_external_global_count)
		{
		}
		else
		{
			datum_delete(hs_global_data, hs_global_runtime_iterator.get_index());
		}
	}

	hs_runtime_globals.initialized = false;
}

void hs_runtime_reset_time(long previous_time)
{
	if (hs_runtime_globals.initialized)
	{
		long delta = game_time_get() - previous_time;
		long thread_index;

		for (thread_index = data_next_index(hs_thread_data, NONE);
			hs_runtime_globals.initialized && thread_index != NONE;
			thread_index = data_next_index(hs_thread_data, thread_index))
		{
			hs_thread *thread = hs_thread_get(thread_index);

			if (thread->sleep_until >= 0)
			{
				thread->sleep_until = thread->sleep_until + delta < 0 ? 0 : thread->sleep_until + delta;
			}

			if (TEST_BIT(thread->flags, _hs_thread_latent_sleep_bit) && thread->latent_sleep_until >= 0)
			{
				thread->latent_sleep_until = thread->latent_sleep_until + delta < 0 ? 0 : thread->latent_sleep_until + delta;
			}
		}
	}
}

void hs_runtime_dirty(void)
{
	ai_reset();
	hs_runtime_dispose_from_old_map();
	hs_compile_initialize(true);
	hs_compile_dispose();
	hs_runtime_initialize_for_new_map();
	ai_handle_script_verification(true);
}

void hs_runtime_update(void)
{
	// at more than 30 ticks per second the scripts of a cinematic run in every second tick
	if (campaign_cinematic_in_progress() && main_time_get_native_tick_rate() > 30 && (game_time_get() & 1))
	{
		return;
	}

	if (hs_runtime_globals.initialized)
	{
		long thread_index;
		long time = game_time_get();
		bool internal_threads = false;

		for (thread_index = data_next_index(hs_thread_data, NONE);
			hs_runtime_globals.initialized && thread_index != NONE;
			thread_index = data_next_index(hs_thread_data, thread_index))
		{
			hs_thread *thread = hs_thread_get(thread_index);

			if (thread->type == _hs_thread_type_command_script)
			{
				continue;
			}
			else if (thread->type == _hs_thread_type_runtime_evaluate)
			{
				internal_threads = true;
			}
			else if (!g_run_game_scripts)
			{
				continue;
			}

			if (thread->sleep_until >= 0 && thread->sleep_until <= time)
			{
				hs_thread_main(thread_index);
			}
		}

		object_list_gc();

		if (hs_runtime_globals.require_gc && !internal_threads && game_time_get() % 16 == 0)
		{
			hs_node_gc();
			hs_runtime_globals.require_gc = false;
		}
	}
}

bool hs_runtime_safe_to_gc(void)
{
	bool safe_to_gc = true;

	if (hs_runtime_globals.initialized)
	{
		long thread_index;

		for (thread_index = data_next_index(hs_thread_data, NONE);
			hs_runtime_globals.initialized && thread_index != NONE;
			thread_index = data_next_index(hs_thread_data, thread_index))
		{
			hs_thread *thread = hs_thread_get(thread_index);

			if (thread->type == _hs_thread_type_runtime_evaluate)
			{
				safe_to_gc = false;
				break;
			}
		}
	}

	return safe_to_gc;
}

short hs_runtime_command_script_evaluate(long thread_index)
{
	short result = _hs_command_script_running;
	hs_thread *thread = hs_thread_get(thread_index);

	if (thread->sleep_until == HS_SLEEP_COMMAND_SCRIPT_ATOM)
	{
		thread->sleep_until = 0;
	}

	if (thread->sleep_until >= 0 && thread->sleep_until <= game_time_get())
	{
		hs_thread_main(thread_index);

		if (thread->sleep_until == HS_SLEEP_FINISHED)
		{
			result = _hs_command_script_finished;
		}
		else if (thread->sleep_until == HS_SLEEP_COMMAND_SCRIPT_ATOM)
		{
			result = _hs_command_script_atom;
		}
		else
		{
			result = _hs_command_script_running;
		}
	}

	return result;
}

#ifdef DEBUG
char const *hs_runtime_get_executing_thread_name(void)
{
	char const *thread_name = NULL;

	if (hs_runtime_globals.executing_thread_index != NONE)
	{
		thread_name = hs_thread_format(hs_runtime_globals.executing_thread_index);
	}

	if (!thread_name)
	{
		thread_name = "[unknown]";
	}

	return thread_name;
}
#endif

void hs_handle_deleted_object(long object_index)
{
	object_datum *object = object_get(object_index);

	if (object->object.flags.test(_object_ever_referenced_by_hs_bit))
	{
		c_data_iterator<hs_global_runtime> hs_global_iterator;

		hs_global_iterator.begin(hs_global_data);
		while (hs_global_iterator.next())
		{
			short global_runtime_index = hs_global_iterator.get_absolute_index();
			bool global_is_external = global_runtime_index < k_hs_external_global_count;
			short global_index = global_is_external ? global_runtime_index : global_runtime_index - k_hs_external_global_count;
			short global_designator = (global_index & MASK(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT)) | (global_is_external ? FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT) : 0);
			short global_type = hs_global_get_type(global_designator);

			if (HS_TYPE_IS_OBJECT(global_type))
			{
				long global_object_index = hs_global_evaluate(global_designator);

				if (global_object_index == object_index)
				{
					hs_global_iterator.get_datum()->value = NONE;
					hs_global_reconcile_write(global_designator);
				}
			}
			else if (global_type == _hs_type_object_list)
			{
				long object_list_index = hs_global_evaluate(global_designator);

				if (object_list_remove(object_list_index, object_index) && object_list_count(object_list_index) == 0)
				{
					object_list_delete(object_list_index);
					hs_global_iterator.get_datum()->value = NONE;
					hs_global_reconcile_write(global_designator);
				}
			}
		}
	}
}

static long hs_global_evaluate(short global_designator)
{
	hs_global_reconcile_read(global_designator);
	return hs_global_runtime_get(global_designator)->value;
}

long hs_find_thread_by_script(short script_index)
{
	long thread_index;

	for (thread_index = data_next_index(hs_thread_data, NONE);
		thread_index != NONE;
		thread_index = data_next_index(hs_thread_data, thread_index))
	{
		hs_thread *thread = hs_thread_get(thread_index);

		if (thread->script_index == script_index)
		{
			return thread_index;
		}
	}

	return NONE;
}

long hs_long_to_boolean(long n)
{
	long result = 0;

	*(bool *)&result = !n;
	return result;
}

long hs_short_to_boolean(long s)
{
	long result = 0;

	*(bool *)&result = !(short)s;
	return result;
}

long hs_short_to_real(long s)
{
	long result = 0;

	*(real *)&result = (real)(short)s;
	return result;
}

long hs_long_to_real(long l)
{
	long result = 0;

	*(real *)&result = (real)l;
	return result;
}

long hs_enum_to_real(long e)
{
	long result = 0;

	*(real *)&result = (real)((short)e + 1);
	return result;
}

long hs_real_to_short(long r)
{
	long result = 0;

	*(short *)&result = (short)*(real *)&r;
	return result;
}

long hs_real_to_long(long r)
{
	long result = 0;

	result = (long)*(real *)&r;
	return result;
}

long hs_short_to_long(long s)
{
	long result = 0;

	result = (short)s;
	return result;
}

long hs_long_to_short(long l)
{
	long result = 0;

	*(short *)&result = (short)l;
	return result;
}

long hs_object_name_to_object_list(long object_name_index)
{
	long object_list_index = NONE;
	long object_index = object_index_from_name_index((short)object_name_index);

	if (object_index != NONE)
	{
		object_list_index = object_list_new();
		object_list_add(object_list_index, object_index);
	}

	return object_list_index;
}

long hs_object_to_object_list(long object_index)
{
	long object_list_index = NONE;

	if (object_index != NONE)
	{
		object_list_index = object_list_new();
		object_list_add(object_list_index, object_index);
	}

	return object_list_index;
}

long *hs_macro_function_evaluate(short function_index, long thread_index, bool initialize)
{
	hs_function_definition const *function_definition = hs_function_get(function_index);

	return hs_arguments_evaluate(thread_index, function_definition->formal_parameter_count, function_definition->formal_parameters, initialize);
}

// The release table shares this callback between 31 unavailable script commands.
void hs_disabled_evaluate(short function_index, long thread_index, bool initialize)
{
	hs_return(thread_index, 0);
}


// The MCC stack frame starts with a 16-byte saved-game reference.
// Only the expression index that follows it is used by these evaluators.
struct s_hs_saved_stack_frame
{
	byte parent_reference[16];
	long expression_index;
};

inline s_hs_saved_stack_frame *hs_stack_frame_get(void const *reference)
{
	return static_cast<s_hs_saved_stack_frame *>(static_cast<s_game_state_reference const *>(reference)->get());
}

void *hs_stack_allocate(long thread_index, long size);
void hs_evaluate(long thread_index, long expression_index, long *destination);
void hs_wake(long thread_index);
extern void (*hs_type_inspectors[NUMBER_OF_HS_NODE_TYPES])(short type, long value, char *buffer, long buffer_size);

void hs_evaluate_begin(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *parameters_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *parameters_result = (long *)hs_stack_allocate(thread_index, sizeof(long));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 26, function_index==_hs_function_begin);

	if (initialize)
	{
		*parameters_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;
		*parameters_result = 0;
	}

	if (*parameters_index != NONE)
	{
		hs_evaluate(thread_index, *parameters_index, parameters_result);
		*parameters_index = hs_syntax_get(*parameters_index)->next_node_index;
	}
	else
	{
		hs_return(thread_index, *parameters_result);
	}
}

static long hs_syntax_nth(long expression_index, short n)
{
	while (n-- > 0)
	{
		expression_index = hs_syntax_get(expression_index)->next_node_index;
	}

	return expression_index;
}

void hs_evaluate_begin_random(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	short *argument_count = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long *argument_evaluation_flags = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	short argument_index;
	short random_argument_index;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 74, function_index==_hs_function_begin_random);

	if (initialize)
	{
		long expression_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;

		for (*argument_count = 0; expression_index != NONE; (*argument_count)++)
		{
			expression_index = hs_syntax_get(expression_index)->next_node_index;
		}

		match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 85, *argument_count<LONG_BITS);
		memset(argument_evaluation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(*argument_count) * sizeof(long));
	}

	random_argument_index = _random_range(get_random_seed_address(), "hs-begin-random", HS_LIBRARY_INTERNAL_RUNTIME_H, 90, 0, *argument_count);

	for (argument_index = 0; argument_index < *argument_count; argument_index++)
	{
		short actual_argument_index = (argument_index + random_argument_index) % *argument_count;

		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(HS_LIBRARY_INTERNAL_RUNTIME_H, 96, argument_evaluation_flags), actual_argument_index))
		{
			hs_evaluate(thread_index, hs_syntax_nth(hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index, actual_argument_index), result);
			BIT_VECTOR_SET_FLAG(match_assert_return(HS_LIBRARY_INTERNAL_RUNTIME_H, 100, argument_evaluation_flags), actual_argument_index, true);
			break;
		}
	}

	if (argument_index == *argument_count)
	{
		hs_return(thread_index, *result);
	}
}

void hs_evaluate_if(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *condition_result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *evaluate_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *evaluate_result = (long *)hs_stack_allocate(thread_index, sizeof(long));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 124, function_index==_hs_function_if);

	if (initialize)
	{
		*condition_result = 0;
		*evaluate_index = NONE;
		hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index, condition_result);
	}
	else if (*evaluate_index == NONE)
	{
		if (*(bool *)condition_result)
		{
			*evaluate_index = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index)->next_node_index;
		}
		else
		{
			*evaluate_index = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index)->next_node_index)->next_node_index;

			if (*evaluate_index == NONE)
			{
				hs_return(thread_index, 0);
				return;
			}
		}

		hs_evaluate(thread_index, *evaluate_index, evaluate_result);
	}
	else
	{
		hs_return(thread_index, *evaluate_result);
	}
}

void hs_evaluate_set(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long variable_reference_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;
	hs_syntax_node *variable_reference = hs_syntax_get(variable_reference_index);
	long *evaluate_result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	short type = hs_global_get_type((short)variable_reference->data);

	if (initialize)
	{
		if (type == _hs_type_object_list)
		{
			object_list_remove_reference(hs_global_evaluate((short)variable_reference->data));
		}

		hs_evaluate(thread_index, hs_syntax_get(variable_reference_index)->next_node_index, &hs_global_runtime_get(variable_reference->data)->value);
	}
	else
	{
		hs_global_reconcile_write((short)variable_reference->data);

		if (type == _hs_type_object_list)
		{
			object_list_add_reference(hs_global_evaluate((short)variable_reference->data));
		}

		hs_return(thread_index, hs_global_evaluate((short)variable_reference->data));
	}
}

void hs_evaluate_logical(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *parameters_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *parameter_result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	bool *result = (bool *)hs_stack_allocate(thread_index, sizeof(bool));
	bool and = function_index == _hs_function_and;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 214, function_index==_hs_function_and || function_index==_hs_function_or);

	if (initialize)
	{
		*parameters_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;
		*result = and;
	}
	else
	{
		bool parameter_result_boolean = *(bool *)parameter_result;

		if (and)
		{
			*result = *result && parameter_result_boolean;
		}
		else
		{
			*result = *result || parameter_result_boolean;
		}
	}

	if (*parameters_index != NONE && *result == and)
	{
		hs_evaluate(thread_index, *parameters_index, parameter_result);
		*parameters_index = hs_syntax_get(*parameters_index)->next_node_index;
	}
	else
	{
		long result_long;

		*(bool *)&result_long = *result;
		hs_return(thread_index, result_long);
	}
}

void hs_evaluate_arithmetic(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	short *parameter_index = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long *parameters_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *parameter_result = (long *)hs_stack_allocate(thread_index, sizeof(long));
	real *result = (real *)hs_stack_allocate(thread_index, sizeof(real));

	if (initialize)
	{
		*parameter_index = 0;
		*parameters_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;
	}
	else
	{
		real parameter_result_real = *(real *)parameter_result;

		if (*parameter_index == 0)
		{
			*result = parameter_result_real;
		}
		else
		{
			switch (function_index)
			{
			case _hs_function_plus:
				*result += parameter_result_real;
				break;
			case _hs_function_minus:
				*result -= parameter_result_real;
				break;
			case _hs_function_times:
				*result *= parameter_result_real;
				break;
			case _hs_function_divide:
				*result /= parameter_result_real;
				break;
			case _hs_function_min:
				*result = MIN(*result, parameter_result_real);
				break;
			case _hs_function_max:
				*result = MAX(*result, parameter_result_real);
				break;
			default:
				match_halt(HS_LIBRARY_INTERNAL_RUNTIME_H, 280);
			}
		}

		(*parameter_index)++;
	}

	if (*parameters_index != NONE)
	{
		hs_evaluate(thread_index, *parameters_index, parameter_result);
		*parameters_index = hs_syntax_get(*parameters_index)->next_node_index;
	}
	else
	{
		long result_long;

		*(real *)&result_long = *result;
		hs_return(thread_index, result_long);
	}
}

void hs_evaluate_equality(short function_index, long thread_index, bool initialize)
{
	short parameter_types[2];
	long *parameter_results;
	long result_long;
	bool result;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 312, function_index==_hs_function_equal || function_index==_hs_function_not_equal);
	parameter_types[1] = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&hs_thread_get(thread_index)->stack)->expression_index)->data)->next_node_index)->type;
	parameter_types[0] = parameter_types[1];
	parameter_results = hs_arguments_evaluate(thread_index, NUMBEROF(parameter_types), parameter_types, initialize);

	if (parameter_results)
	{
		result = memcmp(&parameter_results[0], &parameter_results[1], hs_type_sizes[parameter_types[0]]) == 0;

		if (function_index == _hs_function_not_equal)
		{
			result = !result;
		}

		*(bool *)&result_long = result;
		hs_return(thread_index, result_long);
	}
}

#define hs_inequality(file, line, operand0, operand1) \
{ \
	real arg0 = (operand0); \
	real arg1 = (operand1); \
	\
	switch (function_index) \
	{ \
	case _hs_function_gt: \
		result = arg0 > arg1; \
		break; \
	case _hs_function_lt: \
		result = arg0 < arg1; \
		break; \
	case _hs_function_gte: \
		result = arg0 >= arg1; \
		break; \
	case _hs_function_lte: \
		result = arg0 <= arg1; \
		break; \
	default: \
		result = false; \
		match_halt(file, line); \
	} \
}

void hs_evaluate_inequality(short function_index, long thread_index, bool initialize)
{
	short parameter_types[2];
	long *parameter_results;
	bool result;
	long result_long;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 356, function_index>=_hs_function_gt && function_index<=_hs_function_lte);
	parameter_types[0] = parameter_types[1] = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&hs_thread_get(thread_index)->stack)->expression_index)->data)->next_node_index)->type;
	parameter_results = hs_arguments_evaluate(thread_index, NUMBEROF(parameter_types), parameter_types, initialize);

	if (parameter_results)
	{
		switch (parameter_types[0])
		{
		case _hs_type_real:
			hs_inequality(HS_LIBRARY_INTERNAL_RUNTIME_H, 370, *(real *)&parameter_results[0], *(real *)&parameter_results[1]);
			break;
		case _hs_type_long_integer:
			hs_inequality(HS_LIBRARY_INTERNAL_RUNTIME_H, 373, (real)parameter_results[0], (real)parameter_results[1]);
			break;
		default:
			match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 376, parameter_types[0]==_hs_type_short_integer || HS_TYPE_IS_ENUM(parameter_types[0]));
			hs_inequality(HS_LIBRARY_INTERNAL_RUNTIME_H, 377, (real)*(short *)&parameter_results[0], (real)*(short *)&parameter_results[1]);
			break;
		}

		*(bool *)&result_long = result;
		hs_return(thread_index, result_long);
	}
}

void hs_evaluate_sleep_forever(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long script_node_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;
	long sleep_thread_index = thread_index;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 398, function_index==_hs_function_sleep_forever);

	if (script_node_index != NONE)
	{
		long script_index;
		short short_script_index;

		hs_evaluate(thread_index, script_node_index, &script_index);
		short_script_index = (short)script_index;
		sleep_thread_index = hs_find_thread_by_script(short_script_index);
	}

	if (sleep_thread_index != NONE)
	{
		hs_thread *sleep_thread = hs_thread_get(sleep_thread_index);
		sleep_thread->sleep_until = HS_SLEEP_INDEFINITE;
	}

	hs_return(thread_index, 0);
}

void hs_evaluate_sleep(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *time = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *script_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	short *argument_index = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long sleep_thread_index = thread_index;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 436, function_index==_hs_function_sleep);

	if (initialize)
	{
		hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index, time);
		*script_index = NONE;
		*argument_index = 0;
	}
	else
	{
		if (*argument_index == 0)
		{
			long script_node_index = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index)->next_node_index;

			(*argument_index)++;

			if (script_node_index != NONE)
			{
				hs_evaluate(thread_index, script_node_index, script_index);
				return;
			}
			else
			{
				*script_index = NONE;
			}
		}

		if (*argument_index != 0)
		{
			short short_script_index = *(short *)script_index;

			if (short_script_index != NONE)
			{
				sleep_thread_index = hs_find_thread_by_script(short_script_index);
			}
			else
			{
				short_script_index = (short)hs_thread_get(thread_index)->script_index;
			}

			if (sleep_thread_index != NONE)
			{
				long ticks = 0;
				long hs_ticks = *(short *)time;

				if (hs_ticks >= 0)
				{
					real sleep_seconds = hs_ticks_to_seconds(hs_ticks);
					ticks = game_seconds_to_ticks_round(sleep_seconds);
				}
				else
				{
					error(_error_silent, "script %s tried to sleep %d, maybe use sleep_forever?",
						short_script_index != NONE ? TAG_BLOCK_GET_ELEMENT(&reinterpret_cast<s_hs_scenario_section *>(global_scenario_get())->hs_scripts, short_script_index, hs_script)->name : "<unknown>",
						hs_ticks);
				}

				if (ticks > 0)
				{
					hs_thread *sleep_thread = hs_thread_get(sleep_thread_index);
					long sleep_until = game_time_get() + ticks;

					if (sleep_thread->sleep_until != NONE)
					{
						if (sleep_thread_index != thread_index && !TEST_BIT(sleep_thread->flags, _hs_thread_latent_sleep_bit))
						{
							SET_BIT(sleep_thread->flags, _hs_thread_latent_sleep_bit, true);
							sleep_thread->latent_sleep_until = sleep_thread->sleep_until;
						}

						hs_thread_get(sleep_thread_index)->sleep_until = sleep_until;
					}
				}
			}

			hs_return(thread_index, 0);
		}
	}
}

void hs_evaluate_sleep_until(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *condition = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *period = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *expiration = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *start_time = (long *)hs_stack_allocate(thread_index, sizeof(long));
	short *optional_argument_index = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long optional_argument_expression_index = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index)->next_node_index;

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 546, function_index==_hs_function_sleep_until);

	if (initialize)
	{
		*condition = 0;
		*period = 0;
		*(bool *)condition = false;
		*start_time = game_time_get();
		*optional_argument_index = 0;
		*(short *)period = 30;
		*expiration = NONE;

		if (optional_argument_expression_index != NONE)
		{
			hs_evaluate(thread_index, optional_argument_expression_index, period);
			return;
		}
	}

	if (*optional_argument_index == 0)
	{
		(*optional_argument_index)++;

		if (optional_argument_expression_index != NONE)
		{
			optional_argument_expression_index = hs_syntax_get(optional_argument_expression_index)->next_node_index;

			if (optional_argument_expression_index != NONE)
			{
				hs_evaluate(thread_index, optional_argument_expression_index, expiration);
				return;
			}
		}
	}

	if (*optional_argument_index == 1)
	{
		long expiration_game_ticks = NONE;

		if (*expiration != NONE)
		{
			long expiration_hs_ticks = *expiration;
			expiration_game_ticks = expiration_hs_ticks;
			if (expiration_hs_ticks != 1)
			{
				real expiration_seconds = hs_ticks_to_seconds(expiration_hs_ticks);
				expiration_game_ticks = game_seconds_to_ticks_round(expiration_seconds);
			}
		}

		if (*(bool *)condition || expiration_game_ticks != NONE && game_time_get() >= *start_time + expiration_game_ticks)
		{
			hs_return(thread_index, 0);
		}
		else
		{
			hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index, condition);

			{
				long period_hs_ticks = *(short *)period;
				long period_game_ticks;

				if (period_hs_ticks == 1)
				{
					period_game_ticks = 1;
				}
				else
				{
					real period_seconds = hs_ticks_to_seconds(period_hs_ticks);

					period_game_ticks = game_seconds_to_ticks_round(period_seconds);
				}

				thread->sleep_until = game_time_get() + FLOOR(period_game_ticks, 1);
			}

			if (expiration_game_ticks != NONE)
			{
				thread->sleep_until = MIN(*start_time + expiration_game_ticks, thread->sleep_until);
			}
		}
	}
}

void hs_evaluate_wake(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long script_name_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;
	hs_syntax_node *script_name_node = hs_syntax_get(script_name_index);

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 670, function_index==_hs_function_wake);
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 671, TEST_BIT(script_name_node->flags, _hs_syntax_node_primitive_bit));
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 672, script_name_node->type==_hs_type_script);

	long script_thread_index_to_wake = hs_find_thread_by_script((short)script_name_node->data);
	if (script_thread_index_to_wake != NONE)
	{
		hs_wake(script_thread_index_to_wake);
	}

	hs_return(thread_index, 0);
}

void hs_evaluate_inspect(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *result = (long *)hs_stack_allocate(thread_index, sizeof(long));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 846, function_index==_hs_function_inspect);

	if (initialize)
	{
		hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index, result);
	}
	else
	{
		hs_syntax_node *expression_node = hs_syntax_get(hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index);

		if (TEST_BIT(thread->flags, _hs_thread_display_expression_bit) && hs_type_inspectors[expression_node->type])
		{
			char printbuffer[1024];

			hs_type_inspectors[expression_node->type](expression_node->type, *result, printbuffer, sizeof(printbuffer));
			console_printf(printbuffer);
		}

		hs_return(thread_index, 0);
	}
}

void hs_evaluate_object_cast_up(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *result_index = (long *)hs_stack_allocate(thread_index, sizeof(long));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 879, function_index>=_hs_function_object_to_unit && function_index<=_hs_function_object_to_unit);

	if (initialize)
	{
		hs_evaluate(thread_index, hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index, result_index);
	}
	else
	{
		if (*result_index != NONE)
		{
			object_datum *object = object_get(*result_index);
			short desired_type = function_index - (_hs_function_object_to_unit - 1);

			if (TEST_BIT(hs_object_type_masks[desired_type], object->object.object_identifier.get_type()))
			{
				hs_return(thread_index, *result_index);
			}
			else
			{
				error(_error_silent, "attempt to convert object %s to type %s", tag_get_name(object->definition_index), hs_type_names[desired_type + FIRST_HS_OBJECT_TYPE]);
				hs_return(thread_index, NONE);
			}
		}
		else
		{
			hs_return(thread_index, NONE);
		}
	}
}

static long *hs_arguments_evaluate(long thread_index, short formal_parameter_count, short const *formal_parameters, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *evaluation_results = (long *)hs_stack_allocate(thread_index, formal_parameter_count * sizeof(long));
	short *argument_index = (short *)hs_stack_allocate(thread_index, sizeof(short));
	long *expression_index = (long *)hs_stack_allocate(thread_index, sizeof(long));

	if (evaluation_results && argument_index && expression_index)
	{
		if (initialize)
		{
			*argument_index = 0;
			*expression_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;
		}

		if (*argument_index < formal_parameter_count)
		{
			match_script_assert(THIS_FILE, 1268, thread_index, *expression_index!=NONE, "corrupted syntax tree.");

			if (script_demand(thread_index, hs_syntax_get(*expression_index)->type==formal_parameters[*argument_index], "unexpected actual parameters."))
			{
				hs_evaluate(thread_index, *expression_index, &evaluation_results[*argument_index]);
				*expression_index = hs_syntax_get(*expression_index)->next_node_index;
				(*argument_index)++;
				evaluation_results = NULL;
			}
		}
		else
		{
			match_script_assert(THIS_FILE, 1281, thread_index, *expression_index==NONE, "corrupted syntax tree.");
		}
	}

	return evaluation_results;
}

static bool script_error(long thread_index, char const *message, char const *condition)
{
	error(_error_silent, "script %s needs to be recompiled. (%s: %s)", hs_thread_format(thread_index), message ? message : "no reason given.", condition);

	return false;
}

char const *hs_string_argument(long const *value);

void hs_inspect_boolean(short type, long value, char *buffer, long buffer_size)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 692, type==_hs_type_boolean);

	if (*(bool *)&value)
	{
		csstrnzcpy(buffer, "true", buffer_size);
	}
	else
	{
		csstrnzcpy(buffer, "false", buffer_size);
	}
}

void hs_inspect_real(short type, long value, char *buffer, long buffer_size)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 711, type==_hs_type_real);
	csnzprintf(buffer, buffer_size, "%f", *(real *)&value);
}

void hs_inspect_short_integer(short type, long value, char *buffer, long buffer_size)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 723, type==_hs_type_short_integer);
	csnzprintf(buffer, buffer_size, "%d", *(short *)&value);
}

void hs_inspect_long_integer(short type, long value, char *buffer, long buffer_size)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 735, type==_hs_type_long_integer);
	csnzprintf(buffer, buffer_size, "%ld", value);
}

void hs_inspect_string(short type, long value, char *buffer, long buffer_size)
{
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 747, type==_hs_type_string);
	csstrnzcpy(buffer, hs_string_argument(&value), buffer_size);
}

void hs_inspect_enum(short type, long value, char *buffer, long buffer_size)
{
	short enum_value = (short)value;
	hs_enum_definition const *enum_definition = &hs_enum_table[type - FIRST_HS_ENUM_TYPE];

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 762, HS_TYPE_IS_ENUM(type));
	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 763, enum_value>=0 && enum_value<enum_definition->count);
	csstrnzcpy(buffer, enum_definition->identifiers[enum_value], buffer_size);
}

void hs_evaluate_debug_string(short function_index, long thread_index, bool initialize)
{
	hs_thread *thread = hs_thread_get(thread_index);
	long *parameters_index = (long *)hs_stack_allocate(thread_index, sizeof(long));
	long *string_count = (long *)hs_stack_allocate(thread_index, sizeof(long));
	char const **string_storage = (char const **)hs_stack_allocate(thread_index, MAXIMUM_NUMBER_OF_DEBUG_STRINGS * sizeof(char const *));

	match_assert(HS_LIBRARY_INTERNAL_RUNTIME_H, 919, (function_index>=_hs_function_debug_string__first) && (function_index<=_hs_function_debug_string__last));

	if (initialize)
	{
		*parameters_index = hs_syntax_get(hs_syntax_get(hs_stack_frame_get(&thread->stack)->expression_index)->data)->next_node_index;
		*string_count = 0;
		memset(string_storage, 0, MAXIMUM_NUMBER_OF_DEBUG_STRINGS * sizeof(char const *));
	}

	if (*parameters_index != NONE && *string_count < MAXIMUM_NUMBER_OF_DEBUG_STRINGS)
	{
		long parameter_result;

		hs_evaluate(thread_index, *parameters_index, &parameter_result);
		*parameters_index = hs_syntax_get(*parameters_index)->next_node_index;
		string_storage[(*string_count)++] = hs_string_argument(&parameter_result);
	}
	else
	{
		hs_return(thread_index, NONE);
	}
}

void hs_runtime_require_gc(void)
{
	hs_runtime_globals.require_gc = true;
}

char const *hs_thread_format(long thread_index)
{
	char const *result = NULL;
	hs_thread *thread = hs_thread_get(thread_index);

	switch (thread->type)
	{
	case _hs_thread_type_script:
	case _hs_thread_type_runtime_internal_evaluate:
	case _hs_thread_type_command_script:
	{
		long script_index = hs_thread_get(thread_index)->script_index;

		if (script_index != NONE)
		{
			result = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script)->name;
		}
		else
		{
			result = "[unknown thread type]";
		}
		break;
	}
	case _hs_thread_type_global_initialize:
		result = "[global initialize]";
		break;
	case _hs_thread_type_runtime_evaluate:
		result = "[console command]";
		break;
	default:
		result = "[unknown thread type]";
		break;
	}

	return result;
}

bool hs_object_type_can_cast(short actual_type, short desired_type)
{
	match_assert(THIS_FILE, 1524, actual_type>=0 && actual_type<NUMBER_OF_HS_OBJECT_TYPES);
	match_assert(THIS_FILE, 1525, desired_type>=0 && desired_type<NUMBER_OF_HS_OBJECT_TYPES);

	short actual_type_mask = hs_object_type_masks[actual_type];
	short desired_type_mask = hs_object_type_masks[desired_type];

	return (actual_type_mask & desired_type_mask) == actual_type_mask;
}
