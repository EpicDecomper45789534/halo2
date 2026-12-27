#include "memory/bitstream.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\bitstream.cpp"

#define CHAR_BITS 8
#define SIZEOF_BITS(value) (CHAR_BITS * sizeof(value))
#define FLAG(bit) (1 << (bit))
#define MASK(count) (FLAG(count) - 1)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define NULL 0

#define match_vassert(file, line, expression, string) match_display_assert(file, line, expression, string, true)
#define match_unreachable(file, line) match_vassert(file, line, false, "unreachable")

typedef unsigned long dword;
extern "C" void *memcpy(void *destination, void const *source, unsigned __int64 size);
#define csmemcpy memcpy

enum e_error_priority
{
    _error_delayed = 1,
    _error_silent = 2
};
enum e_error_category
{
    _error_category_networking = 9
};
void error(e_error_priority priority, char const *format, ...);
void error(e_error_category category, e_error_priority priority, char const *format, ...);

union long_point3d
{
	long n[3];
	struct
	{
		long x;
		long y;
		long z;
	};
};

struct s_transport_secure_address
{
	byte data[8];
};

enum
{
	k_bitstream_debug_sentinel = 'debg',
	k_bitstream_debug_sentinel_bits = LONG_BITS,

	k_consistency_check_sentinel = 'X',
	k_consistency_check_sentinel_bits = CHAR_BITS,
	k_consistency_check_tag_bits = LONG_BITS,
	k_consistency_check_value_type_bits = 4,

	/* sentinel, tag, value type and size; padding would really make it 72 */
	k_consistency_check_bits = 64,
	k_consistency_check_padded_bits = 64,

	/* what is behind the end of a string that was read */
	k_bitstream_string_fill = 0xFD
};

/* ---------- types */


struct s_bitstream_secure_map_id
{
	wchar_t name[32];
	byte hash[32];
};

/* ---------- globals */

bool const *c_bitstream::m_debug_print_errors;

static char const *g_bitstream_value_names[] =
{
	"none",
	"identifier",
	"integer",
	"signed-integer",
	"point3d",
	"boolean",
	"raw-data",
	"string",
	"wchar-string",
	"secure-address",
	"quantized-real",
	"logarithmic-quantized-real",
	"unit-vector",
	"vector",
	"axes"
};

long c_bitstream::get_space_used_in_bits() const
{
	match_assert(THIS_FILE, 100, was_writing());

	return m_current_bit_position;
}

long c_bitstream::get_space_left_in_bits() const
{
	match_assert(THIS_FILE, 108, writing());

	return m_data_size_bytes * CHAR_BITS - m_current_bit_position;
}

bool c_bitstream::overflowed() const
{
	match_assert(THIS_FILE, 123, was_reading() || was_writing());

	return m_current_bit_position > (m_data_size_bytes << 3);
}

bool c_bitstream::would_overflow(long desired_value_size_in_bits) const
{
	match_assert(THIS_FILE, 134, reading() || writing());

	if (m_consistency_checks_stored_inline)
	{
		desired_value_size_in_bits += m_human_readable_padding_enabled ? k_consistency_check_padded_bits : k_consistency_check_bits;
	}

	return m_current_bit_position + desired_value_size_in_bits > m_data_size_bytes * CHAR_BITS;
}

bool c_bitstream::error_occurred() const
{
	bool has_error = overflowed();

	if (m_consistency_check_error_detected)
	{
		has_error = true;
	}

	if (m_structure_descriptions_enabled && m_structure_error_detected)
	{
		has_error = true;
	}

	if (m_data_error_detected)
	{
		has_error = true;
	}

	return has_error;
}

byte const *c_bitstream::get_data(long *data_length) const
{
	match_assert(THIS_FILE, 183, !writing());
	match_assert(THIS_FILE, 184, data_length);

	*data_length = m_data_size_bytes;

	return m_data;
}

void c_bitstream::set_data(byte *data, long data_length)
{
	match_assert(THIS_FILE, 195, data);
	match_assert(THIS_FILE, 196, data_length>0);

	m_data = data;
	m_data_size_bytes = data_length;

	reset(_bitstream_state_none);
}

void c_bitstream::write_identifier(char const *debug_string)
{
	match_assert(THIS_FILE, 324, writing());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, 1, 0, _bitstream_value_identifier);
		pop_structure_internal(debug_string, 0, _bitstream_value_identifier);
	}
}

void c_bitstream::read_identifier(char const *debug_string)
{
	match_assert(THIS_FILE, 341, reading());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, 1, 0, _bitstream_value_identifier);
		pop_structure_internal(debug_string, 0, _bitstream_value_identifier);
	}
}

void c_bitstream::begin_writing(long data_size_alignment, long bitstream_debug_mode, bool enable_structure_capture)
{
	switch (data_size_alignment)
	{
	case 1:
	case 2:
	case 4:
	case 8:
		match_assert(THIS_FILE, 372, m_data_size_bytes % data_size_alignment == 0);
		break;

	default:
		match_vassert(THIS_FILE, 375, false, "c_bitstream::begin_writing: bad data alignment");
	}

	m_data_size_alignment = data_size_alignment;

	if (bitstream_debug_mode >= 0 && bitstream_debug_mode < k_bitstream_debug_count)
	{
		m_debug_mode = bitstream_debug_mode;
	}
	else
	{
		error(_error_silent, "### ERROR unknown bitstream debug mode '%d'", bitstream_debug_mode);
		m_debug_mode = _bitstream_debug_mode_none;
	}

	m_structure_descriptions_enabled = enable_structure_capture;

	reset(_bitstream_state_write);
}

void c_bitstream::begin_reading()
{
	match_assert(THIS_FILE, 409, !writing());

	reset(_bitstream_state_read);
}

bool c_bitstream::begin_consistency_check()
{
	match_assert(THIS_FILE, 423, !writing());

	reset(_bitstream_state_read_consistency_check);

	return true;
}

void c_bitstream::finish_reading()
{
	match_assert(THIS_FILE, 473, reading());

	if (overflowed())
	{
		generate_read_error("finish_reading: bitstream read off the end of the stream (%d bits > %d max-size)",
			m_current_bit_position, m_data_size_bytes * CHAR_BITS);
	}

	if (m_current_bit_position < (m_data_size_bytes << 3))
	{
		long byte_index;

		if (m_current_bit_position % CHAR_BITS != 0)
		{
			byte mask = ~((1 << (m_current_bit_position % CHAR_BITS)) - 1);

			if (m_data[m_current_bit_position / CHAR_BITS] & mask)
			{
				generate_read_error("finish_reading: there is still non-zero data in the buffer (posn %d of %d)",
					m_current_bit_position, m_data_size_bytes * CHAR_BITS);
			}
		}

		for (byte_index = m_current_bit_position / CHAR_BITS + 1; byte_index < m_data_size_bytes; byte_index++)
		{
			if (m_data[byte_index])
			{
				generate_read_error("finish_reading: there is still non-zero data in the buffer (posn %d of %d)",
					m_current_bit_position, m_data_size_bytes * CHAR_BITS);
			}
		}
	}

	if (m_structure_descriptions_enabled)
	{
		match_assert(THIS_FILE, 517, m_structure_stack_depth==0);

		if (m_structure_descriptions_available && m_structure_description_position != m_structure_description_count)
		{
			generate_read_error("finish_reading: there is still structure not read from the stream (read %d of %d total)",
				m_structure_description_position, m_structure_description_count);
		}
	}

	m_state = _bitstream_state_read_finished;
}

void c_bitstream::finish_consistency_check()
{
	finish_reading();
}

void c_bitstream::data_is_untrusted(bool untrusted_data)
{
	m_untrusted_data = untrusted_data;
}

void c_bitstream::discard_remaining_data()
{
	match_assert(THIS_FILE, 562, reading());

	if (m_structure_descriptions_enabled && m_structure_descriptions_available)
	{
		m_structure_description_position = m_structure_description_count;
	}

	m_current_bit_position = m_data_size_bytes * CHAR_BITS;
}

void c_bitstream::write_signed_integer(char const *debug_string, long value, long size_in_bits)
{
	unsigned long raw_value;
	long range = FLAG(size_in_bits - 1);

	match_assert(THIS_FILE, 692, writing());
	match_assert(THIS_FILE, 693, size_in_bits>0 && size_in_bits<=LONG_BITS);
	match_assert(THIS_FILE, 694, value>=-range && value<range);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_signed_integer);
	}

	raw_value = value;

	raw_value &= MASK(size_in_bits);
	write_value_internal(raw_value, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_signed_integer);
	}
}

void c_bitstream::write_point3d(char const *debug_string, long_point3d const *point, long axis_encoding_size_in_bits)
{
	match_assert(THIS_FILE, 720, axis_encoding_size_in_bits>=0&&axis_encoding_size_in_bits<=SIZEOF_BITS(point->n[0]));

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_point3d);
	}

	for (long axis = 0; axis < 3; axis++)
	{
		if (axis_encoding_size_in_bits < LONG_BITS)
		{
			match_assert(THIS_FILE, 733, point->n[axis] < (1 << axis_encoding_size_in_bits));
		}

		write_value_internal(point->n[axis], axis_encoding_size_in_bits);
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_point3d);
	}
}

void c_bitstream::write_bool(char const *debug_string, bool value)
{
	match_assert(THIS_FILE, 752, writing());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_bool);
	}

	write_bit_internal(value);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_bool);
	}
}

void c_bitstream::write_raw_data(char const *debug_string, void const *raw_data, long size_in_bits)
{
	match_assert(THIS_FILE, 778, writing());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_raw_data);
	}

	write_bits_internal((byte const *)raw_data, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_raw_data);
	}
}

void c_bitstream::write_secure_address(char const *debug_string, s_transport_secure_address const *address)
{
	match_assert(THIS_FILE, 957, writing());
	match_assert(THIS_FILE, 958, address);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_secure_address);
	}

	write_bits_internal((byte const *)address, SIZEOF_BITS(*address));

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_secure_address);
	}
}

unsigned __int64 c_bitstream::read_integer64(char const *debug_string, long size_in_bits)
{
	unsigned __int64 value;

	match_assert(THIS_FILE, 1416, reading());
	match_assert(THIS_FILE, 1417, size_in_bits>0 && size_in_bits<=64);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_integer);
	}

	if (size_in_bits > LONG_BITS)
	{
		value = read_value_internal(LONG_BITS);
		value += (unsigned __int64)read_value_internal(size_in_bits - LONG_BITS) << LONG_BITS;
	}
	else
	{
		value = read_value_internal(size_in_bits);
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_integer);
	}

	if (size_in_bits < 64)
	{
		match_vassert(THIS_FILE, 1445, value < ((unsigned __int64)1 << size_in_bits), "value < ((uint64)1 << size_in_bits)");
	}

	return value;
}

unsigned long c_bitstream::read_integer(char const *debug_string, long size_in_bits)
{
	match_assert(THIS_FILE, 1457, reading());
	match_assert(THIS_FILE, 1458, size_in_bits>0 && size_in_bits<=LONG_BITS);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_integer);
	}

	unsigned long value = read_value_internal(size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_integer);
	}

	if (size_in_bits < LONG_BITS)
	{
		match_assert(THIS_FILE, 1477, value < (1 << size_in_bits));
	}

	return value;
}

long c_bitstream::read_signed_integer(char const *debug_string, long size_in_bits)
{
	long range = FLAG(size_in_bits - 1);

	match_assert(THIS_FILE, 1494, reading());
	match_assert(THIS_FILE, 1495, size_in_bits>0 && size_in_bits<=LONG_BITS);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_signed_integer);
	}

	unsigned long raw_value = read_value_internal(size_in_bits);
	long value;

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_signed_integer);
	}

	if (size_in_bits < LONG_BITS && (raw_value & FLAG(size_in_bits - 1)))
	{
		unsigned long mask = -FLAG(size_in_bits);

		raw_value |= mask;
	}

	value = raw_value;

	match_assert(THIS_FILE, 1521, value >= -range && value < range);

	return value;
}

void c_bitstream::read_point3d(char const *debug_string, long_point3d *point, long axis_encoding_size_in_bits)
{
	match_assert(THIS_FILE, 1528, reading());
	match_assert(THIS_FILE, 1529, axis_encoding_size_in_bits>=0&&axis_encoding_size_in_bits<=SIZEOF_BITS(point->n[0]));

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_point3d);
	}

	for (long axis = 0; axis < 3; axis++)
	{
		point->n[axis] = read_value_internal(axis_encoding_size_in_bits);

		if (axis_encoding_size_in_bits < LONG_BITS)
		{
			match_assert(THIS_FILE, 1544, point->n[axis] < (1 << axis_encoding_size_in_bits));
		}
	}

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_point3d);
	}
}

bool c_bitstream::read_bool(char const *debug_string)
{
	match_assert(THIS_FILE, 1564, reading());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_bool);
	}

	bool value = read_bit_internal();

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_bool);
	}

	return value;
}

void c_bitstream::read_raw_data(char const *debug_string, void *raw_data, long size_in_bits)
{
	match_assert(THIS_FILE, 1590, reading());

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_raw_data);
	}

	read_bits_internal((byte *)raw_data, size_in_bits);

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_raw_data);
	}
}

void c_bitstream::read_secure_address(char const *debug_string, s_transport_secure_address *address)
{
	match_assert(THIS_FILE, 1843, reading());
	match_assert(THIS_FILE, 1844, address);

	if (m_structure_descriptions_enabled)
	{
		push_structure_internal(debug_string, NONE, 0, _bitstream_value_secure_address);
	}

	read_bits_internal((byte *)address, SIZEOF_BITS(*address));

	if (m_structure_descriptions_enabled)
	{
		pop_structure_internal(debug_string, NONE, _bitstream_value_secure_address);
	}
}

void c_bitstream::read_secure_map_id(void *out_void_secure_map_id)
{
	match_assert(THIS_FILE, 1868, out_void_secure_map_id!=NULL);

	s_bitstream_secure_map_id *secure_map_id = (s_bitstream_secure_map_id *)out_void_secure_map_id;

	read_string_wchar("secure-map-name", secure_map_id->name, NUMBEROF(secure_map_id->name));
	read_raw_data("secure-map-hash", secure_map_id->hash, SIZEOF_BITS(secure_map_id->hash));
}

void c_bitstream::set_debug_parameters(bool const *display_read_errors)
{
	m_debug_print_errors = display_read_errors;
}

void c_bitstream::reset(long state)
{
	match_assert(THIS_FILE, 2351, state>=0 && state<k_bitstream_state_count);

	m_state = state;

	if (writing())
	{
		csmemset(m_data, 0, m_data_size_bytes);
	}

	m_current_bit_position = 0;
	m_position_stack_depth = 0;
	m_data_error_detected = false;

	if (writing())
	{
		if (m_debug_mode != _bitstream_debug_mode_none)
		{
			write_value_internal(k_bitstream_debug_sentinel, k_bitstream_debug_sentinel_bits);
			write_value_internal(m_debug_mode, k_bitstream_debug_mode_bits);
		}

		m_number_of_bits_rewound = 0;
		m_number_of_position_resets = 0;
	}
	else if (reading())
	{
		unsigned long bitstream_sentinel = read_value_internal(k_bitstream_debug_sentinel_bits);

		if (bitstream_sentinel == k_bitstream_debug_sentinel)
		{
			m_debug_mode = read_value_internal(k_bitstream_debug_mode_bits);
		}
		else
		{
			m_current_bit_position = 0;
			m_data_error_detected = false;
			m_debug_mode = _bitstream_debug_mode_none;
		}
	}
	else
	{
		m_debug_mode = _bitstream_debug_mode_none;
	}

	m_consistency_check_error_detected = false;
	m_consistency_checks_stored_inline = false;
	m_human_readable_padding_enabled = false;

	switch (m_debug_mode)
	{
	case _bitstream_debug_mode_none:
		break;

	case _bitstream_debug_mode_padded:
		m_human_readable_padding_enabled = true;
		break;

	case _bitstream_debug_mode_inline_checks:
		m_consistency_checks_stored_inline = true;
		break;

	case _bitstream_debug_mode_inline_checks_padded:
		m_consistency_checks_stored_inline = true;
		m_human_readable_padding_enabled = true;
		break;

	default:
		if (writing())
		{
			match_unreachable(THIS_FILE, 2445);
		}
		else
		{
			if (!m_untrusted_data)
			{
				generate_read_error("inline debug header appears to be corrupt (unknown mode %d)", m_debug_mode);
			}

			m_debug_mode = _bitstream_debug_mode_none;
			m_consistency_check_error_detected = true;
		}
	}

	if (m_structure_descriptions_enabled)
	{
		m_structure_error_detected = false;
		m_structure_description_position = 0;

		if (!reading())
		{
			m_structure_descriptions_available = false;
			m_structure_description_count = 0;
			m_structure_stack_depth = 0;
		}
	}
}

void c_bitstream::write_bool_internal(bool value)
{
	write_bit_internal(value);
	handle_value_alignment();
}

void c_bitstream::write_value_internal(unsigned long value, long size_in_bits)
{
	long space_remaining = m_data_size_bytes * CHAR_BITS - m_current_bit_position;
	long bits_to_write = MIN(space_remaining, size_in_bits);

	match_assert(THIS_FILE, 2585, size_in_bits>0 && size_in_bits<=LONG_BITS);
	match_assert(THIS_FILE, 2586, writing());

	if (bits_to_write > 0)
	{
		long offset = m_current_bit_position & (LONG_BITS - 1);
		long dword_index = m_current_bit_position >> LONG_BITS_BITS;

		value &= 0xffffffff >> (LONG_BITS - bits_to_write);

		if (dword_index == (m_current_bit_position + bits_to_write - 1) >> LONG_BITS_BITS)
		{
			((dword *)m_data)[dword_index] |= value << offset;
		}
		else
		{
			((dword *)m_data)[dword_index] |= value << offset;
			((dword *)m_data)[dword_index + 1] = value >> (LONG_BITS - offset);
		}
	}

	m_current_bit_position += size_in_bits;
	handle_value_alignment();
}

bool c_bitstream::read_bit_internal()
{
	bool value = false;

	match_assert(THIS_FILE, 2621, reading());

	if (!overflowed())
	{
		value = (m_data[m_current_bit_position / CHAR_BITS] & (1 << (m_current_bit_position % CHAR_BITS))) != 0;
	}

	m_current_bit_position++;

	return value;
}

bool c_bitstream::read_bool_internal()
{
	bool value = read_bit_internal();

	handle_value_alignment();

	return value;
}

unsigned long c_bitstream::read_value_internal(long size_in_bits)
{
	unsigned long value = 0;
	long space_remaining;
	long bits_to_read;

	match_assert(THIS_FILE, 2713, reading());
	match_assert(THIS_FILE, 2714, size_in_bits>0 && size_in_bits<=LONG_BITS);

	space_remaining = m_data_size_bytes * CHAR_BITS - m_current_bit_position;
	bits_to_read = MIN(space_remaining, size_in_bits);

	if (bits_to_read > 0)
	{
		long offset = m_current_bit_position & (LONG_BITS - 1);
		long dword_index = m_current_bit_position >> LONG_BITS_BITS;

		if (dword_index == (m_current_bit_position + bits_to_read - 1) >> LONG_BITS_BITS)
		{
			value = ((dword *)m_data)[dword_index] >> offset;
		}
		else
		{
			value = ((dword *)m_data)[dword_index] >> offset;
			value |= ((dword *)m_data)[dword_index + 1] << (LONG_BITS - offset);
		}

		value &= 0xffffffff >> (LONG_BITS - bits_to_read);
	}

	m_current_bit_position += size_in_bits;
	handle_value_alignment();

	return value;
}

void c_bitstream::append(c_bitstream const *stream)
{
	match_assert(THIS_FILE, 2749, stream->m_state==_bitstream_state_write_finished);
	match_assert(THIS_FILE, 2750, writing());

	if (m_structure_descriptions_enabled)
	{
		append_structure_descriptions(stream);
	}

	write_bits_internal(stream->m_data, stream->m_current_bit_position);

	m_number_of_bits_rewound += stream->m_number_of_bits_rewound;
	m_number_of_position_resets += stream->m_number_of_position_resets;
}

void c_bitstream::dump_structure()
{
	if (m_structure_descriptions_enabled)
	{
		for (long structure_description_index = 0; structure_description_index < m_structure_description_count; structure_description_index++)
		{
			error(_error_category_networking, _error_delayed, "%*s%s %d",
				m_structure_descriptions[structure_description_index].depth * 4, "",
				m_structure_descriptions[structure_description_index].block_name,
				m_structure_descriptions[structure_description_index].size_in_bits);
		}
	}
}

long c_bitstream::get_current_bit_position()
{
	return m_current_bit_position;
}

void c_bitstream::append_structure_descriptions(c_bitstream const *stream)
{
	long number_of_descriptions_available = k_bitstream_maximum_structure_count - m_structure_description_count;
	long number_of_descriptions_to_append;

	match_assert(THIS_FILE, 3077, m_structure_descriptions_enabled);
	match_assert(THIS_FILE, 3078, writing());

	number_of_descriptions_to_append = MIN(stream->m_structure_description_count, number_of_descriptions_available);

	match_assert(THIS_FILE, 3082, (m_structure_description_count + number_of_descriptions_to_append) <= k_bitstream_maximum_structure_count);
	match_assert(THIS_FILE, 3085, stream->m_structure_stack_depth==0);

	csmemcpy(&m_structure_descriptions[m_structure_description_count], stream->m_structure_descriptions,
		number_of_descriptions_to_append * sizeof(s_bitstream_structure_description));

	for (long index = m_structure_description_count;
		index < m_structure_description_count + number_of_descriptions_to_append;
		index++)
	{
		m_structure_descriptions[index].depth += m_structure_stack_depth;
	}

	m_structure_description_count += number_of_descriptions_to_append;
	m_structure_description_position = m_structure_description_count;
}

char const *c_bitstream::value_type_to_string(e_bitstream_value_type value_type)
{
	char const *name = "<unknown>";

	if (value_type >= 0 && value_type < k_bitstream_value_count)
	{
		name = g_bitstream_value_names[value_type];
	}

	return name;
}

void c_bitstream::handle_value_alignment()
{
	match_assert(THIS_FILE, 3304, reading() || writing());

	if (m_human_readable_padding_enabled)
	{
		if (m_current_bit_position % CHAR_BITS != 0)
		{
			long padding_bits = CHAR_BITS - m_current_bit_position % CHAR_BITS;

			for (long i = 0; i < padding_bits; i++)
			{
				if (writing())
				{
					write_bit_internal(false);
				}
				else
				{
					bool padding_bit = read_bit_internal();

					if (padding_bit)
					{
						/* the writer pads with zeros, but this is not checked */
					}
				}
			}
		}

		match_assert(THIS_FILE, 3332, m_current_bit_position%CHAR_BITS == 0);
	}
}
