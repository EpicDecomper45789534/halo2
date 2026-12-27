#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

#include "rasterizer_dx11_context.h"
#include "geometry/geometry_definitions_new.h"
#include "tag_files/tag_groups.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_submit.cpp"
#define SHADER_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_vertex_shader_definitions.h"

extern bool g_rasterizer_report_shader_code;
extern long g_vertex_shader_platform;
extern long g_current_vertex_shader_index;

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

class c_vertex_shader_classification
{
public:
	void create_handle(void);

	ID3D11VertexShader *get_handle(void)
	{
		if (!m_handle)
		{
			create_handle();
			match_assert(SHADER_FILE, 180, m_handle);
		}
		return m_handle;
	}

private:
	ID3D11VertexShader *m_handle;
	byte m_unknown8[0x10];
};

class c_vertex_shader_definition
{
public:
	static c_vertex_shader_definition const *get(long definition_index)
	{
		return (c_vertex_shader_definition const *)tag_get('vrtx', definition_index);
	}

	unsigned long get_classification_count(void) const
	{
		return m_classifications[g_vertex_shader_platform].count;
	}

	c_vertex_shader_classification *get_classification(unsigned long classification_index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_classifications[g_vertex_shader_platform], classification_index, c_vertex_shader_classification);
	}

private:
	tag_block m_classifications[2];
};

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
