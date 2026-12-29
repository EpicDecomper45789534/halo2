#ifndef __TERMINAL_H__
#define __TERMINAL_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "dialogs/edit_text.h"
#include "input/input.h"
#include "math/color_math.h"

/* ---------- constants */

enum
{
	k_terminal_gets_maximum_keys = 32,
	k_terminal_gets_prompt_size = 32,
	k_terminal_gets_result_size = 256
};

/* ---------- types */

struct terminal_gets_state
{
	short key_count;
	struct key_stroke keys[k_terminal_gets_maximum_keys];
	real_argb_color color;
	char prompt[k_terminal_gets_prompt_size];
	char result[k_terminal_gets_result_size];
	struct edit_text edit;
};

/* ---------- prototypes */

void terminal_initialize(void);
void terminal_dispose(void);
void terminal_initialize(void);
void terminal_dispose(void);
void terminal_draw(void);
void terminal_clear(void);
boolean terminal_gets_active(void);
boolean terminal_gets_begin(struct terminal_gets_state *state);
void terminal_gets_end(struct terminal_gets_state *state);
void terminal_draw(void);
boolean terminal_update(void);
void terminal_printf(real_argb_color const *color, char const *format, ...);

/* ---------- globals */

extern boolean terminal_render_enable;

#endif
