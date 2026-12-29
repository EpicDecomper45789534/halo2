/*
ACTION_SLEEP.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actors.h"

/* ---------- code */

void action_sleep_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->orders.look.idle_look_type = 0;
}
