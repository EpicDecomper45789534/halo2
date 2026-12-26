#ifndef __GARBAGE_H__
#define __GARBAGE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "items/items.h"

/* ---------- types */

struct _garbage_datum
{
	short destroy_timer;
	word pad;
	long unused[5];
};

struct garbage_datum
{
	long definition_index;
	struct _object_datum object;
	struct _item_datum item;
	struct _garbage_datum garbage;
};

/* ---------- macros */

#define garbage_get(index) ((struct garbage_datum *)object_get_and_verify_type(index, _object_mask_garbage))

/* ---------- prototypes */

boolean garbage_new(long garbage_index);
boolean garbage_update(long garbage_index);

#endif
