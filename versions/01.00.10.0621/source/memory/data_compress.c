/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "memory/data_compress.h"
#include "memory/zlib/zlib.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\data_compress.c"
#else
#define THIS_FILE "memory\\data_compress.c"
#endif

/* ---------- types */

struct compressed_header
{
	unsigned long size;
};

/* ---------- code */

boolean data_compress(
	void *uncompressed_buffer,
	unsigned long uncompressed_size,
	void *compressed_buffer,
	unsigned long *compressed_size,
	unsigned long maximum_compressed_size)
{
	boolean success = FALSE;

	if (maximum_compressed_size >= sizeof(struct compressed_header))
	{
		struct compressed_header *header = (struct compressed_header *)compressed_buffer;

		header->size = SWAP4(uncompressed_size);
		*compressed_size = maximum_compressed_size - sizeof(struct compressed_header);

		if (compress2((byte *)compressed_buffer + sizeof(struct compressed_header), compressed_size, (byte const *)uncompressed_buffer, uncompressed_size, Z_BEST_COMPRESSION) == Z_OK)
		{
			*compressed_size += sizeof(struct compressed_header);
			success = TRUE;
		}
	}

	return success;
}

unsigned long data_decompressed_size(
	void *compressed_buffer,
	unsigned long compressed_size)
{
	unsigned long size = 0;

	if (compressed_size >= sizeof(struct compressed_header))
	{
		struct compressed_header *header = (struct compressed_header *)compressed_buffer;

		size = SWAP4(header->size);
	}

	return size;
}

boolean data_decompress(
	void *compressed_buffer,
	unsigned long compressed_size,
	void *decompressed_buffer,
	unsigned long *decompressed_size,
	unsigned long maximum_decompressed_size)
{
	boolean success = FALSE;

	*decompressed_size = data_decompressed_size(compressed_buffer, compressed_size);

	if (uncompress((byte *)decompressed_buffer, decompressed_size, (byte *)compressed_buffer + sizeof(struct compressed_header), compressed_size) == Z_OK)
	{
		success = TRUE;
	}

	return success;
}
