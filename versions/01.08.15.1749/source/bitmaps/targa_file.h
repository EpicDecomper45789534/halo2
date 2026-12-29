#ifndef __TARGA_FILE_H__
#define __TARGA_FILE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct file_reference;
struct bitmap_data;

char const *targa_export(struct file_reference *file, struct bitmap_data *bitmap);

#endif
