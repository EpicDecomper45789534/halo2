/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

/* ---------- macros */

#ifndef DEBUG
#define verify_tag_reference(reference) ((reference)->index)
#endif

/* ---------- public code */

long unit_definition_get_active_hud_index(struct unit_definition const *unit_definition, boolean in_multiplayer)
{
	short hud_type = in_multiplayer != 0;
	short hud_index = MIN(hud_type, unit_definition->unit.huds.count - 1);

	if (hud_index < 0)
	{
		return NONE;
	}
	else
	{
		struct unit_hud_reference *hud_reference = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.huds, hud_index, struct unit_hud_reference);

		return verify_tag_reference(&hud_reference->hud);
	}
}

long unit_definition_get_seat_active_hud_index(struct unit_definition const *unit_definition, short seat_index, boolean in_multiplayer)
{
	struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);
	short hud_type = in_multiplayer != 0;
	short hud_index = MIN(hud_type, seat->seat_huds.count - 1);

	if (hud_index < 0)
	{
		return NONE;
	}
	else
	{
		struct unit_hud_reference *hud_reference = TAG_BLOCK_GET_ELEMENT(&seat->seat_huds, hud_index, struct unit_hud_reference);

		return verify_tag_reference(&hud_reference->hud);
	}
}
