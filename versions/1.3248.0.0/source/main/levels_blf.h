#pragma once

#include "networking/tools/network_blf.h"
#include "shell/halo_guid.h"

/* the files with the information on a campaign and on a map; the names of the members are guesses */

#pragma pack(push, 1)

struct s_blf_chunk_campaign
{
	enum
	{
		k_chunk_type = 'mccc',
		k_version_major = 1,
		k_version_minor = 1
	};

	s_blf_chunk_campaign(void);
	void initialize(void);

	s_blf_header header;
	dword type;
	s_halo_guid campaign_id;
	s_halo_guid map_ids[64];
	wchar_t names[9][64];
};
static_assert(sizeof(s_blf_chunk_campaign) == 0x8a0, "s_blf_chunk_campaign");

struct s_blf_scenario_insertion
{
	void initialize(void);

	byte data[8];
};

struct s_blf_chunk_scenario
{
	enum
	{
		k_chunk_type = 'mccs',
		k_version_major = 1,
		k_version_minor = 1
	};

	s_blf_chunk_scenario(void);
	void initialize(void);

	s_blf_header header;
	dword flags;
	s_halo_guid map_id;
	char scenario_file[256];
	byte maximum_teams[16];
	wchar_t names[9][32];
	s_blf_scenario_insertion insertions[12];
};
static_assert(sizeof(s_blf_chunk_scenario) == 0x3d0, "s_blf_chunk_scenario");

#pragma pack(pop)
