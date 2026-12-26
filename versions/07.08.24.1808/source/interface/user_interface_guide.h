#ifndef __USER_INTERFACE_GUIDE_H__
#define __USER_INTERFACE_GUIDE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- types */

/* The names of the class and its functions are ours. */
class c_user_interface_guide
{
public:
	bool has_multiplayer_privilege(void);

	byte unknown0[0x8];
	e_xlive_signin_state signin_state;
};

/* ---------- prototypes */

c_user_interface_guide *user_interface_guide_get(void);

#endif // __USER_INTERFACE_GUIDE_H__
