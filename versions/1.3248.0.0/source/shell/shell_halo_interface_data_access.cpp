#include "mcc/vista.h"
#include <string.h>
#include "cseries/cseries.h"
#include "saved_games/game_variant.h"
#include "shell/halo_guid.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\shell_halo_interface_data_access.cpp"
#undef memset
#undef memcpy

// The interface and method names are inferred from the virtual table at 0x181647b30.
// Slots 11, 27 and 28 refer directly to this source file in their assertions.
struct s_variant_metadata
{
	__int64 creation_time;
	__int64 author;
	__int64 modification_time;
	__int64 editor;
};

struct s_halo_variant_data
{
	s_game_variant variant;
	wchar_t name[128];
	wchar_t description[128];
	s_variant_metadata metadata;
};

struct s_halo_variant_buffer
{
	byte unknown0[0x300];
	s_halo_variant_data data;
};

struct s_variant_value_definition
{
	long unknown0;
	long value;
	wchar_t const *name;
	wchar_t const *description;
};

struct s_variant_setting_definition
{
	e_game_variant_parameter parameter;
	wchar_t const *name;
	wchar_t const *description;
	long value_count;
	s_variant_value_definition const *values;
};

struct s_variant_setting_group;

struct s_variant_setting
{
	bool is_setting;
	bool is_group;
	wchar_t const *name;
	wchar_t const *description;
	s_variant_setting_group const *group;
	s_variant_setting_definition const *setting;
	byte unknown28[0x70];
};

struct s_variant_value
{
	wchar_t const *name;
	wchar_t const *description;
	s_variant_value_definition const *value;
	byte unknown18[0x78];
};

struct s_variant_limits;

struct s_variant_equipment
{
	void set_primary(long equipment);
};

bool game_engine_variant_validate(s_game_variant *variant);
void variant_clear_unused_string_data(s_halo_variant_data *data);

class c_halo2_game_variant
{
public:
	explicit c_halo2_game_variant(s_halo_variant_data const &data) : m_data(data)
	{
	}

	virtual void dispose();
	virtual wchar_t const *get_name() const;
	virtual void set_name(wchar_t const *name);
	virtual wchar_t const *get_description() const;
	virtual void set_description(wchar_t const *description);
	virtual bool get_metadata(s_variant_metadata *metadata) const;
	virtual bool set_metadata(s_variant_metadata const *metadata);
	virtual void copy_to_buffer(s_halo_variant_buffer *buffer) const;
	virtual bool get_data(void **data, long *size);
	virtual bool get_serialized_data(void **data, long *size);
	virtual wchar_t const *unknown10() const;
	virtual long get_game_type() const;
	virtual bool unknown12() const;
	virtual bool is_special_variant() const;
	virtual bool teams_enabled() const;
	virtual bool set_teams_enabled(bool enabled);
	virtual long get_maximum_teams(long map_id) const;
	virtual long unknown17() const;
	virtual long enumerate_settings(s_variant_setting const *parent, s_variant_setting *out) const;
	virtual long enumerate_values(s_variant_setting const *setting, s_variant_value *out) const;
	virtual bool get_setting_value(s_variant_setting const *setting, s_variant_value *out) const;
	virtual bool set_setting_value(s_variant_setting const *setting, s_variant_value const *value);
	virtual bool values_equal(s_variant_value const *a, s_variant_value const *b) const;
	virtual long unknown23() const;
	virtual bool unknown24() const;
	virtual void unknown25() const;
	virtual long unknown26() const;
	virtual bool get_limits(s_variant_limits *limits) const;
	virtual bool copy_team_settings(c_halo2_game_variant const *inGameVariant);
	virtual bool get_equipment(s_variant_equipment *equipment) const;
	virtual long unknown30() const;

private:
	s_halo_variant_data m_data;
};

static_assert(sizeof(s_halo_variant_data) == 0x350, "s_halo_variant_data");
static_assert(sizeof(c_halo2_game_variant) == 0x358, "c_halo2_game_variant");
static_assert(sizeof(s_variant_value_definition) == 0x18, "s_variant_value_definition");
static_assert(sizeof(s_variant_setting) == 0x98, "s_variant_setting");
static_assert(sizeof(s_variant_value) == 0x90, "s_variant_value");

void c_halo2_game_variant::dispose()
{
	delete this;
}

wchar_t const *c_halo2_game_variant::get_name() const
{
	if (m_data.name[0] != 0)
	{
		return m_data.name;
	}
	return m_data.variant.name;
}

void c_halo2_game_variant::set_name(wchar_t const *name)
{
	csnzprintf(m_data.name, NUMBEROF(m_data.name), L"%s", name);
	csnzprintf(m_data.variant.name, NUMBEROF(m_data.variant.name), L"%s", m_data.name);
}

wchar_t const *c_halo2_game_variant::get_description() const
{
	return m_data.description;
}

void c_halo2_game_variant::set_description(wchar_t const *description)
{
	csnzprintf(m_data.description, NUMBEROF(m_data.description), L"%s", description);
}

bool c_halo2_game_variant::get_metadata(s_variant_metadata *metadata) const
{
	*metadata = m_data.metadata;
	return true;
}

bool c_halo2_game_variant::set_metadata(s_variant_metadata const *metadata)
{
	m_data.metadata = *metadata;
	return true;
}

void c_halo2_game_variant::copy_to_buffer(s_halo_variant_buffer *buffer) const
{
	buffer->data = m_data;
}

bool c_halo2_game_variant::get_data(void **data, long *size)
{
	__int64 const default_time = 0x5DE61600;
	if (m_data.metadata.creation_time == 0)
	{
		m_data.metadata.creation_time = default_time;
	}
	if (m_data.metadata.modification_time == 0 && m_data.metadata.editor != 0)
	{
		m_data.metadata.modification_time = default_time;
	}
	variant_clear_unused_string_data(&m_data);
	*data = &m_data;
	*size = sizeof(m_data);
	return true;
}

bool c_halo2_game_variant::get_serialized_data(void **data, long *size)
{
	return get_data(data, size);
}

long c_halo2_game_variant::get_game_type() const
{
	if (c_halo2_game_variant::is_special_variant())
	{
		return 26;
	}
	switch (m_data.variant.game_engine_index)
	{
	case _game_engine_type_none: return NONE;
	case _game_engine_type_ctf: return 0;
	case _game_engine_type_slayer: return 1;
	case _game_engine_type_oddball: return 2;
	case _game_engine_type_king: return 3;
	case _game_engine_type_juggernaut: return 4;
	case _game_engine_type_territories: return 15;
	case _game_engine_type_assault: return 16;
	case _game_engine_type_race: return 7;
	case _game_engine_type_headhunter: return 22;
	case _game_engine_type_vip: return 14;
	case _game_engine_type_infection: return 5;
	case _game_engine_type_medic: return NONE;
	default:
		match_vassert(THIS_FILE, 177, false, "invalid or unhandled game engine type");
		return NONE;
	}
}

bool c_halo2_game_variant::is_special_variant() const
{
	return TEST_BIT(m_data.variant.game_engine_flags.get_unsafe(), 19);
}

bool c_halo2_game_variant::teams_enabled() const
{
	return m_data.variant.game_engine_flags.test(_game_engine_teams_enabled_bit);
}

bool c_halo2_game_variant::set_teams_enabled(bool enabled)
{
	m_data.variant.game_engine_flags.set(_game_engine_teams_enabled_bit, enabled);
	return true;
}

long c_halo2_game_variant::get_maximum_teams(long map_id) const
{
	long teams = m_data.variant.maximum_allowable_teams;
	switch (m_data.variant.game_engine_index)
	{
	case _game_engine_type_ctf:
	case _game_engine_type_assault:
		return map_id == 54 || map_id == 55 || map_id == 57 ? 4 : 2;
	case _game_engine_type_infection:
		return 2;
	default:
		return teams == 0 ? 8 : teams;
	}
}

bool c_halo2_game_variant::copy_team_settings(c_halo2_game_variant const *inGameVariant)
{
	match_assert(THIS_FILE, 394, inGameVariant);
	s_game_variant &dest = m_data.variant;
	s_game_variant const &source = inGameVariant->m_data.variant;
	dest.game_engine_flags.set(_game_engine_team_changing_bit, source.game_engine_flags.test(_game_engine_team_changing_bit));
	dest.game_engine_flags.set(_game_engine_friendly_fire_bit, source.game_engine_flags.test(_game_engine_friendly_fire_bit));
	dest.team_score_setting = source.team_score_setting;
	dest.team_respawn_setting = source.team_respawn_setting;
	dest.betrayal_penalty = source.betrayal_penalty;
	dest.unusedB0 = source.unusedB0;
	dest.maximum_allowable_teams = source.maximum_allowable_teams;
	return true;
}

bool c_halo2_game_variant::get_equipment(s_variant_equipment *equipment) const
{
	equipment->set_primary((byte)get_text_value_pair_value_from_variant_parameter_value(&m_data.variant, _game_variant_parameter_equipment_primary_starting_equipment));
	return true;
}

bool c_halo2_game_variant::values_equal(s_variant_value const *a, s_variant_value const *b) const
{
	return a->value == b->value;
}

bool c_halo2_game_variant::set_setting_value(s_variant_setting const *setting, s_variant_value const *value)
{
	set_variant_parameter_value_from_text_value_pair_value(&m_data.variant, setting->setting->parameter, value->value->value);
	return true;
}

bool c_halo2_game_variant::get_setting_value(s_variant_setting const *setting, s_variant_value *out) const
{
	long value = get_text_value_pair_value_from_variant_parameter_value(&m_data.variant, setting->setting->parameter);
	long index = 0;
	for (long i = 0; i < setting->setting->value_count; ++i)
	{
		if (value == setting->setting->values[i].value)
		{
			index = i;
			break;
		}
	}
	s_variant_value_definition const *definition = &setting->setting->values[index];
	memset(out, 0, sizeof(*out));
	out->name = definition->name;
	out->description = definition->description;
	out->value = definition;
	return true;
}

long c_halo2_game_variant::enumerate_values(s_variant_setting const *setting, s_variant_value *out) const
{
	long count = 0;
	if (setting->setting)
	{
		for (long i = 0; i < setting->setting->value_count; ++i)
		{
			s_variant_value *value = &out[count++];
			memset(value, 0, sizeof(*value));
			value->name = setting->setting->values[i].name;
			value->description = setting->setting->values[i].description;
			value->value = &setting->setting->values[i];
		}
	}
	return count;
}

// Slots 2 and 3 of the data access object construct this variant with a GUID.
// Its vtable at 0x181647cf8 shares slot 9 with the game variant.
class c_halo2_map_variant
{
public:
	explicit c_halo2_map_variant(s_halo_guid const &map_id) : m_map_id(map_id)
	{
	}

	virtual void dispose();
	virtual wchar_t const *get_name() const;
	virtual void set_name(wchar_t const *name);
	virtual wchar_t const *get_description() const;
	virtual void set_description(wchar_t const *description);
	virtual bool get_metadata(s_variant_metadata *metadata) const;
	virtual bool set_metadata(s_variant_metadata const *metadata);
	virtual void copy_to_buffer(void *buffer) const;
	virtual bool get_data(void **data, long *size);
	virtual bool get_serialized_data(void **data, long *size);
	virtual bool unknown10() const;
	virtual bool unknown11() const;
	virtual void unknown12();
	virtual s_halo_guid const &get_map_id() const;
	virtual bool unknown14() const;

private:
	s_halo_guid m_map_id;
};

static_assert(sizeof(c_halo2_map_variant) == 0x18, "c_halo2_map_variant");

void c_halo2_map_variant::dispose()
{
	delete this;
}

s_halo_guid const &c_halo2_map_variant::get_map_id() const
{
	return m_map_id;
}

// The two factories at 0x1800cd290 and 0x1800cd370 both install the variant
// vtable above. Their own slots are in the interface at 0x181647f38.
class c_halo2_data_access
{
public:
	virtual void unknown0();
	virtual void unknown1();
	virtual c_halo2_map_variant *create_map_variant(s_halo_guid const &map_id);
	virtual c_halo2_map_variant *create_empty_map_variant(void const *data);
	virtual c_halo2_game_variant *read_game_variant(void const *buffer, long size);
	virtual c_halo2_game_variant *create_game_variant(s_halo_variant_data const *data);
	virtual void unknown6();
	virtual void unknown7();
	virtual void unknown8();
	virtual void unknown9();
	virtual void unknown10();
	virtual void unknown11();
	virtual void unknown12();
	virtual long get_engine_type(long game_type) const;
	virtual void unknown14();
	virtual void unknown15();
	virtual void unknown16();
};

c_halo2_game_variant *c_halo2_data_access::create_game_variant(s_halo_variant_data const *data)
{
	if (data)
	{
		return new c_halo2_game_variant(*data);
	}
	return NULL;
}

c_halo2_game_variant *c_halo2_data_access::read_game_variant(void const *buffer, long size)
{
	s_halo_variant_data data;
	memset(&data, 0, sizeof(data));
	memcpy(&data, buffer, MIN(sizeof(data), size));
	game_engine_variant_validate(&data.variant);
	return new c_halo2_game_variant(data);
}

long c_halo2_data_access::get_engine_type(long game_type) const
{
	switch (game_type)
	{
	case 18: return _game_engine_type_none;
	case 0: return _game_engine_type_ctf;
	case 1: return _game_engine_type_slayer;
	case 2: return _game_engine_type_oddball;
	case 3: return _game_engine_type_king;
	case 7: return _game_engine_type_race;
	case 22: return _game_engine_type_headhunter;
	case 4: return _game_engine_type_juggernaut;
	case 15: return _game_engine_type_territories;
	case 16: return _game_engine_type_assault;
	case 14: return _game_engine_type_vip;
	case 5: return _game_engine_type_infection;
	case 28: return k_number_of_game_engine_types;
	default: return NONE;
	}
}

c_halo2_map_variant *c_halo2_data_access::create_map_variant(s_halo_guid const &map_id)
{
	return new c_halo2_map_variant(map_id);
}

// The extra unused parameter is inferred from the compiler's stack home for new.
c_halo2_map_variant *c_halo2_data_access::create_empty_map_variant(void const *data)
{
	return new c_halo2_map_variant(k_empty_map_id);
}

c_halo2_data_access *shell_create_data_access(void)
{
	return new c_halo2_data_access;
}
