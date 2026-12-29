#ifndef __TAG_FILES_H__
#define __TAG_FILES_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	TAG_STRING_LENGTH = 31
};

/* ---------- prototypes */

char const *tag_name_strip_path(char const *name);
void tag_files_open(void);
void tag_files_close(void);

#endif
