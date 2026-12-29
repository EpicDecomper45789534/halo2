/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animation_playback.h"
#include "cutscene/recorded_animation_playback_v1.h"
#include "cutscene/recorded_animations.h"
#include "game/players.h"
#include "hs/hs_library_external.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "text/draw_string.h"
#include "units/unit_control.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cutscene\\recorded_animations.c"

enum
{
	_recording_thread_finished_bit = 0,
	_recording_thread_killed_bit,
	_recording_thread_unit_was_controlled_bit,
	_recording_thread_delete_unit_on_complete_bit,
	_recording_thread_hover_vehicle_on_complete_bit,
	NUMBER_OF_RECORDING_THREAD_FLAGS
};

enum
{
	MAX_RECORDINGS_PLAYING = 64,
	DEBUG_RECORDING_STRING_SIZE = 10 * 1024,
	DEBUG_RECORDING_DISPLAY_LENGTH = 1024
};

/* ---------- types */

typedef void (*initialize_event_stream_proc)(struct animation_playback_controller *animation_state, struct unit_control_data *control, char const **playback_stream, unsigned char unit_control_version);
typedef boolean (*apply_event_stream_proc)(struct animation_playback_controller *animation_state, struct unit_control_data *control, long *ticks, char const **playback_stream);

struct animation_playback
{
	initialize_event_stream_proc initialize_event_stream;
	apply_event_stream_proc apply_event_stream;
};

struct animation_thread
{
	short identifier;
	long unit_index;
	word ticks_left;
	word flags;
	long relative_ticks;
	char const *event_stream;
	struct unit_control_data controller;
	struct animation_playback_controller animation_state;
	short version;
};

struct animation_thread_debug
{
	boolean valid;
	char const *event_stream_start;
	long stream_length;
	short animation_index;
};

/* ---------- prototypes */

static boolean recorded_animation_play_internal(long unit_index, short animation_index, word extra_flags);
static struct animation_thread *get_controlling_thread(long unit_index, long *thread_index_reference);

/* ---------- globals */

static struct animation_playback current_playback =
{
	recorded_animation_initialize_event_stream,
	recorded_animation_apply_event_stream
};

static struct animation_playback v1_playback =
{
	recorded_animation_initialize_event_stream_v1,
	recorded_animation_apply_event_stream_v1
};

static struct animation_playback *playback_codec[RECORDED_ANIMATION_VERSION] =
{
	&v1_playback,
	&v1_playback,
	&v1_playback,
	&current_playback
};

static struct data_array *animation_threads = NULL;

boolean debug_recording = FALSE;
short debug_recording_newlines = 10;

static struct animation_thread_debug *animation_threads_debug = NULL;

/* ---------- code */

void recorded_animations_initialize(void)
{
	animation_threads = game_state_data_new("recorded animations", MAX_RECORDINGS_PLAYING, sizeof(struct animation_thread));
	match_assert(THIS_FILE, 108, animation_threads);
#ifdef DEBUG

	animation_threads_debug = (struct animation_thread_debug *)match_malloc(THIS_FILE, 111, MAX_RECORDINGS_PLAYING * sizeof(struct animation_thread_debug));
	match_assert(THIS_FILE, 112, animation_threads_debug);
#endif
}

void recorded_animations_dispose(void)
{
#ifdef DEBUG
	if (animation_threads_debug)
	{
		match_free(THIS_FILE, 123, animation_threads_debug);
		animation_threads_debug = NULL;
	}
#endif
}

void recorded_animations_dispose_from_old_map(void)
{
	data_make_invalid(animation_threads);
}

void recorded_animations_clear_debug_storage(void)
{
#ifdef DEBUG
	match_assert(THIS_FILE, 153, animation_threads_debug);
	csmemset(animation_threads_debug, 0, MAX_RECORDINGS_PLAYING * sizeof(struct animation_thread_debug));
#endif
}

void recorded_animations_update(void)
{
	struct data_iterator iterator;
	struct animation_thread *thread;

	data_iterator_new(&iterator, animation_threads);

	while ((thread = (struct animation_thread *)data_iterator_next(&iterator)) != NULL)
	{
		boolean finished;
		void *unit = object_try_and_get_and_verify_type(thread->unit_index, _object_mask_unit);

		if (unit)
		{
			if (!TEST_FLAG(thread->flags, _recording_thread_finished_bit))
			{
#ifdef DEBUG
				struct animation_thread_debug const *thread_debug;

#endif
				thread->ticks_left--;
				finished = !playback_codec[thread->version]->apply_event_stream(
					&thread->animation_state,
					&thread->controller,
					&thread->relative_ticks,
					&thread->event_stream);
				match_assert(THIS_FILE, 344, thread->ticks_left>=0);
				match_assert(THIS_FILE, 345, thread->relative_ticks>=0);

#ifdef DEBUG
				thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index)];

				if (thread_debug->valid)
				{
					match_assert(THIS_FILE, 352, thread->event_stream-thread_debug->event_stream_start<thread_debug->stream_length||(thread->event_stream-thread_debug->event_stream_start==thread_debug->stream_length&&finished));
				}

#endif
				thread->relative_ticks++;
				unit_control(thread->unit_index, &thread->controller);
				SET_FLAG(thread->flags, _recording_thread_finished_bit, finished);
			}
			else
			{
#ifdef DEBUG
				struct animation_thread_debug *thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index)];

				if (thread_debug->valid)
				{
					match_vassert(THIS_FILE, 371, TEST_FLAG(thread->flags, _recording_thread_killed_bit) || thread->ticks_left == 0 || !unit,
						csprintf(temporary, "animation %s appears corrupt",
							TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->recorded_animations, thread_debug->animation_index, struct recorded_animation_definition)->name));
				}

				thread_debug->valid = FALSE;

#endif
				if (unit)
				{
					unit_set_controllable(thread->unit_index, TEST_FLAG(thread->flags, _recording_thread_unit_was_controlled_bit));
					unit_set_possessed(thread->unit_index, FALSE);
					unit_set_actively_controlled(thread->unit_index, FALSE);
					object_set_automatic_deactivation(thread->unit_index, TRUE);

					if (TEST_FLAG(thread->flags, _recording_thread_delete_unit_on_complete_bit))
					{
						hs_object_destroy(thread->unit_index);
					}

					if (TEST_FLAG(thread->flags, _recording_thread_hover_vehicle_on_complete_bit))
					{
						vehicle_hover(thread->unit_index, TRUE);
					}
				}

				datum_delete(animation_threads, iterator.index);
			}
		}
		else
		{
			datum_delete(animation_threads, iterator.index);
		}
	}
}

void recorded_animation_verify(struct recorded_animation_definition const *recording)
{
	struct unit_control_data controller;
	struct animation_playback_controller animation_state;
	char const *stream = (char const *)recording->animation_data.address;
	char const *playback_stream = stream;
	long size = recording->animation_data.size;
	boolean finished = FALSE;
	long ticks_left = recording->ticks;
	long relative_ticks = 0;

	playback_codec[recording->version - 1]->initialize_event_stream(
		&animation_state,
		&controller,
		&playback_stream,
		recording->unit_control_data_version);

	while (!finished)
	{
		ticks_left--;
		finished = !playback_codec[recording->version - 1]->apply_event_stream(
			&animation_state,
			&controller,
			&relative_ticks,
			&playback_stream);
		match_assert(THIS_FILE, 425, ticks_left>=0);
		match_assert(THIS_FILE, 426, relative_ticks>=0);
		match_assert(THIS_FILE, 427, playback_stream-stream<size||(playback_stream-stream==size&&finished));
		relative_ticks++;
	}
}

boolean recorded_animation_controlling_unit(long unit_index)
{
	boolean controlling_unit = FALSE;
	struct data_iterator iterator;
	struct animation_thread const *thread;

	data_iterator_new(&iterator, animation_threads);

	while ((thread = (struct animation_thread const *)data_iterator_next(&iterator)) != NULL)
	{
		if (thread->unit_index == unit_index && !TEST_FLAG(thread->flags, _recording_thread_finished_bit))
		{
			controlling_unit = TRUE;
			break;
		}
	}

	return controlling_unit;
}

static struct animation_thread *get_controlling_thread(long unit_index, long *thread_index_reference)
{
	struct data_iterator iterator;
	struct animation_thread *thread;
	long thread_index = NONE;

	data_iterator_new(&iterator, animation_threads);

	while ((thread = (struct animation_thread *)data_iterator_next(&iterator)) != NULL)
	{
		if (thread->unit_index == unit_index)
		{
			thread_index = iterator.index;
			break;
		}
	}

	if (thread_index_reference)
	{
		*thread_index_reference = thread_index;
	}

	return thread;
}

void render_debug_recording(void)
{
	if (debug_recording)
	{
		short tab_stops[] = { 200, 300 };
		short offset = 0;
		char buffer[DEBUG_RECORDING_STRING_SIZE];
		struct data_iterator iterator;
		struct animation_thread const *thread;
		short new_line;

		for (new_line = 0; new_line < debug_recording_newlines; new_line++)
		{
			offset += sprintf(&buffer[offset], "|n");
		}

		offset += sprintf(&buffer[offset], "recording name|tticks left|tobject name");

		data_iterator_new(&iterator, animation_threads);

		while ((thread = (struct animation_thread const *)data_iterator_next(&iterator)) != NULL)
		{
			struct object_datum const *object = (struct object_datum const *)object_try_and_get_and_verify_type(thread->unit_index, NONE);
			struct animation_thread_debug const *thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index)];

			if (!TEST_FLAG(thread->flags, _recording_thread_finished_bit) && object && object->object.name_index != NONE)
			{
				struct scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, object->object.name_index, struct scenario_object_name);
				char const *animation_name = "<unknown>";

				if (thread_debug->valid)
				{
					struct recorded_animation_definition *animation = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->recorded_animations, thread_debug->animation_index, struct recorded_animation_definition);

					animation_name = animation->name;
				}

				offset += sprintf(&buffer[offset], "|n%s|t", animation_name);
				offset += sprintf(&buffer[offset], "%d|t", thread->ticks_left);
				offset += sprintf(&buffer[offset], "%s", object_name->name);
			}
		}

		buffer[DEBUG_RECORDING_DISPLAY_LENGTH] = '\0';
		draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
		render_debug_string(TRUE, buffer);
		draw_string_set_tab_stops(tab_stops, 0);
	}
}

void recorded_animations_initialize_for_new_map(void)
{
	data_make_valid(animation_threads);
	recorded_animations_clear_debug_storage();
}

void recorded_animation_kill(long unit_index)
{
	struct animation_thread *thread = get_controlling_thread(unit_index, NULL);

	if (thread)
	{
		SET_FLAG(thread->flags, _recording_thread_finished_bit, TRUE);
		SET_FLAG(thread->flags, _recording_thread_killed_bit, TRUE);
		error(_error_silent, "YOU SHOULDN'T DO THIS!!!!!");
	}
}

static boolean recorded_animation_play_internal(long unit_index, short animation_index, word extra_flags)
{
	boolean success = FALSE;

	if (unit_index != NONE)
	{
		if (animation_index != NONE && animation_index < global_scenario_get()->recorded_animations.count)
		{
			struct unit_datum *unit = unit_get(unit_index);
			long player_index = player_index_from_unit_index(unit_index);
			long thread_index;
			struct animation_thread *thread = get_controlling_thread(unit_index, &thread_index);
			struct recorded_animation_definition *animation = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->recorded_animations, animation_index, struct recorded_animation_definition);
			boolean valid_unit = !recorded_animation_controlling_unit(unit_index);

			if (valid_unit)
			{
				if (!thread)
				{
					thread_index = datum_new(animation_threads);

					if (thread_index != NONE)
					{
						thread = DATUM_GET(animation_threads, thread_index, struct animation_thread);
					}
				}

				if (thread)
				{
#ifdef DEBUG
					struct animation_thread_debug *thread_debug;

#endif
					match_assert(THIS_FILE, 232, animation->version>0&&animation->version<=RECORDED_ANIMATION_VERSION&&playback_codec[animation->version-1]);

					thread->unit_index = unit_index;
					thread->relative_ticks = 0;
					thread->ticks_left = animation->ticks;
					thread->event_stream = TAG_DATA_GET_POINTER(&animation->animation_data, 0, animation->animation_data.size, char const);

#ifdef DEBUG
					thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(thread_index)];

					thread_debug->valid = TRUE;
					thread_debug->event_stream_start = thread->event_stream;
					thread_debug->stream_length = animation->animation_data.size;
					thread_debug->animation_index = animation_index;

#endif
					thread->version = animation->version - 1;
					SET_FLAG(thread->flags, _recording_thread_finished_bit, FALSE);
					playback_codec[thread->version]->initialize_event_stream(
						&thread->animation_state,
						&thread->controller,
						&thread->event_stream,
						animation->unit_control_data_version);

					unit_set_actively_controlled(unit_index, TRUE);
					SET_FLAG(thread->flags, _recording_thread_unit_was_controlled_bit, unit_controllable(unit_index));
					unit_set_controllable(unit_index, FALSE);
					unit_set_possessed(unit_index, TRUE);
					object_set_automatic_deactivation(unit_index, FALSE);
					thread->flags |= extra_flags;
					success = TRUE;
				}
				else
				{
					error(_error_silent, "Could not allocate space for a new animation");
				}
			}
#ifdef DEBUG
			else if (thread)
			{
				struct animation_thread_debug const *thread_debug = &animation_threads_debug[DATUM_INDEX_TO_ABSOLUTE_INDEX(thread_index)];
				char const *name = "<unknown>";

				if (thread_debug->valid)
				{
					struct recorded_animation_definition *current_animation = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->recorded_animations, thread_debug->animation_index, struct recorded_animation_definition);

					name = current_animation->name;
				}

				error(_error_silent, "trying to play %s while %s is playing", animation->name, name);
			}
			else
			{
				error(_error_silent, "can't play animation on unit");
			}
#endif
		}
		else
		{
			error(_error_silent, "this animation doesn't exist");
		}
	}
	else
	{
		error(_error_silent, "unit doesn't exist");
	}

	return success;
}

long recorded_animation_get_time_left(long unit_index)
{
	long ticks_left = 0;
	struct animation_thread *thread = get_controlling_thread(unit_index, NULL);

	match_assert(THIS_FILE, 310, !thread||thread->unit_index==unit_index);

	if (thread && thread->unit_index == unit_index)
	{
		ticks_left = thread->ticks_left;
	}

	return ticks_left;
}

boolean recorded_animation_play(long unit_index, short animation_index)
{
	return recorded_animation_play_internal(unit_index, animation_index, 0);
}

boolean recorded_animation_play_and_delete(long unit_index, short animation_index)
{
	return recorded_animation_play_internal(unit_index, animation_index, FLAG(_recording_thread_delete_unit_on_complete_bit));
}

boolean recorded_animation_play_and_hover(long vehicle_index, short animation_index)
{
	return recorded_animation_play_internal(vehicle_index, animation_index, FLAG(_recording_thread_hover_vehicle_on_complete_bit));
}
