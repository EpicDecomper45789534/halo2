/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_engine_list.h"

/* ---------- globals */

extern struct game_engine ctf_engine;
extern struct game_engine slayer_engine;
extern struct game_engine oddball_engine;
extern struct game_engine king_engine;
extern struct game_engine race_engine;
extern struct game_engine stub_engine;

struct game_engine *game_engines[NUMBER_OF_GAME_ENGINES] =
{
	NULL,
	&ctf_engine,
	&slayer_engine,
	&oddball_engine,
	&king_engine,
	&race_engine,
	&stub_engine,
	NULL
};
