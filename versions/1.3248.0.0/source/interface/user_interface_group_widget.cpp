#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_group_widget.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_group_widget.cpp"

/* ---------- public code */

c_group_widget::c_group_widget(e_widget_type widget_type, short controller_mask) :
	c_user_interface_widget(widget_type, controller_mask)
{
}

c_bitmap_widget *c_group_widget::add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference)
{
	match_assert(THIS_FILE, 111, reference!=NULL);
	c_bitmap_widget *widget = UI_NEW(THIS_FILE, 112) c_bitmap_widget(reference);
	if (widget != NULL)
	{
		widget->set_allocated(true);
		add_child_widget(widget);
	}
	else
	{
		error(_error_silent, "add_bitmap_block_from_tag_block_reference failed a memory allocation!");
	}

	return widget;
}

c_text_widget *c_group_widget::add_text_block_from_tag_block_reference(short tag_block_index, s_text_block_reference *reference)
{
	match_assert(THIS_FILE, 131, reference!=NULL);
	c_text_widget *widget;
	if (TEST_FLAG(reference->flags, _text_block_small_text_bit))
	{
		widget = UI_NEW(THIS_FILE, 136) c_small_text_widget(get_first_responding_controller());
	}
	else
	{
		widget = UI_NEW(THIS_FILE, 140) c_normal_text_widget(get_first_responding_controller());
	}

	if (widget != NULL)
	{
		widget->set_allocated(true);
		add_child_widget(widget);
		widget->setup_from_tag_block(tag_block_index, reference);
		widget->set_string(L"");
	}
	else
	{
		error(_error_silent, "add_text_block_from_tag_block_reference failed a memory allocation!");
	}

	return widget;
}

c_hud_widget *c_group_widget::add_hud_block_from_tag_block_reference(s_hud_block_reference *reference)
{
	match_assert(THIS_FILE, 163, reference!=NULL);
	c_hud_widget *widget = UI_NEW(THIS_FILE, 164) c_hud_widget(reference);
	if (widget != NULL)
	{
		widget->set_allocated(true);
		add_child_widget(widget);
	}
	else
	{
		error(_error_silent, "add_hud_block_from_tag_block_reference failed a memory allocation!");
	}

	return widget;
}

c_player_widget *c_group_widget::add_player_block_from_tag_block_reference(point2d const *bottom_left, long player_index, s_player_block_reference *reference)
{
	match_assert(THIS_FILE, 184, reference!=NULL);
	c_player_widget *widget = UI_NEW(THIS_FILE, 185) c_player_widget(player_index, reference);
	if (widget != NULL)
	{
		widget->set_allocated(true);
		add_child_widget(widget);
		widget->setup(bottom_left);
	}
	else
	{
		error(_error_silent, "add_player_block_from_tag_block_reference failed a memory allocation!");
	}

	return widget;
}
