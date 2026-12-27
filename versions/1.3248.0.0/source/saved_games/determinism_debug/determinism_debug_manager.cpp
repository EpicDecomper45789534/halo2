#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "../../cseries/async_helpers.h"
#include "main/console.h"
#include "memory/static_arrays.h"

#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\determinism_debug\\determinism_debug_manager.cpp"

enum { k_maximum_determinism_consumers = 22 };

class c_determinism_debug_consumer_interface
{
public:
	virtual void unknown_00() = 0;
	virtual void unknown_08() = 0;
	virtual void unknown_10() = 0;
	virtual void unknown_18() = 0;
	virtual void unknown_20() = 0;
	virtual void unknown_28() = 0;
	virtual void unknown_30() = 0;
	virtual void unknown_38() = 0;
	virtual long get_type_size(void const *base_address) = 0;
};

struct s_determinism_consumer_definition
{
	char const *name;
	c_determinism_debug_consumer_interface *consumer_interface;
};

extern s_determinism_consumer_definition g_determinism_consumer_definitions[];
extern long g_determinism_consumer_count;


// The consumer layout follows registration, sample-level changes and the reset loop.
struct s_determinism_debug_consumer
{
	char name[32];
	void *base_address;
	long allocation_size;
	byte sample_flags[256];
	struct s_sample { long index; long checksum; } samples[2048];
	long sample_count;
	long sample_position;
	long payload_count;
	c_determinism_debug_consumer_interface *consumer_interface;
	long sample_level;
};
static_assert(sizeof(s_determinism_debug_consumer) == 0x4148, "consumer");

struct s_determinism_debug_settings
{
	bool logging;
	bool trace;
	bool game_state_checksum;
	bool unknown;
	bool compare_on_oos;
	bool verification_active;
	bool unknown2;
	bool world_state_changed;
};

extern c_normal_allocation *g_normal_allocation;
extern c_async_buffer_set g_determinism_log_file;

c_static_array<s_determinism_debug_consumer, k_maximum_determinism_consumers> g_determinism_consumers;
long g_determinism_log_file_index;
long g_determinism_last_tick;
long g_determinism_trace_flags;
long g_determinism_last_sample;
byte g_determinism_sample_storage[0x2804];
s_determinism_debug_settings g_determinism_debug_settings;

static void determinism_debug_clear_consumer(s_determinism_debug_consumer *consumer)
{
	s_determinism_debug_consumer::s_sample empty = { NONE, NONE };

	match_assert(THIS_FILE, 923, consumer);

	consumer->sample_count = 0;
	consumer->sample_position = 0;
	memset(consumer->sample_flags, 0, sizeof(consumer->sample_flags));
	for (long index = 0; index < 2048; index++)
	{
		consumer->samples[index] = empty;
	}
}

void determinism_debug_manager_initialize(void)
{
	memset(&g_determinism_consumers, 0, sizeof(g_determinism_consumers));
	g_determinism_debug_settings.compare_on_oos = false;
	g_determinism_debug_settings.verification_active = false;
	g_determinism_debug_settings.unknown2 = false;
	g_determinism_debug_settings.world_state_changed = true;
	g_determinism_log_file.allocate_storage(g_normal_allocation, 0x80000);
	g_determinism_last_tick = NONE;
	g_determinism_log_file_index = 0;
	g_determinism_trace_flags = 0;
	g_determinism_last_sample = NONE;
	memset(g_determinism_sample_storage, 0, sizeof(g_determinism_sample_storage));
}

void determinism_debug_manager_dispose(void)
{
	g_determinism_log_file.release_storage(g_normal_allocation);
}

void determinism_debug_manager_initialize_for_new_map(void)
{
	for (long index = 0; index < k_maximum_determinism_consumers; index++)
	{
		s_determinism_debug_consumer *consumer = &g_determinism_consumers[index];
		consumer->payload_count = 0;
		determinism_debug_clear_consumer(consumer);
	}

	g_determinism_last_tick = NONE;
	g_determinism_debug_settings.world_state_changed = true;
}

void determinism_debug_manager_dispose_from_old_map(void)
{
	if (g_determinism_log_file.ready_to_write())
	{
		g_determinism_log_file.close_file();
		g_determinism_log_file_index++;
	}
}

void determinism_debug_manager_enable_logging(bool enable)
{
	g_determinism_debug_settings.logging = enable;
	console_printf("determinism logging %s", enable ? "enabled" : "disabled");
}

void determinism_debug_manager_enable_trace(bool enable)
{
	g_determinism_debug_settings.trace = enable;
	console_printf("determinism tracing %s", enable ? "enabled" : "disabled");
}

void determinism_debug_manager_enable_game_state_checksum(bool enable)
{
	g_determinism_debug_settings.game_state_checksum = enable;
	console_printf("determinism checksums %s", enable ? "enabled" : "disabled");
}

void determinism_debug_manager_enable_log_file_comparision_on_oos(bool enable)
{
	g_determinism_debug_settings.compare_on_oos = enable;
	console_printf("log file comparision on oos %s", enable ? "ENABLED" : "DISABLED");
}

void determinism_debug_manager_notify_world_state_change(void)
{
	g_determinism_debug_settings.world_state_changed = true;
}

void determinism_debug_manager_set_trace_flags(long trace_flags)
{
	g_determinism_trace_flags = trace_flags;
	console_printf("determinism trace mask %x", trace_flags);
}

struct c_string_builder
{
	char text[256];

	c_string_builder(char const *format, ...);
	operator char const *() const
	{
		return text;
	}
};

void determinism_debug_register_consumer(char const *consumer_name, void *base_address, long allocation_size)
{
	match_assert(THIS_FILE, 164, consumer_name);
	match_assert(THIS_FILE, 165, base_address);
	match_assert(THIS_FILE, 166, allocation_size > 0);

	for (long index = 0; index < g_determinism_consumer_count; index++)
	{
		if (!strcmp_debug(consumer_name, g_determinism_consumer_definitions[index].name))
		{
			s_determinism_debug_consumer *consumer = &g_determinism_consumers[index];
			match_assert(THIS_FILE, 174, consumer->consumer_interface == NULL);

			csstrnzcpy(consumer->name, consumer_name, sizeof(consumer->name));
			consumer->consumer_interface = g_determinism_consumer_definitions[index].consumer_interface;
			consumer->base_address = base_address;
			consumer->allocation_size = allocation_size;
			consumer->payload_count = 0;
			determinism_debug_clear_consumer(consumer);
			consumer->sample_level = 0;
			long type_size = consumer->consumer_interface->get_type_size(base_address);
			if (type_size > 0)
			{
				match_vassert(THIS_FILE, 191, allocation_size == type_size, c_string_builder("%s: consumer type size 0x%08X does allocation size 0x%08X", consumer_name, type_size, allocation_size));
			}
		}
	}
}

void determinism_debug_manager_set_consumer_sample_level(char const *consumer_name, long sample_level)
{
	bool all_consumers = !strcmp_debug(consumer_name, "*");
	if (sample_level >= 0 && sample_level < 3)
	{
		bool found = false;
		for (long index = 0; index < g_determinism_consumer_count; index++)
		{
			s_determinism_debug_consumer *consumer = &g_determinism_consumers[index];
			if (all_consumers || !strcmp_debug(consumer->name, consumer_name))
			{
				consumer->sample_level = sample_level;
				found = true;
				console_printf("consumer %s sample level set to %d", consumer_name, sample_level);
				if (!all_consumers)
				{
					break;
				}
			}
		}
		if (!found)
		{
			error(_error_category_generic, _error_silent, "determinism: failed to set sample level %d for consumer %s", sample_level, consumer_name);
		}
	}
	else
	{
		error(_error_category_generic, _error_silent, "determinism: invalid sample level (%d)", sample_level);
	}
}
