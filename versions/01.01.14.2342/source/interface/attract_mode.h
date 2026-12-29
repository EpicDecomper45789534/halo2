#ifndef __ATTRACT_MODE_H__
#define __ATTRACT_MODE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_bink_movie_attract1 = 0,
	_bink_movie_attract2,
	_bink_movie_attract3,
	_bink_movie_intro,
	_bink_movie_credits,
	NUMBER_OF_BINK_MOVIES
};

/* ---------- prototypes */

boolean attract_mode_should_start(void);
void game_end_credits_start(void);
void attract_mode_reset_timer(void);
void attract_mode_start(void);
char const *attract_mode_get_localized_movie_path(short movie);

#endif
