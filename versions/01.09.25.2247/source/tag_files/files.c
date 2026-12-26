#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "tag_files/files.h"

#include <stdarg.h>
#include <stdio.h>

#define THIS_FILE "c:\\halo\\SOURCE\\tag_files\\files.c"

#ifdef DEBUG
#define strlen csstrlen
#endif

/* ---------- constants */

enum
{
	DATASTORE_MAX_ENTRIES = 200,
	DATASTORE_MAX_FIELD_NAME_SIZE = 255,
	DATASTORE_MAX_DATA_SIZE = 255
};

/* ---------- types */

struct datastore_entry
{
	char name[DATASTORE_MAX_FIELD_NAME_SIZE];
	char data[DATASTORE_MAX_DATA_SIZE];
};

struct datastore
{
	struct datastore_entry entry[DATASTORE_MAX_ENTRIES];
};

/* ---------- globals */

char file_location_volume_names[NUMBER_OF_FILE_REFERENCE_LOCATIONS][MAXIMUM_FILENAME_LENGTH + 1];

/* ---------- code */

void file_location_set_volume(
	short location,
	char const *volume_name)
{
	match_assert(THIS_FILE, 75, location>0 && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);
	match_assert(THIS_FILE, 76, strlen(file_location_volume_names[location])==0);
	match_assert(THIS_FILE, 77, strlen(volume_name)<=MAXIMUM_FILENAME_LENGTH);

	csstrncpy(file_location_volume_names[location], volume_name, MAXIMUM_FILENAME_LENGTH);
	file_location_volume_names[location][MAXIMUM_FILENAME_LENGTH] = 0;
}

struct file_reference *file_reference_create(
	struct file_reference *reference,
	short location)
{
	struct file_reference_info *info = (struct file_reference_info *)reference;

	match_assert(THIS_FILE, 91, info);
	match_assert(THIS_FILE, 92, location>=NONE && location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);

	csmemset(info, 0, sizeof(struct file_reference));
	info->signature = FILE_REFERENCE_SIGNATURE;
	info->location = location;

	return reference;
}

struct file_reference *file_reference_create_from_path(
	struct file_reference *reference,
	char const *path,
	boolean directory)
{
	file_reference_create(reference, NONE);
	if (directory)
	{
		file_reference_add_directory(reference, path);
	}
	else
	{
		file_reference_set_name(reference, path);
	}

	return reference;
}

struct file_reference *file_reference_copy(
	struct file_reference *destination,
	struct file_reference const *source)
{
	file_reference_get_info(source);
	csmemcpy(destination, source, sizeof(struct file_reference_info));

	return destination;
}

struct file_reference *file_reference_add_directory(
	struct file_reference *reference,
	char const *directory)
{
	struct file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 137, directory);
	match_assert(THIS_FILE, 138, !TEST_FLAG(info->flags, _has_filename_bit));

	file_path_add_name(info->path, directory);

	return reference;
}

struct file_reference *file_reference_set_name(
	struct file_reference *reference,
	char const *name)
{
	struct file_reference_info *info = file_reference_get_info(reference);

	match_assert(THIS_FILE, 151, name);

	if (TEST_FLAG(info->flags, _has_filename_bit))
	{
		file_path_remove_name(info->path);
	}
	file_path_add_name(info->path, name);
	SET_FLAG(info->flags, _has_filename_bit, TRUE);

	return reference;
}

short file_reference_get_location(
	struct file_reference const *reference)
{
	return file_reference_get_info(reference)->location;
}

char *file_reference_get_name(
	struct file_reference const *reference,
	unsigned long flags,
	char *name)
{
	struct file_reference_info *info = file_reference_get_info(reference);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	char *directory;
	char *parent_directory;
	char *filename;
	char *extension;

	match_assert(THIS_FILE, 185, name);
	match_assert(THIS_FILE, 186, VALID_FLAGS(info->flags, NUMBER_OF_NAME_FLAGS));
	match_assert(THIS_FILE, 187, flags);
	match_assert(THIS_FILE, 188, flags!=(FLAG(_name_directory_bit)|FLAG(_name_extension_bit)));
	match_assert(THIS_FILE, 189, !TEST_FLAG(flags, _name_directory_bit) || !TEST_FLAG(flags, _name_parent_directory_bit));

	file_location_get_full_path(info->location, info->path, full_path);
	file_path_split(full_path, &directory, &parent_directory, &filename, &extension,
		info->flags & FLAG(_has_filename_bit));
	name[0] = 0;

	if (TEST_FLAG(flags, _name_directory_bit))
	{
		file_path_add_name(name, directory);
	}
	if (TEST_FLAG(flags, _name_parent_directory_bit))
	{
		file_path_add_name(name, parent_directory);
	}
	if (TEST_FLAG(flags, _name_filename_bit))
	{
		file_path_add_name(name, filename);
	}
	if (TEST_FLAG(flags, _name_extension_bit))
	{
		file_path_add_extension(name, extension);
	}

	return name;
}

boolean file_references_equal(
	struct file_reference const *reference0,
	struct file_reference const *reference1)
{
	struct file_reference_info *info0 = file_reference_get_info(reference0);
	struct file_reference_info *info1 = file_reference_get_info(reference1);
	boolean equal = FALSE;

	if (info0->location == info1->location && csstrcmp(info0->path, info1->path) == 0)
	{
		equal = TRUE;
	}

	return equal;
}

long find_files(
	unsigned long flags,
	struct file_reference const *directory,
	long maximum_count,
	struct file_reference *references)
{
	long count = 0;

	match_assert(THIS_FILE, 257, maximum_count>0);
	match_assert(THIS_FILE, 258, references);

	find_files_start(flags, directory);
	while (count < maximum_count && find_files_next(&references[count], NULL))
	{
		count++;
	}

	return count;
}

void *file_read_into_memory(
	struct file_reference *reference,
	unsigned long *size)
{
	void *buffer = NULL;

	if (file_open(reference, FLAG(_permission_read_bit)))
	{
		*size = file_get_eof(reference);
		buffer = match_malloc(THIS_FILE, 280, *size);
		if (buffer && !file_read(reference, *size, buffer))
		{
			match_free(THIS_FILE, 286, buffer);
			buffer = NULL;
		}
		file_close(reference);
	}

	return buffer;
}

void file_printf(
	struct file_reference *reference,
	char const *format,
	...)
{
	char buffer[1024];

	if (format)
	{
		va_list arglist;

		va_start(arglist, format);
		vsprintf(buffer, format, arglist);
		va_end(arglist);

		file_write(reference, strlen(buffer), buffer);
		file_set_eof(reference, file_get_position(reference));
	}
}

void directory_create_or_delete_contents(
	char const *directory_name)
{
	struct file_reference directory;

	file_reference_create_from_path(&directory, directory_name, TRUE);
	if (file_exists(&directory))
	{
		struct file_reference file;

		find_files_start(0, &directory);
		while (find_files_next(&file, NULL))
		{
			file_delete(&file);
		}
	}
	else
	{
		file_create(&directory);
	}
}

boolean datastore_read(
	char const *file_name,
	char const *field_name,
	long length,
	void *data)
{
	boolean success;
	struct file_reference file;
	struct datastore *datastore = NULL;
	unsigned long datastore_size = 0;

	match_assert(THIS_FILE, 369, NULL != file_name);
	match_assert(THIS_FILE, 370, NULL != field_name);
	match_assert(THIS_FILE, 371, '\0' != file_name[0]);
	match_assert(THIS_FILE, 372, '\0' != field_name[0]);
	match_assert(THIS_FILE, 373, length < DATASTORE_MAX_DATA_SIZE);
	match_assert(THIS_FILE, 374, strlen(field_name) < DATASTORE_MAX_FIELD_NAME_SIZE);

	file_reference_create_from_path(&file, file_name, FALSE);

	if (file_exists(&file))
	{
		datastore = (struct datastore *)file_read_into_memory(&file, &datastore_size);
		if (datastore == NULL)
		{
			file_delete(&file);
		}

		if (datastore_size != sizeof(struct datastore))
		{
			match_free(THIS_FILE, 389, datastore);
			datastore = NULL;
			datastore_size = 0;
			file_delete(&file);
		}

		if (datastore != NULL)
		{
			long i;

			for (i = 0; i < DATASTORE_MAX_ENTRIES; i++)
			{
				if (csstrcmp(datastore->entry[i].name, field_name) == 0)
				{
					csmemcpy(data, datastore->entry[i].data, length);
					success = TRUE;
					break;
				}
				if (datastore->entry[i].name[0] == '\0')
				{
					break;
				}
			}

			match_free(THIS_FILE, 416, datastore);
		}
	}

	return success;
}

boolean datastore_write(
	char const *file_name,
	char const *field_name,
	long length,
	void const *data)
{
	boolean success = FALSE;
	struct file_reference file;
	struct datastore *datastore = NULL;
	unsigned long datastore_size = 0;

	match_assert(THIS_FILE, 430, NULL != file_name);
	match_assert(THIS_FILE, 431, NULL != field_name);
	match_assert(THIS_FILE, 432, '\0' != file_name[0]);
	match_assert(THIS_FILE, 433, '\0' != field_name[0]);
	match_assert(THIS_FILE, 434, length < DATASTORE_MAX_DATA_SIZE);
	match_assert(THIS_FILE, 435, strlen(field_name) < DATASTORE_MAX_FIELD_NAME_SIZE);

	file_reference_create_from_path(&file, file_name, FALSE);

	if (file_exists(&file))
	{
		datastore = (struct datastore *)file_read_into_memory(&file, &datastore_size);
		if (datastore == NULL)
		{
			file_delete(&file);
		}

		if (datastore_size != sizeof(struct datastore))
		{
			match_free(THIS_FILE, 450, datastore);
			datastore = NULL;
			datastore_size = 0;
			file_delete(&file);
		}
	}

	if (datastore == NULL)
	{
		datastore = (struct datastore *)match_malloc(THIS_FILE, 461, sizeof(struct datastore));
		if (datastore != NULL)
		{
			csmemset(datastore, 0, sizeof(struct datastore));
		}
	}

	if (datastore != NULL)
	{
		long i;

		for (i = 0; i < DATASTORE_MAX_ENTRIES; i++)
		{
			if (datastore->entry[i].name[0] == '\0' || csstrcmp(datastore->entry[i].name, field_name) == 0)
			{
				csstrcpy(datastore->entry[i].name, field_name);
				csmemcpy(datastore->entry[i].data, data, length);
				success = TRUE;
				break;
			}
		}

		if (!file_exists(&file))
		{
			file_create(&file);
		}

		if (file_open(&file, FLAG(_permission_write_bit)))
		{
			file_write(&file, sizeof(struct datastore), datastore);
			file_close(&file);
		}

		match_free(THIS_FILE, 492, datastore);
	}

	match_assert(THIS_FILE, 495, success);

	return success;
}

#ifdef DEBUG
struct file_reference_info *file_reference_get_info(
	struct file_reference const *reference)
{
	struct file_reference_info *info = (struct file_reference_info *)reference;

	match_assert(THIS_FILE, 508, info);
	match_assert(THIS_FILE, 509, info->signature==FILE_REFERENCE_SIGNATURE);
	match_assert(THIS_FILE, 510, VALID_FLAGS(info->flags, NUMBER_OF_REFERENCE_INFO_FLAGS));
	match_assert(THIS_FILE, 511, info->location>=NONE && info->location<NUMBER_OF_FILE_REFERENCE_LOCATIONS);

	return info;
}
#endif
