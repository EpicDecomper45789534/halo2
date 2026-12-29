#ifndef __OBJECT_DELETED_PROCS_H__
#define __OBJECT_DELETED_PROCS_H__

/* ---------- types */

typedef void (*object_deleted_proc)(long deleted_object_index);

/* ---------- prototypes */

void object_deleted_procs_call(long object_index);

#endif
