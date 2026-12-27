#ifndef __DETERMINISM_DEBUG_CONSUMER_TYPES_H__
#define __DETERMINISM_DEBUG_CONSUMER_TYPES_H__
#pragma once

/* ---------- headers */

#include "saved_games/determinism_debug/determinism_debug_consumers.h"

/* ---------- types */

struct object_header_datum;
struct player_datum;
struct effect_datum;
struct effect_location_datum;
struct s_game_sound_impulse_datum;
struct actor_datum;
struct command_script_datum;
struct hs_thread;
struct s_vocalization_record;

/* These leave out what may differ between two machines, or follow the items to the data behind them. */

class c_game_state_consumer_objects : public c_game_state_consumer_datum_array<object_header_datum>
{
public:
	virtual long get_item_size(void *iterator);
	virtual void describe(void *iterator, c_static_string<128> *description_out);
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
	virtual bool compare_items(long item_1_index, long item_1_size, void const *item_1_data, long item_2_index, long item_2_size, void const *item_2_data);
};

class c_game_state_consumer_players : public c_game_state_consumer_datum_array<player_datum>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_effects : public c_game_state_consumer_datum_array<effect_datum>
{
public:
	virtual bool next(void *iterator);
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_effect_locations : public c_game_state_consumer_datum_array<effect_location_datum>
{
public:
	virtual bool next(void *iterator);
};

class c_game_state_consumer_game_sound_scripted_impulses : public c_game_state_consumer_generic<s_game_sound_impulse_datum, 16>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_actors : public c_game_state_consumer_datum_array<actor_datum>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_command_scripts : public c_game_state_consumer_datum_array<command_script_datum>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_hs_threads : public c_game_state_consumer_datum_array<hs_thread>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_vocalization_records : public c_game_state_consumer_datum_array<s_vocalization_record>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

/* ---------- globals */

extern c_game_state_consumer_effects g_effects_consumer;
extern c_game_state_consumer_effect_locations g_effect_locations_consumer;
extern c_game_state_consumer_objects g_objects_consumer;
extern c_game_state_consumer_players g_players_consumer;
extern c_game_state_consumer_actors g_actors_consumer;
extern c_game_state_consumer_command_scripts g_command_scripts_consumer;
extern c_game_state_consumer_hs_threads g_hs_threads_consumer;
extern c_game_state_consumer_vocalization_records g_vocalization_records_consumer;

#endif // __DETERMINISM_DEBUG_CONSUMER_TYPES_H__
