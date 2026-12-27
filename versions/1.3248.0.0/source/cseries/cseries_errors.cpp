#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "math/color_math.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries_errors.cpp"
#define REPORT_FILE_EXTENSION ".txt"

struct s_file_reference;
struct s_mutex_handle
{
	void *handle;
};

typedef unsigned char utf8;

void console_warning(char const *format, ...);
bool file_write(s_file_reference *file, unsigned long count, void const *buffer);
void stack_walk_dispose(void);
void mutex_dispose(s_mutex_handle mutex);
extern s_mutex_handle const k_invalid_mutex_handle;
void utf8_string_to_wchar_string(utf8 const *src, wchar_t *dst, long count);
char *csstrnzcat(char *, char const *, size_t);
void error_va(e_error_category category, e_error_priority priority, char const *format, char *arguments);
void error_va(e_error_category category, e_error_priority priority, wchar_t const *format, char *arguments);
void flush_error_file_cache(void);
s_file_reference *acquire_report_file_reference(e_error_category category);
void release_report_file_reference(e_error_category category, bool close_reference);

enum
{
	k_error_message_buffer_maximum_size = 2048,
	k_maximum_error_message_length = 1024,
	k_error_subfolder_length = 128,
	k_number_of_fatal_error_callbacks = 32,

	k_file_output_buffer_size = 2048,
	k_maximum_error_report_size = 0x200000,

	k_maximum_error_file_cache_entries = 1024,
	k_error_file_cache_string_buffer_size = 32768,
	k_maximum_error_file_cache_write_timeout = 5000,

	k_maximum_errors_per_interval = 5,
	k_error_interval_milliseconds = 2000,
	k_error_reset_milliseconds = 10000
};

struct s_error_category_constants
{
	e_error_category category;
	char const *name;
	real_rgb_color color;
	char const *path;
};

class c_file_output_buffer
{
public:
	c_file_output_buffer();
	~c_file_output_buffer();

	void initialize_from_reference(s_file_reference *reference);
	void release_reference();
	void write(long buffer_size, void const *buffer);
	void flush();

private:
	s_file_reference *m_file;
	char m_buffer[k_file_output_buffer_size];
	long m_buffer_length;
};

struct s_error_global_data
{
	bool initialized;
	bool output_to_debug_file;
	bool display_state;
	bool recursion_lock;
	bool overflow_suppression;
	bool streaming_restricted;
	bool cache_file_output;
	bool display_to_standard_error;
	short message_buffer_size;
	char message_buffer[k_error_message_buffer_maximum_size];
	wchar_t wide_message_buffer[k_error_message_buffer_maximum_size];
	long callback_count;
	void (*callbacks[k_number_of_fatal_error_callbacks])(void);
	bool display_disabled[k_error_category_count];
	bool output_to_generic_file_disabled[k_error_category_count];
	char subfolder[k_error_subfolder_length];
	s_mutex_handle mutex;
};

struct s_error_file_cache_entry
{
	e_error_category category;
	char const *string;
	char const *date;
};

struct s_error_file_cache
{
	unsigned long last_flush_time;
	unsigned long cached_categories;
	long entry_count;
	s_error_file_cache_entry entries[k_maximum_error_file_cache_entries];
	char entry_string_cache[k_error_file_cache_string_buffer_size];
	long entry_string_cache_size;
};

static_assert(sizeof(s_error_global_data) == 0x19C0, "error globals");
static_assert(sizeof(s_error_file_cache) == 0xE018, "error file cache");

s_error_global_data error_globals;
s_error_file_cache g_error_file_cache;

static s_error_category_constants const k_category_constants[k_error_category_count] =
{
	{ _error_category_generic, "generic", { 1.0f, 1.0f, 1.0f }, "" },
	{ _error_category_internal_full, "generic", { 1.0f, 1.0f, 1.0f }, "" },
	{ _error_category_internal_subfolder, "generic", { 1.0f, 1.0f, 1.0f }, "debug" REPORT_FILE_EXTENSION },
	{ _error_category_animation, "animation", { 1.0f, 1.0f, 0.0f }, "animation_debug" REPORT_FILE_EXTENSION },
	{ _error_category_ai, "ai", { 1.0f, 0.63f, 0.48f }, "ai_debug" REPORT_FILE_EXTENSION },
	{ _error_category_shaders, "shaders", { 0.0f, 0.0f, 1.0f }, "shaders_debug" REPORT_FILE_EXTENSION },
	{ _error_category_geometry, "geometry", { 0.0f, 0.0f, 0.8f }, "geometry_debug" REPORT_FILE_EXTENSION },
	{ _error_category_environment, "environment", { 0.0f, 0.0f, 0.6f }, "environment_debug" REPORT_FILE_EXTENSION },
	{ _error_category_objects, "objects", { 0.4f, 0.1f, 0.4f }, "objects_debug" REPORT_FILE_EXTENSION },
	{ _error_category_networking, "networking", { 1.0f, 0.4f, 0.7f }, "networking_debug_%s" REPORT_FILE_EXTENSION },
	{ _error_category_tags, "tags", { 1.0f, 0.0f, 1.0f }, "tag_debug" REPORT_FILE_EXTENSION },
	{ _error_category_ui, "ui", { 1.0f, 0.5f, 0.0f }, "ui_debug" REPORT_FILE_EXTENSION },
	{ _error_category_sound, "sound", { 0.7f, 0.7f, 0.7f }, "sound_debug" REPORT_FILE_EXTENSION },
	{ _error_category_multiplayer, "multiplayer", { 0.8f, 0.1f, 0.6f }, "multiplayer_debug" REPORT_FILE_EXTENSION },
	{ _error_category_effects, "effects", { 0.0f, 0.0f, 0.8f }, "effects_debug" REPORT_FILE_EXTENSION },
	{ _error_category_animation_audio_content, "animation_audio_content", { 0.7f, 0.7f, 0.5f }, "animation_audio_content_debug" REPORT_FILE_EXTENSION },
	{ _error_category_environment_materials, "environment_materials", { 0.0f, 0.0f, 0.6f }, "environment_materials_debug" REPORT_FILE_EXTENSION },
	{ _error_category_object_materials, "object_materials", { 0.4f, 0.1f, 0.4f }, "object_materials_debug" REPORT_FILE_EXTENSION },
	{ _error_category_design, "design", { 1.0f, 0.63f, 0.48f }, "design_debug" REPORT_FILE_EXTENSION },
	{ _error_category_localization, "localization", { 0.0f, 0.0f, 0.0f }, "localization_debug" REPORT_FILE_EXTENSION }
};

c_file_output_buffer::c_file_output_buffer()
{
	m_file = NULL;
	m_buffer_length = 0;
}

c_file_output_buffer::~c_file_output_buffer()
{
	flush();
}

void c_file_output_buffer::initialize_from_reference(s_file_reference *reference)
{
	match_assert(THIS_FILE, 248, reference);

	flush();
	m_file = reference;
	m_buffer_length = 0;
}

void c_file_output_buffer::release_reference()
{
	if (m_file)
	{
		flush();
		m_file = NULL;
		m_buffer_length = 0;
	}
}

void c_file_output_buffer::write(long buffer_size, void const *buffer)
{
	match_assert(THIS_FILE, 273, m_file);

	if (m_file)
	{
		if (m_buffer_length + buffer_size > sizeof(m_buffer))
		{
			flush();
		}

		if (m_buffer_length + buffer_size <= sizeof(m_buffer))
		{
			csmemcpy(&m_buffer[m_buffer_length], buffer, buffer_size);
			m_buffer_length += buffer_size;
		}
		else
		{
			match_assert(THIS_FILE, 289, m_buffer_length==0);

			file_write(m_file, buffer_size, buffer);
		}
	}
}

void c_file_output_buffer::flush()
{
	if (m_buffer_length > 0)
	{
		match_assert(THIS_FILE, 302, m_file);

		if (m_file)
		{
			file_write(m_file, m_buffer_length, m_buffer);
		}

		m_buffer_length = 0;
	}
}

void error_specificy_subfolder(char const *subfolder)
{
	if (!subfolder)
	{
		error_globals.subfolder[0] = '\0';
	}
	else
	{
		csstrnzcpy(error_globals.subfolder, subfolder, sizeof(error_globals.subfolder));
	}
}

void errors_dispose(void)
{
	flush_error_file_cache();
	stack_walk_dispose();
	error_globals.initialized = false;
	mutex_dispose(error_globals.mutex);
	error_globals.mutex = k_invalid_mutex_handle;
}

void errors_flush(void)
{
	flush_error_file_cache();
}

bool errors_add_fatal_error_callback(void (*proc)(void))
{
	bool success = false;

	match_assert(THIS_FILE, 619, error_globals.callback_count >= 0);

	if (error_globals.callback_count < k_number_of_fatal_error_callbacks)
	{
		error_globals.callbacks[error_globals.callback_count] = proc;
		error_globals.callback_count++;
		success = true;
	}
	else
	{
		match_vwarn(THIS_FILE, 630, false, NULL);
	}

	return success;
}

void call_fatal_error_callbacks(void)
{
	for (long callback_index = 0; callback_index < error_globals.callback_count; callback_index++)
	{
		if (error_globals.callbacks[callback_index])
		{
			error_globals.callbacks[callback_index]();
		}
	}
}

void error(e_error_priority priority, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(_error_category_generic, priority, format, arglist);
	va_end(arglist);
}

void error(e_error_category category, e_error_priority priority, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(category, priority, format, arglist);
	va_end(arglist);
}

void error(e_error_priority priority, wchar_t const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(_error_category_generic, priority, format, arglist);
	va_end(arglist);
}

void error(e_error_category category, e_error_priority priority, wchar_t const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(category, priority, format, arglist);
	va_end(arglist);
}

real_rgb_color error_color(e_error_category category)
{
	match_assert(THIS_FILE, 718, category < NUMBEROF(k_category_constants));

	return k_category_constants[category].color;
}

void error_enable_display(e_error_category category, bool enable)
{
	match_assert(THIS_FILE, 728, (category >= 0) && (category < k_error_category_count));

	error_globals.display_disabled[category] = !enable;
}

void error_enable_output_to_generic_file(e_error_category category, bool enable)
{
	match_assert(THIS_FILE, 741, category>=0 && category<k_error_category_count);

	error_globals.output_to_generic_file_disabled[category] = !enable;
}

e_error_category error_category_from_string(char const *name)
{
	e_error_category result = k_error_category_count;

	for (e_error_category category = _error_category_generic; category < k_error_category_count; category = (e_error_category)(category + 1))
	{
		if (csstricmp(name, k_category_constants[category].name) == 0)
		{
			result = category;
			break;
		}
	}

	return result;
}

void error_enable_display_by_string(char const *name, bool enable)
{
	e_error_category category = error_category_from_string(name);

	if (category >= 0 && category < k_error_category_count)
	{
		error_enable_display(category, enable);
	}
	else
	{
		console_warning("category %s was unknown", name);
	}
}

void errors_output_to_debug_file(bool output_to_debug_file)
{
	error_globals.output_to_debug_file = output_to_debug_file;
}

void errors_overflow_suppression_enable(bool overflow_suppression)
{
	error_globals.overflow_suppression = overflow_suppression;
}

char const *error_get(void)
{
	return error_globals.message_buffer;
}

/* the name is ours */
wchar_t const *error_get_wide(void)
{
	utf8_string_to_wchar_string((utf8 const *)error_globals.message_buffer, error_globals.wide_message_buffer, NUMBEROF(error_globals.wide_message_buffer));

	return error_globals.wide_message_buffer;
}

static void reset_error_state(void)
{
	error_globals.message_buffer_size = 0;
	error_globals.message_buffer[0] = '\0';
}

void errors_clear(void)
{
	flush_error_file_cache();
	reset_error_state();
}

void errors_idle(void)
{
	if (error_globals.cache_file_output)
	{
		unsigned long current_time = system_milliseconds();

		if (current_time - g_error_file_cache.last_flush_time >= k_maximum_error_file_cache_write_timeout)
		{
			flush_error_file_cache();
		}
	}
}

void errors_allow_streaming(void)
{
	error_globals.streaming_restricted = false;
}

void write_raw_to_error_file(c_file_output_buffer *file_buffer, e_error_category category, char const *string, char const *date, bool flush)
{
	if (error_globals.output_to_debug_file)
	{
		char const *output_string = NULL;
		char buffer[1024];

		if (date)
		{
			csstrnzcpy(buffer, date, sizeof(buffer));
			csstrnzcat(buffer, "  ", sizeof(buffer));
			csstrnzcat(buffer, string, sizeof(buffer));
			output_string = buffer;
		}
		else
		{
			output_string = string;
		}

		match_assert(THIS_FILE, 1090, output_string);

		if (file_buffer)
		{
			file_buffer->write(strlen_debug(output_string), output_string);
		}
		else
		{
			s_file_reference *file = acquire_report_file_reference(category);

			file_write(file, strlen_debug(output_string), output_string);
			release_report_file_reference(category, flush);
		}
	}
}
