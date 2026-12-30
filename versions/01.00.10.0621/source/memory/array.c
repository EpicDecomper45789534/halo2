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

/* ---------- prototypes */

static boolean dynamic_array_resize_internal(struct dynamic_array *array, long count, long value, boolean initialize);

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

/* The names of the static functions here, of dynamic_array_resize_with_value and of dynamic_array_resize_uninitialized are ours. */
static long array_capacity_from_count(
	long count)
{
	long capacity;

	for (capacity = 0; capacity < count; capacity |= 1)
	{
		capacity <<= 1;
	}

	return capacity;
}

static void *dynamic_array_reallocate(
	struct dynamic_array *array,
	long count)
{
	long new_capacity = array_capacity_from_count(count);
	long capacity = array_capacity_from_count(array->count);
	void *elements;

	if (new_capacity != capacity)
	{
		elements = match_realloc(THIS_FILE, 72, array->elements, new_capacity * array->element_size);
	}
	else
	{
		elements = array->elements;
	}

	return elements;
}

boolean dynamic_array_resize(
	struct dynamic_array *array,
	long count)
{
	return dynamic_array_resize_with_value(array, count, 0);
}

boolean dynamic_array_resize_with_value(
	struct dynamic_array *array,
	long count,
	long value)
{
	return dynamic_array_resize_internal(array, count, value, TRUE);
}

boolean dynamic_array_resize_uninitialized(
	struct dynamic_array *array,
	long count)
{
	return dynamic_array_resize_internal(array, count, 0, FALSE);
}

static boolean dynamic_array_resize_internal(
	struct dynamic_array *array,
	long count,
	long value,
	boolean initialize)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 122, array);
	match_assert(THIS_FILE, 123, array->element_size>0);
	match_assert(THIS_FILE, 124, array->count>=0);
	match_assert(THIS_FILE, 125, (array->count!=0)==(array->elements!=NULL));

	if (count >= 0 && count <= LONG_MAX)
	{
		if (count != array->count)
		{
			void *elements = dynamic_array_reallocate(array, count);

			if ((count != 0) == (elements != NULL))
			{
				if (count > array->count && initialize)
				{
					csmemset((char *)elements + array->count * array->element_size, value, (count - array->count) * array->element_size);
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
		void *elements = dynamic_array_reallocate(array, count);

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

	return (char *)array->elements + index * array->element_size;
}

void dynamic_array_delete_element(
	struct dynamic_array *array,
	long index)
{
	match_assert(THIS_FILE, 250, array);
	match_assert(THIS_FILE, 251, array->element_size>0);
	match_assert(THIS_FILE, 252, array->count>=0);
	match_assert(THIS_FILE, 253, (array->count!=0)==(array->elements!=NULL));
	match_assert(THIS_FILE, 254, index>=0 && index<array->count);

	if (array->count > 0)
	{
		long count = array->count - 1;

		if (index < count)
		{
			void *element = (char *)array->elements + index * array->element_size;

			memmove_in_buffer(element, (char *)element + array->element_size, (count - index) * array->element_size, array->elements, array->count * array->element_size);
		}
		array->elements = dynamic_array_reallocate(array, count);
		array->count = count;
		match_assert(THIS_FILE, 270, (array->count!=0)==(array->elements!=NULL));
	}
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
	csmemset(elements, NONE, maximum_count * element_size);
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
			char *end = (char *)elements + *count * element_size;
			char *new_end = (char *)elements + new_count * element_size;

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
		index = *count;
		*count += 1;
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

	return (char *)elements + index * element_size;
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

	*count -= 1;
	if (index < *count)
	{
		void *element = (char *)elements + index * element_size;

		csmemmove(element, (char *)element + element_size, (*count - index) * element_size);
	}
	csmemset((char *)elements + *count * element_size, NONE, element_size);
}
