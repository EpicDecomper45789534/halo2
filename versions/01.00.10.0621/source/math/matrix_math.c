/*
MATRIX_MATH.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\math\\matrix_math.c"
#else
#define THIS_FILE "math\\matrix_math.c"
#endif

/* ---------- public code */

void matrix4x3_identity(real_matrix4x3 *matrix)
{
	matrix->scale = 1.0f;
	matrix->n[0][0] = 1.0f;
	matrix->n[0][1] = 0.0f;
	matrix->n[0][2] = 0.0f;
	matrix->n[1][0] = 0.0f;
	matrix->n[1][1] = 1.0f;
	matrix->n[1][2] = 0.0f;
	matrix->n[2][0] = 0.0f;
	matrix->n[2][1] = 0.0f;
	matrix->n[2][2] = 1.0f;
	matrix->n[3][0] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][2] = 0.0f;
}

void matrix4x3_transpose(real_matrix4x3 *matrix)
{
	real swap;

	swap = matrix->n[1][0];
	matrix->n[1][0] = matrix->n[0][1];
	matrix->n[0][1] = swap;
	swap = matrix->n[2][0];
	matrix->n[2][0] = matrix->n[0][2];
	matrix->n[0][2] = swap;
	swap = matrix->n[2][1];
	matrix->n[2][1] = matrix->n[1][2];
	matrix->n[1][2] = swap;
}

void matrix4x3_inverse(real_matrix4x3 const *matrix, real_matrix4x3 *result)
{
	if (matrix->scale != 0.0f)
	{
		real x = -matrix->n[3][0];
		real y = -matrix->n[3][1];
		real z = -matrix->n[3][2];
		real swap;

		if (matrix->scale != 1.0f)
		{
			result->scale = 1.0f / matrix->scale;
			x *= result->scale;
			y *= result->scale;
			z *= result->scale;
		}
		else
		{
			result->scale = 1.0f;
		}

		result->n[0][0] = matrix->n[0][0];
		result->n[1][1] = matrix->n[1][1];
		result->n[2][2] = matrix->n[2][2];
		swap = matrix->n[1][0];
		result->n[1][0] = matrix->n[0][1];
		result->n[0][1] = swap;
		swap = matrix->n[2][0];
		result->n[2][0] = matrix->n[0][2];
		result->n[0][2] = swap;
		swap = matrix->n[2][1];
		result->n[2][1] = matrix->n[1][2];
		result->n[1][2] = swap;

		result->n[3][0] = x * result->n[0][0] + y * result->n[1][0] + z * result->n[2][0];
		result->n[3][1] = x * result->n[0][1] + y * result->n[1][1] + z * result->n[2][1];
		result->n[3][2] = x * result->n[0][2] + y * result->n[1][2] + z * result->n[2][2];
	}
	else
	{
		csmemset(result, 0, sizeof(*result));
	}
}

void matrix4x3_scale(real_matrix4x3 *matrix, real scale)
{
	matrix->scale = scale;
	matrix->n[0][0] = 1.0f;
	matrix->n[0][1] = 0.0f;
	matrix->n[0][2] = 0.0f;
	matrix->n[1][0] = 0.0f;
	matrix->n[1][1] = 1.0f;
	matrix->n[1][2] = 0.0f;
	matrix->n[2][0] = 0.0f;
	matrix->n[2][1] = 0.0f;
	matrix->n[2][2] = 1.0f;
	matrix->n[3][0] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][2] = 0.0f;
}

void matrix4x3_translation(real_matrix4x3 *matrix, real_point3d const *point)
{
	matrix->scale = 1.0f;
	matrix->n[0][0] = 1.0f;
	matrix->n[0][1] = 0.0f;
	matrix->n[0][2] = 0.0f;
	matrix->n[1][0] = 0.0f;
	matrix->n[1][1] = 1.0f;
	matrix->n[1][2] = 0.0f;
	matrix->n[2][0] = 0.0f;
	matrix->n[2][1] = 0.0f;
	matrix->n[2][2] = 1.0f;
	matrix->position = *point;
}

void matrix4x3_rotation_from_axis_and_angle(real_matrix4x3 *matrix, real_vector3d const *axis, real sine, real cosine)
{
	real_vector3d axis_squared;
	real_vector3d axis_sine;

	axis_squared.i = axis->i * axis->i;
	axis_squared.j = axis->j * axis->j;
	axis_squared.k = axis->k * axis->k;
	axis_sine.i = sine * axis->i;
	axis_sine.j = sine * axis->j;
	axis_sine.k = sine * axis->k;

	matrix->scale = 1.0f;
	matrix->n[0][0] = axis_squared.i + cosine * (1.0f - axis_squared.i);
	matrix->n[1][0] = matrix->n[0][1] = axis->i * axis->j * (1.0f - cosine);
	matrix->n[1][0] -= axis_sine.k;
	matrix->n[0][1] += axis_sine.k;
	matrix->n[1][1] = axis_squared.j + cosine * (1.0f - axis_squared.j);
	matrix->n[2][0] = matrix->n[0][2] = axis->k * axis->i * (1.0f - cosine);
	matrix->n[2][0] += axis_sine.j;
	matrix->n[0][2] -= axis_sine.j;
	matrix->n[2][2] = axis_squared.k + cosine * (1.0f - axis_squared.k);
	matrix->n[2][1] = matrix->n[1][2] = axis->j * axis->k * (1.0f - cosine);
	matrix->n[2][1] -= axis_sine.i;
	matrix->n[1][2] += axis_sine.i;
	matrix->n[3][2] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][0] = 0.0f;
}

void matrix4x3_rotation_from_quaternion(real_matrix4x3 *matrix, real_quaternion const *quaternion)
{
	real n = quaternion->v.i * quaternion->v.i + quaternion->v.j * quaternion->v.j + quaternion->v.k * quaternion->v.k + quaternion->w * quaternion->w;
	real scale = n != 0.0f ? 2.0f / n : 0.0f;
	real xs = quaternion->v.i * scale;
	real ys = quaternion->v.j * scale;
	real zs = quaternion->v.k * scale;
	real wx = quaternion->w * xs;
	real wy = quaternion->w * ys;
	real wz = quaternion->w * zs;
	real xx = quaternion->v.i * xs;
	real xy = quaternion->v.i * ys;
	real xz = quaternion->v.i * zs;
	real yy = quaternion->v.j * ys;
	real yz = quaternion->v.j * zs;
	real zz = quaternion->v.k * zs;

	matrix->scale = 1.0f;
	matrix->n[0][0] = 1.0f - (yy + zz);
	matrix->n[0][1] = xy - wz;
	matrix->n[0][2] = xz + wy;
	matrix->n[1][0] = xy + wz;
	matrix->n[1][1] = 1.0f - (xx + zz);
	matrix->n[1][2] = yz - wx;
	matrix->n[2][0] = xz - wy;
	matrix->n[2][1] = yz + wx;
	matrix->n[2][2] = 1.0f - (xx + yy);
	matrix->n[3][0] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][2] = 0.0f;
}

void matrix4x3_from_point_and_quaternion(real_matrix4x3 *matrix, real_point3d const *point, real_quaternion const *quaternion)
{
	matrix4x3_rotation_from_quaternion(matrix, quaternion);
	matrix->position = *point;
}

void matrix4x3_from_orientation(real_matrix4x3 *matrix, real_orientation const *orientation)
{
	matrix4x3_rotation_from_quaternion(matrix, &orientation->rotation);
	matrix->scale = orientation->scale;
	matrix->origin = orientation->translation;
}

void matrix4x3_to_point_and_vectors(real_matrix4x3 const *matrix, real_point3d *point, real_vector3d *forward, real_vector3d *up)
{
	*forward = matrix->forward;
	*up = matrix->up;
	*point = matrix->origin;
}

real_point3d *matrix4x3_transform_point(real_matrix4x3 const *matrix, real_point3d const *point, real_point3d *result)
{
	real x = point->x;
	real y = point->y;
	real z = point->z;

	if (matrix->scale != 1.0f)
	{
		x *= matrix->scale;
		y *= matrix->scale;
		z *= matrix->scale;
	}

	result->x = x * matrix->n[0][0] + y * matrix->n[1][0] + z * matrix->n[2][0] + matrix->n[3][0];
	result->y = x * matrix->n[0][1] + y * matrix->n[1][1] + z * matrix->n[2][1] + matrix->n[3][1];
	result->z = x * matrix->n[0][2] + y * matrix->n[1][2] + z * matrix->n[2][2] + matrix->n[3][2];

	return result;
}

real_vector3d *matrix4x3_transform_vector(real_matrix4x3 const *matrix, real_vector3d const *vector, real_vector3d *result)
{
	real i = vector->i;
	real j = vector->j;
	real k = vector->k;

	if (matrix->scale != 1.0f)
	{
		i *= matrix->scale;
		j *= matrix->scale;
		k *= matrix->scale;
	}

	result->i = i * matrix->n[0][0] + j * matrix->n[1][0] + k * matrix->n[2][0];
	result->j = i * matrix->n[0][1] + j * matrix->n[1][1] + k * matrix->n[2][1];
	result->k = i * matrix->n[0][2] + j * matrix->n[1][2] + k * matrix->n[2][2];

	return result;
}

real_vector3d *matrix4x3_transform_normal(real_matrix4x3 const *matrix, real_vector3d const *normal, real_vector3d *result)
{
	real i = normal->i;
	real j = normal->j;
	real k = normal->k;

	result->i = i * matrix->n[0][0] + j * matrix->n[1][0] + k * matrix->n[2][0];
	result->j = i * matrix->n[0][1] + j * matrix->n[1][1] + k * matrix->n[2][1];
	result->k = i * matrix->n[0][2] + j * matrix->n[1][2] + k * matrix->n[2][2];

	return result;
}

real_point3d *matrix4x3_inverse_transform_point(real_matrix4x3 const *matrix, real_point3d const *point, real_point3d *result)
{
	if (matrix->scale != 0.0f)
	{
		real x = point->x - matrix->n[3][0];
		real y = point->y - matrix->n[3][1];
		real z = point->z - matrix->n[3][2];

		if (matrix->scale != 1.0f)
		{
			real one_over_scale = 1.0f / matrix->scale;

			x *= one_over_scale;
			y *= one_over_scale;
			z *= one_over_scale;
		}

		result->x = x * matrix->n[0][0] + y * matrix->n[0][1] + z * matrix->n[0][2];
		result->y = x * matrix->n[1][0] + y * matrix->n[1][1] + z * matrix->n[1][2];
		result->z = x * matrix->n[2][0] + y * matrix->n[2][1] + z * matrix->n[2][2];
	}
	else
	{
		result->x = 0.0f;
		result->y = 0.0f;
		result->z = 0.0f;
	}

	return result;
}

real_vector3d *matrix4x3_inverse_transform_vector(real_matrix4x3 const *matrix, real_vector3d const *vector, real_vector3d *result)
{
	real i = vector->i;
	real j = vector->j;
	real k = vector->k;

	if (matrix->scale != 1.0f)
	{
		real one_over_scale = 1.0f / matrix->scale;

		i *= one_over_scale;
		j *= one_over_scale;
		k *= one_over_scale;
	}

	result->i = i * matrix->n[0][0] + j * matrix->n[0][1] + k * matrix->n[0][2];
	result->j = i * matrix->n[1][0] + j * matrix->n[1][1] + k * matrix->n[1][2];
	result->k = i * matrix->n[2][0] + j * matrix->n[2][1] + k * matrix->n[2][2];

	return result;
}

real_vector3d *matrix4x3_inverse_transform_normal(real_matrix4x3 const *matrix, real_vector3d const *normal, real_vector3d *result)
{
	real i = normal->i;
	real j = normal->j;
	real k = normal->k;

	result->i = i * matrix->n[0][0] + j * matrix->n[0][1] + k * matrix->n[0][2];
	result->j = i * matrix->n[1][0] + j * matrix->n[1][1] + k * matrix->n[1][2];
	result->k = i * matrix->n[2][0] + j * matrix->n[2][1] + k * matrix->n[2][2];

	return result;
}

void matrix4x3_multiply(real_matrix4x3 const *a, real_matrix4x3 const *b, real_matrix4x3 *result)
{
	real const *An = &a->forward.i;
	real const *Bn = &b->forward.i;
	real *Rn = &result->forward.i;
	real const *Ascl = &a->scale;

	__asm
	{
		mov ecx, An
		mov edx, Bn
		mov eax, Rn

		movss xmm2, [ecx + 0x20]
		movhps xmm2, [ecx + 0x18]
		movss xmm3, [edx]
		movss xmm4, [edx + 0x4]
		movss xmm0, [ecx]
		movhps xmm0, [ecx + 0x4]
		shufps xmm2, xmm2, 0x36
		shufps xmm3, xmm3, 0x0
		movss xmm1, [ecx + 0xc]
		movhps xmm1, [ecx + 0x10]
		shufps xmm4, xmm4, 0x0
		mulps xmm3, xmm0
		movss xmm5, [edx + 0x8]
		movss xmm6, [edx + 0xc]
		mulps xmm4, xmm1
		shufps xmm5, xmm5, 0x0
		mulps xmm5, xmm2
		shufps xmm6, xmm6, 0x0
		mulps xmm6, xmm0
		addps xmm3, xmm4
		movss xmm7, [edx + 0x10]
		movss xmm4, [edx + 0x1c]
		shufps xmm7, xmm7, 0x0
		addps xmm3, xmm5
		mulps xmm7, xmm1
		shufps xmm4, xmm4, 0x0
		movss xmm5, [edx + 0x14]
		shufps xmm5, xmm5, 0x0
		mulps xmm4, xmm1
		mulps xmm5, xmm2
		addps xmm6, xmm7
		movss xmm7, [edx + 0x18]
		movss [eax], xmm3
		movhps [eax + 0x4], xmm3
		addps xmm6, xmm5
		shufps xmm7, xmm7, 0x0
		movss xmm5, [edx + 0x20]
		mulps xmm7, xmm0
		shufps xmm5, xmm5, 0x0
		movss [eax + 0xc], xmm6
		mulps xmm5, xmm2
		addps xmm7, xmm4
		movhps [eax + 0x10], xmm6
		addps xmm7, xmm5
		shufps xmm7, xmm7, 0x8f
		movhps [eax + 0x18], xmm7
		movss [eax + 0x20], xmm7

		movss xmm3, [edx + 0x24]
		movss xmm4, [edx + 0x28]
		movss xmm5, [edx + 0x2c]
		shufps xmm3, xmm3, 0x0
		shufps xmm4, xmm4, 0x0
		shufps xmm5, xmm5, 0x0
		mulps xmm3, xmm0
		mulps xmm4, xmm1
		mulps xmm5, xmm2
		movss xmm6, [ecx + 0x24]
		addps xmm3, xmm4
		movhps xmm6, [ecx + 0x28]
		addps xmm3, xmm5
		mov ecx, Ascl
		movss xmm5, [ecx]
		shufps xmm5, xmm5, 0x0
		mulps xmm3, xmm5
		addps xmm3, xmm6
		movss [eax + 0x24], xmm3
		movhps [eax + 0x28], xmm3
	}

	result->scale = a->scale * b->scale;
}

real matrix3x3_determinant(real_matrix3x3 const *matrix)
{
	return matrix->n[0][0] * matrix->n[1][1] * matrix->n[2][2]
		+ matrix->n[0][1] * matrix->n[1][2] * matrix->n[2][0]
		+ matrix->n[0][2] * matrix->n[1][0] * matrix->n[2][1]
		- matrix->n[0][0] * matrix->n[1][2] * matrix->n[2][1]
		- matrix->n[0][1] * matrix->n[1][0] * matrix->n[2][2]
		- matrix->n[0][2] * matrix->n[1][1] * matrix->n[2][0];
}

real_matrix3x3 *matrix3x3_transpose(real_matrix3x3 const *matrix, real_matrix3x3 *result)
{
	if (matrix == result)
	{
		real swap;

		swap = matrix->n[0][1];
		result->n[0][1] = matrix->n[1][0];
		result->n[1][0] = swap;
		swap = matrix->n[0][2];
		result->n[0][2] = matrix->n[2][0];
		result->n[2][0] = swap;
		swap = matrix->n[1][2];
		result->n[1][2] = matrix->n[2][1];
		result->n[2][1] = swap;
	}
	else
	{
		result->n[0][0] = matrix->n[0][0];
		result->n[0][1] = matrix->n[1][0];
		result->n[0][2] = matrix->n[2][0];
		result->n[1][0] = matrix->n[0][1];
		result->n[1][1] = matrix->n[1][1];
		result->n[1][2] = matrix->n[2][1];
		result->n[2][0] = matrix->n[0][2];
		result->n[2][1] = matrix->n[1][2];
		result->n[2][2] = matrix->n[2][2];
	}

	return result;
}

real_matrix3x3 *matrix3x3_inverse(real_matrix3x3 const *matrix, real determinant, real_matrix3x3 *result)
{
	real_matrix3x3 copy;
	real oodeterminant;
	short i;
	short j;

	if (matrix == result)
	{
		copy = *matrix;
		matrix = &copy;
	}

	match_assert(THIS_FILE, 1235, !realcmp(determinant, 0.0f));

	oodeterminant = 1.0f / determinant;

	for (i = 0; i < 3; i++)
	{
		for (j = 0; j < 3; j++)
		{
			short i1 = i < 2 ? i + 1 : 0;
			short i2 = i > 0 ? i - 1 : 2;
			short j1 = j < 2 ? j + 1 : 0;
			short j2 = j > 0 ? j - 1 : 2;

			result->n[j][i] = (matrix->n[i1][j1] * matrix->n[i2][j2] - matrix->n[i1][j2] * matrix->n[i2][j1]) * oodeterminant;
		}
	}

	return result;
}

real_matrix3x3 *matrix3x3_from_axis_and_angle(real_matrix3x3 *matrix, real_vector3d const *axis, real sine, real cosine)
{
	real_vector3d axis_squared;
	real_vector3d axis_sine;

	axis_squared.i = axis->i * axis->i;
	axis_squared.j = axis->j * axis->j;
	axis_squared.k = axis->k * axis->k;
	axis_sine.i = sine * axis->i;
	axis_sine.j = sine * axis->j;
	axis_sine.k = sine * axis->k;

	matrix->n[0][0] = axis_squared.i + cosine * (1.0f - axis_squared.i);
	matrix->n[1][0] = matrix->n[0][1] = axis->i * axis->j * (1.0f - cosine);
	matrix->n[1][0] -= axis_sine.k;
	matrix->n[0][1] += axis_sine.k;
	matrix->n[1][1] = axis_squared.j + cosine * (1.0f - axis_squared.j);
	matrix->n[2][0] = matrix->n[0][2] = axis->k * axis->i * (1.0f - cosine);
	matrix->n[2][0] += axis_sine.j;
	matrix->n[0][2] -= axis_sine.j;
	matrix->n[2][2] = axis_squared.k + cosine * (1.0f - axis_squared.k);
	matrix->n[2][1] = matrix->n[1][2] = axis->j * axis->k * (1.0f - cosine);
	matrix->n[2][1] -= axis_sine.i;
	matrix->n[1][2] += axis_sine.i;

	return matrix;
}

real_matrix3x3 *matrix3x3_multiply(real_matrix3x3 const *a, real_matrix3x3 const *b, real_matrix3x3 *result)
{
	real_matrix3x3 copy;

	if (a == result)
	{
		copy = *a;
		a = &copy;
	}

	if (b == result)
	{
		copy = *b;
		b = &copy;
	}

	result->n[0][0] = a->n[0][0] * b->n[0][0] + a->n[1][0] * b->n[0][1] + a->n[2][0] * b->n[0][2];
	result->n[0][1] = a->n[0][1] * b->n[0][0] + a->n[1][1] * b->n[0][1] + a->n[2][1] * b->n[0][2];
	result->n[0][2] = a->n[0][2] * b->n[0][0] + a->n[1][2] * b->n[0][1] + a->n[2][2] * b->n[0][2];
	result->n[1][0] = a->n[0][0] * b->n[1][0] + a->n[1][0] * b->n[1][1] + a->n[2][0] * b->n[1][2];
	result->n[1][1] = a->n[0][1] * b->n[1][0] + a->n[1][1] * b->n[1][1] + a->n[2][1] * b->n[1][2];
	result->n[1][2] = a->n[0][2] * b->n[1][0] + a->n[1][2] * b->n[1][1] + a->n[2][2] * b->n[1][2];
	result->n[2][0] = a->n[0][0] * b->n[2][0] + a->n[1][0] * b->n[2][1] + a->n[2][0] * b->n[2][2];
	result->n[2][1] = a->n[0][1] * b->n[2][0] + a->n[1][1] * b->n[2][1] + a->n[2][1] * b->n[2][2];
	result->n[2][2] = a->n[0][2] * b->n[2][0] + a->n[1][2] * b->n[2][1] + a->n[2][2] * b->n[2][2];

	return result;
}

real_vector3d *matrix3x3_transform_vector(real_matrix3x3 const *matrix, real_vector3d const *vector, real_vector3d *result)
{
	real_vector3d copy;

	if (vector == result)
	{
		copy = *vector;
		vector = &copy;
	}

	result->i = vector->i * matrix->n[0][0] + vector->j * matrix->n[1][0] + vector->k * matrix->n[2][0];
	result->j = vector->i * matrix->n[0][1] + vector->j * matrix->n[1][1] + vector->k * matrix->n[2][1];
	result->k = vector->i * matrix->n[0][2] + vector->j * matrix->n[1][2] + vector->k * matrix->n[2][2];

	return result;
}

void matrix4x3_rotation_from_vectors(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up)
{
	matrix->scale = 1.0f;
	matrix->forward = *forward;
	cross_product3d(up, forward, &matrix->left);
	matrix->up = *up;
	set_real_point3d(&matrix->position, 0.0f, 0.0f, 0.0f);
}

void matrix4x3_rotation_from_angles(real_matrix4x3 *matrix, real yaw, real pitch, real roll)
{
	real a = cosine(roll);
	real b = sine(roll);
	real c = cosine(pitch);
	real d = sine(pitch);
	real e = cosine(yaw);
	real f = sine(yaw);
	real ad = a * d;
	real bd = b * d;

	matrix->scale = 1.0f;
	matrix->n[0][0] = c * e;
	matrix->n[0][1] = -bd * e + a * f;
	matrix->n[0][2] = ad * e + b * f;
	matrix->n[1][0] = -c * f;
	matrix->n[1][1] = bd * f + a * e;
	matrix->n[1][2] = -ad * f + b * e;
	matrix->n[2][0] = -d;
	matrix->n[2][1] = -b * c;
	matrix->n[2][2] = a * c;
	matrix->n[3][0] = 0.0f;
	matrix->n[3][1] = 0.0f;
	matrix->n[3][2] = 0.0f;
}

void matrix4x3_rotation_to_angles(real_matrix4x3 *matrix, real_euler_angles3d *angles)
{
	real tr_x;
	real tr_y;
	real C;

	angles->pitch = -arcsine(matrix->n[2][0]);
	C = cosine(angles->pitch);

	if (C > 0.0001)
	{
		tr_x = matrix->n[2][2] / C;
		tr_y = -matrix->n[2][1] / C;
		angles->roll = arctangent(tr_y, tr_x);

		tr_x = matrix->n[0][0] / C;
		tr_y = -matrix->n[1][0] / C;
		angles->yaw = arctangent(tr_y, tr_x);
	}
	else
	{
		angles->roll = 0.0f;

		tr_x = matrix->n[1][1];
		tr_y = matrix->n[0][1];
		angles->yaw = arctangent(tr_y, tr_x);
	}
}

void matrix4x3_rotation_to_quaternion(real_matrix4x3 const *matrix, real_quaternion *quaternion)
{
	real trace = matrix->matrix3x3.n[0][0] + matrix->matrix3x3.n[1][1] + matrix->matrix3x3.n[2][2];
	real s;

	if (trace > 0.0f)
	{
		s = square_root(trace + 1.0f);

		quaternion->w = s / 2.0f;
		s = 0.5f / s;

		quaternion->v.i = (matrix->matrix3x3.n[2][1] - matrix->matrix3x3.n[1][2]) * s;
		quaternion->v.j = (matrix->matrix3x3.n[0][2] - matrix->matrix3x3.n[2][0]) * s;
		quaternion->v.k = (matrix->matrix3x3.n[1][0] - matrix->matrix3x3.n[0][1]) * s;
	}
	else
	{
		short i;
		short j;
		short k;
		real_vector3d q;
		static short next_index[3] = { 1, 2, 0 };

		i = 0;
		if (matrix->matrix3x3.n[1][1] > matrix->matrix3x3.n[0][0])
		{
			i = 1;
		}
		if (matrix->matrix3x3.n[2][2] > matrix->matrix3x3.n[i][i])
		{
			i = 2;
		}
		j = next_index[i];
		k = next_index[j];

		s = square_root(matrix->matrix3x3.n[i][i] - (matrix->matrix3x3.n[j][j] + matrix->matrix3x3.n[k][k]) + 1.0f);
		q.n[i] = s * 0.5f;
		if (s != 0.0f)
		{
			s = 0.5f / s;
		}

		q.n[j] = (matrix->matrix3x3.n[j][i] + matrix->matrix3x3.n[i][j]) * s;
		q.n[k] = (matrix->matrix3x3.n[k][i] + matrix->matrix3x3.n[i][k]) * s;
		quaternion->w = (matrix->matrix3x3.n[k][j] - matrix->matrix3x3.n[j][k]) * s;
		quaternion->v.i = q.n[0];
		quaternion->v.j = q.n[1];
		quaternion->v.k = q.n[2];
	}
}

void matrix4x3_from_point_and_vectors(real_matrix4x3 *matrix, real_point3d const *point, real_vector3d const *forward, real_vector3d const *up)
{
	matrix4x3_rotation_from_vectors(matrix, forward, up);
	matrix->position = *point;
}

real_vector3d *vector_from_matrices4x3(real_matrix4x3 const *a, real_matrix4x3 const *b, real_vector3d *rotation)
{
	__declspec(align(8)) real_matrix4x3 b_inverse;
	__declspec(align(8)) real_matrix4x3 displacement_rotation_matrix;
	real_quaternion displacement_rotation_quaternion;
	real angle;

	matrix4x3_inverse(b, &b_inverse);
	matrix4x3_multiply(a, &b_inverse, &displacement_rotation_matrix);
	matrix4x3_rotation_to_quaternion(&displacement_rotation_matrix, &displacement_rotation_quaternion);
	quaternion_to_angle_and_vector(&displacement_rotation_quaternion, &angle, rotation);
	scale_vector3d(rotation, angle, rotation);

	return rotation;
}

real_plane3d *matrix4x3_transform_plane(real_matrix4x3 const *matrix, real_plane3d const *plane, real_plane3d *result)
{
	matrix4x3_transform_normal(matrix, &plane->n, &result->n);
	result->d = matrix->scale * plane->d + dot_product3d((real_vector3d const *)&matrix->position, &result->n);

	return result;
}

real_plane3d *matrix4x3_inverse_transform_plane(real_matrix4x3 const *matrix, real_plane3d const *plane, real_plane3d *result)
{
	if (matrix->scale != 0.0f)
	{
		result->d = plane->d - dot_product3d((real_vector3d const *)&matrix->position, &plane->n);

		if (matrix->scale != 1.0f)
		{
			result->d /= matrix->scale;
		}
	}
	else
	{
		result->d = 0.0f;
	}

	matrix4x3_inverse_transform_vector(matrix, &plane->n, &result->n);

	return result;
}

real_matrix3x3 *matrix3x3_from_forward_and_up(real_matrix3x3 *matrix, real_vector3d const *forward, real_vector3d const *up)
{
	matrix->forward = *forward;
	cross_product3d(up, forward, &matrix->left);
	matrix->up = *up;

	return matrix;
}

real_quaternion *matrix3x3_rotation_to_quaternion(real_matrix3x3 const *matrix, real_quaternion *quaternion)
{
	real trace = matrix->n[0][0] + matrix->n[1][1] + matrix->n[2][2];
	real s;

	if (trace > 0.0f)
	{
		s = square_root(trace + 1.0f);

		quaternion->w = s / 2.0f;
		s = 0.5f / s;

		quaternion->v.i = (matrix->n[2][1] - matrix->n[1][2]) * s;
		quaternion->v.j = (matrix->n[0][2] - matrix->n[2][0]) * s;
		quaternion->v.k = (matrix->n[1][0] - matrix->n[0][1]) * s;
	}
	else
	{
		short i;
		short j;
		short k;
		real_vector3d q;
		static short next_index[3] = { 1, 2, 0 };

		i = 0;
		if (matrix->n[1][1] > matrix->n[0][0])
		{
			i = 1;
		}
		if (matrix->n[2][2] > matrix->n[i][i])
		{
			i = 2;
		}
		j = next_index[i];
		k = next_index[j];

		s = square_root(matrix->n[i][i] - (matrix->n[j][j] + matrix->n[k][k]) + 1.0f);
		q.n[i] = s * 0.5f;
		if (s != 0.0f)
		{
			s = 0.5f / s;
		}

		q.n[j] = (matrix->n[j][i] + matrix->n[i][j]) * s;
		q.n[k] = (matrix->n[k][i] + matrix->n[i][k]) * s;
		quaternion->w = (matrix->n[k][j] - matrix->n[j][k]) * s;
		quaternion->v.i = q.n[0];
		quaternion->v.j = q.n[1];
		quaternion->v.k = q.n[2];
	}

	return quaternion;
}

void matrix4x3_from_plane(real_matrix4x3 *matrix, real_plane3d const *plane)
{
	real_vector3d forward;
	real_point3d origin;

	match_assert(THIS_FILE, 370, valid_real_plane3d(plane));

	perpendicular3d(&plane->n, &forward);
	normalize3d(&forward);

	origin.x = plane->n.i * plane->d;
	origin.y = plane->n.j * plane->d;
	origin.z = plane->n.k * plane->d;

	matrix4x3_from_point_and_vectors(matrix, &origin, &forward, &plane->n);
}
