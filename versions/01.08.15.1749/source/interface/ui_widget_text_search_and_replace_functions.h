#ifndef __UI_WIDGET_TEXT_SEARCH_AND_REPLACE_FUNCTIONS_H__
#define __UI_WIDGET_TEXT_SEARCH_AND_REPLACE_FUNCTIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"

#include <wchar.h>

/* ---------- constants */

enum
{
	_widget_replace_function_null = 0,
	_widget_replace_function_widget_controller,
	NUMBER_OF_WIDGET_REPLACE_FUNCTIONS
};

/* ---------- prototypes */

struct widget_instance;

wchar_t *ui_widget_search_and_replace_invoke(struct widget_instance *widget, short function);

#endif
