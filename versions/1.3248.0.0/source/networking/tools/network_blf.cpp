#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "networking/tools/network_blf.h"

#include <new>
#include <winsock2.h>

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\tools\\network_blf.cpp"

/* ---------- prototypes */

extern "C"
{
	unsigned long _byteswap_ulong(unsigned long value);
	unsigned short _byteswap_ushort(unsigned short value);
	__declspec(dllimport) unsigned long __stdcall htonl(unsigned long hostlong);
	__declspec(dllimport) unsigned short __stdcall htons(unsigned short hostshort);
	__declspec(dllimport) unsigned long __stdcall ntohl(unsigned long netlong);
	__declspec(dllimport) unsigned short __stdcall ntohs(unsigned short netshort);
}

/* ---------- code */

void s_blf_header::setup(
	long type,
	long size,
	short major,
	short minor)
{
	chunk_type = _byteswap_ulong(type);
	chunk_size = _byteswap_ulong(size);
	version_major = SWAP2((word)major);
	version_minor = SWAP2((word)minor);
}

long s_blf_header::get_chunk_type(void) const
{
	return ntohl(chunk_type);
}

long s_blf_header::get_chunk_size(void) const
{
	return ntohl(chunk_size);
}

short s_blf_header::get_version_major(void) const
{
	return ntohs(version_major);
}

void s_blf_header::set_chunk_type(long type)
{
	chunk_type = htonl(type);
}

void s_blf_header::set_chunk_size(long size)
{
	chunk_size = htonl(size);
}

void s_blf_header::set_version_major(short major)
{
	version_major = htons(major);
}

s_blf_chunk_start_of_file::s_blf_chunk_start_of_file(void)
{
	initialize();
}

void s_blf_chunk_start_of_file::initialize(void)
{
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	byte_order_mark = k_byte_order_mark;
	memset(name, 0, sizeof(name));
	memset(pad, 0, sizeof(pad));
}

s_blf_chunk_end_of_file::s_blf_chunk_end_of_file(void)
{
	initialize();
}

void s_blf_chunk_end_of_file::initialize(void)
{
	header.setup(s_blf_chunk_end_of_file::k_chunk_type, sizeof(*this), s_blf_chunk_end_of_file::k_version_major, s_blf_chunk_end_of_file::k_version_minor);
	total_file_size = 0;
	authentication_type = _blf_authentication_type_none;
}

long s_blf_chunk_end_of_file::get_total_file_size(void) const
{
	return ntohl(total_file_size);
}

void s_blf_chunk_end_of_file::set_total_file_size(long size)
{
	total_file_size = htonl(size);
}

s_blf_chunk_end_of_file_with_crc::s_blf_chunk_end_of_file_with_crc(void)
{
	initialize();
}

void s_blf_chunk_end_of_file_with_crc::initialize(void)
{
	header.setup(s_blf_chunk_end_of_file::k_chunk_type, sizeof(*this), s_blf_chunk_end_of_file::k_version_major, s_blf_chunk_end_of_file::k_version_minor);
	total_file_size = 0;
	authentication_type = _blf_authentication_type_crc;
	memset(&checksum, 0, sizeof(checksum));
}

long s_blf_chunk_end_of_file_with_crc::get_total_file_size(void) const
{
	return ntohl(total_file_size);
}

void s_blf_chunk_end_of_file_with_crc::set_total_file_size(long size)
{
	total_file_size = htonl(size);
}

unsigned long s_blf_chunk_end_of_file_with_crc::get_checksum(void) const
{
	return ntohl(checksum);
}

void s_blf_chunk_end_of_file_with_crc::set_checksum(unsigned long value)
{
	checksum = htonl(value);
}

s_blf_chunk_end_of_file_with_rsa::s_blf_chunk_end_of_file_with_rsa(void)
{
	initialize();
}

void s_blf_chunk_end_of_file_with_rsa::initialize(void)
{
	header.setup(s_blf_chunk_end_of_file::k_chunk_type, sizeof(*this), s_blf_chunk_end_of_file::k_version_major, s_blf_chunk_end_of_file::k_version_minor);
	total_file_size = 0;
	authentication_type = _blf_authentication_type_rsa;
	memset(signature, 0, sizeof(signature));
}

long s_blf_chunk_end_of_file_with_rsa::get_total_file_size(void) const
{
	return ntohl(total_file_size);
}

void s_blf_chunk_end_of_file_with_rsa::set_total_file_size(long size)
{
	total_file_size = htonl(size);
}

s_blf_chunk_end_of_file_with_sha1::s_blf_chunk_end_of_file_with_sha1(void)
{
	initialize();
}

void s_blf_chunk_end_of_file_with_sha1::initialize(void)
{
	header.setup(s_blf_chunk_end_of_file::k_chunk_type, sizeof(*this), s_blf_chunk_end_of_file::k_version_major, s_blf_chunk_end_of_file::k_version_minor);
	total_file_size = 0;
	authentication_type = _blf_authentication_type_sha1;
	memset(signature, 0, sizeof(signature));
}

long s_blf_chunk_end_of_file_with_sha1::get_total_file_size(void) const
{
	return ntohl(total_file_size);
}

void s_blf_chunk_end_of_file_with_sha1::set_total_file_size(long size)
{
	total_file_size = htonl(size);
}

long blf_eof_chunk_size(
	long authentication_type)
{
	switch (authentication_type)
	{
	case _blf_authentication_type_none:
		return sizeof(s_blf_chunk_end_of_file);
	case _blf_authentication_type_crc:
		return sizeof(s_blf_chunk_end_of_file_with_crc);
	case _blf_authentication_type_sha1:
		return sizeof(s_blf_chunk_end_of_file_with_sha1);
	case _blf_authentication_type_rsa:
		return sizeof(s_blf_chunk_end_of_file_with_rsa);
	default:
		match_unreachable(THIS_FILE, 162);
		break;
	}

	return 0;
}

bool blf_read_start_of_file_chunk(
	byte *buffer,
	long buffer_count,
	byte *out_must_byte_swap,
	unsigned long *out_chunk_size)
{
	bool success = false;

	if (out_chunk_size != NULL)
	{
		*out_chunk_size = 0;
	}

	if (buffer_count >= sizeof(s_blf_chunk_start_of_file))
	{
		s_blf_chunk_start_of_file const *chunk = (s_blf_chunk_start_of_file const *)buffer;
		long chunk_type = _byteswap_ulong(chunk->header.chunk_type);
		long chunk_size = _byteswap_ulong(chunk->header.chunk_size);
		short version_major = SWAP2((word)chunk->header.version_major);

		if (chunk->byte_order_mark == s_blf_chunk_start_of_file::k_byte_order_mark)
		{
			if (out_must_byte_swap != NULL)
			{
				*out_must_byte_swap = false;
			}
		}
		else if ((word)SWAP2(chunk->byte_order_mark) == s_blf_chunk_start_of_file::k_byte_order_mark)
		{
			if (out_must_byte_swap != NULL)
			{
				*out_must_byte_swap = true;
			}
		}

		if (chunk_type == s_blf_chunk_start_of_file::k_chunk_type &&
			version_major == s_blf_chunk_start_of_file::k_version_major &&
			chunk_size >= sizeof(s_blf_chunk_start_of_file))
		{
			if (out_chunk_size != NULL)
			{
				*out_chunk_size = chunk_size;
			}
			success = true;
		}
	}

	return success;
}

c_blf_buffer_writer::c_blf_buffer_writer(
	byte *buffer,
	unsigned long buffer_bytes) :
	m_buffer(buffer),
	m_buffer_bytes(buffer_bytes),
	m_current_buffer_byte(0)
{
	match_assert(THIS_FILE, 970, m_buffer_bytes >= (sizeof(s_blf_chunk_start_of_file) + sizeof(s_blf_chunk_end_of_file)));
}

void c_blf_buffer_writer::start_file(void)
{
	match_assert(THIS_FILE, 976, m_current_buffer_byte == 0);

	new (&m_buffer[m_current_buffer_byte]) s_blf_chunk_start_of_file;
	m_current_buffer_byte += sizeof(s_blf_chunk_start_of_file);
}
