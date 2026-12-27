#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_dialogue.h"
#include "ai/cl_engine.h"
#include "hs/hs.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_ai.h"

/* the C library's own functions, not those of cseries */
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\determinism_debug\\determinism_debug_consumer_ai.cpp"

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

/* ---------- globals */

c_game_state_consumer_actors g_actors_consumer;
c_game_state_consumer_command_scripts g_command_scripts_consumer;
c_game_state_consumer_hs_threads g_hs_threads_consumer;

/* ---------- code */

void c_game_state_consumer_actors::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	c_mcc_profile_section_scoped profile_scope(L"actors_get_det_item_data");

	c_game_state_consumer_datum_array<actor_datum>::get_item(index, game_state_base_address, data_out, max_size, size_out);

	/* the thresholds behind the counted ones are left from earlier paths */
	path_error_info *error_info = &((actor_datum *)data_out)->control.path.path.error_info;
	memset(&error_info->failed_threshold[error_info->num_thresholds], 0, sizeof(path_step_source) * (MAXIMUM_PATH_ERROR_THRESHOLDS - error_info->num_thresholds));
}

/* whether a thread exists matters, its index does not */
unsigned long c_game_state_consumer_command_scripts::checksum(unsigned long initial_checksum, long index, void *game_state_base_address)
{
	static command_script_datum mask;
	static command_script_datum values;

	command_script_datum const *command_script = (command_script_datum const *)datum_get_absolute((s_data_array *)game_state_base_address, DATUM_INDEX_TO_ABSOLUTE_INDEX(index));

	if (command_script->thread_index != NONE)
	{
		mask.thread_index = NONE;
		values.thread_index = 0;

		return hash_constant_size_masked<sizeof(command_script_datum)>(initial_checksum, command_script, &mask, &values);
	}

	return hash_constant_size<sizeof(command_script_datum)>(initial_checksum, command_script);
}

void c_game_state_consumer_command_scripts::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	c_mcc_profile_section_scoped profile_scope(L"cs_get_det_item_data");

	c_game_state_consumer_datum_array<command_script_datum>::get_item(index, game_state_base_address, data_out, max_size, size_out);

	command_script_datum *command_script = (command_script_datum *)data_out;
	if (command_script->thread_index != NONE)
	{
		command_script->thread_index = 0;
	}
}

void c_game_state_consumer_hs_threads::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	c_mcc_profile_section_scoped profile_scope(L"hs_get_det_item_data");

	c_game_state_consumer_datum_array<hs_thread>::get_item(index, game_state_base_address, data_out, max_size, size_out);

	hs_thread *thread = (hs_thread *)data_out;
	/* the reference to the stack frame, as far as it is in use */
	memset(&thread->stack, 0, sizeof(long));
	memset(thread->stack_data, 0, sizeof(thread->stack_data));
}
