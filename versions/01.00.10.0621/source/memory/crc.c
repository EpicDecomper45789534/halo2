/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/crc.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\crc.c"
#else
#define THIS_FILE "memory\\crc.c"
#endif

#define CRC_NEW 0xFFFFFFFF
#define CRC_TABLE_SIZE 256
#define CRC32_POLYNOMIAL 0xEDB88320

/* ---------- prototypes */

static void build_crc_table(unsigned long *crc_table);

/* ---------- code */

void crc_new(
	unsigned long *crc_reference)
{
	*crc_reference = CRC_NEW;
}

void crc_checksum_buffer(
	unsigned long *crc_reference,
	void const *buffer,
	long buffer_size)
{
	static unsigned long crc_table[CRC_TABLE_SIZE];
	static boolean crc_table_built = FALSE;
	unsigned long crc;

	match_assert(THIS_FILE, 42, buffer_size>=0);

	if (!crc_table_built)
	{
		build_crc_table(crc_table);
		crc_table_built = TRUE;
	}

	crc = *crc_reference;
	while (buffer_size-- > 0)
	{
		unsigned long a = (crc >> 8) & 0xFFFFFF;
		unsigned long b = crc_table[(crc ^ *((byte const *)buffer)) & 0xFF];

		buffer = (byte const *)buffer + 1;
		crc = a ^ b;
	}
	*crc_reference = crc;
}

static void build_crc_table(
	unsigned long *crc_table)
{
	short index;

	for (index = 0; index < CRC_TABLE_SIZE; index++)
	{
		unsigned long crc = index;
		short round;

		for (round = 0; round < 8; round++)
		{
			crc = (crc & 1) ? ((crc >> 1) ^ CRC32_POLYNOMIAL) : (crc >> 1);
		}
		crc_table[index] = crc;
	}
}
