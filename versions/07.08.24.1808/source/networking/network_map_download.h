#ifndef __NETWORK_MAP_DOWNLOAD_H__
#define __NETWORK_MAP_DOWNLOAD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

/* 0: nothing to do, NONE: a map is on its way, 1 to 7: the errors */
long network_map_download_get_status(void);
void network_map_download_update(void);

#endif // __NETWORK_MAP_DOWNLOAD_H__
