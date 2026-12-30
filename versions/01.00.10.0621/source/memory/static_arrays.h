#ifndef __STATIC_ARRAYS_H__
#define __STATIC_ARRAYS_H__

#include "cseries/cseries.h"

/* ---------- classes */

/* Named after the class of Halo 2 with the same constructor. */
template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	~c_static_string()
	{
	}

	/* Formats a message. Asserts take one in place of csprintf(temporary, ...). */
	c_static_string(char const *format, ...) :
		c_static_string()
	{
		va_list arguments;

		va_start(arguments, format);
		print_va(format, arguments);
		va_end(arguments);
	}

	void print_va(char const *format, va_list arguments)
	{
		cvsnzprintf(m_string, k_maximum_count, format, arguments);
	}

	char const *get_string() const
	{
		return m_string;
	}

private:
	char m_string[k_maximum_count];
};

#endif /* __STATIC_ARRAYS_H__ */
