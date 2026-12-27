#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "../../cseries/async_helpers.h"
#include "memory/static_arrays.h"
#include "saved_games/determinism_debug/determinism_debug_log.h"

/* the C library's own functions, not those of cseries */
#undef memcmp
#undef memset

/* ---------- constants */

enum
{
	k_random_use_history_count = 32
};

/* ---------- types */

/* The names of this file are guesses, those of the members of a random use come from the messages. */
struct s_random_use
{
	long seed;
	char type[32];
	char purpose[32];
	char source_file[32];
	long source_line;
};

struct s_random_use_history_entry
{
	long tick;
	s_random_use random_use;
	long sequence_number;
};

struct s_random_use_history
{
	c_static_array<s_random_use_history_entry, k_random_use_history_count> entries;
	long next_sequence_number;
};

static_assert(sizeof(s_random_use) == 0x68, "random use");
static_assert(sizeof(s_random_use_history_entry) == 0x70, "random use history entry");

/* ---------- globals */

extern s_random_use_history g_determinism_random_use_history;
extern c_async_buffer_set g_determinism_compare_file_1;
extern c_async_buffer_set g_determinism_compare_file_2;

/* ---------- code */

/* Keeps the last uses, in place of the oldest one when the history is full. */
static void determinism_log_add_random_use_to_history(long tick, s_random_use const *random_use)
{
	long oldest_sequence_number = NONE;
	long history_index = NONE;

	for (long index = 0; index < k_random_use_history_count; index++)
	{
		long sequence_number = g_determinism_random_use_history.entries[index].sequence_number;

		if (sequence_number == NONE)
		{
			history_index = index;
			break;
		}

		if (oldest_sequence_number == NONE || sequence_number < oldest_sequence_number)
		{
			oldest_sequence_number = sequence_number;
			history_index = index;
		}
	}

	s_random_use_history_entry *entry = &g_determinism_random_use_history.entries[history_index];

	entry->tick = tick;
	entry->random_use = *random_use;
	entry->sequence_number = g_determinism_random_use_history.next_sequence_number;
	g_determinism_random_use_history.next_sequence_number++;
}

/* False only when one of the files ends. */
bool determinism_log_compare_random_use(char const *file_1_name, char const *file_2_name, long const *tick)
{
	s_random_use random_use_1 = {};
	s_random_use random_use_2 = {};
	long bytes_read = 0;

	g_determinism_compare_file_1.read(&random_use_1, sizeof(random_use_1), &bytes_read);
	if (bytes_read != sizeof(random_use_1))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read random use from %s", file_1_name);
		return false;
	}

	bytes_read = 0;
	g_determinism_compare_file_2.read(&random_use_2, sizeof(random_use_2), &bytes_read);
	if (bytes_read != sizeof(random_use_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read random use from %s", file_2_name);
		return false;
	}

	bool equal = memcmp(&random_use_1, &random_use_2, sizeof(random_use_1)) == 0;

	if (!equal)
	{
		if (random_use_1.seed != random_use_2.seed)
		{
			determinism_log_printf(_determinism_log_failure, "random usage: seed mismatch %d != %d", random_use_1.seed, random_use_2.seed);
		}

		if (strncmp_debug(random_use_1.type, random_use_2.type, sizeof(random_use_1.type)))
		{
			determinism_log_printf(_determinism_log_failure, "random usage: type mismatch %s != %s", random_use_1.type, random_use_2.type);
		}

		if (strncmp_debug(random_use_1.purpose, random_use_2.purpose, sizeof(random_use_1.purpose)))
		{
			determinism_log_printf(_determinism_log_failure, "random usage: purpose mismatch %s != %s", random_use_1.purpose, random_use_2.purpose);
		}

		if (strncmp_debug(random_use_1.source_file, random_use_2.source_file, sizeof(random_use_1.source_file)))
		{
			determinism_log_printf(_determinism_log_failure, "random usage: source file mismatch %s != %s", random_use_1.source_file, random_use_2.source_file);
		}

		if (random_use_1.source_line != random_use_2.source_line)
		{
			determinism_log_printf(_determinism_log_failure, "random usage: source line mismatch %d != %d", random_use_1.source_line, random_use_2.source_line);
		}

		return true;
	}

	determinism_log_add_random_use_to_history(*tick, &random_use_1);

	return equal;
}
