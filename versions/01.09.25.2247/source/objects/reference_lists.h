#ifndef __REFERENCE_LISTS_H__
#define __REFERENCE_LISTS_H__

/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "memory/data.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define REFERENCE_LISTS_H "..\\objects\\reference_lists.h"

/* ---------- types */

struct data_reference
{
	short identifier;
	word pad;
	long datum_index;
	long next_reference_index;
};

/* ---------- public code */

__inline struct data_array *reference_list_new(
	char const *name,
	short maximum_count)
{
	char buffer[256];

	sprintf(buffer, "%s reference", name);

	return game_state_data_new(buffer, maximum_count, sizeof(struct data_reference));
}

__inline void reference_list_add(
	struct data_array *data,
	long *first_reference_index,
	long datum_index)
{
	long reference_index= datum_new(data);

	if (reference_index!=NONE)
	{
		struct data_reference *reference= DATUM_GET(data, reference_index, struct data_reference);

		reference->datum_index= datum_index;
		reference->next_reference_index= *first_reference_index;
		*first_reference_index= reference_index;
	}
	else
	{
		error(_error_silent, "WARNING: maximum %ss per map (%d) exceeded.", data->name, data->maximum_count);
	}

	return;
}

__inline void reference_list_remove(
	struct data_array *data,
	long *reference_index,
	long datum_index)
{
	while (*reference_index!=NONE)
	{
		struct data_reference *reference= DATUM_GET(data, *reference_index, struct data_reference);

		if (reference->datum_index==datum_index)
		{
			datum_delete(data, *reference_index);
			*reference_index= reference->next_reference_index;

			return;
		}

		reference_index= &reference->next_reference_index;
	}

	match_vassert(REFERENCE_LISTS_H, 109, FALSE, csprintf(temporary, "attempt to remove invalid element %ld from reference list", datum_index));

	return;
}

__inline void reference_list_delete(
	struct data_array *data,
	long reference_index)
{
	while (reference_index!=NONE)
	{
		struct data_reference *reference= DATUM_GET(data, reference_index, struct data_reference);

		datum_delete(data, reference_index);
		reference_index= reference->next_reference_index;
	}

	return;
}

__inline long reference_list_get_next_datum_index(
	struct data_array *data,
	long *reference_index)
{
	long datum_index;

	if (*reference_index!=NONE)
	{
		struct data_reference *reference= DATUM_GET(data, *reference_index, struct data_reference);

		*reference_index= reference->next_reference_index;
		datum_index= reference->datum_index;
	}
	else
	{
		datum_index= NONE;
	}

	return datum_index;
}

__inline void reference_list_copy(
	struct data_array *result,
	struct data_array const *source)
{
	struct data_reference *result_reference;
	struct data_reference const *source_reference;
	short i;

	match_assert(REFERENCE_LISTS_H, 136, result->size==source->size);
	match_assert(REFERENCE_LISTS_H, 137, result->maximum_count==source->maximum_count);

	result_reference= (struct data_reference *)result->data;
	source_reference= (struct data_reference const *)source->data;
	for (i= 0; i<result->maximum_count; i++, source_reference++, result_reference++)
	{
		if (source_reference->identifier)
		{
			*result_reference= *source_reference;
		}
		else if (result_reference->identifier)
		{
			datum_delete(result, i);
		}
	}

	return;
}

#endif
