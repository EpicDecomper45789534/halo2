#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\content_item.cpp"

/* ---------- code */

/* nothing shows its name */
unsigned __int64 content_item_generate_random_identifier(void)
{
	return ((unsigned __int64)_random(get_local_random_seed_address(), NULL, THIS_FILE, 234) << 32) | _random(get_local_random_seed_address(), NULL, THIS_FILE, 234);
}
