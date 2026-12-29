#ifndef __UI_WIDGET_EVENT_HANDLER_FUNCTIONS_H__
#define __UI_WIDGET_EVENT_HANDLER_FUNCTIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	NUMBER_OF_UI_WIDGET_EVENT_HANDLER_FUNCTIONS = 102
};

/* ---------- types */

struct widget_instance;
struct event_record;

typedef boolean (*ui_widget_event_handler_function)(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);

/* ---------- prototypes */

void reset_last_player1_profile_index(void);
boolean ui_widget_event_handler_function_invoke(struct widget_instance *widget, struct event_record *event, short function, boolean *widget_deleted);

/* ---------- globals */

extern struct enum_definition event_handler_functions;

#endif
