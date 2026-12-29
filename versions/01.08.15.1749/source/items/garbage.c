/* ---------- headers */

#include "cseries/cseries.h"
#include "items/garbage.h"

/* ---------- code */

boolean garbage_update(long garbage_index)
{
	return TRUE;
}

boolean garbage_new(long garbage_index)
{
	object_set_garbage(garbage_index, TRUE);

	return TRUE;
}
