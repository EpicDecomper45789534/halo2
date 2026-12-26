#ifndef __MESSAGE_ENCRYPTION_H__
#define __MESSAGE_ENCRYPTION_H__

/* ---------- headers */

#include "bungie_net/common/message_header.h"

/* ---------- constants */

enum
{
	MESSAGE_KEY_BYTES = 8,
	MESSAGE_KEY_DWORDS = 2
};

/* ---------- types */

union message_encryption_key
{
	byte bytes[MESSAGE_KEY_BYTES];
	unsigned long dwords[MESSAGE_KEY_DWORDS];
};

/* ---------- prototypes */

void reversible_crypt(byte *data, long size, byte const *key, long key_size);
void tea_encipher(unsigned long const *input, unsigned long *output, unsigned long const *key);
void tea_decipher(unsigned long const *input, unsigned long *output, unsigned long const *key);
void message_encrypt(message_header *msgptr, unsigned long const *key);
void message_decrypt(message_header *msgptr, unsigned long const *key);

#endif
