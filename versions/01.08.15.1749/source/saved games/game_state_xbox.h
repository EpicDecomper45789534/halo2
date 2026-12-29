#ifndef __GAME_STATE_XBOX_H__
#define __GAME_STATE_XBOX_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void *game_state_allocate_buffer(unsigned long address, unsigned long cpu_size, unsigned long gpu_size);
void game_state_free_buffer(void);
void game_state_create_or_open_file(void);
void game_state_close_file(void);
boolean game_state_write_to_file(void);
boolean game_state_read_from_file(void);
boolean game_state_write_core(char const *name, void const *buffer, long size);
boolean game_state_read_core_header(char const *name, void *buffer, long size);
void game_state_read_core(char const *name, void *buffer, long size);
boolean game_state_read_header_from_persistent_storage(void *header, unsigned long *checksum, long header_size, long size, boolean *corrupted);
char const *game_state_get_persistent_storage_filename(void);
void game_state_write_to_persistent_storage(void *buffer, unsigned long *checksum, long header_size, long size);
void game_state_read_from_persistent_storage(void *buffer, long size);
void game_state_create_persistent_storage(char const *path);

#endif
