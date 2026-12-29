#ifndef __UI_WIDGET_H__
#define __UI_WIDGET_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "interface/hud_definitions.h"

/* ---------- constants */

#define UI_WIDGET_DEFINITION_TAG 'DeLa'

enum
{
	_error_network_connected_play_no_network = 5,
	_error_controller_unplugged_start_to_continue = 12,
	_error_controller_unplugged,
	_error_controller_coop_controller_conflict = 18,
	_error_cannot_delete_default_game_settings = 26,
	_error_warning_saved_game_file_damaged = 31,
	_error_unable_to_create_player_profile = 37,
	_error_unable_to_create_multiplayer_game_file,
	_error_saved_game_state_corrupt
};

enum
{
	_widget_type_container,
	_widget_type_text_box,
	_widget_type_spinner_list,
	_widget_type_column_list
};

/* ---------- types */

struct event_record;

struct ui_widget_definition
{
	short type;
	short controller_index;
	char name[32];
	rectangle2d bounds;
	unsigned long flags;
	long millisecond_to_auto_close;
	long millisecond_auto_close_fade_time;
	struct tag_reference background_bitmap;
	struct tag_block game_data_input_references;
	struct tag_block event_handler_references;
	struct tag_block search_and_replace_references;
	long unused[32];
	struct tag_reference text_label_unicode_string_list_tag;
	struct tag_reference font_tag;
	real_argb_color text_color;
	short justification;
	short text_box_flags;
	struct tag_block unused_tag_block;
	short pad1;
	short string_list_index;
	short hoffset;
	short voffset;
	long widget_type_text_box_unused[6];
	short pad2;
	unsigned long list_flags;
	struct tag_reference list_header_bitmap;
	struct tag_reference list_footer_bitmap;
	rectangle2d list_header_bounds;
	rectangle2d list_footer_bounds;
	long widget_type_spinner_list_unused[8];
	struct tag_reference extended_description_widget_tag;
	long widget_type_column_list_unused[8];
	long widget_type_game_model_unused[64];
	struct tag_block conditional_widget_references;
	long widget_type_movie_unused[32];
	long widget_type_custom_unused[32];
	struct tag_block child_widget_references;
};

struct event_handler_reference
{
	long flags;
	short event_type;
	short function;
	struct tag_reference ui_widget_tag;
	struct tag_reference sound_effect_tag;
	char script_command[32];
};

struct game_data_input_reference
{
	short function;
	short unused_flags;
	long unused[8];
};

struct search_and_replace_reference
{
	char search_string[32];
	short replace_function;
};

struct conditional_widget_reference
{
	struct tag_reference ui_widget_tag;
	char name_unused[32];
	long flags;
	short custom_controller_index;
	short pad;
	long unused[6];
};

struct child_widget_reference
{
	struct tag_reference ui_widget_tag;
	char name_unused[32];
	long flags;
	short custom_controller_index;
	short vertical_offset;
	short horizontal_offset;
	short pad;
	long unused[5];
};

struct widget_animation_data
{
	short current_frame_index;
	short first_frame_index;
	short last_frame_index;
	short number_of_sprite_frames;
};

struct widget_instance
{
	long ui_widget_tag_index;
	char *name;
	short local_player_index;
	short horizontal_offset;
	short vertical_offset;
	short widget_type;
	boolean visible;
	boolean render_regardless_of_controller_index;
	boolean never_receive_events;
	boolean pause_game_time;
	boolean delete_recursion_lock;
	boolean widget_is_error_dialog;
	boolean close_if_local_player_controller_present;
	unsigned long creation_time;
	unsigned long milliseconds_to_auto_close;
	unsigned long auto_close_fade_time;
	real alpha_modifier;
	struct widget_instance *previous;
	struct widget_instance *next;
	struct widget_instance *parent;
	struct widget_instance *children;
	struct widget_instance *focused_child;
	byte parameters[20];
	struct widget_animation_data animation_data;
};

struct widget_stack_node_data
{
	long previous_widget_tag;
	long focused_child_parent_widget_tag;
	short focused_child_index;
	short local_player_index;
};

struct widget_stack_node
{
	struct widget_stack_node_data data;
	struct widget_stack_node *next;
};

/* ---------- prototypes */

void ui_widgets_initialize(void);
void ui_widgets_dispose(void);
void ui_widgets_safe_to_load(boolean safe);
void ui_widgets_set_fade_value(real fade_value);
void ui_widget_debug_show_path(boolean show);
void process_ui_widgets(void);
void render_ui_widgets(short local_player_index, rectangle2d const *viewport_bounds);
void render_ui_widgets_postgame(short local_player_index, rectangle2d *viewport_bounds);

struct widget_instance *ui_widget_load_by_name_or_tag(char *name, long tag_index, struct widget_instance *parent, short controller_index, long topmost_tag_index, long focused_child_parent_tag_index, short focused_child_index);
void ui_widget_delete(struct widget_instance *widget);
void ui_widgets_close_all(void);
short widget_instance_count_children(struct widget_instance const *widget);
struct widget_instance *widget_instance_get_nth_child(struct widget_instance *widget, int child_index);
struct widget_instance *widget_instance_get_topmost_parent(struct widget_instance *widget);
int widget_instance_get_child_index_from_parent(struct widget_instance *widget);
void widget_instance_set_visibility_recursive(struct widget_instance *widget, boolean visible);
boolean ui_widgets_active(void);
boolean ui_widgets_active_for_local_player(short local_player_index);

boolean widget_event_function_list_widget_goto_next_item(struct widget_instance *widget, struct event_record *event, boolean *processed);
boolean widget_event_function_list_widget_goto_previous_item(struct widget_instance *widget, struct event_record *event, boolean *processed);

void main_screen_shell_load(void);
void main_screen_shell_begin_fade(unsigned long duration);
void ui_play_audio_feedback_sound(short sound);
void display_error(short error_index, short local_player_index, boolean modal, boolean pause_game_time);
void display_error_when_main_menu_loaded(short error_index);
boolean main_menu_is_active(void);
void display_error_deferred(short error_index, short local_player_index, boolean modal, boolean pause_game_time);
boolean filesystem_check_thread_is_active(void);
void display_error_abort_to_dashboard_deferred(short error_index, boolean modal);
void display_error_damaged_media(void);
void display_scenario_help(short help_index);
boolean main_menu_screen_is_active(void);
void ui_start_main_menu_music(void);
void ui_stop_main_menu_music(void);
boolean ui_main_menu_music_active(void);

void display_errors_deferred_until_cinematic_stop(void);

struct bitmap_data;
struct rasterizer_dynamic_screen_geometry_parameters;

void draw_bitmap_in_rect(struct bitmap_data *bitmap, rectangle2d *rect, rectangle2d *bitmap_rect, rectangle2d *clip_rect, unsigned long color, struct rasterizer_dynamic_screen_geometry_parameters *multitexture_params, boolean no_plasma);
#ifdef DEBUG
void *ui_widget_realloc(void *pointer, word size, char const *file, long line);
#else
void *ui_widget_realloc(void *pointer, word size);
#define ui_widget_realloc(pointer, size, file, line) (ui_widget_realloc)(pointer, size)
#endif
void widget_free(void *pointer);
void ui_widgets_pop_stack(short local_player_index);
void ui_widget_load_progress_widget(void);

short remap_sticks_for_local_player(short icon_index, short local_player_index);
void draw_string_and_hack_in_icons(rectangle2d *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, unsigned short const *string, boolean unknown);

void ui_widgets_close_all_for_local_player(short local_player_index);
void ui_widgets_delete_history(void);
void ui_widgets_inhibit_processing(boolean inhibit);
void ui_widgets_disable_pause_game(long duration_ticks);
void main_menu_active(boolean active);
void ui_set_next_level(short level);
void network_game_reset_to_pregame_ui(void);
unsigned long modulate_pixel32_by_real_alpha(unsigned long argb, real alpha);
void set_ui_plasma_effect_color(real alpha, real red, real green, real blue);
real_rgb_color get_ui_rgb_white(void);
real_argb_color get_ui_argb_white(void);

/* ---------- globals */

extern short dashboard_abort_error;

extern short local_player_index_for_draw_string_and_hack_in_icons;
extern real_argb_color ui_plasma_effect_color;

#endif
