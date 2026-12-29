#ifndef __REAL_MATH_TYPES_H__
#define __REAL_MATH_TYPES_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

typedef union real_euler_angles2d
{
	real n[2];
	struct
	{
		real yaw;
		real pitch;
	};
} real_euler_angles2d;

typedef union real_euler_angles3d
{
	real n[3];
	struct
	{
		real yaw;
		real pitch;
		real roll;
	};
} real_euler_angles3d;

typedef union real_point2d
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
} real_point2d;

typedef union real_point3d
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
} real_point3d;

typedef union real_vector2d
{
	real n[2];
	struct
	{
		real i;
		real j;
	};
} real_vector2d;

typedef union real_vector3d
{
	real n[3];
	struct
	{
		real i;
		real j;
		real k;
	};
} real_vector3d;

typedef union real_vector4d
{
	real n[4];
	struct
	{
		real i;
		real j;
		real k;
		real l;
	};
} real_vector4d;

typedef struct real_quaternion
{
	real_vector3d v;
	real w;
} real_quaternion;

typedef struct real_orientation
{
	real_quaternion rotation;
	real_point3d translation;
	real scale;
} real_orientation;

typedef struct real_matrix3x3
{
	union
	{
		real n[3][3];
		real_vector3d basis[3];
		struct
		{
			real_vector3d forward;
			real_vector3d left;
			real_vector3d up;
		};
	};
} real_matrix3x3;

typedef struct real_matrix4x3
{
	real scale;
	union
	{
		real n[4][3];
		real_matrix3x3 matrix3x3;
		struct
		{
			real_vector3d basis[3];
			real_point3d origin;
		};
		struct
		{
			real_vector3d forward;
			real_vector3d left;
			real_vector3d up;
			real_point3d position;
		};
	};
} real_matrix4x3;

typedef struct real_plane2d
{
	real_vector2d n;
	real d;
} real_plane2d;

typedef struct real_plane3d
{
	real_vector3d n;
	real d;
} real_plane3d;

typedef union real_rectangle2d
{
	real n[4];
	struct
	{
		real x0;
		real x1;
		real y0;
		real y1;
	};
} real_rectangle2d;

typedef union real_rectangle3d
{
	real n[6];
	struct
	{
		real x0;
		real x1;
		real y0;
		real y1;
		real z0;
		real z1;
	};
} real_rectangle3d;

typedef struct real_bounds
{
	real lower;
	real upper;
} real_bounds;

typedef struct angle_bounds
{
	real lower;
	real upper;
} angle_bounds;

#endif
