#ifndef __S3TC_H__
#define __S3TC_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

typedef union S3TC_COLOR
{
	unsigned long color;
	struct
	{
		unsigned char b;
		unsigned char g;
		unsigned char r;
		unsigned char a;
	};
	unsigned char rgba[4];
} S3TC_COLOR;

typedef struct S3TCBlockRGB
{
	unsigned short rgb0;
	unsigned short rgb1;
	unsigned long pixbm;
} S3TCBlockRGB;

typedef struct S3TCBlockAlpha4
{
	unsigned short alphabm[4];
	S3TCBlockRGB rgb;
} S3TCBlockAlpha4;

typedef struct S3TCBlockAlpha3
{
	unsigned char alpha0;
	unsigned char alpha1;
	unsigned char alphabm[6];
	S3TCBlockRGB rgb;
} S3TCBlockAlpha3;

/* ---------- prototypes */

void EncodeBlockRGB(S3TC_COLOR *colorSrc, S3TCBlockRGB *pblockDst);
void EncodeBlockRGBColorKey(S3TC_COLOR *colorSrc, S3TCBlockRGB *pblockDst, unsigned char alphaKey);
void DecodeBlockRGB(S3TCBlockRGB *pblockSrc, S3TC_COLOR *colorDst);
void DecodeBlockRGB__single_pixel(S3TCBlockRGB const *pblockSrc, S3TC_COLOR *colorDst, short u, short v);
void EncodeBlockAlpha4(S3TC_COLOR *colorSrc, S3TCBlockAlpha4 *pblockDst);
void DecodeBlockAlpha4(S3TCBlockAlpha4 *pblockSrc, S3TC_COLOR *colorDst);
void DecodeBlockAlpha4__single_pixel(S3TCBlockAlpha4 const *pblockSrc, S3TC_COLOR *colorDst, short u, short v);
void EncodeBlockAlpha3(S3TC_COLOR *colorSrc, S3TCBlockAlpha3 *pblockDst);
void DecodeBlockAlpha3(S3TCBlockAlpha3 *pblockSrc, S3TC_COLOR *colorDst);
void DecodeBlockAlpha3__single_pixel(S3TCBlockAlpha3 const *pblockSrc, S3TC_COLOR *colorDst, short u, short v);

#endif
