#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

#include "cache/cache_files.h"
#include "rasterizer_dx11_vertex_shaders.h"
#include "rasterizer_dx11_constants.h"
#include "geometry/geometry_definitions_new.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "rasterizer/rasterizer_globals.h"
#undef memset
#undef memcpy

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_submit.cpp"

extern bool g_rasterizer_report_shader_code;

enum
{
	NUMBER_OF_VERTEX_SHADERS = 2,
	k_shader_input_count = 16
};

struct s_vertex_shader_reference
{
	ID3D11VertexShader *shader;
	void const *bytecode;
	long size;
};

extern s_vertex_shader_reference vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];

struct s_submitted_declaration
{
	long m_submitted_stream_count;
	byte m_declaration_indices[8];
	long m_unknown;
};

class c_gpu_frontend
{
public:
	void set_shader_code(long vertex_shader_index, long vertex_shader_class);
	void set_stream_and_declaration(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);

private:
	void set_stream(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, long stream_index);
	void set_shader_input_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);
	void clear_streams(void);
	friend void rasterizer_submit_disable_streams(void);
	friend bool rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index);
	ID3D11VertexShader *get_shader(long vertex_shader_index, unsigned long vertex_shader_class);
	void get_shader_bytecode(long vertex_shader_index, unsigned long vertex_shader_class, void const **code, long *length, long *hash);

	byte m_unknown0[8];
	ID3D11VertexShader *m_shader;
	void const *m_shader_code;
	long m_shader_code_length;
	long m_shader_hash;
	bool m_shader_dirty;
	rasterizer_vertex_declaration const *m_shader_input_declarations[8];
	s_submitted_declaration m_submitted_decl_fast;
	bool m_declarations_dirty;
	ID3D11Buffer *m_stream_inputs_vb[k_shader_input_count];
	unsigned long m_stream_inputs_offset[k_shader_input_count];
	unsigned long m_stream_inputs_stride[k_shader_input_count];
	long m_index_buffer;
	byte m_unknown184[0x10];
	bool m_streams_dirty;
	bool m_stream_dirty[k_shader_input_count];
	byte m_unknown1a5[0xb];
};
static_assert(sizeof(c_gpu_frontend) == 0x1b0, "GPU frontend size");

struct s_submit_globals
{
	c_gpu_frontend gpu_frontend;
	ID3D11ShaderResourceView *last_textures[16];
};

extern s_submit_globals submit_globals;
__declspec(noinline) long rasterizer_get_vertex_shader_class(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
void rasterizer_submit_vertex_shader(long vertex_shader_index, long vertex_shader_class);

void rasterizer_submit_geometry_vertex_shader(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
{
	long vertex_shader_class= rasterizer_get_vertex_shader_class(vertex_shader_index, geometry_classification, max_nodes_per_vertex);

	rasterizer_submit_vertex_shader(vertex_shader_index, vertex_shader_class);
}

void rasterizer_submit_vertex_shader(long vertex_shader_index, long vertex_shader_class)
{
	submit_globals.gpu_frontend.set_shader_code(vertex_shader_index, vertex_shader_class);
}

bool rasterizer_submit_stream_and_declaration(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration)
{
	submit_globals.gpu_frontend.set_stream_and_declaration(vertex_buffer, stride, offset, declaration);

	return true;
}

__declspec(noinline) long rasterizer_get_vertex_shader_class(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
{
	long vertex_shader_class= 0;

	switch (geometry_classification)
	{
	case _geometry_classification_world:
		vertex_shader_class= 0;
		break;
	case _geometry_classification_rigid:
		vertex_shader_class= 1;
		break;
	case _geometry_classification_rigid_boned:
		vertex_shader_class= 2;
		break;
	case _geometry_classification_skinned:
		{
			match_assert(THIS_FILE, 1425, max_nodes_per_vertex>=1 && max_nodes_per_vertex<=4);
			vertex_shader_class= max_nodes_per_vertex+2;

			c_vertex_shader_definition const *vertex_shader= c_vertex_shader_definition::get(vertex_shader_index);
			match_assert(THIS_FILE, 1430, vertex_shader);
			if (vertex_shader_class>=vertex_shader->get_classification_count())
			{
				vertex_shader_class= 0;
			}
		}
		break;
	default:
		match_unreachable(THIS_FILE, 1439);
	}

	return vertex_shader_class;
}

__declspec(noinline) void c_gpu_frontend::set_stream_and_declaration(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration)
{
	long stream_index= m_submitted_decl_fast.m_submitted_stream_count;

	set_stream(vertex_buffer, stride, offset, stream_index);
	set_shader_input_declaration(declaration, stream_index);
	m_submitted_decl_fast.m_submitted_stream_count++;
}

inline void c_gpu_frontend::set_stream(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, long stream_index)
{
	match_assert(THIS_FILE, 266, stream_index>=0 && stream_index<16);
	match_assert(THIS_FILE, 267, (stride % 4) == 0);
	match_assert(THIS_FILE, 268, (offset % 4) == 0);

	if (m_stream_inputs_stride[stream_index]!=stride ||
		m_stream_inputs_vb[stream_index]!=vertex_buffer ||
		m_stream_inputs_offset[stream_index]!=offset)
	{
		m_stream_inputs_offset[stream_index]= offset;
		m_stream_inputs_stride[stream_index]= stride;
		m_stream_inputs_vb[stream_index]= vertex_buffer;
		m_streams_dirty= true;
		m_stream_dirty[stream_index]= true;
	}
}

inline void c_gpu_frontend::set_shader_input_declaration(rasterizer_vertex_declaration const *declaration, long stream_index)
{
	if (m_shader_input_declarations[stream_index]!=declaration)
	{
		m_shader_input_declarations[stream_index]= declaration;
		m_submitted_decl_fast.m_declaration_indices[stream_index]= declaration->declaration_index;
		m_submitted_decl_fast.m_unknown = 0;
		m_declarations_dirty= true;
	}
}

bool rasterizer_submit_texture(unsigned long stage, ID3D11ShaderResourceView *texture)
{
	if (submit_globals.last_textures[stage]!=texture)
	{
		rasterizer_get_context()->PSSetShaderResources(stage, 1, &texture);
		submit_globals.last_textures[stage]= texture;
	}

	return true;
}

inline ID3D11VertexShader *c_gpu_frontend::get_shader(long vertex_shader_index, unsigned long vertex_shader_class)
{
	ID3D11VertexShader *result= NULL;

	if (vertex_shader_index==NONE)
	{
		match_assert(THIS_FILE, 172, vertex_shader_class < NUMBER_OF_VERTEX_SHADERS);
		result= vertex_shader_table[vertex_shader_class].shader;
	}
	else
	{
		c_vertex_shader_definition *vertex_shader= (c_vertex_shader_definition *)c_vertex_shader_definition::get(vertex_shader_index);
		match_assert(THIS_FILE, 178, vertex_shader);

		c_vertex_shader_classification *shader_class= vertex_shader->get_classification(vertex_shader_class);
		match_assert(THIS_FILE, 182, shader_class);

		g_current_vertex_shader_index = vertex_shader_index;
		result= shader_class->get_handle();
		g_current_vertex_shader_index = NONE;
	}

	return result;
}

__declspec(noinline) void c_gpu_frontend::clear_streams(void)
{
	for (long stream_index = 0; stream_index < k_shader_input_count; stream_index++)
	{
		m_stream_inputs_offset[stream_index] = 0;
		m_stream_inputs_stride[stream_index] = 0;
		m_stream_inputs_vb[stream_index] = NULL;
		m_stream_dirty[stream_index] = true;
	}
	m_index_buffer = NONE;
	if (rasterizer_get_context())
	{
		rasterizer_get_context()->IASetIndexBuffer(NULL, 0, 0);
	}
	m_streams_dirty = true;
}

__declspec(noinline) void c_gpu_frontend::set_shader_code(long vertex_shader_index, long vertex_shader_class)
{
	if (g_rasterizer_report_shader_code)
	{
		if (vertex_shader_index==NONE)
		{
			error(_error_silent, "set_shader_code(-1, %d)", vertex_shader_class);
		}
		else
		{
			error(_error_silent, "set_shader_code(%s, %d)", tag_get_name(vertex_shader_index), vertex_shader_class);
		}
	}

	ID3D11VertexShader *vertex_shader= get_shader(vertex_shader_index, vertex_shader_class);
	match_assert(THIS_FILE, 462, vertex_shader);

	if (vertex_shader!=m_shader)
	{
		m_shader= vertex_shader;
		get_shader_bytecode(vertex_shader_index, vertex_shader_class, &m_shader_code, &m_shader_code_length, &m_shader_hash);
		m_shader_dirty= true;
	}

	clear_streams();
	m_submitted_decl_fast.m_submitted_stream_count= 0;
}

void rasterizer_submit_pending_states(void);
enum
{
	D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED = 0,
	k_primitive_point_list = 1,
	k_primitive_line_list,
	k_primitive_line_strip,
	k_primitive_triangle_list,
	k_primitive_triangle_strip,
	k_primitive_triangle_fan
};

static unsigned int g_topology[] = { 0, 1, 2, 3, 4, 5, 0 };

bool rasterizer_submit_primitive(unsigned long type, short start_vertex, long primitive_count)
{
	rasterizer_submit_pending_states();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());

	long vertex_count = 0;
	switch (type)
	{
	case k_primitive_point_list:
		vertex_count = primitive_count;
		break;
	case k_primitive_line_list:
		vertex_count = primitive_count * 2;
		break;
	case k_primitive_line_strip:
		vertex_count = primitive_count + 1;
		break;
	case k_primitive_triangle_list:
		vertex_count = primitive_count * 3;
		break;
	case k_primitive_triangle_strip:
	case k_primitive_triangle_fan:
		vertex_count = primitive_count + 2;
		break;
	default:
		match_unreachable(THIS_FILE, 1126);
	}

	match_assert(THIS_FILE, 1129, 0 < type && type < NUMBEROF(g_topology));
	unsigned int topo = g_topology[type];
	match_assert(THIS_FILE, 1131, topo != D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED);
	rasterizer_get_context()->IASetPrimitiveTopology(topo);
	rasterizer_get_context()->Draw(vertex_count, start_vertex);
	return true;
}

struct s_global_vertex_shader_reference
{
	tag_reference vertex_shader;
};

void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index, long geometry_classification, long max_nodes_per_vertex)
{
	match_assert(THIS_FILE, 1467, global_rasterizer_data!=NULL);

	s_global_vertex_shader_reference const *vertex_shader_reference= TAG_BLOCK_GET_ELEMENT(&global_rasterizer_data->global_vertex_shaders, global_vertex_shader_index, s_global_vertex_shader_reference);
	match_assert(THIS_FILE, 1471, vertex_shader_reference && vertex_shader_reference->vertex_shader.index != NONE);

	long vertex_shader_class= rasterizer_get_vertex_shader_class(vertex_shader_reference->vertex_shader.index, geometry_classification, max_nodes_per_vertex);

	submit_globals.gpu_frontend.set_shader_code(vertex_shader_reference->vertex_shader.index, vertex_shader_class);
}

void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index)
{
	match_assert(THIS_FILE, 1480, global_rasterizer_data!=NULL);

	s_global_vertex_shader_reference const *vertex_shader_reference= TAG_BLOCK_GET_ELEMENT(&global_rasterizer_data->global_vertex_shaders, global_vertex_shader_index, s_global_vertex_shader_reference);
	match_assert(THIS_FILE, 1485, vertex_shader_reference);

	if (vertex_shader_reference->vertex_shader.index==NONE && g_rasterizer_report_shader_code)
	{
		error(_error_silent, "failed to get shader %d", global_vertex_shader_index);
	}

	submit_globals.gpu_frontend.set_shader_code(vertex_shader_reference->vertex_shader.index, 0);
}

void rasterizer_submit_hardcoded_vertex_shader(long vertex_shader_index)
{
	submit_globals.gpu_frontend.set_shader_code(NONE, vertex_shader_index);
}

__declspec(noinline) void rasterizer_submit_disable_streams(void)
{
	c_gpu_frontend &frontend = submit_globals.gpu_frontend;
	frontend.m_streams_dirty = true;
	frontend.m_declarations_dirty = true;
	frontend.clear_streams();
	memset(frontend.m_shader_input_declarations, 0, sizeof(frontend.m_shader_input_declarations));
	memset(&frontend.m_submitted_decl_fast, 0, sizeof(frontend.m_submitted_decl_fast));

	ID3D11Buffer *buffers[8] = {};
	UINT zeros[8] = {};
	rasterizer_get_context()->IASetVertexBuffers(0, 8, buffers, zeros, zeros);
}

enum
{
	D3D11_MAP_WRITE_DISCARD = 4,
	D3D11_MAP_WRITE_NO_OVERWRITE = 5
};

bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer)
{
	rasterizer_submit_pending_states();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());

	rasterizer_submit_disable_streams();

	unsigned long vertex_count = 0;
	switch (type)
	{
	case k_primitive_point_list:
		vertex_count = primitive_count;
		break;
	case k_primitive_line_list:
		vertex_count = primitive_count * 2;
		break;
	case k_primitive_line_strip:
		vertex_count = primitive_count + 1;
		break;
	case k_primitive_triangle_list:
		vertex_count = primitive_count * 3;
		break;
	case k_primitive_triangle_strip:
	case k_primitive_triangle_fan:
		vertex_count = primitive_count + 2;
		break;
	default:
		match_unreachable(THIS_FILE, 1185);
	}
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT result = rasterizer_get_context()->Map((ID3D11Resource *)vertex_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	bool success = true;
	if (result >= 0)
	{
		match_assert(THIS_FILE, 1193, vertex_count * vertex_stride <= mapped.RowPitch);
		memcpy(mapped.pData, vertex_data, vertex_count * vertex_stride);
		rasterizer_get_context()->Unmap((ID3D11Resource *)vertex_buffer, 0);

		UINT buffer_offset = 0;
		rasterizer_get_context()->IASetVertexBuffers(0, 1, &vertex_buffer, &vertex_stride, &buffer_offset);
		match_assert(THIS_FILE, 1204, 0 < type && type < NUMBEROF(g_topology));
		unsigned int topo = g_topology[type];
		match_assert(THIS_FILE, 1206, topo != D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED);
		rasterizer_get_context()->IASetPrimitiveTopology(topo);
		rasterizer_get_context()->Draw(vertex_count, 0);
	}
	else
	{
		success = false;
		rasterizer_dx11_error(result, "global_d3d_device->Map(vertex_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)");
	}
	return success;
}

bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer, UINT &offset)
{
	rasterizer_submit_pending_states();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());

	rasterizer_submit_disable_streams();

	unsigned long vertex_count = 0;
	switch (type)
	{
	case k_primitive_point_list:
		vertex_count = primitive_count;
		break;
	case k_primitive_line_list:
		vertex_count = primitive_count * 2;
		break;
	case k_primitive_line_strip:
		vertex_count = primitive_count + 1;
		break;
	case k_primitive_triangle_list:
		vertex_count = primitive_count * 3;
		break;
	case k_primitive_triangle_strip:
	case k_primitive_triangle_fan:
		vertex_count = primitive_count + 2;
		break;
	default:
		match_unreachable(THIS_FILE, 1264);
	}
	UINT mapFlag = offset ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD;
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT result = rasterizer_get_context()->Map((ID3D11Resource *)vertex_buffer, 0, mapFlag, 0, &mapped);
	bool success = true;
	if (result >= 0)
	{
		match_assert(THIS_FILE, 1274, (offset + vertex_count) * vertex_stride <= mapped.RowPitch);
		memcpy((byte *)mapped.pData + offset * vertex_stride, vertex_data, vertex_count * vertex_stride);
		rasterizer_get_context()->Unmap((ID3D11Resource *)vertex_buffer, 0);

		UINT buffer_offset = 0;
		rasterizer_get_context()->IASetVertexBuffers(0, 1, &vertex_buffer, &vertex_stride, &buffer_offset);
		match_assert(THIS_FILE, 1285, 0 < type && type < NUMBEROF(g_topology));
		unsigned int topo = g_topology[type];
		match_assert(THIS_FILE, 1287, topo != D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED);
		rasterizer_get_context()->IASetPrimitiveTopology(topo);
		rasterizer_get_context()->Draw(vertex_count, offset);
	}
	else
	{
		success = false;
		rasterizer_dx11_error(result, "global_d3d_device->Map(vertex_buffer, 0, mapFlag, 0, &mapped)");
	}
	offset += vertex_count;
	return success;
}

bool rasterizer_submit_declaration(rasterizer_vertex_declaration const *declaration, long stream_index)
{
	submit_globals.gpu_frontend.set_shader_input_declaration(declaration, stream_index);

	return true;
}

void rasterizer_submit_geometry_decompression(unsigned long compression_flags, geometry_compression_info const *compression_info)
{
	bool compressed= false;
	real_vector4d decompression_constants[3]=
	{
		{ 1.0f, 1.0f, 1.0f, 1.0f },
		{ 0.0f, 0.0f, 0.0f, 0.0f },
		{ 1.0f, 1.0f, 0.0f, 0.0f }
	};

	if ((compression_flags & (FLAG(_geometry_compression_position_bit) | FLAG(_geometry_compression_texcoord_bit))) && compression_info)
	{
		compressed= true;
		if (TEST_FLAG(compression_flags, _geometry_compression_position_bit))
		{
			decompression_constants[0].i= (compression_info->position_bounds.x1 - compression_info->position_bounds.x0) * 0.5f;
			decompression_constants[0].j= (compression_info->position_bounds.y1 - compression_info->position_bounds.y0) * 0.5f;
			decompression_constants[0].k= (compression_info->position_bounds.z1 - compression_info->position_bounds.z0) * 0.5f;
			decompression_constants[0].l= 1.0f;
			decompression_constants[1].i= (compression_info->position_bounds.x1 + compression_info->position_bounds.x0) * 0.5f;
			decompression_constants[1].j= (compression_info->position_bounds.y1 + compression_info->position_bounds.y0) * 0.5f;
			decompression_constants[1].k= (compression_info->position_bounds.z1 + compression_info->position_bounds.z0) * 0.5f;
			decompression_constants[1].l= 0.0f;
		}
		if (TEST_FLAG(compression_flags, _geometry_compression_texcoord_bit))
		{
			decompression_constants[2].i= (compression_info->texcoord_bounds.x1 - compression_info->texcoord_bounds.x0) * 0.5f;
			decompression_constants[2].j= (compression_info->texcoord_bounds.y1 - compression_info->texcoord_bounds.y0) * 0.5f;
			decompression_constants[2].k= (compression_info->texcoord_bounds.x1 + compression_info->texcoord_bounds.x0) * 0.5f;
			decompression_constants[2].l= (compression_info->texcoord_bounds.y1 + compression_info->texcoord_bounds.y0) * 0.5f;
		}
	}

	if (compressed || rasterizer_globals.geometry_decompression_dirty)
	{
		g_vertex_shader_constants.set(170, decompression_constants, NUMBEROF(decompression_constants));
		rasterizer_globals.geometry_decompression_dirty= compressed;
	}
}

void rasterizer_submit_disable_textures(void)
{
	for (long stage = 0; stage < 8; stage++)
		rasterizer_submit_texture(stage, NULL);
}

enum D3D_SRV_DIMENSION
{
	D3D_SRV_DIMENSION_UNKNOWN,
	D3D_SRV_DIMENSION_BUFFER,
	D3D_SRV_DIMENSION_TEXTURE1D,
	D3D_SRV_DIMENSION_TEXTURE1DARRAY,
	D3D_SRV_DIMENSION_TEXTURE2D,
	D3D_SRV_DIMENSION_TEXTURE2DARRAY,
	D3D_SRV_DIMENSION_TEXTURE2DMS,
	D3D_SRV_DIMENSION_TEXTURE2DMSARRAY,
	D3D_SRV_DIMENSION_TEXTURE3D,
	D3D_SRV_DIMENSION_TEXTURECUBE,
	D3D_SRV_DIMENSION_TEXTURECUBEARRAY,
	D3D_SRV_DIMENSION_BUFFEREX
};

char const *rasterizer_get_shader_resource_view_dimension_name(D3D_SRV_DIMENSION dimension)
{
	switch (dimension)
	{
	case D3D_SRV_DIMENSION_UNKNOWN: return "D3D_SRV_DIMENSION_UNKNOWN";
	case D3D_SRV_DIMENSION_BUFFER: return "D3D_SRV_DIMENSION_BUFFER";
	case D3D_SRV_DIMENSION_TEXTURE1D: return "D3D_SRV_DIMENSION_TEXTURE1D";
	case D3D_SRV_DIMENSION_TEXTURE1DARRAY: return "D3D_SRV_DIMENSION_TEXTURE1DARRAY";
	case D3D_SRV_DIMENSION_TEXTURE2D: return "D3D_SRV_DIMENSION_TEXTURE2D";
	case D3D_SRV_DIMENSION_TEXTURE2DARRAY: return "D3D_SRV_DIMENSION_TEXTURE2DARRAY";
	case D3D_SRV_DIMENSION_TEXTURE2DMS: return "D3D_SRV_DIMENSION_TEXTURE2DMS";
	case D3D_SRV_DIMENSION_TEXTURE2DMSARRAY: return "D3D_SRV_DIMENSION_TEXTURE2DMSARRAY";
	case D3D_SRV_DIMENSION_TEXTURE3D: return "D3D_SRV_DIMENSION_TEXTURE3D";
	case D3D_SRV_DIMENSION_TEXTURECUBE: return "D3D_SRV_DIMENSION_TEXTURECUBE";
	case D3D_SRV_DIMENSION_TEXTURECUBEARRAY: return "D3D_SRV_DIMENSION_TEXTURECUBEARRAY";
	case D3D_SRV_DIMENSION_BUFFEREX: return "D3D_SRV_DIMENSION_BUFFEREX";
	default: return "unknown";
	}
}
