#ifndef __HS_H__
#define __HS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data.h"

/* ---------- constants */

enum
{
	HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES = 1024,

	MAXIMUM_NUMBER_OF_HS_THREADS = 256,
	MAXIMUM_NUMBER_OF_HS_GLOBALS = 1024,
	HS_THREAD_STACK_SIZE = 512,

	HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT = 15
};

enum
{
	_hs_unparsed = 0,
	_hs_special_form,
	_hs_function_name,
	_hs_passthrough,

	FIRST_HS_TYPE,
	_hs_type_void = FIRST_HS_TYPE,
	_hs_type_boolean,
	_hs_type_real,
	_hs_type_short_integer,
	_hs_type_long_integer,
	_hs_type_string,
	_hs_type_script,
	_hs_type_trigger_volume,
	_hs_type_cutscene_flag,
	_hs_type_cutscene_camera_point,
	_hs_type_cutscene_title,
	_hs_type_cutscene_recording,
	_hs_type_device_group,
	_hs_type_ai,
	_hs_type_ai_command_list,
	_hs_type_starting_profile,
	_hs_type_conversation,
	_hs_type_navpoint,
	_hs_type_hud_message,
	_hs_type_object_list,

	FIRST_HS_TAG_REFERENCE_TYPE,
	_hs_type_sound = FIRST_HS_TAG_REFERENCE_TYPE,
	_hs_type_effect,
	_hs_type_damage,
	_hs_type_looping_sound,
	_hs_type_animation_graph,
	_hs_type_actor_variant,
	_hs_type_damage_effect,
	_hs_type_object_definition,
	NOT_LAST_HS_TAG_REFERENCE_TYPE,
	NUMBER_OF_HS_TAG_REFERENCE_TYPES = NOT_LAST_HS_TAG_REFERENCE_TYPE - FIRST_HS_TAG_REFERENCE_TYPE,
	LAST_HS_TAG_REFERENCE_TYPE = NOT_LAST_HS_TAG_REFERENCE_TYPE - 1,

	FIRST_HS_ENUM_TYPE = NOT_LAST_HS_TAG_REFERENCE_TYPE,
	_hs_type_enum_game_difficulty = FIRST_HS_ENUM_TYPE,
	_hs_type_enum_team,
	_hs_type_enum_ai_default_state,
	_hs_type_enum_actor_type,
	_hs_type_enum_hud_corner,
	NOT_LAST_HS_ENUM_TYPE,
	NUMBER_OF_HS_ENUM_TYPES = NOT_LAST_HS_ENUM_TYPE - FIRST_HS_ENUM_TYPE,
	LAST_HS_ENUM_TYPE = NOT_LAST_HS_ENUM_TYPE - 1,

	FIRST_HS_OBJECT_TYPE = NOT_LAST_HS_ENUM_TYPE,
	_hs_type_object = FIRST_HS_OBJECT_TYPE,
	_hs_type_unit,
	_hs_type_vehicle,
	_hs_type_weapon,
	_hs_type_device,
	_hs_type_scenery,
	FIRST_HS_OBJECT_NAME_TYPE,
	NUMBER_OF_HS_OBJECT_TYPES = FIRST_HS_OBJECT_NAME_TYPE - FIRST_HS_OBJECT_TYPE,
	LAST_HS_OBJECT_TYPE = FIRST_HS_OBJECT_NAME_TYPE - 1,

	_hs_type_object_name = FIRST_HS_OBJECT_NAME_TYPE,
	_hs_type_unit_name,
	_hs_type_vehicle_name,
	_hs_type_weapon_name,
	_hs_type_device_name,
	_hs_type_scenery_name,

	NUMBER_OF_HS_NODE_TYPES,
	LAST_HS_OBJECT_NAME_TYPE = NUMBER_OF_HS_NODE_TYPES - 1
};

enum
{
	_hs_script_startup = 0,
	_hs_script_dormant,
	_hs_script_continuous,
	_hs_script_static,
	_hs_script_stub,
	NUMBER_OF_HS_SCRIPT_TYPES
};

enum
{
	_hs_syntax_node_primitive_bit = 0,
	_hs_syntax_node_script_bit,
	_hs_syntax_node_variable_bit,
	_hs_syntax_node_permanent_bit,
	NUMBER_OF_HS_SYNTAX_NODE_FLAGS
};

enum
{
	_hs_token_type_form = 0,
	_hs_token_type_script_type,
	_hs_token_type_type,
	_hs_token_type_function,
	_hs_token_type_script,
	_hs_token_type_variable,
	_hs_token_type_ai,
	_hs_token_type_ai_command_list,
	_hs_token_type_starting_profile,
	_hs_token_type_conversation,
	_hs_token_type_object,
	_hs_token_type_trigger_volume,
	_hs_token_type_cutscene_flag,
	_hs_token_type_cutscene_camera_point,
	_hs_token_type_cutscene_title,
	_hs_token_type_cutscene_recording,
	_hs_token_type_navpoint,
	_hs_token_type_hud_message,
	NUMBER_OF_HS_TOKEN_TYPES
};

enum
{
	_hs_thread_type_script = 0,
	_hs_thread_type_global_initialize,
	_hs_thread_type_runtime_evaluate,
	NUMBER_OF_HS_THREAD_TYPES
};

enum
{
	_hs_thread_in_function_call_bit = 0,
	_hs_thread_latent_sleep_bit,
	NUMBER_OF_HS_THREAD_FLAGS
};

/* special values of hs_thread.sleep_until */
enum
{
	HS_SLEEP_FINISHED = NONE,
	HS_SLEEP_INDEFINITE = -2
};

/* ---------- macros */

#define hs_type_valid(type) ((type) >= FIRST_HS_TYPE && (type) < NUMBER_OF_HS_NODE_TYPES)
#define HS_TYPE_IS_NUMBER(type) ((type) >= _hs_type_real && (type) <= _hs_type_long_integer)
#define HS_TYPE_IS_TAG_REFERENCE(type) ((type) >= FIRST_HS_TAG_REFERENCE_TYPE && (type) <= LAST_HS_TAG_REFERENCE_TYPE)
#define HS_TYPE_IS_ENUM(type) ((type) >= FIRST_HS_ENUM_TYPE && (type) <= LAST_HS_ENUM_TYPE)
#define HS_TYPE_IS_OBJECT(type) ((type) >= FIRST_HS_OBJECT_TYPE && (type) <= LAST_HS_OBJECT_TYPE)
#define HS_TYPE_IS_OBJECT_NAME(type) ((type) >= FIRST_HS_OBJECT_NAME_TYPE && (type) <= LAST_HS_OBJECT_NAME_TYPE)

#define HS_GLOBAL_INDEX(designator) ((designator) & MASK(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))

/* ---------- types */

struct hs_syntax_node
{
	short identifier;
	union
	{
		short script_index;
		short function_index;
		short constant_type;
	};
	short type;
	word flags;
	long next_node_index;
	long source_offset;
	unsigned long data;
};

struct hs_function_definition
{
	short return_type;
	char const *name;
	boolean (*parse)(short function_index, long expression_index);
	void (*evaluate)(short function_index, long thread_index, boolean initialize);
	char const *documentation;
	char const *parameters;
	short formal_parameter_count;
	short formal_parameters[];
};

struct hs_enum_definition
{
	short count;
	char const **identifiers;
};

struct hs_global_internal
{
	char name[32];
	short type;
	word pad;
	long pad2;
	long initialization_expression_index;
	long unused[12];
};

struct hs_global_external
{
	char const *name;
	short type;
	void *pointer;
};

struct hs_global_runtime
{
	short identifier;
	word pad;
	long value;
};

struct hs_stack_frame
{
	struct hs_stack_frame *parent;
	long expression_index;
	long *child_result;
	short size;
	byte data[];
};

struct hs_thread
{
	short identifier;
	byte type;
	byte flags;
	long script_index;
	long sleep_until;
	long latent_sleep_until;
	struct hs_stack_frame *stack;
	long result;
	byte stack_data[HS_THREAD_STACK_SIZE];
};

/* ---------- prototypes */

boolean hs_compile_and_evaluate(char const *expression);
short hs_tokens_enumerate(char const *substring, long type_flags, char const **results, short maximum_count);
short hs_find_script_by_name(char const *name);
short hs_find_tag_reference_by_index(long tag_index);
boolean hs_evaluate_by_name(char const *script_name);
boolean hs_scenario_postprocess(boolean hack);
void hs_initialize(void);
void hs_dispose(void);
void hs_initialize_for_new_map(void);
void hs_dispose_from_old_map(void);
void hs_update(void);
void hs_recompile(void);
void hs_hack(void);
void hs_node_gc(void);
short hs_global_get_type(short designator);
char const *hs_global_get_name(short designator);
short hs_find_global_by_name(char const *name);
short hs_find_function_by_name(char const *name);
void hs_help(char const *function_name);
void hs_doc(void);

/* ---------- globals */

extern struct data_array *hs_syntax_data;
extern char *hs_type_names[NUMBER_OF_HS_NODE_TYPES];
extern char *hs_script_type_names[NUMBER_OF_HS_SCRIPT_TYPES];
extern short const hs_type_sizes[NUMBER_OF_HS_NODE_TYPES];
extern short const hs_object_type_masks[NUMBER_OF_HS_OBJECT_TYPES];
extern tag const hs_tag_reference_type_group_tags[NUMBER_OF_HS_TAG_REFERENCE_TYPES];
extern struct hs_enum_definition const hs_enum_table[NUMBER_OF_HS_ENUM_TYPES];
extern struct hs_function_definition const *hs_function_table[];
extern long const hs_function_table_count;
extern struct hs_global_external *hs_external_globals[];

/* ---------- inline code */

#ifdef DEBUG
struct hs_function_definition const *hs_function_get(short function_index);
struct hs_global_external *hs_global_external_get(short global_index);
#else
#define hs_function_get(function_index) ((struct hs_function_definition const *)hs_function_table[function_index])
#define hs_global_external_get(global_index) (hs_external_globals[global_index])
#endif
extern short const hs_external_global_count;
extern struct hs_global_external *hs_external_globals[];
extern boolean const _hs_type_boolean_default;
extern real const _hs_type_real_default;
extern short const _hs_type_short_integer_default;
extern long const _hs_type_long_integer_default;
extern char const *_hs_type_string_default;
extern short const _hs_type_script_default;
extern short const _hs_type_trigger_volume_default;
extern short const _hs_type_cutscene_flag_default;
extern short const _hs_type_cutscene_camera_point_default;
extern short const _hs_type_cutscene_title_default;
extern short const _hs_type_cutscene_recording_default;
extern short const _hs_type_device_group_default;
extern long const _hs_type_ai_default;
extern short const _hs_type_ai_command_list_default;
extern short const _hs_type_starting_profile_default;
extern short const _hs_type_conversation_default;
extern short const _hs_type_navpoint_default;
extern short const _hs_type_hud_message_default;
extern long const _hs_type_object_list_default;
extern long const _hs_type_sound_default;
extern long const _hs_type_effect_default;
extern long const _hs_type_damage_default;
extern long const _hs_type_looping_sound_default;
extern long const _hs_type_animation_graph_default;
extern long const _hs_type_actor_variant_default;
extern long const _hs_type_damage_effect_default;
extern long const _hs_type_object_definition_default;
extern short const _hs_type_enum_game_difficulty_default;
extern short const _hs_type_enum_team_default;
extern short const _hs_type_enum_ai_default_state_default;
extern short const _hs_type_enum_actor_type_default;
extern short const _hs_type_enum_hud_corner_default;
extern long const _hs_type_object_default;
extern long const _hs_type_unit_default;
extern long const _hs_type_vehicle_default;
extern long const _hs_type_weapon_default;
extern long const _hs_type_device_default;
extern long const _hs_type_scenery_default;
extern short const _hs_type_object_name_default;

#endif
