#include "mcc/vista.h"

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
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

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
long *hs_arguments_evaluate(long thread_index, short formal_parameter_count, short const *formal_parameters, bool initialize);
bool script_error(long thread_index, char const *message, char const *condition);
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
