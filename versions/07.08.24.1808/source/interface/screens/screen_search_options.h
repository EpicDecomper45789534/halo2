#ifndef __SCREEN_SEARCH_OPTIONS_H__
#define __SCREEN_SEARCH_OPTIONS_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_widget_window.h"

/* ---------- classes */

class c_screen_search_options : public c_screen_widget
{
public:
	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
};

#endif // __SCREEN_SEARCH_OPTIONS_H__
