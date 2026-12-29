/*
UI_WIDGET_TEXT_SEARCH_AND_REPLACE_FUNCTIONS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/ui_widget.h"
#include "interface/ui_widget_text_search_and_replace_functions.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\ui_widget_text_search_and_replace_functions.c"

/* ---------- prototypes */

static wchar_t *widget_replace_function_null(struct widget_instance *widget);
static wchar_t *widget_controller(struct widget_instance *widget);

/* ---------- globals */

static wchar_t *(*widget_replace_functions[NUMBER_OF_WIDGET_REPLACE_FUNCTIONS])(struct widget_instance *) =
{
	widget_replace_function_null,
	widget_controller
};

static wchar_t widget_controller_string[2];

/* ---------- public code */

wchar_t *ui_widget_search_and_replace_invoke(
	struct widget_instance *widget,
	short function)
{
	wchar_t *result;

	match_assert(THIS_FILE, 42, widget);

	if (function >= 0 && function < NUMBEROF(widget_replace_functions))
	{
		result = widget_replace_functions[function](widget);
	}
	else
	{
		result = L"<invalid>";
	}

	return result;
}

/* ---------- private code */

static wchar_t *widget_replace_function_null(
	struct widget_instance *widget)
{
	return L"";
}

static wchar_t *widget_controller(
	struct widget_instance *widget)
{
	switch (widget->local_player_index)
	{
	case NONE:
	case 0:
		widget_controller_string[0] = L'1';
		widget_controller_string[1] = 0;
		break;

	case 1:
		widget_controller_string[0] = L'2';
		widget_controller_string[1] = 0;
		break;

	case 2:
		widget_controller_string[0] = L'3';
		widget_controller_string[1] = 0;
		break;

	case 3:
		widget_controller_string[0] = L'4';
		widget_controller_string[1] = 0;
		break;

	default:
		widget_controller_string[0] = L'?';
		widget_controller_string[1] = 0;
		break;
	}

	return widget_controller_string;
}
