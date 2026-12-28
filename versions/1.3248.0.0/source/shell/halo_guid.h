#pragma once

#include "cseries/cseries.h"

enum e_mcc_map_id : int;
enum e_campaign_id : int;
struct s_std_string;

struct s_halo_guid
{
	unsigned long data1;
	unsigned short data2;
	unsigned short data3;
	byte data4[8];

	constexpr s_halo_guid() : data1(0), data2(0), data3(0), data4{} {}
	explicit s_halo_guid(e_mcc_map_id map_id);
	explicit s_halo_guid(e_campaign_id campaign_id);

	unsigned __int64 tail() const
	{
		unsigned __int64 high = (unsigned __int64)data4[0] << 24 | (unsigned __int64)data4[1] << 16 | (unsigned __int64)data4[2] << 8 | (unsigned __int64)data4[3];
		high <<= 32;
		unsigned __int64 low = (unsigned __int64)data4[4] << 24 | (unsigned __int64)data4[5] << 16 | (unsigned __int64)data4[6] << 8 | (unsigned __int64)data4[7];
		return high | low;
	}

	bool is_empty() const
	{
		return data1 == 0 && data2 == 0 && data3 == 0 && tail() == 0;
	}

	/* IsNotNull where the original has no call */
	__forceinline bool is_not_empty() const
	{
		return data1 != 0 || data2 != 0 || data3 != 0 || tail() != 0;
	}

	__declspec(noinline) bool IsNull() const
	{
		return is_empty();
	}

	bool IsNotNull() const;
	s_std_string to_string() const; /* name is ours */
	bool IsBuiltInMapAndInsertionPointPair() const;
	bool is_valid() const;
	int compare(s_halo_guid const &other) const;
	bool operator!=(s_halo_guid const &other) const;
	bool is_campaign() const;
	bool is_built_in_map_id() const;

	bool is_custom_map() const
	{
		if (data3 == 0x8888 && !tail())
		{
			return false;
		}
		return is_valid();
	}
};

inline int compare_halo_guids(s_halo_guid const &a, s_halo_guid const &b)
{
	if (a.data1 != b.data1)
	{
		return a.data1 < b.data1 ? -1 : 1;
	}
	if (a.data2 != b.data2)
	{
		return a.data2 < b.data2 ? -1 : 1;
	}
	if (a.data3 != b.data3)
	{
		return a.data3 < b.data3 ? -1 : 1;
	}
	for (size_t index = 0; index < 8; index++)
	{
		if (a.data4[index] != b.data4[index])
		{
			return a.data4[index] < b.data4[index] ? -1 : 1;
		}
	}

	return 0;
}

__declspec(noinline) inline int s_halo_guid::compare(s_halo_guid const &other) const
{
	return compare_halo_guids(*this, other);
}

__declspec(noinline) inline bool s_halo_guid::operator!=(s_halo_guid const &other) const
{
	return compare_halo_guids(*this, other) != 0;
}

static_assert(sizeof(s_halo_guid) == 16, "s_halo_guid");
extern s_halo_guid const k_empty_campaign_id;
extern s_halo_guid const k_empty_map_id;
extern s_halo_guid g_default_campaign_id;
