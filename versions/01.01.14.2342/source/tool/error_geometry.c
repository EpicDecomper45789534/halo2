/*
ERROR_GEOMETRY.C
*/

/* ---------- headers */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tool/error_geometry.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\tool\\error_geometry.c"

#define ERROR_GEOMETRY_FILE_EXTENSION ".wrl"
#define MAXIMUM_ERROR_GEOMETRY_NAME_LENGTH (sizeof(error_geometry_file_name) - sizeof(ERROR_GEOMETRY_FILE_EXTENSION))

#define ERROR_GEOMETRY_SCALE 100.0f
#define ERROR_GEOMETRY_POINT_RADIUS 0.01f

/* ---------- prototypes */

static boolean error_geometry_file_is_open(void);

/* ---------- globals */

static FILE *error_geometry_file = NULL;

static char error_geometry_file_name[64] = "debug.wrl";

static real_matrix4x3 error_geometry_transform =
{
	1.0f,
	{
		1.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 1.0f,
		0.0f, 0.0f, 0.0f
	}
};

/* ---------- private code */

static boolean error_geometry_file_is_open(void)
{
	if (!error_geometry_file)
	{
		error_geometry_file = fopen(error_geometry_file_name, "w");

		if (error_geometry_file)
		{
			fprintf(error_geometry_file, "#VRML V1.0 ascii\n\n");
			fflush(error_geometry_file);
		}
	}

	return error_geometry_file != NULL;
}

/* ---------- public code */

void error_geometry_initialize(void)
{
	match_assert(THIS_FILE, 68, error_geometry_file==NULL);

	remove(error_geometry_file_name);
}

void error_geometry_dispose(void)
{
	if (error_geometry_file)
	{
		fclose(error_geometry_file);
		error_geometry_file = NULL;
	}
}

void error_geometry_set_name(char const *name)
{
	if (csstrncmp(error_geometry_file_name, name, MAXIMUM_ERROR_GEOMETRY_NAME_LENGTH))
	{
		error_geometry_dispose();

		csstrncpy(error_geometry_file_name, name, MAXIMUM_ERROR_GEOMETRY_NAME_LENGTH);
		error_geometry_file_name[MAXIMUM_ERROR_GEOMETRY_NAME_LENGTH] = '\0';
		csstrcat(error_geometry_file_name, ERROR_GEOMETRY_FILE_EXTENSION);

		error_geometry_initialize();
	}
}

void error_geometry_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color)
{
	match_assert(THIS_FILE, 143, p0);
	match_assert(THIS_FILE, 144, p1);
	match_assert(THIS_FILE, 145, color);

	if (error_geometry_file_is_open())
	{
		real_point3d transformed_p0;
		real_point3d transformed_p1;

		matrix4x3_transform_point(&error_geometry_transform, p0, &transformed_p0);
		matrix4x3_transform_point(&error_geometry_transform, p1, &transformed_p1);

		fprintf(error_geometry_file, "Separator\n{\n");
		fprintf(error_geometry_file, "\tCoordinate3 { point[%f %f %f, %f %f %f] }\n",
			transformed_p0.x * ERROR_GEOMETRY_SCALE,
			transformed_p0.y * ERROR_GEOMETRY_SCALE,
			transformed_p0.z * ERROR_GEOMETRY_SCALE,
			transformed_p1.x * ERROR_GEOMETRY_SCALE,
			transformed_p1.y * ERROR_GEOMETRY_SCALE,
			transformed_p1.z * ERROR_GEOMETRY_SCALE);
		fprintf(error_geometry_file, "\tMaterialBinding { value PER_VERTEX }\n");
		fprintf(error_geometry_file, "\tMaterial { diffuseColor[%f %f %f, %f %f %f] transparency[%f, %f] }\n",
			color->rgb.red, color->rgb.green, color->rgb.blue,
			color->rgb.red, color->rgb.green, color->rgb.blue,
			1.0f - color->alpha, 1.0f - color->alpha);
		fprintf(error_geometry_file, "\tIndexedLineSet { coordIndex[0,1,-1] }\n");
		fprintf(error_geometry_file, "}\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color)
{
	match_assert(THIS_FILE, 177, p0);
	match_assert(THIS_FILE, 178, p1);
	match_assert(THIS_FILE, 179, p2);
	match_assert(THIS_FILE, 180, color);

	if (error_geometry_file_is_open())
	{
		real_point3d transformed_p0;
		real_point3d transformed_p1;
		real_point3d transformed_p2;

		matrix4x3_transform_point(&error_geometry_transform, p0, &transformed_p0);
		matrix4x3_transform_point(&error_geometry_transform, p1, &transformed_p1);
		matrix4x3_transform_point(&error_geometry_transform, p2, &transformed_p2);

		fprintf(error_geometry_file, "Separator\n{\n");
		fprintf(error_geometry_file, "\tCoordinate3 { point[%f %f %f, %f %f %f, %f %f %f] }\n",
			transformed_p0.x * ERROR_GEOMETRY_SCALE,
			transformed_p0.y * ERROR_GEOMETRY_SCALE,
			transformed_p0.z * ERROR_GEOMETRY_SCALE,
			transformed_p1.x * ERROR_GEOMETRY_SCALE,
			transformed_p1.y * ERROR_GEOMETRY_SCALE,
			transformed_p1.z * ERROR_GEOMETRY_SCALE,
			transformed_p2.x * ERROR_GEOMETRY_SCALE,
			transformed_p2.y * ERROR_GEOMETRY_SCALE,
			transformed_p2.z * ERROR_GEOMETRY_SCALE);
		fprintf(error_geometry_file, "\tMaterialBinding { value PER_FACE }\n");
		fprintf(error_geometry_file, "\tMaterial { diffuseColor[%f %f %f] transparency[%f] }\n",
			color->rgb.red, color->rgb.green, color->rgb.blue,
			1.0f - color->alpha);
		fprintf(error_geometry_file, "\tIndexedFaceSet { coordIndex[0,1,2,-1] }\n");
		fprintf(error_geometry_file, "}\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_polygon(short point_count, real_point3d const *points, real_argb_color const *color)
{
	match_assert(THIS_FILE, 211, point_count>=0);
	match_assert(THIS_FILE, 212, points);
	match_assert(THIS_FILE, 213, color);

	if (point_count >= 3 && error_geometry_file_is_open())
	{
		short point_index;

		fprintf(error_geometry_file, "Separator\n{\n");
		fprintf(error_geometry_file, "\tCoordinate3 { point[");

		for (point_index = 0; point_index < point_count; point_index++)
		{
			real_point3d transformed_point;

			matrix4x3_transform_point(&error_geometry_transform, &points[point_index], &transformed_point);
			fprintf(error_geometry_file, "%f %f %f%s",
				transformed_point.x * ERROR_GEOMETRY_SCALE,
				transformed_point.y * ERROR_GEOMETRY_SCALE,
				transformed_point.z * ERROR_GEOMETRY_SCALE,
				point_index < point_count - 1 ? ", " : "] }\n");
		}

		fprintf(error_geometry_file, "\tMaterialBinding { value PER_FACE }\n");
		fprintf(error_geometry_file, "\tMaterial { diffuseColor[%f %f %f] transparency[%f] }\n",
			color->rgb.red, color->rgb.green, color->rgb.blue,
			1.0f - color->alpha);
		fprintf(error_geometry_file, "\tIndexedFaceSet { coordIndex[");

		for (point_index = 0; point_index < point_count; point_index++)
		{
			fprintf(error_geometry_file, "%d,", point_index);
		}

		fprintf(error_geometry_file, "-1] }\n");
		fprintf(error_geometry_file, "}\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_polygon_list(long polygon_count, short const *point_counts, real_point3d const *points, real_argb_color const *colors)
{
	match_assert(THIS_FILE, 332, polygon_count>=0);
	match_assert(THIS_FILE, 333, point_counts);
	match_assert(THIS_FILE, 334, points);

	if (polygon_count > 0 && error_geometry_file_is_open())
	{
		long polygon_index;
		long point_index;
		short i;

		fprintf(error_geometry_file, "Separator\n{\n");
		fprintf(error_geometry_file, "\tCoordinate3\n\t{\n\t\tpoint\n\t\t[\n");

		point_index = 0;
		for (polygon_index = 0; polygon_index < polygon_count; polygon_index++)
		{
			for (i = 0; i < point_counts[polygon_index]; i++, point_index++)
			{
				real_point3d transformed_point;

				matrix4x3_transform_point(&error_geometry_transform, &points[point_index], &transformed_point);
				fprintf(error_geometry_file, "\t\t\t%f %f %f,\n",
					transformed_point.x * ERROR_GEOMETRY_SCALE,
					transformed_point.y * ERROR_GEOMETRY_SCALE,
					transformed_point.z * ERROR_GEOMETRY_SCALE);
			}
		}

		fprintf(error_geometry_file, "\t\t]\n\t}\n");
		fprintf(error_geometry_file, "\tMaterialBinding\n\t{\n\t\tvalue PER_FACE\n\t}\n");

		if (colors)
		{
			fprintf(error_geometry_file, "\tMaterial\n\t{\n\t\tdiffuseColor\n\t\t[\n");

			for (polygon_index = 0; polygon_index < polygon_count; polygon_index++)
			{
				for (i = 2; i < point_counts[polygon_index]; i++)
				{
					fprintf(error_geometry_file, "\t\t\t%f %f %f, ",
						colors[polygon_index].rgb.red,
						colors[polygon_index].rgb.green,
						colors[polygon_index].rgb.blue);
				}
				fprintf(error_geometry_file, "\n");
			}

			fprintf(error_geometry_file, "\t\t]\n\t\ttransparency[%f]\n\t}\n", 1.0f - colors->alpha);
		}

		fprintf(error_geometry_file, "\tIndexedFaceSet\n\t{\n\t\tcoordIndex\n\t\t[\n");

		point_index = 0;
		for (polygon_index = 0; polygon_index < polygon_count; polygon_index++)
		{
			fprintf(error_geometry_file, "\t\t\t");
			for (i = 2; i < point_counts[polygon_index]; i++)
			{
				fprintf(error_geometry_file, "%d,%d,%d,-1, ", point_index, point_index + i - 1, point_index + i);
			}
			fprintf(error_geometry_file, "\n");
			point_index += point_counts[polygon_index];
		}

		fprintf(error_geometry_file, "\t\t]\n\t}\n}\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_polygon_mesh__textured_with_no_import_scale(long width, long height, real_point3d const *points, real_point2d const *texcoords)
{
	match_assert(THIS_FILE, 428, width>0);
	match_assert(THIS_FILE, 429, height>0);
	match_assert(THIS_FILE, 430, points);
	match_assert(THIS_FILE, 431, texcoords);

	if (error_geometry_file_is_open())
	{
		long point_count;
		long point_index;
		long x;
		long y;

		fprintf(error_geometry_file, "Separator\n{\n");
		fprintf(error_geometry_file, "\tCoordinate3\n\t{\n\t\tpoint\n\t\t[\n");

		point_count = width * height;
		for (point_index = 0; point_index < point_count; point_index++)
		{
			fprintf(error_geometry_file, "\t\t\t%f %f %f,\n",
				points[point_index].x, points[point_index].y, points[point_index].z);
		}

		fprintf(error_geometry_file, "\t\t]\n\t}\n");
		fprintf(error_geometry_file, "\tTextureCoordinate\n\t{\n\t\tpoint\n\t\t[\n");

		for (point_index = 0; point_index < point_count; point_index++)
		{
			fprintf(error_geometry_file, "\t\t\t%f %f,\n", texcoords[point_index].x, texcoords[point_index].y);
		}

		fprintf(error_geometry_file, "\t\t]\n\t}\n");
		fprintf(error_geometry_file, "\tMaterialBinding\n\t{\n\t\tvalue PER_FACE\n\t}\n");
		fprintf(error_geometry_file, "\tIndexedFaceSet\n\t{\n\t\tcoordIndex\n\t\t[\n");

		for (y = 0; y < height - 1; y++)
		{
			for (x = 0; x < width - 1; x++)
			{
				fprintf(error_geometry_file, "\t\t\t");
				fprintf(error_geometry_file, "%d,%d,%d,%d,-1,",
					y * width + x,
					y * width + x + 1,
					(y + 1) * width + x + 1,
					(y + 1) * width + x);
				fprintf(error_geometry_file, "\n");
			}
		}

		fprintf(error_geometry_file, "\t\t]\n\t}\n}\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_comment(char const *format, ...)
{
	match_assert(THIS_FILE, 669, format);

	if (error_geometry_file_is_open())
	{
		va_list arglist;

		fprintf(error_geometry_file, "#");
		va_start(arglist, format);
		vfprintf(error_geometry_file, format, arglist);
		va_end(arglist);
		fprintf(error_geometry_file, "\n");
		fflush(error_geometry_file);
	}
}

void error_geometry_rectangle3d(real_rectangle3d const *bounds, real_argb_color const *color)
{
	match_assert(THIS_FILE, 491, bounds);
	match_assert(THIS_FILE, 492, color);

	if (error_geometry_file_is_open())
	{
		real_point3d points[4];

		set_real_point3d(&points[0], bounds->x0, bounds->y0, bounds->z0);
		set_real_point3d(&points[1], bounds->x0, bounds->y1, bounds->z0);
		set_real_point3d(&points[2], bounds->x0, bounds->y1, bounds->z1);
		set_real_point3d(&points[3], bounds->x0, bounds->y0, bounds->z1);
		error_geometry_polygon(4, points, color);

		set_real_point3d(&points[0], bounds->x1, bounds->y0, bounds->z0);
		set_real_point3d(&points[1], bounds->x1, bounds->y1, bounds->z0);
		set_real_point3d(&points[2], bounds->x1, bounds->y1, bounds->z1);
		set_real_point3d(&points[3], bounds->x1, bounds->y0, bounds->z1);
		error_geometry_polygon(4, points, color);

		set_real_point3d(&points[0], bounds->x0, bounds->y0, bounds->z0);
		set_real_point3d(&points[1], bounds->x1, bounds->y0, bounds->z0);
		set_real_point3d(&points[2], bounds->x1, bounds->y0, bounds->z1);
		set_real_point3d(&points[3], bounds->x0, bounds->y0, bounds->z1);
		error_geometry_polygon(4, points, color);

		set_real_point3d(&points[0], bounds->x0, bounds->y1, bounds->z0);
		set_real_point3d(&points[1], bounds->x1, bounds->y1, bounds->z0);
		set_real_point3d(&points[2], bounds->x1, bounds->y1, bounds->z1);
		set_real_point3d(&points[3], bounds->x0, bounds->y1, bounds->z1);
		error_geometry_polygon(4, points, color);

		set_real_point3d(&points[0], bounds->x0, bounds->y0, bounds->z0);
		set_real_point3d(&points[1], bounds->x0, bounds->y1, bounds->z0);
		set_real_point3d(&points[2], bounds->x1, bounds->y1, bounds->z0);
		set_real_point3d(&points[3], bounds->x1, bounds->y0, bounds->z0);
		error_geometry_polygon(4, points, color);

		set_real_point3d(&points[0], bounds->x0, bounds->y0, bounds->z1);
		set_real_point3d(&points[1], bounds->x0, bounds->y1, bounds->z1);
		set_real_point3d(&points[2], bounds->x1, bounds->y1, bounds->z1);
		set_real_point3d(&points[3], bounds->x1, bounds->y0, bounds->z1);
		error_geometry_polygon(4, points, color);
	}
}

void error_geometry_bounded_line(real_point3d const *p0, real_point3d const *p1, real radius, real_argb_color const *color)
{
	match_assert(THIS_FILE, 567, p0);
	match_assert(THIS_FILE, 568, p1);
	match_assert(THIS_FILE, 569, color);

	if (error_geometry_file_is_open())
	{
		real_rectangle3d bounds;
		real_argb_color bounds_color;

		bounds.x0 = MIN(p0->x, p1->x) - radius;
		bounds.x1 = MAX(p0->x, p1->x) + radius;
		bounds.y0 = MIN(p0->y, p1->y) - radius;
		bounds.y1 = MAX(p0->y, p1->y) + radius;
		bounds.z0 = MIN(p0->z, p1->z) - radius;
		bounds.z1 = MAX(p0->z, p1->z) + radius;

		bounds_color.alpha = color->alpha * 0.5f;
		bounds_color.rgb = color->rgb;

		error_geometry_rectangle3d(&bounds, &bounds_color);
		error_geometry_line(p0, p1, color);
	}
}

void error_geometry_bounded_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real radius, real_argb_color const *color)
{
	match_assert(THIS_FILE, 597, p0);
	match_assert(THIS_FILE, 598, p1);
	match_assert(THIS_FILE, 599, p2);
	match_assert(THIS_FILE, 600, color);

	if (error_geometry_file_is_open())
	{
		real_rectangle3d bounds;
		real_argb_color bounds_color;

		bounds.x0 = MIN(p0->x, MIN(p1->x, p2->x)) - radius;
		bounds.x1 = MAX(p0->x, MAX(p1->x, p2->x)) + radius;
		bounds.y0 = MIN(p0->y, MIN(p1->y, p2->y)) - radius;
		bounds.y1 = MAX(p0->y, MAX(p1->y, p2->y)) + radius;
		bounds.z0 = MIN(p0->z, MIN(p1->z, p2->z)) - radius;
		bounds.z1 = MAX(p0->z, MAX(p1->z, p2->z)) + radius;

		bounds_color.alpha = color->alpha * 0.5f;
		bounds_color.rgb = color->rgb;

		error_geometry_rectangle3d(&bounds, &bounds_color);
		error_geometry_triangle(p0, p1, p2, color);
	}
}

void error_geometry_bounded_polygon(short point_count, real_point3d const *points, real radius, real_argb_color const *color)
{
	match_assert(THIS_FILE, 627, point_count>=0);
	match_assert(THIS_FILE, 628, points);
	match_assert(THIS_FILE, 629, color);

	if (point_count >= 3 && error_geometry_file_is_open())
	{
		real_rectangle3d bounds;
		real_argb_color bounds_color;
		short point_index;

		set_real_rectangle3d(&bounds, REAL_MAX, -REAL_MAX, REAL_MAX, -REAL_MAX, REAL_MAX, -REAL_MAX);

		for (point_index = 0; point_index < point_count; point_index++)
		{
			real_point3d const *point = &points[point_index];

			bounds.x0 = MIN(bounds.x0, point->x);
			bounds.x1 = MAX(bounds.x1, point->x);
			bounds.y0 = MIN(bounds.y0, point->y);
			bounds.y1 = MAX(bounds.y1, point->y);
			bounds.z0 = MIN(bounds.z0, point->z);
			bounds.z1 = MAX(bounds.z1, point->z);
		}

		bounds.x0 -= radius;
		bounds.x1 += radius;
		bounds.y0 -= radius;
		bounds.y1 += radius;
		bounds.z0 -= radius;
		bounds.z1 += radius;

		bounds_color.alpha = color->alpha * 0.5f;
		bounds_color.rgb = color->rgb;

		error_geometry_rectangle3d(&bounds, &bounds_color);
		error_geometry_polygon(point_count, points, color);
	}
}

void error_geometry_set_transform(real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 107, matrix);
	match_assert_valid_real_matrix4x3(THIS_FILE, 108, matrix);

	error_geometry_transform = *matrix;
}

void error_geometry_point(real_point3d const *point, real_argb_color const *color)
{
	match_assert(THIS_FILE, 119, point);
	match_assert(THIS_FILE, 120, color);

	if (error_geometry_file_is_open())
	{
		real_rectangle3d bounds;

		bounds.x0 = point->x - ERROR_GEOMETRY_POINT_RADIUS;
		bounds.x1 = point->x + ERROR_GEOMETRY_POINT_RADIUS;
		bounds.y0 = point->y - ERROR_GEOMETRY_POINT_RADIUS;
		bounds.y1 = point->y + ERROR_GEOMETRY_POINT_RADIUS;
		bounds.z0 = point->z - ERROR_GEOMETRY_POINT_RADIUS;
		bounds.z1 = point->z + ERROR_GEOMETRY_POINT_RADIUS;

		error_geometry_rectangle3d(&bounds, color);
	}
}

void error_geometry_bounded_point(real_point3d const *point, real radius, real_argb_color const *color)
{
	match_assert(THIS_FILE, 539, point);
	match_assert(THIS_FILE, 540, color);

	if (error_geometry_file_is_open())
	{
		real_rectangle3d bounds;
		real_argb_color bounds_color;

		bounds.x0 = point->x - radius;
		bounds.x1 = point->x + radius;
		bounds.y0 = point->y - radius;
		bounds.y1 = point->y + radius;
		bounds.z0 = point->z - radius;
		bounds.z1 = point->z + radius;

		bounds_color.alpha = color->alpha * 0.5f;
		bounds_color.rgb = color->rgb;

		error_geometry_rectangle3d(&bounds, &bounds_color);
		error_geometry_point(point, color);
	}
}
