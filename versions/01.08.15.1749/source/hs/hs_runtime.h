#ifndef __HS_RUNTIME_H__
#define __HS_RUNTIME_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"
#include "scenario/scenario.h"

/* ---------- types */

struct hs_debug_data_definition
{
	unsigned long activated_trigger_volumes[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO)];
};

/* ---------- globals */

extern boolean debug_scripting;
extern boolean debug_trigger_volumes;
extern struct hs_debug_data_definition hs_debug_data;
extern struct data_array *hs_thread_data;

/* ---------- prototypes */

void render_debug_scripting(void);
void render_debug_trigger_volumes(void);
long hs_runtime_evaluate(long expression_index);
boolean hs_wake_by_name(char const *script_name);
void hs_runtime_initialize(void);
void hs_runtime_initialize_for_new_map(void);
void hs_runtime_dispose_from_old_map(void);
void hs_runtime_dispose(void);
void hs_runtime_update(void);
boolean hs_can_cast(short actual_type, short desired_type);
long hs_cast(long thread_index, short actual_type, short desired_type, long value);
void hs_return(long thread_index, long value);
void hs_evaluate_begin(short function_index, long thread_index, boolean initialize);
void hs_evaluate_begin_random(short function_index, long thread_index, boolean initialize);
void hs_evaluate_if(short function_index, long thread_index, boolean initialize);
void hs_evaluate_set(short function_index, long thread_index, boolean initialize);
void hs_evaluate_logical(short function_index, long thread_index, boolean initialize);
void hs_evaluate_arithmetic(short function_index, long thread_index, boolean initialize);
void hs_evaluate_equality(short function_index, long thread_index, boolean initialize);
void hs_evaluate_inequality(short function_index, long thread_index, boolean initialize);
void hs_evaluate_sleep(short function_index, long thread_index, boolean initialize);
void hs_evaluate_sleep_until(short function_index, long thread_index, boolean initialize);
void hs_evaluate_wake(short function_index, long thread_index, boolean initialize);
void hs_evaluate_inspect(short function_index, long thread_index, boolean initialize);
void hs_evaluate_object_cast_up(short function_index, long thread_index, boolean initialize);
void hs_evaluate_debug_string(short function_index, long thread_index, boolean initialize);
long *hs_macro_function_evaluate(short function_index, long thread_index, boolean initialize);
char const *hs_runtime_get_executing_thread_name(void);

#endif
