/*
MESSAGE_ENCRYPTION.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/message_encryption.h"

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\common\\message_encryption.c"

/* ---------- constants */

#define TEA_DELTA 0x9E3779B9
#define TEA_ROUNDS 32

/* ---------- public code */

void reversible_crypt(
	byte *data,
	long size,
	byte const *key,
	long key_size)
{
	long i = 0;
	long key_index = 0;
	long direction = 1;

	while (i < size)
	{
		data[i] = ~(data[i] ^ key[key_index]);
		i++;

		key_index += direction;
		if (key_index == key_size || key_index < 0)
		{
			direction = -direction;
			key_index += direction;
		}
	}
}

void tea_encipher(
	unsigned long const *input,
	unsigned long *output,
	unsigned long const *key)
{
	unsigned long y = input[0], z = input[1];
	unsigned long sum = 0;
	unsigned long a = key[0], b = key[1], c = key[2], d = key[3];
	unsigned long n = TEA_ROUNDS;

	do
	{
		sum += TEA_DELTA;
		y += ((z << 4) + a) ^ ((z >> 5) + b) ^ (z + sum);
		z += ((y << 4) + c) ^ ((y >> 5) + d) ^ (y + sum);
	} while (--n);

	output[0] = y;
	output[1] = z;
}

void tea_decipher(
	unsigned long const *input,
	unsigned long *output,
	unsigned long const *key)
{
	unsigned long y = input[0], z = input[1];
	unsigned long sum = TEA_DELTA * TEA_ROUNDS;
	unsigned long a = key[0], b = key[1], c = key[2], d = key[3];
	unsigned long n = TEA_ROUNDS;

	do
	{
		z -= ((y << 4) + c) ^ ((y >> 5) + d) ^ (y + sum);
		y -= ((z << 4) + a) ^ ((z >> 5) + b) ^ (z + sum);
		sum -= TEA_DELTA;
	} while (--n);

	output[0] = y;
	output[1] = z;
}

void message_encrypt(
	message_header *msgptr,
	unsigned long const *key)
{
	unsigned short flags;

	match_assert(THIS_FILE, 31, msgptr && key);

	flags = GET_MESSAGE_FLAGS(*msgptr);
	if (!TEST_FLAG(flags, _message_flag_encrypted_bit))
	{
		unsigned long tea_key[4];
		unsigned short block_count = (unsigned long)(GET_MESSAGE_SIZE(*msgptr) - sizeof(message_header)) >> 3;
		short remainder = (GET_MESSAGE_SIZE(*msgptr) - sizeof(message_header)) & 7;
		byte *data = (byte *)(msgptr + 1);
		unsigned short i;

		tea_key[0] = tea_key[2] = key[0];
		tea_key[1] = tea_key[3] = key[1];

		for (i = 0; i < block_count; i++)
		{
			tea_encipher((unsigned long *)data, (unsigned long *)data, tea_key);
			data += 8;
		}

		if (remainder)
		{
			reversible_crypt(data, remainder, (byte const *)key, MESSAGE_KEY_BYTES);
		}

		flags |= FLAG(_message_flag_encrypted_bit);
		match_assert(THIS_FILE, 76, (0<=flags) && ((flags)<=MESSAGE_FLAG_BITS_MASK));
		SET_MESSAGE_FLAGS(*msgptr, flags);
	}
}

void message_decrypt(
	message_header *msgptr,
	unsigned long const *key)
{
	unsigned short flags;

	match_assert(THIS_FILE, 88, msgptr && key);

	flags = GET_MESSAGE_FLAGS(*msgptr);
	if (TEST_FLAG(flags, _message_flag_encrypted_bit))
	{
		unsigned long tea_key[4];
		unsigned short block_count = (unsigned long)(GET_MESSAGE_SIZE(*msgptr) - sizeof(message_header)) >> 3;
		short remainder = (GET_MESSAGE_SIZE(*msgptr) - sizeof(message_header)) & 7;
		byte *data = (byte *)(msgptr + 1);
		unsigned short i;

		tea_key[0] = tea_key[2] = key[0];
		tea_key[1] = tea_key[3] = key[1];

		for (i = 0; i < block_count; i++)
		{
			tea_decipher((unsigned long *)data, (unsigned long *)data, tea_key);
			data += 8;
		}

		if (remainder)
		{
			reversible_crypt(data, remainder, (byte const *)key, MESSAGE_KEY_BYTES);
		}

		flags &= ~FLAG(_message_flag_encrypted_bit);
		match_assert(THIS_FILE, 131, (0<=flags) && ((flags)<=MESSAGE_FLAG_BITS_MASK));
		SET_MESSAGE_FLAGS(*msgptr, flags);
	}
}
