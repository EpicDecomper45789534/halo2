/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_vertex_shaders_initialize.c"

/* ---------- globals */

static DWORD const decal_vertex_declaration[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(4, D3DVSDT_NORMSHORT2),
	D3DVSD_END()
};

static DWORD const detail_object_vertex_declaration[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_PBYTE3),
	D3DVSD_REG(9, D3DVSDT_PBYTE3),
	D3DVSD_REG(8, D3DVSDT_SHORT1),
	D3DVSD_END()
};

static DWORD const dynamic_unlit_vertex_declaration[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(4, D3DVSDT_FLOAT2),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static DWORD const dynamic_lit_vertex_declaration[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(4, D3DVSDT_FLOAT2),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_STREAM(1),
	D3DVSD_REG(11, D3DVSDT_PBYTE2),
	D3DVSD_END()
};

static DWORD const dynamic_screen_vertex_declaration[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT2),
	D3DVSD_REG(4, D3DVSDT_FLOAT2),
	D3DVSD_REG(9, D3DVSDT_D3DCOLOR),
	D3DVSD_END()
};

static DWORD const model_vertex_declaration[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(1, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(2, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(3, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(4, D3DVSDT_NORMSHORT2),
	D3DVSD_REG(5, D3DVSDT_PBYTE2),
	D3DVSD_REG(6, D3DVSDT_NORMSHORT1),
	D3DVSD_END()
};

static DWORD const environment_lightmap_vertex_declaration[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(1, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(2, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(3, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(4, D3DVSDT_FLOAT2),
	D3DVSD_STREAM(1),
	D3DVSD_REG(7, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(8, D3DVSDT_NORMSHORT2),
	D3DVSD_END()
};

static DWORD const environment_vertex_declaration[]=
{
	D3DVSD_STREAM(0),
	D3DVSD_REG(0, D3DVSDT_FLOAT3),
	D3DVSD_REG(1, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(2, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(3, D3DVSDT_NORMPACKED3),
	D3DVSD_REG(4, D3DVSDT_FLOAT2),
	D3DVSD_END()
};

/* ---------- public code */

boolean rasterizer_vertex_shaders_initialize(void)
{
	short vertex_shader_index;
	boolean success= TRUE;

	for (vertex_shader_index= 0; vertex_shader_index<NUMBER_OF_VERTEX_SHADERS; vertex_shader_index++)
	{
		vertex_shader_table[vertex_shader_index].declaration= NULL;
	}

	vertex_shader_table[35].declaration= dynamic_screen_vertex_declaration;
	vertex_shader_table[36].declaration= dynamic_screen_vertex_declaration;
	vertex_shader_table[0].declaration= dynamic_screen_vertex_declaration;
	vertex_shader_table[5].declaration= dynamic_unlit_vertex_declaration;
	vertex_shader_table[73].declaration= dynamic_unlit_vertex_declaration;
	vertex_shader_table[75].declaration= dynamic_unlit_vertex_declaration;
	vertex_shader_table[72].declaration= dynamic_unlit_vertex_declaration;
	vertex_shader_table[1].declaration= NULL;
	vertex_shader_table[2].declaration= NULL;
	vertex_shader_table[74].declaration= NULL;
	vertex_shader_table[11].declaration= environment_lightmap_vertex_declaration;
	vertex_shader_table[6].declaration= environment_vertex_declaration;
	vertex_shader_table[20].declaration= environment_vertex_declaration;
	vertex_shader_table[33].declaration= environment_vertex_declaration;
	vertex_shader_table[22].declaration= environment_vertex_declaration;
	vertex_shader_table[25].declaration= environment_vertex_declaration;
	vertex_shader_table[24].declaration= environment_lightmap_vertex_declaration;
	vertex_shader_table[17].declaration= environment_lightmap_vertex_declaration;
	vertex_shader_table[13].declaration= environment_vertex_declaration;
	vertex_shader_table[15].declaration= environment_vertex_declaration;
	vertex_shader_table[19].declaration= environment_lightmap_vertex_declaration;
	vertex_shader_table[18].declaration= environment_vertex_declaration;
	vertex_shader_table[8].declaration= environment_vertex_declaration;
	vertex_shader_table[10].declaration= environment_vertex_declaration;
	vertex_shader_table[12].declaration= model_vertex_declaration;
	vertex_shader_table[7].declaration= model_vertex_declaration;
	vertex_shader_table[21].declaration= model_vertex_declaration;
	vertex_shader_table[34].declaration= model_vertex_declaration;
	vertex_shader_table[23].declaration= model_vertex_declaration;
	vertex_shader_table[26].declaration= model_vertex_declaration;
	vertex_shader_table[14].declaration= model_vertex_declaration;
	vertex_shader_table[16].declaration= model_vertex_declaration;
	vertex_shader_table[9].declaration= model_vertex_declaration;
	vertex_shader_table[37].declaration= model_vertex_declaration;
	vertex_shader_table[39].declaration= model_vertex_declaration;
	vertex_shader_table[42].declaration= model_vertex_declaration;
	vertex_shader_table[41].declaration= model_vertex_declaration;
	vertex_shader_table[38].declaration= model_vertex_declaration;
	vertex_shader_table[43].declaration= model_vertex_declaration;
	vertex_shader_table[44].declaration= model_vertex_declaration;
	vertex_shader_table[40].declaration= model_vertex_declaration;
	vertex_shader_table[3].declaration= detail_object_vertex_declaration;
	vertex_shader_table[4].declaration= detail_object_vertex_declaration;
	vertex_shader_table[45].declaration= environment_vertex_declaration;
	vertex_shader_table[51].declaration= environment_vertex_declaration;
	vertex_shader_table[49].declaration= environment_vertex_declaration;
	vertex_shader_table[48].declaration= environment_vertex_declaration;
	vertex_shader_table[54].declaration= environment_vertex_declaration;
	vertex_shader_table[46].declaration= model_vertex_declaration;
	vertex_shader_table[71].declaration= model_vertex_declaration;
	vertex_shader_table[52].declaration= model_vertex_declaration;
	vertex_shader_table[50].declaration= model_vertex_declaration;
	vertex_shader_table[47].declaration= model_vertex_declaration;
	vertex_shader_table[53].declaration= model_vertex_declaration;
	vertex_shader_table[62].declaration= environment_vertex_declaration;
	vertex_shader_table[58].declaration= environment_vertex_declaration;
	vertex_shader_table[60].declaration= environment_vertex_declaration;
	vertex_shader_table[61].declaration= environment_vertex_declaration;
	vertex_shader_table[55].declaration= environment_lightmap_vertex_declaration;
	vertex_shader_table[63].declaration= model_vertex_declaration;
	vertex_shader_table[57].declaration= model_vertex_declaration;
	vertex_shader_table[59].declaration= model_vertex_declaration;
	vertex_shader_table[56].declaration= model_vertex_declaration;
	vertex_shader_table[67].declaration= environment_vertex_declaration;
	vertex_shader_table[69].declaration= environment_vertex_declaration;
	vertex_shader_table[68].declaration= model_vertex_declaration;
	vertex_shader_table[70].declaration= model_vertex_declaration;
	vertex_shader_table[64].declaration= environment_vertex_declaration;
	vertex_shader_table[65].declaration= model_vertex_declaration;
	vertex_shader_table[66].declaration= model_vertex_declaration;
	vertex_shader_table[27].declaration= environment_vertex_declaration;
	vertex_shader_table[28].declaration= environment_vertex_declaration;
	vertex_shader_table[29].declaration= environment_vertex_declaration;
	vertex_shader_table[30].declaration= environment_vertex_declaration;
	vertex_shader_table[31].declaration= environment_vertex_declaration;
	vertex_shader_table[32].declaration= environment_vertex_declaration;

	for (vertex_shader_index= 0; vertex_shader_index<NUMBER_OF_VERTEX_SHADERS; vertex_shader_index++)
	{
		match_assert(THIS_FILE, 242, vertex_shader_table[vertex_shader_index].declaration);
		match_assert(THIS_FILE, 243, vertex_shader_table[vertex_shader_index].code);
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVertexShader(global_d3d_device, (DWORD*)vertex_shader_table[vertex_shader_index].declaration, (DWORD*)vertex_shader_table[vertex_shader_index].code, (DWORD*)&vertex_shader_table[vertex_shader_index].handle, 0));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_initialize failed");
	}

	return success;
}

void rasterizer_vertex_shaders_dispose(void)
{
	short vertex_shader_index;
	boolean success= TRUE;

	for (vertex_shader_index= 0; vertex_shader_index<NUMBER_OF_VERTEX_SHADERS; vertex_shader_index++)
	{
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_DeleteVertexShader(global_d3d_device, (DWORD)vertex_shader_table[vertex_shader_index].handle));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_dispose failed");
	}
}
