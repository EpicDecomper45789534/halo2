#pragma once

#include "cseries/cseries.h"

template<typename t_type, typename t_storage, long k_maximum_count>
class c_flags
{
public:
	c_flags(t_storage flags) noexcept :
		m_flags(flags)
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\static_arrays.h", 1588, valid());
	}

	bool valid(void) const
	{
		return (m_flags & ~MASK(k_maximum_count)) == 0;
	}

private:
	t_storage m_flags;
};
