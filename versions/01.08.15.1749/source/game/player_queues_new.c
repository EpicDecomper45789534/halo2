/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_server_manager.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\player_queues_new.c"

enum
{
	MAXIMUM_NUMBER_OF_SERVER_UPDATES = 32,
	MAXIMUM_NUMBER_OF_CLIENT_UPDATES = 128
};

/* ---------- macros */

#define LATCHED_CONTROL_FLAGS 0x4d0

#define UPDATE_RECEIVED(update) ((update)->data.number_of_actions > 0 && (update)->data.number_of_actions <= MAXIMUM_NUMBER_OF_UPDATE_QUEUES)

/* ---------- types */

struct update
{
	long update_number;
	struct game_update data;
};

struct update_server_queue
{
	short identifier;
	word pad;
	long next_update_number;
	struct player_action current_action;
};

struct update_client_queue
{
	short identifier;
	word pad0;
	unsigned long control_flags;
	unsigned long latched_control_flags;
	real_euler_angles2d desired_facing;
	real_vector2d throttle;
	real primary_trigger;
	short desired_weapon_index;
	short desired_grenade_index;
	short desired_zoom_level;
	word pad1;
};

struct update_server_globals_definition
{
	boolean initialized;
	long next_update_number_to_build;
	struct data_array *queues;
	struct update updates[MAXIMUM_NUMBER_OF_SERVER_UPDATES];
};

struct update_client_globals_definition
{
	boolean initialized;
	long next_update_number_to_dequeue;
	long latest_update_number_received;
	struct player_action pending_actions[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	long pending_action_count;
	struct data_array *queues;
	struct update updates[MAXIMUM_NUMBER_OF_CLIENT_UPDATES];
};

/* ---------- prototypes */

static struct update *update_server_get_update(long update_number);
static struct update *update_client_get_update(long update_number);

/* ---------- globals */

static struct update_server_globals_definition update_server_globals;
static struct update_client_globals_definition update_client_globals;

/* ---------- code */

boolean update_server_new(void)
{
	match_assert(THIS_FILE, 169, !update_server_globals.initialized);

	csmemset(&update_server_globals, 0, sizeof(update_server_globals));
	update_server_globals.queues = data_new("update server queues", MAXIMUM_NUMBER_OF_UPDATE_QUEUES, sizeof(struct update_server_queue));

	if (update_server_globals.queues)
	{
		csmemset(update_server_globals.updates, 0, sizeof(update_server_globals.updates));
		if (update_client_new())
		{
			update_server_globals.initialized = TRUE;
		}
	}

	return update_server_globals.initialized;
}

void update_server_delete(void)
{
	if (update_server_globals.queues)
	{
		data_dispose(update_server_globals.queues);
		update_server_globals.queues = NULL;
	}

	update_server_globals.initialized = FALSE;
	update_server_globals.next_update_number_to_build = 0;
	update_client_delete();
}

void update_server_start(void)
{
	struct data_iterator iterator;

	match_assert(THIS_FILE, 204, update_server_globals.initialized);

	data_make_valid(update_server_globals.queues);
	data_delete_all(update_server_globals.queues);

	data_iterator_new(&iterator, player_data);
	while (data_iterator_next(&iterator))
	{
		long queue_index = datum_new_at_index(update_server_globals.queues, iterator.index);

		match_assert(THIS_FILE, 218, queue_index!=NONE);
	}

	update_client_start();
}

void update_server_add_player(long player_index)
{
	long queue_index = datum_new_at_index(update_server_globals.queues, player_index);

	match_assert(THIS_FILE, 232, queue_index!=NONE);
}

void update_server_next_update(void)
{
	long update_number = update_server_globals.next_update_number_to_build;
	struct update *update;
	struct update_server_queue *queue;
	short queue_index;

	match_assert(THIS_FILE, 247, update_server_globals.initialized);

	update_server_globals.next_update_number_to_build++;
	update = update_server_get_update(update_number);

	match_assert(THIS_FILE, 253, update);

	update->update_number = update_number;
	update->data.number_of_actions = 0;

	for (queue_index = 0, queue = (struct update_server_queue *)update_server_globals.queues->data; queue_index < update_server_globals.queues->count; queue_index++, queue++)
	{
		csmemcpy(&update->data.actions[queue_index], &queue->current_action, sizeof(struct player_action));
		update->data.number_of_actions++;
	}

	update_client_handle_server_update(&update->data, update_number);
}

void update_server_build_server_update(long machine_index, struct game_update *update, long *update_number)
{
	struct update_server_queue *queue;

	system_milliseconds();
	queue = NULL;

	match_assert(THIS_FILE, 279, update && update_number && update_server_globals.initialized);

	if (machine_index != NONE)
	{
		match_assert(THIS_FILE, 283, machine_index<MAXIMUM_NETWORK_MACHINE_COUNT);

		queue = DATUM_GET(update_server_globals.queues, machine_index, struct update_server_queue);

		if (queue->next_update_number < update_server_globals.next_update_number_to_build)
		{
			*update_number = queue->next_update_number;
		}
		else
		{
			*update_number = NONE;
		}
	}

	if (*update_number != NONE)
	{
		struct update *server_update = update_server_get_update(*update_number);

		if (server_update)
		{
			csmemcpy(update, &server_update->data, sizeof(struct game_update));
		}

		if (queue)
		{
			queue->next_update_number++;
		}
	}
}

boolean update_client_new(void)
{
	match_assert(THIS_FILE, 323, !update_client_globals.initialized);

	csmemset(&update_client_globals, 0, sizeof(update_client_globals));
	update_client_globals.queues = data_new("update client queues", MAXIMUM_NUMBER_OF_UPDATE_QUEUES, sizeof(struct update_client_queue));

	if (update_client_globals.queues)
	{
		csmemset(update_client_globals.updates, NONE, sizeof(update_client_globals.updates));
		update_client_globals.latest_update_number_received = NONE;
		update_client_globals.next_update_number_to_dequeue = 0;
		update_client_globals.initialized = TRUE;
	}

	return update_client_globals.initialized;
}

void update_client_delete(void)
{
	if (update_client_globals.queues)
	{
		data_dispose(update_client_globals.queues);
		update_client_globals.queues = NULL;
	}

	update_client_globals.latest_update_number_received = NONE;
	update_client_globals.next_update_number_to_dequeue = 0;
	update_client_globals.initialized = FALSE;
}

void update_client_start(void)
{
	struct data_iterator iterator;

	match_assert(THIS_FILE, 357, update_client_globals.initialized);

	data_make_valid(update_client_globals.queues);
	data_delete_all(update_client_globals.queues);

	data_iterator_new(&iterator, player_data);
	while (data_iterator_next(&iterator))
	{
		long queue_index = datum_new_at_index(update_client_globals.queues, iterator.index);

		match_assert(THIS_FILE, 371, queue_index!=NONE);
	}
}

void update_client_add_player(long player_index)
{
	long queue_index = datum_new_at_index(update_client_globals.queues, player_index);

	match_assert(THIS_FILE, 383, queue_index!=NONE);
}

void update_client_queue(struct player_action const *action)
{
	update_client_globals.pending_actions[update_client_globals.pending_action_count] = *action;
	update_client_globals.pending_action_count++;
}

void update_client_queue_push(void)
{
	update_client_globals.pending_action_count = 0;
	csmemset(update_client_globals.pending_actions, 0, sizeof(update_client_globals.pending_actions));
}

long update_client_get_maximum_actions(void)
{
	return update_client_globals.latest_update_number_received - update_client_globals.next_update_number_to_dequeue + 1;
}

boolean update_client_dequeue(struct player_action *actions)
{
	struct update *update;
	struct update_client_queue *queue;
	short queue_index;

	match_assert(THIS_FILE, 428, update_client_globals.initialized);

	update = update_client_get_update(update_client_globals.next_update_number_to_dequeue);

	if (update && update_client_globals.next_update_number_to_dequeue <= update_client_globals.latest_update_number_received && UPDATE_RECEIVED(update))
	{
		for (queue_index = 0, queue = (struct update_client_queue *)update_client_globals.queues->data; queue_index < update_client_globals.queues->count; queue_index++, queue++)
		{
			if (queue_index < update->data.number_of_actions)
			{
				struct player_action *action = &update->data.actions[queue_index];

				queue->control_flags = action->control_flags;
				queue->desired_facing = action->desired_facing;
				queue->throttle = action->throttle;
				queue->primary_trigger = action->primary_trigger;
				queue->desired_weapon_index = action->desired_weapon_index;
				queue->desired_grenade_index = action->desired_grenade_index;
				queue->desired_zoom_level = action->desired_zoom_level;

				match_assert(THIS_FILE, 454, (NONE == queue->desired_weapon_index) || (queue->desired_weapon_index>=0 && queue->desired_weapon_index<MAXIMUM_WEAPONS_PER_UNIT));
				match_assert(THIS_FILE, 455, (NONE == queue->desired_grenade_index) || (queue->desired_grenade_index>=0 && queue->desired_grenade_index<NUMBER_OF_UNIT_GRENADE_TYPES));
				match_assert(THIS_FILE, 456, (NONE == queue->desired_zoom_level) || (queue->desired_zoom_level>=0));
			}
		}

		for (queue_index = 0, queue = (struct update_client_queue *)update_client_globals.queues->data; queue_index < update_client_globals.queues->count; queue_index++, queue++)
		{
			actions[queue_index].control_flags = queue->control_flags & ~queue->latched_control_flags;
			queue->latched_control_flags = queue->control_flags & LATCHED_CONTROL_FLAGS;
			actions[queue_index].desired_facing = queue->desired_facing;
			actions[queue_index].throttle = queue->throttle;
			actions[queue_index].primary_trigger = queue->primary_trigger;
			actions[queue_index].desired_weapon_index = queue->desired_weapon_index;
			actions[queue_index].desired_grenade_index = queue->desired_grenade_index;
			actions[queue_index].desired_zoom_level = queue->desired_zoom_level;

			match_assert(THIS_FILE, 483, (NONE == actions[queue_index].desired_weapon_index) || (actions[queue_index].desired_weapon_index>=0 && actions[queue_index].desired_weapon_index<MAXIMUM_WEAPONS_PER_UNIT));
			match_assert(THIS_FILE, 484, (NONE == actions[queue_index].desired_grenade_index) || (actions[queue_index].desired_grenade_index>=0 && actions[queue_index].desired_grenade_index<NUMBER_OF_UNIT_GRENADE_TYPES));
			match_assert(THIS_FILE, 485, (NONE == actions[queue_index].desired_zoom_level) || (actions[queue_index].desired_zoom_level>=0));
		}

		update_client_globals.next_update_number_to_dequeue++;

		return TRUE;
	}

	return FALSE;
}

long update_client_get_maximum_possible_server_time(void)
{
	long update_number = update_client_globals.next_update_number_to_dequeue;
	struct update *update;

	while (update_number <= update_client_globals.latest_update_number_received && (update = update_client_get_update(update_number)) != NULL && UPDATE_RECEIVED(update))
	{
		update_number++;
	}

	return update_number;
}

void update_client_local_ticks(short ticks_elapsed)
{
	struct player_action actions[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	long machine_index = 0;

	match_assert(THIS_FILE, 520, game_connection()==_game_connection_local);

	update_client_build_client_update(actions);
	update_server_handle_client_update(machine_index, actions);

	while (ticks_elapsed-- > 0)
	{
		struct game_update update;
		long update_number;

		update_server_next_update();
		update_server_build_server_update(machine_index, &update, &update_number);
	}
}

void update_server_handle_client_update(long machine_index, struct player_action const *actions)
{
	long *player_indices = machine_get_player_list(machine_index);
	long action_index = 0;
	long local_player_index;

	match_assert(THIS_FILE, 551, update_server_globals.initialized);

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		long player_index = player_indices[local_player_index];

		if (player_index != NONE)
		{
			struct update_server_queue *queue = DATUM_GET(update_server_globals.queues, player_index, struct update_server_queue);

			queue->current_action = actions[action_index++];

			match_assert_valid_real(THIS_FILE, 565, queue->current_action.desired_facing.pitch);
			match_assert_valid_real(THIS_FILE, 566, queue->current_action.desired_facing.yaw);
		}
	}
}

void update_client_build_client_update(struct player_action *action_collection)
{
	match_assert(THIS_FILE, 577, action_collection && update_client_globals.initialized);

	csmemcpy(action_collection, update_client_globals.pending_actions, sizeof(update_client_globals.pending_actions));
}

void update_client_handle_server_update(struct game_update const *new_update, long update_number)
{
	struct update *update = update_client_get_update(update_number);

	if (update)
	{
		update->update_number = update_number;
		csmemcpy(&update->data, new_update, sizeof(struct game_update));

		if (update_number > update_client_globals.latest_update_number_received)
		{
			long missed_update_number;

			for (missed_update_number = update_client_globals.latest_update_number_received + 1; missed_update_number < update_number; missed_update_number++)
			{
				update->data.number_of_actions = NONE;
			}

			update_client_globals.latest_update_number_received = update_number;
		}
	}
	else if ((!global_network_game_client_get() || !global_network_game_server_get()) && !main_menu_is_active())
	{
		error(_error_silent, "failed to get an update (#%d); sp scenario= '%s'", update_number, main_get_map_name());
		error(_error_silent, "if you're in a multiplayer game, you might be out of sync now");
		error(_error_silent, "if you're playing single player/coop, you can probably ignore this");
	}

	switch (game_connection())
	{
	case _game_connection_local:
	case _game_connection_network_client:
	case _game_connection_network_server:
		main_menu_is_active();
		break;
	}
}

void update_queues_reset_and_fill_with_lies(void)
{
	if (update_server_globals.initialized)
	{
		update_server_globals.next_update_number_to_build = 0;
		csmemset(update_server_globals.updates, 0, sizeof(update_server_globals.updates));
	}

	if (update_client_globals.initialized)
	{
		long time;
		long update_number;
		struct update *update;

		csmemset(update_client_globals.updates, NONE, sizeof(update_client_globals.updates));
		csmemset(update_client_globals.pending_actions, 0, sizeof(update_client_globals.pending_actions));
		update_client_globals.latest_update_number_received = NONE;
		update_client_globals.next_update_number_to_dequeue = 0;

		time = game_time_get();

		update = update_client_globals.updates;
		for (update_number = FLOOR(time - MAXIMUM_NUMBER_OF_CLIENT_UPDATES, 0); update_number < time; update_number++)
		{
			update->update_number = update_number;
			update->data.number_of_actions = 1;
			csmemset(update->data.actions, 0, sizeof(update->data.actions));
			update++;
		}

		update_client_globals.latest_update_number_received = time - 1;
		update_client_globals.next_update_number_to_dequeue = time;
		update_server_globals.next_update_number_to_build = time;
	}

	if (update_server_globals.initialized)
	{
		struct update_server_queue *queue;

		update_server_start();
		queue = DATUM_GET(update_server_globals.queues, 0, struct update_server_queue);
		queue->next_update_number = update_server_globals.next_update_number_to_build;
	}
	else if (update_client_globals.initialized)
	{
		update_client_start();
	}
}

long player_new_queue(long player_index)
{
	long queue_index = datum_new_at_index(update_server_globals.queues, player_index);

	match_assert(THIS_FILE, 648, queue_index!=NONE);

	return queue_index;
}

static struct update *update_server_get_update(long update_number)
{
	match_assert(THIS_FILE, 660, update_server_globals.initialized);

	return (update_number < update_server_globals.next_update_number_to_build && update_number >= update_server_globals.next_update_number_to_build - MAXIMUM_NUMBER_OF_SERVER_UPDATES) ? &update_server_globals.updates[update_number & (MAXIMUM_NUMBER_OF_SERVER_UPDATES - 1)] : NULL;
}

static struct update *update_client_get_update(long update_number)
{
	return (update_number >= update_client_globals.next_update_number_to_dequeue && update_number < update_client_globals.next_update_number_to_dequeue + MAXIMUM_NUMBER_OF_CLIENT_UPDATES) ? &update_client_globals.updates[update_number & (MAXIMUM_NUMBER_OF_CLIENT_UPDATES - 1)] : NULL;
}
