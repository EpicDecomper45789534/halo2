#ifndef __SAVED_GAME_FILES_H__
#define __SAVED_GAME_FILES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"

enum
{
	_saved_game_file_index_default_file_bit = 30,
	_saved_game_file_index_checksum_valid_bit = 31
};

/* ---------- prototypes */

boolean saved_game_files_take_mutex(void);
short saved_game_perform_file_system_checks(void);
void saved_game_file_get_useable_untitled_profile_name(wchar_t *name);
boolean saved_game_file_get_path_to_enclosing_directory(long saved_game_file_index, char *path);
long saved_game_file_find_profile_index_for_directory_path(char const *path, short type);
void saved_game_file_remember_last_used_multiplayer_map(char const *map_name);
boolean saved_game_file_retrieve_last_used_multiplayer_map(char *map_name);
void saved_game_file_remember_last_used_multiplayer_variant_directory(char const *path);
boolean saved_game_file_retrieve_last_used_multiplayer_variant_directory(char *path);
void saved_game_files_initialize(void);
void saved_game_files_dispose(void);
word saved_game_file_get_type(long saved_game_file_index);
void saved_game_file_remember_player1_last_used_profile_directory(char const *path);
boolean saved_game_file_retrieve_player1_last_used_profile_directory(char *path);
boolean saved_game_file_name_unique(wchar_t *name);
void saved_game_files_release_mutex(void);
void saved_game_files_notify_memory_units_changed(void);
boolean saved_game_file_open(struct file_reference *file, long index);
boolean saved_game_file_close(struct file_reference *file, long index);
void saved_game_file_generate_checksum(void const *data, unsigned short size, void *checksum);
wchar_t *saved_game_file_get_display_name(long index);
boolean synchronize_metadata_display_name_with_profile_name(long index, wchar_t const *name);
boolean delete_enumerated_saved_game_file(long index);
long create_enumerated_saved_game_file(unsigned short type, short local_player_index, wchar_t const *name);
void saved_game_files_enumerate_available_to_local_player_index(short local_player_index, unsigned short type, unsigned short *count, long *indices, boolean include_default_files);
void saved_game_files_delete_all_custom_profiles(void);
void enumerate_memory_units_test(void);

#endif
