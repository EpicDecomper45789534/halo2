#ifndef __WEAPONS_H__
#define __WEAPONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "items/items.h"
#include "objects/object_scenario_definitions.h"

/* ---------- constants */

enum
{
	MAXIMUM_MAGAZINES_PER_WEAPON = 2,
	MAXIMUM_TRIGGERS_PER_WEAPON = 2
};

/* ---------- types */

struct weapon_interface_magazine_state
{
	boolean reloading;
	boolean can_fire;
	short rounds_loaded;
	short rounds_loaded_maximum;
	short rounds_remaining;
	short rounds_remaining_maximum;
};

struct weapon_interface_state
{
	real heat;
	real age;
	boolean overheated;
	short magazine_count;
	struct weapon_interface_magazine_state magazines[MAXIMUM_MAGAZINES_PER_WEAPON];
};

struct weapon_trigger
{
	char idle_ticks;
	char state;
	short state_timer;
	unsigned long flags;
	word firing_effects_used_flags;
	short firing_effect_index;
	short firing_effect_shots_remaining;
	short sequential_non_tracer_rounds;
	real rate_of_fire;
	real ejection_port_position;
	real illumination;
	real error;
	long charging_effect_index;
};

struct weapon_magazine
{
	short state;
	short state_timer;
	short original_time;
	short rounds_total;
	short rounds_loaded;
	short rounds_fractional_recharged;
};

struct _weapon_datum
{
	unsigned long flags;
	word control_flags;
	word pad;
	real primary_trigger;
	char state;
	char unknown_D;
	short state_timer;
	real heat;
	real age;
	real overcharged;
	real integrated_light_power;
	long unknown_20;
	long tracked_object_index;
	byte unknown_28[8];
	short alternate_shots_loaded;
	word pad_32;
	struct weapon_trigger triggers[MAXIMUM_TRIGGERS_PER_WEAPON];
	struct weapon_magazine magazines[MAXIMUM_MAGAZINES_PER_WEAPON];
	long unknown_94;
	long overheated_effect_index;
	long game_time_last_fired;
};

struct scenario_weapon_datum
{
	struct scenario_object_datum object;
	byte unknown_28[32];
	short rounds_total;
	short rounds_loaded;
	word flags;
};

struct weapon_datum
{
	long definition_index;
	struct _object_datum object;
	struct _item_datum item;
	struct _weapon_datum weapon;
};

/* ---------- macros */

#define weapon_get(index) ((struct weapon_datum *)object_get_and_verify_type(index, _object_mask_weapon))
#define weapon_try_and_get(index) ((struct weapon_datum *)object_try_and_get_and_verify_type(index, _object_mask_weapon))

/* ---------- prototypes */

void weapons_initialize(void);
void weapons_initialize_for_new_map(void);
void weapons_dispose_from_old_map(void);
void weapons_dispose(void);
long weapon_place(long weapon_index, struct scenario_weapon_datum *scenario_weapon);
boolean weapon_new(long weapon_index);
void weapon_delete(long weapon_index);
boolean weapon_update(long weapon_index);
void weapon_export_function_values(long weapon_index);
void weapon_preprocess_node_orientations(long weapon_index, real_orientation *node_orientations);
boolean weapon_is_flag(long weapon_index);
char const *weapon_get_label(long weapon_index);
boolean weapon_must_be_readied(long weapon_index);
boolean weapon_can_be_fired(long weapon_index);
boolean weapon_useful(long weapon_index);
boolean weapon_overcharged(long weapon_index);
boolean weapon_reloading(long weapon_index);
boolean weapon_put_away(long weapon_index, boolean immediately);
void weapon_ready(long weapon_index);
void weapon_owner_update(long weapon_index, unsigned long control_flags, real primary_trigger);
void weapon_build_weapon_interface_state(long weapon_index, struct weapon_interface_state *state);
short weapon_rotate_zoom_level(long weapon_index, short zoom_level);
real weapon_get_zoom_magnification(long weapon_index, short zoom_level);
real weapon_get_field_of_view(long weapon_index, real default_field_of_view, short zoom_level);
void weapon_melee_attack(long weapon_index);
boolean weapon_prevents_melee_attack(long weapon_index);
boolean weapon_prevents_grenade_throwing(long weapon_index);
short weapon_get_first_person_animation_time(long weapon_index, short type, short animation, short shotgun_reload_type);
boolean weapon_handle_potential_inventory_item(long weapon_index, long item_index, short local_player_index, short *rounds_picked_up);
void weapon_set_integrated_light_power(long weapon_index, real power);
boolean weapon_aim(long weapon_index, short trigger_index, real_point3d const *origin, real_point3d const *target_point, boolean lob, real_vector3d *result_aim_vector, real *result_ticks, real *result_distance, boolean *result_linear);
real weapon_estimate_time_to_target(long weapon_index, short trigger_index, real target_distance);
real weapon_compute_movement_penalty(long weapon_index, boolean forward, boolean zoomed);
void weapon_set_total_rounds(long weapon_index, short *rounds_array);
void weapon_set_current_amount(long weapon_index, real current_amount);
void weapon_stop_reload(long weapon_index);

#endif
