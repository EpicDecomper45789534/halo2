#ifndef __SCREEN_BUNGIE_NEWS_H__
#define __SCREEN_BUNGIE_NEWS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget_window.h"

/* ---------- classes */

/* only what user_interface_networking.cpp needs, until agent 25's header is there */
class c_screen_bungie_news : public c_screen_with_menu
{
public:
	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
};

#endif // __SCREEN_BUNGIE_NEWS_H__
