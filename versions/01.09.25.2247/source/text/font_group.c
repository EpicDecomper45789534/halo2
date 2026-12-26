#include "cseries/cseries.h"
#include "text/font_group.h"

#define THIS_FILE "c:\\halo\\SOURCE\\text\\font_group.c"

/* ---------- code */

struct font_character *font_get_character_by_ascii_code(
	struct font_header *font,
	unsigned short character_code)
{
	struct font_character_tables_entry *entry = TAG_BLOCK_GET_ELEMENT(&font->character_tables, character_code >> 8, struct font_character_tables_entry);
	struct font_character *result = NULL;

	if (entry->table.count > 0)
	{
		short *index = entry->table.count == 256 ? TAG_BLOCK_GET_ELEMENT(&entry->table, character_code & 0xff, short) : NULL;

		if (*index != NONE)
		{
			result = TAG_BLOCK_GET_ELEMENT(&font->characters, *index, struct font_character);
		}
	}

	return result;
}
