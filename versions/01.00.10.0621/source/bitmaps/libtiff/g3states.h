/* state tables for CCITT Group 3 and 4 decoding, made by mkg3states */
/*
 * Copyright (c) 1991, 1992 Sam Leffler
 * Copyright (c) 1991, 1992 Silicon Graphics, Inc.
 *
 * Permission to use, copy, modify, distribute, and sell this software and 
 * its documentation for any purpose is hereby granted without fee, provided
 * that (i) the above copyright notices and this permission notice appear in
 * all copies of the software and related documentation, and (ii) the names of
 * Sam Leffler and Silicon Graphics may not be used in any advertising or
 * publicity relating to the software without the specific, prior written
 * permission of Sam Leffler and Silicon Graphics.
 * 
 * THE SOFTWARE IS PROVIDED "AS-IS" AND WITHOUT WARRANTY OF ANY KIND, 
 * EXPRESS, IMPLIED OR OTHERWISE, INCLUDING WITHOUT LIMITATION, ANY 
 * WARRANTY OF MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE.  
 * 
 * IN NO EVENT SHALL SAM LEFFLER OR SILICON GRAPHICS BE LIABLE FOR
 * ANY SPECIAL, INCIDENTAL, INDIRECT OR CONSEQUENTIAL DAMAGES OF ANY KIND,
 * OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
 * WHETHER OR NOT ADVISED OF THE POSSIBILITY OF DAMAGE, AND ON ANY THEORY OF 
 * LIABILITY, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE 
 * OF THIS SOFTWARE.
 */

#ifndef _G3STATES_
#define	_G3STATES_

/* actions of the 2d decoder */
#define	MODE_NULL	0
#define	MODE_PASS	1
#define	MODE_HORIZ	2
#define	MODE_VERT_VL3	3
#define	MODE_VERT_VL2	4
#define	MODE_VERT_VL1	5
#define	MODE_VERT_V0	6
#define	MODE_VERT_VR1	7
#define	MODE_VERT_VR2	8
#define	MODE_VERT_VR3	9
#define	MODE_UNCOMP	10
#define	MODE_ERROR	11
#define	MODE_ERROR_1	12

/* actions of the decoder of uncompressed data */
#define	UNCOMP_INCOMP	0
#define	UNCOMP_RUN0	1
#define	UNCOMP_RUN1	2
#define	UNCOMP_RUN2	3
#define	UNCOMP_RUN3	4
#define	UNCOMP_RUN4	5
#define	UNCOMP_RUN5	6
#define	UNCOMP_RUN6	7
#define	UNCOMP_TRUN0	8
#define	UNCOMP_TRUN1	9
#define	UNCOMP_TRUN2	10
#define	UNCOMP_TRUN3	11
#define	UNCOMP_TRUN4	12
#define	UNCOMP_EOF	13
#define	UNCOMP_INVALID	14
#define	UNCOMP_EXIT	UNCOMP_TRUN0

/* actions of the 1d decoder: a run is an index into the code tables from one of these */
#define	ACT_INCOMP	0
#define	ACT_INVALID	1
#define	ACT_WRUNT	2
#define	ACT_BRUNT	106
#define	ACT_EOL		210

unsigned char TIFFFax2DMode[20][256] = {
#include "generated/g3states_2dmode.inl"
};
unsigned char TIFFFax2DNextState[20][256] = {
#include "generated/g3states_2dnextstate.inl"
};
unsigned char TIFFFaxUncompAction[20][256] = {
#include "generated/g3states_uncompaction.inl"
};
unsigned char TIFFFaxUncompNextState[20][256] = {
#include "generated/g3states_uncompnextstate.inl"
};
unsigned char TIFFFax1DAction[230][256] = {
#include "generated/g3states_1daction.inl"
};
unsigned char TIFFFax1DNextState[230][256] = {
#include "generated/g3states_1dnextstate.inl"
};
#endif
