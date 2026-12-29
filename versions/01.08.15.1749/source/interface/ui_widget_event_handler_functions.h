#ifndef __UI_WIDGET_EVENT_HANDLER_FUNCTIONS_H__
#define __UI_WIDGET_EVENT_HANDLER_FUNCTIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	NUMBER_OF_UI_WIDGET_EVENT_HANDLER_FUNCTIONS = 95
};

/* ---------- types */

struct widget_instance;
struct event_record;

typedef boolean (*ui_widget_event_handler_function)(struct widget_instance *widget, struct event_record *event);

/* ---------- prototypes */

boolean ui_widget_event_handler_function_invoke(struct widget_instance *widget, struct event_record *event, short function);

/* ---------- globals */

extern struct enum_definition event_handler_functions;

#endif
