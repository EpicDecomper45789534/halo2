#ifndef __BITMAPS_QUANTITIZE_H__
#define __BITMAPS_QUANTITIZE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- globals */

extern short bits_per_channel_r5g6b5[4];
extern short bits_per_channel_a1r5g5b5[4];
extern short bits_per_channel_a4r4g4b4[4];

/* ---------- prototypes */

struct bitmap_data;

void bitmap_quantitize(struct bitmap_data *bitmap, short const *bits_per_channel);

#endif
