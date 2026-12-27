#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "effects/effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#endif
#include "render/render.h"
#include "render/render_submit.h"
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

/* ---------- constants */

/* How one particle shows its sprite. */
enum
{
	_particle_flip_u_bit = 0,
	_particle_flip_v_bit
};

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_definitions.cpp"

/* ---------- types */

struct s_particle_render_context
{
	c_particle_definition const *definition;
	bitmap_group const *bitmap_group;
	bitmap_group_sequence const *bitmap_sequence;
	real aspect_ratio;
};

/* ---------- globals */

#ifdef _XBOX
static shader_extern_info g_particle_extern_info;
#endif

/* ---------- public code */

void c_particle_sprite_definition_interface::set_tag_index(
	long tag_index)
{
	c_particle_definition_interface::set_tag_index(tag_index);
	m_definition = c_particle_definition::get(tag_index);
}
