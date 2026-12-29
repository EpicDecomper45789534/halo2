/*
PUBLIC_KEY_CRYPT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bungie_net/common/64bit_math.h"
#include "bungie_net/common/prime_numbers.h"
#include "bungie_net/common/public_key_crypt.h"
#include "bungie_net/common/random_numbers.h"
#include "memory/byte_swapping.h"

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\common\\public_key_crypt.c"

/* ---------- prototypes */

static unsigned long x_exp_y_mod_n(unsigned long x, unsigned long y, unsigned long n);
static unsigned long generate_diffie_hellman_public_key(unsigned long p, unsigned long x, unsigned long g);
static unsigned long generate_diffie_hellman_private_key(unsigned long p, unsigned long x, unsigned long public_key);

/* ---------- private code */

static unsigned long x_exp_y_mod_n(
	unsigned long x,
	unsigned long y,
	unsigned long n)
{
	union uint64 s;
	union uint64 t;
	union uint64 modulus;

	s.qword = 1;
	t.qword = x;
	modulus.qword = n;

	while (y)
	{
		union uint64 product;

		if (y & 1)
		{
			multiply64(&s, &t, &product);
			divide64(&modulus, &product, NULL, &s);
		}
		multiply64(&t, &t, &product);
		divide64(&modulus, &product, NULL, &t);
		y >>= 1;
	}

	match_assert(THIS_FILE, 95, s.qword <= 0xFFFFFFFF);

	return (unsigned long)s.qword;
}

static unsigned long generate_diffie_hellman_public_key(
	unsigned long p,
	unsigned long x,
	unsigned long g)
{
	match_assert(THIS_FILE, 112, p>2);
	match_assert(THIS_FILE, 113, x<(p-1));
	match_assert(THIS_FILE, 114, g<p);

	return x_exp_y_mod_n(g, x, p);
}

static unsigned long generate_diffie_hellman_private_key(
	unsigned long p,
	unsigned long x,
	unsigned long public_key)
{
	match_assert(THIS_FILE, 133, p>2);
	match_assert(THIS_FILE, 134, x<(p-1));

	return x_exp_y_mod_n(public_key, x, p);
}

/* ---------- public code */

void generate_key_parameters(
	union message_encryption_key *p,
	union message_encryption_key *x,
	union message_encryption_key *g)
{
	long i;

	for (i = 0; i < MESSAGE_KEY_DWORDS; i++)
	{
		do
		{
			unsigned long prime = randomprime(0xFFFF);

			p->dwords[i] = randomprime(0xFFFF) * prime + 2;
		} while (p->dwords[i] < 0xFFFFFF);

		x->dwords[i] = randomrange(0xFF, p->dwords[i] - 2);
		g->dwords[i] = randomrange(0xFF, p->dwords[i] - 1);

		match_assert(THIS_FILE, 162, x->dwords[i] < (p->dwords[i] - 2));
		match_assert(THIS_FILE, 163, g->dwords[i] < (p->dwords[i] - 1));
	}
}

void generate_public_key(
	union message_encryption_key const *p,
	union message_encryption_key const *x,
	union message_encryption_key const *g,
	union message_encryption_key *public_key)
{
	long i;

	for (i = 0; i < MESSAGE_KEY_DWORDS; i++)
	{
		public_key->dwords[i] = generate_diffie_hellman_public_key(p->dwords[i], x->dwords[i], g->dwords[i]);
	}

	error(_error_silent, "p= %8lX%8lX\nx= %8lX%8lX\ng= %8lX%8lX\npublic key= %8lX%8lX",
		p->dwords[0], p->dwords[1], x->dwords[0], x->dwords[1], g->dwords[0], g->dwords[1],
		public_key->dwords[0], public_key->dwords[1]);
}

void generate_private_key(
	union message_encryption_key const *public_key,
	union message_encryption_key const *p,
	union message_encryption_key const *x,
	union message_encryption_key *private_key)
{
	long i;

	for (i = 0; i < MESSAGE_KEY_DWORDS; i++)
	{
		unsigned long key = generate_diffie_hellman_private_key(p->dwords[i], x->dwords[i], public_key->dwords[i]);

		private_key->dwords[i] = SWAP4(key);
	}

	error(_error_silent, "public_key= %8lX%8lX\np= %8lX%8lX\nx= %8lX%8lX\nprivate key= %8lX%8lX",
		public_key->dwords[0], public_key->dwords[1], p->dwords[0], p->dwords[1], x->dwords[0], x->dwords[1],
		private_key->dwords[0], private_key->dwords[1]);
}
