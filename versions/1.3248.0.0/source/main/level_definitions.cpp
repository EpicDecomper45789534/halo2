#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/level_definitions.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\level_definitions.cpp"

/* ---------- public code */

wchar_t const *campaign_ui_level_definition_get_name(s_campaign_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 161, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *campaign_ui_level_definition_get_description(s_campaign_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 168, level_definition);

	return level_definition->description[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_name(s_multiplayer_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 175, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_description(s_multiplayer_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 182, level_definition);

	return level_definition->description[get_current_language()];
}

wchar_t const *multiplayer_map_level_definition_get_name(s_multiplayer_map_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 189, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *multiplayer_map_level_definition_get_description(s_multiplayer_map_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 196, level_definition);

	return level_definition->description[get_current_language()];
}
