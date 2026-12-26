/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/objects.h"
#include "sound/sound_scenery.h"

/* ---------- public code */

boolean sound_scenery_new(long object_index)
{
	struct object_datum *object = object_get_and_verify_type(object_index, _object_mask_sound_scenery);

	SET_FLAG(object->object.flags, _object_shadowless_bit, TRUE);

	return TRUE;
}

void sound_scenery_delete(long sound_scenery_index)
{
}
