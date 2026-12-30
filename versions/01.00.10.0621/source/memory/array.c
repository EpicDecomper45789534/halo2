/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "memory/array.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\array.c"
#else
#define THIS_FILE "memory\\array.c"
#endif

/* ---------- code */

void dynamic_array_new(
	struct dynamic_array *array,
	long element_size)
{
	match_assert(THIS_FILE, 80, array);
	match_assert(THIS_FILE, 81, element_size>0);

	array->element_size = element_size;
	array->count = 0;
	array->elements = NULL;
}

boolean dynamic_array_resize(
	struct dynamic_array *array,
	long count)
{
	static struct profile_section resize_section = { "memory_dynamic_array_resize", NONE, TRUE };
	boolean success = FALSE;

	match_assert(THIS_FILE, 122, array);
	match_assert(THIS_FILE, 123, array->element_size>0);
	match_assert(THIS_FILE, 124, array->count>=0);
	match_assert(THIS_FILE, 125, (array->count!=0)==(array->elements!=NULL));

	profile_enter(resize_section);

	if (count >= 0 && count <= LONG_MAX)
	{
		if (count != array->count)
		{
			void *elements = match_realloc(THIS_FILE, 44, array->elements, array->element_size * count);

			if ((count != 0) == (elements != NULL))
			{
				if (count > array->count)
				{
					csmemset((char *)elements + array->count * array->element_size, 0, (count - array->count) * array->element_size);
				}
				array->count = count;
				array->elements = elements;
				success = TRUE;
			}
		}
		else
		{
			success = TRUE;
		}
	}

	profile_exit(resize_section);

	return success;
}

void dynamic_array_delete(
	struct dynamic_array *array)
{
	match_assert(THIS_FILE, 159, array);
	match_assert(THIS_FILE, 160, array->count>=0);
	match_assert(THIS_FILE, 161, (array->count!=0)==(array->elements!=NULL));

	array->element_size = NONE;
	array->count = NONE;
	if (array->elements)
	{
		array->elements = match_realloc(THIS_FILE, 166, array->elements, 0);
	}
}

long dynamic_array_add_element(
	struct dynamic_array *array)
{
	static struct profile_section add_element_section = { "memory_dynamic_array_add_element", NONE, TRUE };
	long index = NONE;

	match_assert(THIS_FILE, 179, array);
	match_assert(THIS_FILE, 180, array->element_size>0);
	match_assert(THIS_FILE, 181, array->count>=0);
	match_assert(THIS_FILE, 182, (array->count!=0)==(array->elements!=NULL));

	profile_enter(add_element_section);

	if (array->count < LONG_MAX)
	{
		long count = array->count + 1;
		void *elements = match_realloc(THIS_FILE, 103, array->elements, array->element_size * count);

		if (elements)
		{
			index = array->count;
			csmemset((char *)elements + index * array->element_size, 0, array->element_size);
			array->count = count;
			array->elements = elements;
		}
	}

	profile_exit(add_element_section);

	return index;
}

void *dynamic_array_get_element(
	struct dynamic_array *array,
	long index,
	long element_size)
{
	match_assert(THIS_FILE, 236, array);
	match_assert(THIS_FILE, 237, array->element_size>0);
	match_assert(THIS_FILE, 238, array->element_size==element_size);
	match_assert(THIS_FILE, 239, array->count>=0);
	match_assert(THIS_FILE, 240, (array->count!=0)==(array->elements!=NULL));
	match_assert(THIS_FILE, 241, index>=0 && index<array->count);

	return (char *)array->elements + array->element_size * index;
}

void dynamic_array_delete_element(
	struct dynamic_array *array,
	long index)
{
	static struct profile_section delete_element_section = { "memory_dynamic_array_delete_element", NONE, TRUE };

	match_assert(THIS_FILE, 250, array);
	match_assert(THIS_FILE, 251, array->element_size>0);
	match_assert(THIS_FILE, 252, array->count>=0);
	match_assert(THIS_FILE, 253, (array->count!=0)==(array->elements!=NULL));
	match_assert(THIS_FILE, 254, index>=0 && index<array->count);

	profile_enter(delete_element_section);

	array->count--;
	if (index < array->count)
	{
		void *element = (char *)array->elements + array->element_size * index;

		csmemmove(element, (char *)element + array->element_size, (array->count - index) * array->element_size);
	}
	array->elements = match_realloc(THIS_FILE, 156, array->elements, array->element_size * array->count);
	match_assert(THIS_FILE, 270, (array->count!=0)==(array->elements!=NULL));

	profile_exit(delete_element_section);
}

void static_array_new(
	unsigned char *count,
	void *elements,
	short element_size,
	short maximum_count)
{
	match_assert(THIS_FILE, 317, count);
	match_assert(THIS_FILE, 318, elements);
	match_assert(THIS_FILE, 319, element_size>0);
	match_assert(THIS_FILE, 320, maximum_count<=UNSIGNED_CHAR_MAX);

	*count = 0;
	csmemset(elements, NONE, element_size * maximum_count);
}

boolean static_array_resize(
	unsigned char *count,
	void *elements,
	short element_size,
	short maximum_count,
	short new_count)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 337, count && *count>=0);
	match_assert(THIS_FILE, 338, elements);
	match_assert(THIS_FILE, 339, element_size>0);
	match_assert(THIS_FILE, 340, maximum_count<=UNSIGNED_CHAR_MAX);

	if (new_count >= 0 && new_count < maximum_count)
	{
		if (*count != new_count)
		{
			char *end = (char *)elements + element_size * *count;
			char *new_end = (char *)elements + element_size * new_count;

			if (new_end > end)
			{
				csmemset(end, 0, new_end - end);
			}
			else
			{
				csmemset(new_end, NONE, end - new_end);
			}
			*count = (unsigned char)new_count;
		}
		success = TRUE;
	}

	return success;
}

short static_array_add_element(
	unsigned char *count,
	void *elements,
	short element_size,
	short maximum_count)
{
	short index = NONE;

	match_assert(THIS_FILE, 376, count && *count>=0);
	match_assert(THIS_FILE, 377, elements);
	match_assert(THIS_FILE, 378, element_size>0);
	match_assert(THIS_FILE, 379, maximum_count<=UNSIGNED_CHAR_MAX);

	if (*count < maximum_count)
	{
		index = (*count)++;
		csmemset((char *)elements + index * element_size, 0, element_size);
	}

	return index;
}

void *static_array_get_element(
	unsigned char count,
	void *elements,
	short element_size,
	short index)
{
	match_assert(THIS_FILE, 397, count>0);
	match_assert(THIS_FILE, 398, elements);
	match_assert(THIS_FILE, 399, element_size>0);
	match_assert(THIS_FILE, 400, index>=0 && index<count);

	return (char *)elements + element_size * index;
}

void static_array_delete_element(
	unsigned char *count,
	void *elements,
	short element_size,
	short index)
{
	match_assert(THIS_FILE, 411, count && *count>0);
	match_assert(THIS_FILE, 412, elements);
	match_assert(THIS_FILE, 413, element_size>0);
	match_assert(THIS_FILE, 414, index>=0 && index<*count);

	(*count)--;
	if (index < *count)
	{
		void *element = (char *)elements + element_size * index;

		csmemmove(element, (char *)element + element_size, (*count - index) * element_size);
	}
	csmemset((char *)elements + *count * element_size, NONE, element_size);
}
