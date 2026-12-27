#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\unit_definitions.cpp"

/* ---------- public code */

long unit_definition_get_seat_active_new_hud_index(unit_definition const *unit_definition, short seat_index, bool in_multiplayer)
{
	unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 82, unit_definition)->unit.seats, seat_index, unit_seat);
	long result = NONE;
	short hud_index = in_multiplayer ? _unit_hud_multiplayer : _unit_hud_default;

	match_assert(THIS_FILE, 86, seat);

	hud_index = (short)MIN(hud_index, seat->new_hud_interfaces.count - 1);
	result = hud_index < 0 ? NONE : TAG_BLOCK_GET_ELEMENT(&seat->new_hud_interfaces, hud_index, unit_hud_reference)->hud.index;

	return result;
}
