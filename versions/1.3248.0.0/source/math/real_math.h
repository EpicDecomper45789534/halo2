#pragma once

typedef float real;

union real_point2d
{
	real n[2];
	struct
	{
		real x;
		real y;
	};
	struct
	{
		real u;
		real v;
	};
};

union real_point3d
{
	real n[3];
	struct
	{
		real x;
		real y;
		real z;
	};
	struct
	{
		real u;
		real v;
		real w;
	};
};

union real_rectangle2d
{
	real n[4];
	real m[2][2];
	struct
	{
		real x0;
		real x1;
		real y0;
		real y1;
	};
};

union real_rectangle3d
{
	real n[6];
	real m[3][2];
	struct
	{
		real x0;
		real x1;
		real y0;
		real y1;
		real z0;
		real z1;
	};
};

union double_point3d
{
	double n[3];
	struct
	{
		double x;
		double y;
		double z;
	};
	struct
	{
		double u;
		double v;
		double w;
	};
};

union real_vector2d
{
	real n[2];
	struct
	{
		real i;
		real j;
	};
};

union real_vector3d
{
	real n[3];
	struct
	{
		real i;
		real j;
		real k;
	};
};

struct real_quaternion
{
	real_vector3d v;
	real w;
};

struct real_plane3d
{
	real_vector3d n;
	real d;
};

inline real magnitude_squared2d(real_vector2d const *v)
{
	return v->i * v->i + v->j * v->j;
}

inline real magnitude_squared3d(real_vector3d const *v)
{
	return v->i * v->i + v->j * v->j + v->k * v->k;
}

inline real dot_product3d(real_vector3d const *a, real_vector3d const *b)
{
	return a->i * b->i + a->j * b->j + a->k * b->k;
}
