#ifndef __PANORAMA_PRESENCE_H__
#define __PANORAMA_PRESENCE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* the values are those of the title's contexts; the names are ours */
enum e_panorama_presence
{
	_panorama_presence_pre_game = 4,
	_panorama_presence_post_game
};

/* ---------- prototypes */

void panorama_presence_set(long presence);

#endif // __PANORAMA_PRESENCE_H__
