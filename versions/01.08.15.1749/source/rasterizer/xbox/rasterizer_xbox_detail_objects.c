/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/errors.h"
#include "main/main.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "scenario/scenario.h"
#include "structures/detail_object_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_detail_objects.c"

#define RASTERIZER_DYNAMIC_BUFFER_USAGE (D3DUSAGE_DYNAMIC|D3DUSAGE_WRITEONLY)
#define RASTERIZER_DYNAMIC_BUFFER_POOL 0

enum
{
	RASTERIZER_MAXIMUM_DETAIL_OBJECTS_PER_FRAME = 4096,
	NUMBER_OF_VERTICES_PER_QUADRILATERAL = 4
};

enum
{
	VSH_CONSTANTS__DETAILOBJ_OFFSET = -81,
	VSH_CONSTANTS__DETAILOBJ_COUNT = 6,
	VSH_CONSTANTS__DETAILOBJ_TYPEDATA_OFFSET = -75,
	VSH_CONSTANTS__DETAILOBJ_FRAMEDATA_OFFSET = -36
};

/* ---------- structures */

struct detail_object_vertex
{
	byte position[3];
	byte color[3];
	word data;
};

/* ---------- prototypes */

static void detail_object_build_vertices(struct detail_object_collection_definition *definition, struct detail_object const *detail_objects,
	struct detail_object_vertex *vertices, long detail_object_count);

/* ---------- globals */

static IDirect3DVertexBuffer8 *local_d3d_vertex_buffer= NULL;

/* ---------- public code */

boolean rasterizer_detail_objects_initialize(
	void)
{
	boolean success= TRUE;

	match_assert(THIS_FILE, 98, global_d3d_device);

	RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVertexBuffer(global_d3d_device, RASTERIZER_MAXIMUM_DETAIL_OBJECTS_PER_FRAME*NUMBER_OF_VERTICES_PER_QUADRILATERAL*sizeof(struct detail_object_vertex), RASTERIZER_DYNAMIC_BUFFER_USAGE, 0, RASTERIZER_DYNAMIC_BUFFER_POOL, &local_d3d_vertex_buffer));

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_detail_objects_initialize failed");
	}

	return success;
}

void _rasterizer_detail_objects_end(
	void)
{
	rasterizer_profile_end(21);
}

void rasterizer_detail_objects_dispose(
	void)
{
	match_assert(THIS_FILE, 119, local_d3d_vertex_buffer);
	match_assert(THIS_FILE, 120, global_d3d_device);

	if (local_d3d_vertex_buffer)
	{
		IDirect3DVertexBuffer8_Release(local_d3d_vertex_buffer);
		local_d3d_vertex_buffer= NULL;
	}
}

void _rasterizer_detail_objects_begin(
	void)
{
	rasterizer_profile_begin(21);

	if (rasterizer_debug_options.draw_detail_objects && (short)main_get_window_count()<=1)
	{
		match_assert(THIS_FILE, 136, local_d3d_vertex_buffer);
		match_assert(THIS_FILE, 137, global_d3d_device);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

		{
			real vsh_constants__detailobj[VSH_CONSTANTS__DETAILOBJ_COUNT][4]=
			{
				{ 1.0f/256.0f, 16.0f, 541.0f, 659.0f },
				{ 8.0f, 8.0f, 8.0f, 0.0f },
				{ 1.0f, 1.0f, 0.5f, 0.0f },
				{ 0.0f, 1.0f, -0.5f, 0.0f },
				{ 0.0f, 0.0f, -0.5f, 1.0f },
				{ 1.0f, 0.0f, 0.5f, 1.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__DETAILOBJ_OFFSET, vsh_constants__detailobj, VSH_CONSTANTS__DETAILOBJ_COUNT);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, local_d3d_vertex_buffer, sizeof(struct detail_object_vertex));
	}
}

void _rasterizer_detail_objects_rebuild_vertices(
	struct detail_object_view_data const *detail_object_view_data)
{
	if (rasterizer_debug_options.draw_detail_objects && (short)main_get_window_count()<=1)
	{
		struct scenario *scenario= global_scenario_get();
		struct detail_object_vertex *vertices= NULL;

		match_assert(THIS_FILE, 215, detail_object_view_data);
		match_assert(THIS_FILE, 216, local_d3d_vertex_buffer);
		match_assert(THIS_FILE, 217, global_d3d_device);

		rasterizer_profile_lock_begin(3);
		IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, 0, RASTERIZER_MAXIMUM_DETAIL_OBJECTS_PER_FRAME*NUMBER_OF_VERTICES_PER_QUADRILATERAL*sizeof(struct detail_object_vertex), (BYTE **)&vertices, 0);
		rasterizer_profile_lock_end();

		if (vertices)
		{
			struct structure_detail_object_data *detail_object_data= global_structure_bsp_get()->detail_object_data.count ?
				TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->detail_object_data, 0, struct structure_detail_object_data) : NULL;
			struct detail_object *detail_objects= TAG_BLOCK_GET_ELEMENT(&detail_object_data->detail_objects, 0, struct detail_object);
			long detail_object_count= 0;
			long vertex_count= 0;
			boolean overflow= FALSE;
			short layer_index;

			for (layer_index= 0; layer_index<detail_object_view_data->layer_count; layer_index++)
			{
				struct detail_object_layer_data *layer= &detail_object_view_data->layers[layer_index];
				struct scenario_detail_object_collection_palette_entry *entry= TAG_BLOCK_GET_ELEMENT(&scenario->detail_object_collection_palette, layer->collection_definition_index, struct scenario_detail_object_collection_palette_entry);
				struct detail_object_collection_definition *definition= (struct detail_object_collection_definition *)tag_get(DETAIL_OBJECT_COLLECTION_DEFINITION_TAG, entry->reference.index);
				short cell_index;

				for (cell_index= 0; cell_index<layer->cell_count; cell_index++)
				{
					struct detail_object_cell_data *cell= &layer->cells[cell_index];
					long count= MIN(cell->detail_object_count, RASTERIZER_MAXIMUM_DETAIL_OBJECTS_PER_FRAME - detail_object_count);

					detail_object_build_vertices(definition, &detail_objects[cell->first_detail_object_index], &vertices[vertex_count], count);
					cell->internal__first_vertex_index= vertex_count;
					vertex_count+= cell->detail_object_count*NUMBER_OF_VERTICES_PER_QUADRILATERAL;

					if (cell->detail_object_count>count)
					{
						cell->detail_object_count= count;

						if (!overflow)
						{
							overflow= TRUE;
							error(_error_silent, "### ERROR too many detail object submitted for frame (max=#%d)", RASTERIZER_MAXIMUM_DETAIL_OBJECTS_PER_FRAME);
						}
					}

					detail_object_count+= count;
				}
			}

			IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer);
		}
	}
}

void _rasterizer_detail_objects_draw(
	struct detail_object_view_data const *detail_object_view_data)
{
	boolean success= TRUE;

	if (rasterizer_debug_options.draw_detail_objects && (short)main_get_window_count()<=1)
	{
		struct scenario *scenario= global_scenario_get();
		short layer_index;

		match_assert(THIS_FILE, 304, detail_object_view_data);
		match_assert(THIS_FILE, 305, global_d3d_device);

		for (layer_index= 0; layer_index<detail_object_view_data->layer_count; layer_index++)
		{
			struct detail_object_layer_data *layer= &detail_object_view_data->layers[layer_index];
			struct scenario_detail_object_collection_palette_entry *entry= TAG_BLOCK_GET_ELEMENT(&scenario->detail_object_collection_palette, layer->collection_definition_index, struct scenario_detail_object_collection_palette_entry);
			struct detail_object_collection_definition *collection_definition= (struct detail_object_collection_definition *)tag_get(DETAIL_OBJECT_COLLECTION_DEFINITION_TAG, entry->reference.index);
			struct bitmap_group *bitmap= bitmap_group_get(collection_definition->map.index);
			short frame_count;
			short type_index;
			short sequence_index;
			short cell_index;
			real vsh_constants__detailobj_typedata[MAXIMUM_DETAIL_OBJECT_TYPES_PER_COLLECTION][4];
			real vsh_constants__detailobj_framedata[MAXIMUM_DETAIL_OBJECT_FRAMES_PER_COLLECTION][4];

			rasterizer_set_texture(0, 0, 1, collection_definition->map.index, 0);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

			if (collection_definition->collection_type!=NONE)
			{
				rasterizer_set_vertex_shader_permutation(3, _rasterizer_vertex_type_detail_object, collection_definition->collection_type);
			}

			frame_count= 0;

			for (type_index= 0; type_index<collection_definition->type_definitions.count; type_index++)
			{
				struct detail_object_type_definition *type= TAG_BLOCK_GET_ELEMENT(&collection_definition->type_definitions, type_index, struct detail_object_type_definition);
				struct bitmap_group_sequence *sequence= TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, type->sequence_index, struct bitmap_group_sequence);
				struct bitmap_data *bitmap_data= TAG_BLOCK_GET_ELEMENT(&bitmap->bitmaps, sequence->first_bitmap_index, struct bitmap_data);
				real fade_scale= type->far_fade_distance - type->near_fade_distance;
				real size= type->size_min;
				real *typedata;

				if (fade_scale>0.0f)
				{
					fade_scale= 1.0f/fade_scale;
				}

				typedata= vsh_constants__detailobj_typedata[type_index];
				typedata[0]= fade_scale*type->far_fade_distance;
				typedata[1]= -fade_scale;
				typedata[2]= (real)bitmap_data->width*size;
				typedata[3]= (real)bitmap_data->height*size;
			}

			for (sequence_index= 0; sequence_index<bitmap->sequences.count; sequence_index++)
			{
				struct bitmap_group_sequence *sequence= TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, sequence_index, struct bitmap_group_sequence);
				short sprite_index;

				for (sprite_index= 0; sprite_index<sequence->sprites.count; sprite_index++)
				{
					struct bitmap_group_sprite *sprite= TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, struct bitmap_group_sprite);
					struct bitmap_data *bitmap_data= TAG_BLOCK_GET_ELEMENT(&bitmap->bitmaps, sprite->bitmap_index, struct bitmap_data);
					real *frame= vsh_constants__detailobj_framedata[frame_count++];

					frame[0]= sprite->bounds.x0;
					frame[1]= sprite->bounds.y0;
					frame[2]= sprite->bounds.x1 - sprite->bounds.x0;
					frame[3]= sprite->bounds.y1 - sprite->bounds.y0;
				}
			}

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__DETAILOBJ_TYPEDATA_OFFSET, vsh_constants__detailobj_typedata, collection_definition->type_definitions.count));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__DETAILOBJ_FRAMEDATA_OFFSET, vsh_constants__detailobj_framedata, frame_count));

			for (cell_index= 0; cell_index<layer->cell_count; cell_index++)
			{
				struct detail_object_cell_data *cell= &layer->cells[cell_index];

				match_assert(THIS_FILE, 392, cell->z_reference_vector);

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData4f(global_d3d_device, 2, (real)(cell->cell_x*DETAIL_OBJECT_CELL_SIZE), (real)(cell->cell_y*DETAIL_OBJECT_CELL_SIZE), (cell->cell_z*(real)DETAIL_OBJECT_CELL_SIZE), 1.0f));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData4f(global_d3d_device, 3, cell->z_reference_vector->i, cell->z_reference_vector->j, cell->z_reference_vector->k, cell->z_reference_vector->l));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_DrawVertices(global_d3d_device, D3DPT_QUADLIST, cell->internal__first_vertex_index, cell->detail_object_count*NUMBER_OF_VERTICES_PER_QUADRILATERAL));
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_detail_objects_draw failed");
	}
}

/* ---------- private code */

static void detail_object_build_vertices(
	struct detail_object_collection_definition *definition,
	struct detail_object const *detail_objects,
	struct detail_object_vertex *vertices,
	long detail_object_count)
{
	long detail_object_index;

	for (detail_object_index= 0; detail_object_index<detail_object_count; detail_object_index++)
	{
		struct detail_object const *detail_object= &detail_objects[detail_object_index];
		struct detail_object_vertex vertex;
		struct detail_object_type_definition *type;
		short type_index;
		word color;

		vertex.position[0]= detail_object->position[0];
		vertex.position[1]= detail_object->position[1];
		vertex.position[2]= detail_object->position[2];

		color= detail_object->color;
		vertex.color[0]= (byte)(((color>>8)&0xF8) | ((color>>13)&7));
		vertex.color[1]= (byte)(((color>>3)&0xFC) | ((color>>9)&3));
		vertex.color[2]= (byte)((color<<3) | ((color>>2)&7));

		type_index= (detail_object->data>>4)%definition->type_definitions.count;
		type= TAG_BLOCK_GET_ELEMENT(&definition->type_definitions, type_index, struct detail_object_type_definition);
		vertex.data= (word)(((((detail_object->data&0xF)%type->frame_count) + type->first_frame_index)<<8) | (type_index<<4));

		*vertices++= vertex;
		vertex.data++;
		*vertices++= vertex;
		vertex.data++;
		*vertices++= vertex;
		vertex.data++;
		*vertices++= vertex;
	}
}
