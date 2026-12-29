#ifndef __HS_COMPILE_H__
#define __HS_COMPILE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void hs_compile_initialize(boolean permanent);
void hs_compile_dispose(void);
long hs_compile_expression(long source_size, char const *source_data, char const **error_message_pointer, char const **error_source_pointer);
void hs_compile(long source_file_size, char const *source_file_data, char const **error_message_pointer, char const **error_source_pointer);
boolean hs_verify_source_offset(long source_offset);
boolean hs_compile_postprocess(char const **error_message_pointer, char const **error_source_pointer);
boolean hs_parse(long expression_index, short expected_type);
boolean hs_parse_begin(short function_index, long expression_index);
boolean hs_parse_if(short function_index, long expression_index);
boolean hs_parse_cond(short function_index, long expression_index);
boolean hs_parse_set(short function_index, long expression_index);
boolean hs_parse_logical(short function_index, long expression_index);
boolean hs_parse_arithmetic(short function_index, long expression_index);
boolean hs_parse_equality(short function_index, long expression_index);
boolean hs_parse_inequality(short function_index, long expression_index);
boolean hs_parse_sleep(short function_index, long expression_index);
boolean hs_parse_sleep_until(short function_index, long expression_index);
boolean hs_parse_wake(short function_index, long expression_index);
boolean hs_parse_inspect(short function_index, long expression_index);
boolean hs_parse_object_cast_up(short function_index, long expression_index);
boolean hs_parse_debug_string(short function_index, long expression_index);
boolean hs_macro_function_parse(short function_index, long expression_index);

#endif
