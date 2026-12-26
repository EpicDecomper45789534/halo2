#ifndef __USER_INTERFACE_TEXT_CHAT_RECEIVER_H__
#define __USER_INTERFACE_TEXT_CHAT_RECEIVER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- classes */

/* New in 2007; the names are ours, except for that of the file. */
class c_user_interface_text_chat_receiver
{
public:
	void update(void);

	void set_changed(void);

private:
	byte m_unknown0[0x1E04];
	bool m_changed;
};

/* ---------- prototypes */

c_user_interface_text_chat_receiver *user_interface_get_text_chat_receiver(void);

#endif // __USER_INTERFACE_TEXT_CHAT_RECEIVER_H__
