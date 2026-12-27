#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

struct ID3D11Buffer;
class c_gpu_frontend
{
public:
	void set_shader_code(long vertex_shader_index, long vertex_shader_class);
	void set_stream_and_declaration(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);
};

struct s_submit_globals
{
	c_gpu_frontend gpu_frontend;
};

extern s_submit_globals submit_globals;
long rasterizer_get_vertex_shader_class(long vertex_shader_index, long geometry_classification, long max_nodes_per_vertex);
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
