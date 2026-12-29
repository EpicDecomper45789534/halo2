#ifndef __RASTERIZER_FRAME_STATISTICS_H__
#define __RASTERIZER_FRAME_STATISTICS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct rasterizer_frame_statistics
{
	real frames_per_second;
	short frame_count;
	word pad6;
	real average_frames_per_second;
	real minimum_frames_per_second;
	real maximum_frames_per_second;
	long unknown_14[4];
	long unknown_24;
	long unknown_28;
	long unknown_2C;
	long unknown_30;
	long unknown_34;
	long unknown_38;
	long unknown_3C;
	long unknown_40;
	long unknown_44;
	long unknown_48;
	long unknown_4C;
	long unknown_50;
	long unknown_54;
	long unknown_58;
	long unknown_5C;
	long unknown_60;
	long unknown_64;
	long unknown_68;
	long unknown_6C;
	long unknown_70;
	long unknown_74;
	long unknown_78;
	long unknown_7C;
	long unknown_80;
	long unknown_84;
	long unknown_88;
	long unknown_8C;
	long unknown_90;
	long unknown_94;
	long unknown_98;
	long unknown_9C;
	long unknown_A0;
	long unknown_A4;
	long unknown_A8;
	long unknown_AC;
	long unknown_B0;
	long unknown_B4;
	long unknown_B8;
	long unknown_BC;
	long unknown_C0;
	long unknown_C4;
	long unknown_C8;
	long unknown_CC;
	long unknown_D0;
	long unknown_D4;
	long unknown_D8;
	long unknown_DC;
	long unknown_E0;
	long unknown_E4;
	long unknown_E8;
	long unknown_EC;
	long unknown_F0;
	long unknown_F4;
	long unknown_F8;
	long unknown_FC;
	long unknown_100;
	long dynamic_unlit_group_count;
	long dynamic_unlit_triangle_count;
	long dynamic_unlit_maximum_triangle_count;
	long dynamic_unlit_vertex_count;
	byte unknown_114[0x1C];
	long dynamic_vertex_count;
	long dynamic_vertex_buffer_count;
	long dynamic_triangle_count;
	long dynamic_triangle_buffer_count;
	long debug_primitive_count;
	byte unknown_144[0x4];
	long light_count;
	long lens_flare_count;
	long unknown_150;
	long unknown_154;
	long unknown_158;
	long unknown_15C;
	long unknown_160;
	long unknown_164;
	long unknown_168;
	byte unknown_16C[0x4];
};

/* ---------- globals */

extern struct rasterizer_frame_statistics rasterizer_frame_statistics;

/* ---------- prototypes */

boolean rasterizer_frame_statistics_initialize(void);
void rasterizer_frame_statistics_dispose(void);
void rasterizer_frame_statistics_begin(void);
void rasterizer_frame_statistics_end(void);
void rasterizer_frame_statistics_get_fps(struct rasterizer_frame_statistics *statistics);
void rasterizer_frame_statistics_draw(void);
long rasterizer_frame_statistics_count_dynamic_vertices(long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count);
long rasterizer_frame_statistics_count_static_vertices(struct triangle_buffer const *triangle_buffer, struct vertex_buffer const *vertex_buffer);

#endif
