#ifndef __SAVED_GAME_FILES_H__
#define __SAVED_GAME_FILES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"

/* ---------- prototypes */

boolean saved_game_files_take_mutex(void);
void saved_game_file_get_useable_untitled_profile_name(wchar_t *name);
boolean saved_game_file_get_path_to_enclosing_directory(long saved_game_file_index, char *path);
void saved_game_files_initialize(void);
void saved_game_files_dispose(void);
word saved_game_file_get_type(long saved_game_file_index);
void saved_game_files_release_mutex(void);
void saved_game_files_notify_memory_cards_changed(void);
boolean saved_game_file_open(struct file_reference *file, long index);
boolean saved_game_file_close(struct file_reference *file, long index);
wchar_t *saved_game_file_get_display_name(long index);
boolean synchronize_metadata_display_name_with_profile_name(long index, wchar_t const *name);
boolean delete_enumerated_saved_game_file(long index);
long create_enumerated_saved_game_file(unsigned short type, short local_player_index, wchar_t const *name);
void saved_game_files_enumerate_available_to_local_player_index(short local_player_index, unsigned short type, unsigned short *count, long *indices);
void saved_game_files_delete_all_custom_profiles(void);
void enumerate_memory_units_test(void);

#endif
