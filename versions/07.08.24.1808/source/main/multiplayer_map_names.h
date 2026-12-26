#ifndef __MULTIPLAYER_MAP_NAMES_H__
#define __MULTIPLAYER_MAP_NAMES_H__
#pragma once

/* The original has this in a file whose name no assertion shows; the names are ours. */

/* ---------- headers */

#include "main/levels.h"

/* ---------- prototypes */

/* the twelve multiplayer maps that the game came with on the Xbox */
bool multiplayer_map_is_original(e_map_id map_id);
bool multiplayer_map_is_new(e_map_id map_id);

#endif // __MULTIPLAYER_MAP_NAMES_H__
