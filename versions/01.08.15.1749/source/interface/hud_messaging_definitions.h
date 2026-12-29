#ifndef __HUD_MESSAGING_DEFINITIONS_H__
#define __HUD_MESSAGING_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define HUD_STATE_MESSAGES_TAG 0x686d7420 /* 'hmt ' */

/* ---------- types */

struct hud_state_message_definition
{
	char name[32];
	unsigned short text_start_index;
	unsigned short element_start_index;
	byte element_count;
	byte unused[27];
};

struct hud_state_message_element
{
	byte type;
	byte data;
};

/* hud_state_message_element.type */
enum
{
	_hud_message_type_text = 0,
	_hud_message_type_icon
};

struct hud_state_messages
{
	struct tag_data text_data;
	struct tag_block elements;
	struct tag_block messages;                            /* hud_state_message_definition */
	byte unknown_2c[84];
};

#endif
