#ifndef __INTERNATIONAL_STRINGS_H__
#define __INTERNATIONAL_STRINGS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void set_language_code(short code);
boolean double_byte_character(unsigned char *string);
unsigned short get_next_character(unsigned char *string, short *index);
unsigned short get_previous_character(unsigned char *string, short *index);
void align_to_character(unsigned char *string, short *index);
boolean character_in_pattern(unsigned short character, char *pattern);

#endif
