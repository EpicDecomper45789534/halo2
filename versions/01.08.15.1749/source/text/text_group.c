#include "cseries/cseries.h"
#include "text/text_group.h"

#define THIS_FILE "c:\\halo\\SOURCE\\text\\text_group.c"

/* ---------- code */

char *string_list_get_string(
	long tag_index,
	short string_index)
{
	char *result = "<missing string>";

	if (tag_index != NONE)
	{
		struct string_list *list = tag_get(STRING_LIST_TAG, tag_index);

		if (string_index >= 0 && string_index < list->strings.count)
		{
			struct string_list_string *element = TAG_BLOCK_GET_ELEMENT(&list->strings, string_index, struct string_list_string);

			if (element->string.size > 0)
			{
				result = element->string.address;
				result[element->string.size - 1] = 0;
			}
		}
	}

	return result;
}

unsigned short *unicode_string_list_get_string(
	long tag_index,
	short string_index)
{
	unsigned short *result = L"<missing string>";

	if (tag_index != NONE)
	{
		struct string_list *list = tag_get(UNICODE_STRING_LIST_TAG, tag_index);

		if (string_index >= 0 && string_index < list->strings.count)
		{
			struct string_list_string *element = TAG_BLOCK_GET_ELEMENT(&list->strings, string_index, struct string_list_string);

			if (element->string.size > 0)
			{
				result = element->string.address;
				result[element->string.size / sizeof(unsigned short) - 1] = 0;
			}
		}
	}

	return result;
}
