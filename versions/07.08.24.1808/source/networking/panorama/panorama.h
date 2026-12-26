/* The name of this file is ours: no assertion shows it. */
#ifndef __PANORAMA_H__
#define __PANORAMA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

/* what a user has on Games for Windows - LIVE: friends, favorites, history, achievements, profile */
void panorama_initialize(void);
void panorama_dispose(void);
void panorama_update(void);

#endif // __PANORAMA_H__
