#include "mcc/vista.h"

/*
NETWORK_EVENT.CPP
*/

/* ---------- headers */

#include <ctype.h>
#include <stdarg.h>

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_time.h"
#include "main/console.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport_security.h"
#include "render/render.h"

/* ---------- constants */

enum
{
	k_network_event_maximum_length = 2048,
	k_network_event_maximum_categories = 1024,
	k_network_event_category_maximum_depth = 8,
	k_network_event_category_name_maximum_length = 64,
};

enum
{
	_network_event_response_display_bit = 0,
	_network_event_response_log_bit,
	_network_event_response_data_mine_bit,
	_network_event_response_critical_bit,
	k_network_event_response_flag_count,
};

/* ---------- macros */

#define strnlen csstrnlen

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_event.cpp"

/* ---------- types */

struct s_network_event_category
{
	short identifier;
	short depth;
	char name[k_network_event_category_name_maximum_length];
	long current_display_level;
	long current_log_level;
	long parent_index;
	long first_child_index;
	long sibling_index;
};

/* ---------- prototypes */

void network_event_generate(e_network_event_level event_level, long event_category_index, char const *format, char *arguments);
void network_event_set_properties_recursive(long category_index, long display_level, long log_level, bool set_siblings);
long network_event_category_from_name(char const *event_name, bool create_if_missing);
void network_event_recalculate_minimum_level(void);
void network_event_recalculate_minimum_category_level(void);

/* ---------- globals */

char const *k_network_event_level_names[k_network_event_level_count] =
{
	"verbose",
	"status",
	"message",
	"warning",
	"error",
	"critical",
};

char const *k_network_event_level_severity_strings[k_network_event_level_count] =
{
	"verbose",
	"status ",
	"message",
	"WARNING",
	"-ERROR-",
	"-FATAL-",
};

s_network_event_globals network_event_globals =
{
	false,
	true,
#ifdef DEBUG
	_network_event_level_warning,
	_network_event_level_message,
	_network_event_level_message,
#else
	_network_event_level_error,
	_network_event_level_error,
	_network_event_level_error,
#endif
	NONE,
	NONE,
	NULL,
};

/* ---------- public code */

c_network_event::c_network_event(void)
{
	m_event_level = _network_event_level_none;
	m_category_initialized = false;
	m_event_category_index = NONE;
}

void c_network_event::generate(char *format, ...)
{
	if (network_event_globals.initialized && !m_category_initialized)
	{
		m_event_category_index = network_event_category_from_name(format, true);
		m_category_initialized = true;
	}

	va_list arguments;
	va_start(arguments, format);
	network_event_generate(m_event_level, m_event_category_index, format, arguments);
	va_end(arguments);
}

void network_event_set_display_level_by_name(char const *event_name, long display_level)
{
	long category_index = network_event_category_from_name(event_name, true);
	if (category_index != NONE && display_level >= 0 && display_level < k_network_event_level_count)
	{
		network_event_set_properties_recursive(category_index, display_level, NONE, false);
		network_event_recalculate_minimum_category_level();
		network_event_recalculate_minimum_level();
	}
	else
	{
		error(_error_silent, "### ERROR invalid network event category '%s'", event_name);
	}
}

void network_event_set_log_level_by_name(char const *event_name, long log_level)
{
	long category_index = network_event_category_from_name(event_name, true);
	if (category_index != NONE && log_level >= 0 && log_level < k_network_event_level_count)
	{
		network_event_set_properties_recursive(category_index, NONE, log_level, false);
		network_event_recalculate_minimum_category_level();
		network_event_recalculate_minimum_level();
	}
	else
	{
		error(_error_silent, "### ERROR invalid network event category '%s'", event_name);
	}
}
