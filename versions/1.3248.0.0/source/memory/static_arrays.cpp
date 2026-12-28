#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <string.h>

/* ---------- public code */

/* Looks for a whole flag in a string of flags with '|' between them. Nothing calls it; its name is ours. */
char const *find_flag_in_string(char const *flags_string, char const *flag_name)
{
	char const *flag = strstr(flags_string, flag_name);

	if (flag != NULL)
	{
		char const *separator = strchr(flag, '|');
		size_t length = separator != NULL ? separator - flag : strlen(flag);

		if (strlen(flag_name) != length)
		{
			flag = NULL;
		}
	}

	return flag;
}
