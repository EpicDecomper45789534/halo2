#ifndef __PUBLIC_KEY_CRYPT_H__
#define __PUBLIC_KEY_CRYPT_H__

/* ---------- headers */

#include "bungie_net/common/message_encryption.h"

/* ---------- prototypes */

void generate_key_parameters(union message_encryption_key *p, union message_encryption_key *x, union message_encryption_key *g);
void generate_public_key(union message_encryption_key const *p, union message_encryption_key const *x, union message_encryption_key const *g, union message_encryption_key *public_key);
void generate_private_key(union message_encryption_key const *public_key, union message_encryption_key const *p, union message_encryption_key const *x, union message_encryption_key *private_key);

#endif
