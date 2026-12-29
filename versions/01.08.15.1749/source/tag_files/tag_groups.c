
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

#define THIS_FILE "c:\\halo\\SOURCE\\tag_files\\tag_groups.c"

/* ---------- code */

long verify_tag_reference(
	struct tag_reference const *reference)
{
	long index;

	match_assert(THIS_FILE, 3047, reference);

	index = tag_loaded(reference->group_tag, reference->name);

	match_vassert(THIS_FILE, 3053, reference->index==index,
		csprintf(temporary, "tag reference \"%s\" and actual index do not match: is %08lX but should be %08lX",
			reference->name, reference->index, index));

	return index;
}

void *tag_data_get_pointer(
	struct tag_data const *data,
	long offset,
	long size)
{
	match_assert(THIS_FILE, 3065, size>=0);
	match_assert(THIS_FILE, 3066, offset>=0 && offset+size<=data->size);

	return (char *)data->address + offset;
}

void *tag_block_get_element_with_size(
	struct tag_block const *block,
	long index,
	long element_size)
{
	match_assert(THIS_FILE, 3076, block);
	match_assert(THIS_FILE, 3077, block->count>=0);
	match_assert(THIS_FILE, 3078, !block->definition || block->definition->element_size==element_size);
	match_vassert(THIS_FILE, 3081, index>=0 && index<block->count,
		csprintf(temporary, "#%d is not a valid %s index in [#0,#%d)",
			index, block->definition ? block->definition->name : "<unknown>", block->count));
	match_assert(THIS_FILE, 3082, block->address);

	return (char *)block->address + index*element_size;
}
