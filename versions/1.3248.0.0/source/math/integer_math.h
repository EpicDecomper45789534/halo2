#pragma once

union point2d
{
	short n[2];
	struct
	{
		short x;
		short y;
	};
};

union rectangle2d
{
	short n[4];
	short m[2][2];
	struct
	{
		short y0;
		short x0;
		short y1;
		short x1;
	};
};

inline long short_fixed_to_long(short f)
{
	long result = f >> 8;

	return result;
}

rectangle2d *offset_rectangle2d(rectangle2d *rectangle, short dx, short dy);
