#ifndef __RASTERIZER_XBOX_PROFILE_H__
#define __RASTERIZER_XBOX_PROFILE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

boolean rasterizer_profile_initialize(void);
void rasterizer_profile_dispose(void);
void rasterizer_profile_frame_begin(void);
void rasterizer_profile_frame_end(void);
void rasterizer_profile_window_begin(void);
void rasterizer_profile_window_end(void);
char const *rasterizer_profile_get_string(short profile_element_index);
real rasterizer_profile_query(short profile_element_index);
long rasterizer_profile_query_pushbuffer(short profile_element_index);
void rasterizer_profile_begin(short profile_element_index);
void rasterizer_profile_end(short profile_element_index);

#endif
