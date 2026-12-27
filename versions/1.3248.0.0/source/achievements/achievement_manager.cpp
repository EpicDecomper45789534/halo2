#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "achievements/achievement_base.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "objects/objects.h"
#include "units/units.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\achievements\\achievement_manager.cpp"

long vehicle_get_driver(long vehicle_index);
extern bool debug_achievements;

inline void *operator new(size_t size, char const *file, long line) noexcept
{
	return debug_malloc(size, 0, file, line, NULL, NULL, NULL);
}

inline void operator delete(void *pointer, char const *file, long line) noexcept
{
	debug_free(pointer, file, line);
}

struct s_achievement_event_vehicle_entry : s_achievement_event
{
	s_achievement_event_vehicle_entry(long vehicle_index, long player_index) :
		s_achievement_event((e_achievement_event_type)16),
		vehicle_index(vehicle_index),
		player_index(player_index)
	{
	}

	long vehicle_index;
	long player_index;
};

achievement_manager *achievement_manager::get(void)
{
	return m_singleton;
}

void achievement_handle_vehicle_entry(long unit_index, long vehicle_index)
{
	if (game_is_campaign())
	{
		unit_datum *unit = unit_try_and_get(unit_index);
		if (unit && unit->unit.player_index != NONE && object_get_type(vehicle_index) == _object_type_vehicle
			&& vehicle_get_driver(vehicle_index) == unit_index)
		{
			s_achievement_event_vehicle_entry event(vehicle_index, unit->unit.player_index);
			achievement_manager::get()->handle_event(&event, unit->unit.player_index);
		}
	}
}

void achievement_manager::initialize(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: manager initialize");
	}
	match_assert(THIS_FILE, 52, !m_singleton);
	m_singleton = new (THIS_FILE, 53) achievement_manager;
}

void achievement_manager::set_state(void)
{
	m_saving_checkpoints = m_save_checkpoints_desired;
	m_earning_achievements = m_earn_achievements_desired;
	if (debug_achievements)
	{
		error(_error_silent, "achievements: set_state: saving checkpoints: %d, earning achievements: %d", m_saving_checkpoints, m_earning_achievements);
	}
}

void achievement_manager::start_level_chosen(bool save_checkpoints)
{
	m_live = true;
	if (debug_achievements)
	{
		error(_error_silent, "achievements: start_level_chosen: live: %d", m_live);
	}

	if (m_live)
	{
		m_save_checkpoints_desired = save_checkpoints;
		m_earn_achievements_desired = true;
	}
	else
	{
		m_save_checkpoints_desired = false;
		m_earn_achievements_desired = false;
	}

	set_state();
}

void achievement_manager::checkpoint_loaded(bool valid)
{
	m_live = true;

	if (m_live && valid)
	{
		m_save_checkpoints_desired = true;
		m_earn_achievements_desired = true;
	}
	else
	{
		m_earn_achievements_desired = false;
		m_save_checkpoints_desired = false;
	}

	set_state();
	m_loading_checkpoint = false;
}

void achievement_manager::play_offline(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: play_offline");
	}
	m_save_checkpoints_desired = false;
	m_earn_achievements_desired = false;
	set_state();
}

void achievement_manager::dropped_connection_continue_without_achievements(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: dropped_connection_continue_without_achievements");
	}
	play_offline();
}

void achievement_manager::hash_mismatch_continue_without_achievements(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: hash_mismatch_continue_without_achievements");
	}
	play_offline();
}

void achievement_manager::continue_without_achievements(void)
{
	play_offline();
}

void achievement_manager::disable_all_achievements(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: disable_all_achievements");
	}

	for (long i = 0; i < (size_t)m_achievements.get_count(); i++)
	{
		m_achievements[i]->set_possible(false);
		m_achievements[i]->clear_achieved();
	}
}

void achievement_manager::start_next_level(void)
{
	start_level_chosen(true);
}

void achievement_manager::handle_live_signin_notification(bool signed_in)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: handle_live_signin_notification: %d", signed_in);
	}
	m_live = signed_in;
	m_saving_checkpoints = false;
	m_earning_achievements = false;
}

e_achievement_checkpoint_mode achievement_manager::get_checkpoint_mode(void) const
{
	if (!m_earn_achievements_desired)
	{
		return _achievement_checkpoint_mode_disabled;
	}

	if (m_live)
	{
		return !m_earning_achievements ? _achievement_checkpoint_mode_not_earning : _achievement_checkpoint_mode_earning;
	}

	return _achievement_checkpoint_mode_connection_lost;
}

bool achievement_manager::is_loading_checkpoint(void) const
{
	return m_loading_checkpoint;
}

template<typename T>
static void delete_achievement_object(T *object, long line)
{
	if (object)
	{
		object->~T();
		debug_free(object, THIS_FILE, line);
	}
}

achievement_manager::~achievement_manager(void)
{
	for (long i = 0; i < m_achievements.get_count(); i++)
	{
		delete_achievement_object(m_achievements[i], 142);
		m_achievements[i] = NULL;
	}
}

void achievement_manager::dispose(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: manager dispose");
	}
	match_assert(THIS_FILE, 64, m_singleton);
	delete_achievement_object(m_singleton, 65);
	m_singleton = NULL;
}
