#ifndef __GAME_ENGINE_LIST_H__
#define __GAME_ENGINE_LIST_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	NUMBER_OF_GAME_ENGINES = 8
};

/* ---------- globals */

struct game_engine;

extern struct game_engine *game_engines[NUMBER_OF_GAME_ENGINES];

#endif
