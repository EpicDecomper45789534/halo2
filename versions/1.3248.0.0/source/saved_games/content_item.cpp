#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/random_math.h"
#include "saved_games/content_item.h"
#include "text/unicode.h"

#include <string.h>
#undef memcmp

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\content_item.cpp"

/* ---------- code */

/* nothing shows its name */
unsigned __int64 content_item_generate_random_identifier(void)
{
	return ((unsigned __int64)_random(get_local_random_seed_address(), NULL, THIS_FILE, 234) << 32) | _random(get_local_random_seed_address(), NULL, THIS_FILE, 234);
}

/* nothing shows the names of these three */
long content_item_get_type_from_file_type(long file_type)
{
	long type = k_content_item_type_none;

	if (IN_RANGE_INCLUSIVE(file_type, _saved_game_file_type_halo3_first_variant, _saved_game_file_type_halo3_last_variant))
	{
		type = _content_item_type_variant;
	}
	else
	{
		switch (file_type)
		{
		case _saved_game_file_type_halo3_usermap:
			type = _content_item_type_usermap;
			break;
		case _saved_game_file_type_halo3_film:
			type = _content_item_type_film;
			break;
		case _saved_game_file_type_halo3_film_clip:
			type = _content_item_type_film_clip;
			break;
		case _saved_game_file_type_halo3_screenshot:
			type = _content_item_type_screenshot;
			break;
		}
	}

	return type;
}

long s_saved_game_item_metadata::get_content_item_type(void) const
{
	return content_item_get_type_from_file_type(file_type);
}

long content_item_type_get_file_type(long type)
{
	long file_type = k_saved_game_file_type_halo3_none;

	switch (type)
	{
	case _content_item_type_film:
		file_type = _saved_game_file_type_halo3_film;
		break;
	case _content_item_type_film_clip:
		file_type = _saved_game_file_type_halo3_film_clip;
		break;
	case _content_item_type_usermap:
		file_type = _saved_game_file_type_halo3_usermap;
		break;
	case _content_item_type_screenshot:
		file_type = _saved_game_file_type_halo3_screenshot;
		break;
	case _content_item_type_variant:
		file_type = k_saved_game_file_type_halo3_any;
		break;
	}

	return file_type;
}

bool s_saved_game_item_metadata::is_valid(void) const
{
	bool valid = true;
	byte const zeros[3] = { 0 };

	for (long index = ustrnlen(name, NUMBEROF(name)); index < NUMBEROF(name); index++)
	{
		valid = valid && name[index] == 0;
		if (!valid)
		{
			error(_error_silent, "saved_games: s_saved_game_item_metadata::is_valid failed because the display name was not zero-padded (required for encode/decode consistency)");
		}
	}

	for (long index = csstrnlen(description, NUMBEROF(description)); index < NUMBEROF(description); index++)
	{
		valid = valid && description[index] == 0;
		if (!valid)
		{
			error(_error_silent, "saved_games: s_saved_game_item_metadata::is_valid failed because the description was not zero-padded (required for encode/decode consistency)");
		}
	}

	for (long index = csstrnlen(author, NUMBEROF(author)); index < NUMBEROF(author); index++)
	{
		valid = valid && author[index] == 0;
		if (!valid)
		{
			error(_error_silent, "saved_games: s_saved_game_item_metadata::is_valid failed because the author name was not zero-padded (required for encode/decode consistency)");
		}
	}

	/* An original bug: without a difficulty all that was found before is forgotten. */
	valid = valid &&
		memcmp(pad0, zeros, sizeof(pad0)) == 0 &&
		memcmp(pad1, zeros, sizeof(pad1)) == 0 &&
		VALID_INDEX(game_engine_type, 14) &&
		VALID_INDEX(file_type, k_saved_game_file_type_halo3_count);
	valid = (valid && VALID_INDEX(campaign_difficulty, 4)) || campaign_difficulty == NONE;

	switch (get_content_item_type())
	{
	case _content_item_type_film:
	case _content_item_type_film_clip:
		if (campaign_id != NONE)
		{
			valid = valid && game_engine_type == 0 && campaign_difficulty != NONE;
		}
		break;
	case _content_item_type_usermap:
		valid = valid && campaign_difficulty == NONE && hopper_id == 0xffff;
		break;
	case _content_item_type_screenshot:
		if (campaign_id != NONE)
		{
			valid = valid && game_engine_type == 0 && campaign_difficulty != NONE;
		}
		break;
	case _content_item_type_variant:
		valid = valid && game_engine_type != 0 && campaign_difficulty == NONE && hopper_id == 0xffff;
		break;
	}

	return valid;
}
