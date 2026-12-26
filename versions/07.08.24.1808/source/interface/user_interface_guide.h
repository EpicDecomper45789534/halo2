#ifndef __USER_INTERFACE_GUIDE_H__
#define __USER_INTERFACE_GUIDE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

/* The names of the class and its functions are ours. */
class c_user_interface_guide
{
public:
	bool has_multiplayer_privilege(void);
	bool set_custom_action(long action_index, wchar_t const *text, unsigned long flags, void (*callback)(void *));
	void show_party_management(long first_player_index, long second_player_index, void (*callback)(void *));

	char const *get_gamertag(void) const
	{
		return gamertag;
	}

	byte unknown0[0x8];
	e_xlive_signin_state signin_state;
	byte unknownC[0x42];
	char gamertag[16];
};

/* ---------- prototypes */

c_user_interface_guide *user_interface_guide_get(void);
void user_interface_guide_get_string(string_id id, c_static_wchar_string<512> *text);

#endif // __USER_INTERFACE_GUIDE_H__
