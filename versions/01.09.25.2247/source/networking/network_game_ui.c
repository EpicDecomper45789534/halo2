/*
NETWORK_GAME_UI.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "networking/network_game_ui.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

#define UNICODE_STRING_LIST_TAG 'ustr'

/* ---------- public code */

unsigned short *network_game_get_random_player_name(
	void)
{
	unsigned short *name = L"";
	long tag_index = tag_loaded(UNICODE_STRING_LIST_TAG, "ui\\random_player_names");

	if (tag_index != NONE)
	{
		short *string_count = (short *)tag_get(UNICODE_STRING_LIST_TAG, tag_index);

		if (string_count)
		{
			short last_string_index = (short)(*string_count - 1);

			name = unicode_string_list_get_string(tag_index,
				seed_random_range(get_global_local_random_seed_address(), 0, last_string_index));
		}
	}

	return name;
}
