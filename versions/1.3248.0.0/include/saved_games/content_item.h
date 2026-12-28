#ifndef __CONTENT_ITEM_H__
#define __CONTENT_ITEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

/* What a saved file tells about its content. The assertions name file_type, the other names are those of Halo 3's saved games. */
struct s_saved_game_item_metadata
{
	s_saved_game_item_metadata(void);
	void initialize(void);
	void initialize(long user_index, long file_type, wchar_t const *item_name, wchar_t const *item_description, unsigned __int64 item_size);

	unsigned __int64 unique_id;
	wchar_t name[16];
	char description[128];
	char author[16];
	long file_type;
	bool author_is_online;
	unsigned __int64 author_id;
	unsigned __int64 size_in_bytes;
	unsigned __int64 date;
	long length_seconds;
	long campaign_id;
	long map_id;
	long game_engine_type;
	long campaign_difficulty;
	short hopper_id;
	unsigned __int64 game_id;
};
static_assert(sizeof(s_saved_game_item_metadata) == 0xF8, "s_saved_game_item_metadata");

/* ---------- inline code */

inline s_saved_game_item_metadata::s_saved_game_item_metadata(void)
{
	initialize();
}

inline void s_saved_game_item_metadata::initialize(void)
{
	wchar_t *item_name = name;
	char *item_description = description;
	item_name[0] = 0;
	item_description[0] = 0;
	file_type = NONE;
	author[0] = 0;
	date = 0;
	length_seconds = 0;
	map_id = NONE;
	game_engine_type = 0;
}

#endif // __CONTENT_ITEM_H__
