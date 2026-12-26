#include "cseries/cseries.h"
#include "tag_files/tag_files.h"

#define THIS_FILE "c:\\halo\\SOURCE\\tag_files\\tag_files.c"

/* ---------- code */

char const *tag_name_strip_path(
	char const *name)
{
	char const *slash;

	match_assert(THIS_FILE, 1374, name);

	slash = strrchr(name, '\\');

	return slash ? slash + 1 : name;
}
