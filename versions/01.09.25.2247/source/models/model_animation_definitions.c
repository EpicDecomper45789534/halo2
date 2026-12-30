/* ---------- headers */

#include "cseries/cseries.h"
#include "models/model_animation_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\models\\model_animation_definitions.c"

/* ---------- code */

void *animation_get_frame_data(struct animation const *animation, short frame_index)
{
	boolean compressed = TEST_FLAG(animation->flags, _animation_compressed_bit) && hs_model_animation_compression_enabled;
	char *data = TAG_DATA_GET_POINTER(&animation->data, 0, 0, char);

	match_assert(THIS_FILE, 1146, frame_index>=0 && frame_index<animation->frame_count);

	if (compressed)
	{
		data += animation->compressed_data_offset;
	}
	else
	{
		data += animation->frame_size * frame_index;
	}

	return data;
}

#ifdef DEBUG
void *animation_get_frame_info(struct animation const *animation, short frame_index, short size)
{
	match_assert(THIS_FILE, 1166, frame_index>=0 && frame_index<animation->frame_count);

	return TAG_DATA_GET_POINTER(&animation->frame_info, frame_index * size, size, void);
}
#endif

char const *animation_list_get_string(struct animation_list const *list, short index)
{
	char const *string = NULL;

	if (index < list->count)
	{
		string = list->animations[index].name;
	}

	return string ? string : "#<invalid>";
}
