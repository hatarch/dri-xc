/* $XFree86$ */
/**************************************************************************

Copyright 2002 Tungsten Graphics Inc, Cedar Park, TX.

All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
TUNGSTEN GRAPHICS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Keith Whitwell <keith@tungstengraphics.com>
 */

#include "r200_context.h"
#include "r200_ioctl.h"
#include "r200_sanity.h"

/* Set this '1' to get more verbiage.
 */
#define MORE_VERBOSE 0

#if MORE_VERBOSE
#define VERBOSE (R200_DEBUG & DEBUG_VERBOSE)
#define NORMAL  (1)
#else
#define VERBOSE 0
#define NORMAL  (R200_DEBUG & DEBUG_VERBOSE)
#endif


/* New (1.3) state mechanism.  3 commands (packet, scalar, vector) in
 * 1.3 cmdbuffers allow all previous state to be updated as well as
 * the tcl scalar and vector areas.  
 */
static struct { 
   int start; 
   int len; 
   const char *name;
} packet[R200_MAX_STATE_PACKETS] = {
   { R200_PP_MISC,7,"R200_PP_MISC" },
   { R200_PP_CNTL,3,"R200_PP_CNTL" },
   { R200_RB3D_COLORPITCH,1,"R200_RB3D_COLORPITCH" },
   { R200_RE_LINE_PATTERN,2,"R200_RE_LINE_PATTERN" },
   { R200_SE_LINE_WIDTH,1,"R200_SE_LINE_WIDTH" },
   { R200_PP_LUM_MATRIX,1,"R200_PP_LUM_MATRIX" },
   { R200_PP_ROT_MATRIX_0,2,"R200_PP_ROT_MATRIX_0" },
   { R200_RB3D_STENCILREFMASK,3,"R200_RB3D_STENCILREFMASK" },
   { R200_SE_VPORT_XSCALE,6,"R200_SE_VPORT_XSCALE" },
   { R200_SE_CNTL,2,"R200_SE_CNTL" },
   { R200_SE_CNTL_STATUS,1,"R200_SE_CNTL_STATUS" },
   { R200_RE_MISC,1,"R200_RE_MISC" },
   { R200_PP_TXFILTER_0,6,"R200_PP_TXFILTER_0" },
   { R200_PP_BORDER_COLOR_0,1,"R200_PP_BORDER_COLOR_0" },
   { R200_PP_TXFILTER_1,6,"R200_PP_TXFILTER_1" },
   { R200_PP_BORDER_COLOR_1,1,"R200_PP_BORDER_COLOR_1" },
   { R200_PP_TXFILTER_2,6,"R200_PP_TXFILTER_2" },
   { R200_PP_BORDER_COLOR_2,1,"R200_PP_BORDER_COLOR_2" },
   { R200_SE_ZBIAS_FACTOR,2,"R200_SE_ZBIAS_FACTOR" },
   { R200_SE_TCL_OUTPUT_VTX_FMT,11,"R200_SE_TCL_OUTPUT_VTX_FMT" },
   { R200_SE_TCL_MATERIAL_EMMISSIVE_RED,17,"R200_SE_TCL_MATERIAL_EMMISSIVE_RED" },
};

struct reg_names {
   int idx;
   const char *name;
};

static struct reg_names reg_names[] = {
   { R200_PP_MISC, "R200_PP_MISC" },
   { R200_PP_FOG_COLOR, "R200_PP_FOG_COLOR" },
   { R200_RE_SOLID_COLOR, "R200_RE_SOLID_COLOR" },
   { R200_RB3D_BLENDCNTL, "R200_RB3D_BLENDCNTL" },
   { R200_RB3D_DEPTHOFFSET, "R200_RB3D_DEPTHOFFSET" },
   { R200_RB3D_DEPTHPITCH, "R200_RB3D_DEPTHPITCH" },
   { R200_RB3D_ZSTENCILCNTL, "R200_RB3D_ZSTENCILCNTL" },
   { R200_PP_CNTL, "R200_PP_CNTL" },
   { R200_RB3D_CNTL, "R200_RB3D_CNTL" },
   { R200_RB3D_COLOROFFSET, "R200_RB3D_COLOROFFSET" },
   { R200_RB3D_COLORPITCH, "R200_RB3D_COLORPITCH" },
   { R200_SE_CNTL, "R200_SE_CNTL" },
   { R200_SE_COORD_FMT, "R200_SE_COORDFMT" },
   { R200_SE_CNTL_STATUS, "R200_SE_CNTL_STATUS" },
   { R200_RE_LINE_PATTERN, "R200_RE_LINE_PATTERN" },
   { R200_RE_LINE_STATE, "R200_RE_LINE_STATE" },
   { R200_SE_LINE_WIDTH, "R200_SE_LINE_WIDTH" },
   { R200_RB3D_STENCILREFMASK, "R200_RB3D_STENCILREFMASK" },
   { R200_RB3D_ROPCNTL, "R200_RB3D_ROPCNTL" },
   { R200_RB3D_PLANEMASK, "R200_RB3D_PLANEMASK" },
   { R200_SE_VPORT_XSCALE, "R200_SE_VPORT_XSCALE" },
   { R200_SE_VPORT_XOFFSET, "R200_SE_VPORT_XOFFSET" },
   { R200_SE_VPORT_YSCALE, "R200_SE_VPORT_YSCALE" },
   { R200_SE_VPORT_YOFFSET, "R200_SE_VPORT_YOFFSET" },
   { R200_SE_VPORT_ZSCALE, "R200_SE_VPORT_ZSCALE" },
   { R200_SE_VPORT_ZOFFSET, "R200_SE_VPORT_ZOFFSET" },
   { R200_RE_MISC, "R200_RE_MISC" },
   { R200_PP_TXFILTER_0, "R200_PP_TXFILTER_0" },
   { R200_PP_TXFILTER_1, "R200_PP_TXFILTER_1" },
   { R200_PP_TXFILTER_2, "R200_PP_TXFILTER_2" },
   { R200_PP_TXFORMAT_0, "R200_PP_TXFORMAT_0" },
   { R200_PP_TXFORMAT_1, "R200_PP_TXFORMAT_1" },
   { R200_PP_TXFORMAT_2, "R200_PP_TXFORMAT_3" },
   { R200_PP_TXOFFSET_0, "R200_PP_TXOFFSET_0" },
   { R200_PP_TXOFFSET_1, "R200_PP_TXOFFSET_1" },
   { R200_PP_TXOFFSET_2, "R200_PP_TXOFFSET_3" },
   { R200_PP_TXCBLEND_0, "R200_PP_TXCBLEND_0" },
   { R200_PP_TXCBLEND_1, "R200_PP_TXCBLEND_1" },
   { R200_PP_TXCBLEND_2, "R200_PP_TXCBLEND_3" },
   { R200_PP_TXABLEND_0, "R200_PP_TXABLEND_0" },
   { R200_PP_TXABLEND_1, "R200_PP_TXABLEND_1" },
   { R200_PP_TXABLEND_2, "R200_PP_TXABLEND_3" },
   { R200_PP_TFACTOR_0, "R200_PP_TFACTOR_0" },
   { R200_PP_TFACTOR_1, "R200_PP_TFACTOR_1" },
   { R200_PP_TFACTOR_2, "R200_PP_TFACTOR_3" },
   { R200_PP_BORDER_COLOR_0, "R200_PP_BORDER_COLOR_0" },
   { R200_PP_BORDER_COLOR_1, "R200_PP_BORDER_COLOR_1" },
   { R200_PP_BORDER_COLOR_2, "R200_PP_BORDER_COLOR_3" },
   { R200_SE_ZBIAS_FACTOR, "R200_SE_ZBIAS_FACTOR" },
   { R200_SE_ZBIAS_CONSTANT, "R200_SE_ZBIAS_CONSTANT" },
   { R200_SE_TCL_OUTPUT_VTX_FMT, "R200_SE_TCL_OUTPUT_VTXFMT" },
   { R200_SE_TCL_OUTPUT_VTX_SEL, "R200_SE_TCL_OUTPUT_VTXSEL" },
   { R200_SE_TCL_MATRIX_SELECT_0, "R200_SE_TCL_MATRIX_SELECT_0" },
   { R200_SE_TCL_MATRIX_SELECT_1, "R200_SE_TCL_MATRIX_SELECT_1" },
   { R200_SE_TCL_UCP_VERT_BLEND_CTL, "R200_SE_TCL_UCP_VERT_BLEND_CTL" },
   { R200_SE_TCL_TEXTURE_PROC_CTL, "R200_SE_TCL_TEXTURE_PROC_CTL" },
   { R200_SE_TCL_LIGHT_MODEL_CTL, "R200_SE_TCL_LIGHT_MODEL_CTL" },
   { R200_SE_TCL_PER_LIGHT_CTL_0, "R200_SE_TCL_PER_LIGHT_CTL_0" },
   { R200_SE_TCL_PER_LIGHT_CTL_1, "R200_SE_TCL_PER_LIGHT_CTL_1" },
   { R200_SE_TCL_PER_LIGHT_CTL_2, "R200_SE_TCL_PER_LIGHT_CTL_2" },
   { R200_SE_TCL_PER_LIGHT_CTL_3, "R200_SE_TCL_PER_LIGHT_CTL_3" },
   { R200_SE_TCL_MATERIAL_EMMISSIVE_RED, "R200_SE_TCL_EMMISSIVE_RED" },
   { R200_SE_TCL_MATERIAL_EMMISSIVE_GREEN, "R200_SE_TCL_EMMISSIVE_GREEN" },
   { R200_SE_TCL_MATERIAL_EMMISSIVE_BLUE, "R200_SE_TCL_EMMISSIVE_BLUE" },
   { R200_SE_TCL_MATERIAL_EMMISSIVE_ALPHA, "R200_SE_TCL_EMMISSIVE_ALPHA" },
   { R200_SE_TCL_MATERIAL_AMBIENT_RED, "R200_SE_TCL_AMBIENT_RED" },
   { R200_SE_TCL_MATERIAL_AMBIENT_GREEN, "R200_SE_TCL_AMBIENT_GREEN" },
   { R200_SE_TCL_MATERIAL_AMBIENT_BLUE, "R200_SE_TCL_AMBIENT_BLUE" },
   { R200_SE_TCL_MATERIAL_AMBIENT_ALPHA, "R200_SE_TCL_AMBIENT_ALPHA" },
   { R200_SE_TCL_MATERIAL_DIFFUSE_RED, "R200_SE_TCL_DIFFUSE_RED" },
   { R200_SE_TCL_MATERIAL_DIFFUSE_GREEN, "R200_SE_TCL_DIFFUSE_GREEN" },
   { R200_SE_TCL_MATERIAL_DIFFUSE_BLUE, "R200_SE_TCL_DIFFUSE_BLUE" },
   { R200_SE_TCL_MATERIAL_DIFFUSE_ALPHA, "R200_SE_TCL_DIFFUSE_ALPHA" },
   { R200_SE_TCL_MATERIAL_SPECULAR_RED, "R200_SE_TCL_SPECULAR_RED" },
   { R200_SE_TCL_MATERIAL_SPECULAR_GREEN, "R200_SE_TCL_SPECULAR_GREEN" },
   { R200_SE_TCL_MATERIAL_SPECULAR_BLUE, "R200_SE_TCL_SPECULAR_BLUE" },
   { R200_SE_TCL_MATERIAL_SPECULAR_ALPHA, "R200_SE_TCL_SPECULAR_ALPHA" },
   { R200_SE_TCL_SHININESS, "R200_SE_TCL_SHININESS" },
   { R200_SE_COORD_FMT, "R200_SE_COORD_FMT" }
};

static struct reg_names scalar_names[] = {
   { R200_SS_LIGHT_DCD_ADDR, "LIGHT_DCD" },
   { R200_SS_LIGHT_SPOT_EXPONENT_ADDR, "LIGHT_SPOT_EXPONENT" },
   { R200_SS_LIGHT_SPOT_CUTOFF_ADDR, "LIGHT_SPOT_CUTOFF" },
   { R200_SS_LIGHT_SPECULAR_THRESH_ADDR, "LIGHT_SPECULAR_THRESH" },
   { R200_SS_LIGHT_RANGE_CUTOFF_ADDR, "LIGHT_RANGE_CUTOFF" },
   { R200_SS_VERT_GUARD_CLIP_ADJ_ADDR, "VERT_GUARD_CLIP" },
   { R200_SS_VERT_GUARD_DISCARD_ADJ_ADDR, "VERT_GUARD_DISCARD" },
   { R200_SS_HORZ_GUARD_CLIP_ADJ_ADDR, "HORZ_GUARD_CLIP" },
   { R200_SS_HORZ_GUARD_DISCARD_ADJ_ADDR, "HORZ_GUARD_DISCARD" },
   { R200_SS_SHININESS, "SHININESS" },
   { 1000, "" },
};

/* Puff these out to make them look like normal (dword) registers.
 */
static struct reg_names vector_names[] = {
   { R200_VS_MATRIX_0_ADDR * 4, "MATRIX_0" },
   { R200_VS_MATRIX_1_ADDR * 4, "MATRIX_1" },
   { R200_VS_MATRIX_2_ADDR * 4, "MATRIX_2" },
   { R200_VS_MATRIX_3_ADDR * 4, "MATRIX_3" },
   { R200_VS_MATRIX_4_ADDR * 4, "MATRIX_4" },
   { R200_VS_MATRIX_5_ADDR * 4, "MATRIX_5" },
   { R200_VS_MATRIX_6_ADDR * 4, "MATRIX_6" },
   { R200_VS_MATRIX_7_ADDR * 4, "MATRIX_7" },
   { R200_VS_MATRIX_8_ADDR * 4, "MATRIX_8" },
   { R200_VS_MATRIX_9_ADDR * 4, "MATRIX_9" },
   { R200_VS_MATRIX_10_ADDR * 4, "MATRIX_10" },
   { R200_VS_MATRIX_11_ADDR * 4, "MATRIX_11" },
   { R200_VS_MATRIX_12_ADDR * 4, "MATRIX_12" },
   { R200_VS_MATRIX_13_ADDR * 4, "MATRIX_13" },
   { R200_VS_MATRIX_14_ADDR * 4, "MATRIX_14" },
   { R200_VS_MATRIX_15_ADDR * 4, "MATRIX_15" },
   { R200_VS_LIGHT_AMBIENT_ADDR * 4, "LIGHT_AMBIENT" },
   { R200_VS_LIGHT_DIFFUSE_ADDR * 4, "LIGHT_DIFFUSE" },
   { R200_VS_LIGHT_SPECULAR_ADDR * 4, "LIGHT_SPECULAR" },
   { R200_VS_LIGHT_DIRPOS_ADDR * 4, "LIGHT_DIRPOS" },
   { R200_VS_LIGHT_HWVSPOT_ADDR * 4, "LIGHT_HWVSPOT" },
   { R200_VS_LIGHT_ATTENUATION_ADDR * 4, "LIGHT_ATTENUATION" },
   { R200_VS_MATRIX_EYE2CLIP_ADDR * 4, "MATRIX_EYE2CLIP" },
   { R200_VS_UCP_ADDR * 4, "UCP" },
   { R200_VS_GLOBAL_AMBIENT_ADDR * 4, "GLOBAL_AMBIENT" },
   { R200_VS_FOG_PARAM_ADDR * 4, "FOG_PARAM" },
   { R200_VS_EYE_VECTOR_ADDR * 4, "EYE_VECTOR" },
   { 1000, "" },
};

union fi { float f; int i; };

struct reg {
   int idx; 
   struct reg_names *closest;
   int is_float;
   union fi current;
   union fi *values;
   int nvalues;
   int nalloc;
   float vmin, vmax;
};


static struct reg regs[Elements(reg_names)+1];
static struct reg scalars[64+1];
static struct reg vectors[128*4+1];

#define V_VTXFMT 0
#define V_MAX 1

static struct reg others[] = {
   { V_VTXFMT, 0, 0 },
   { -1 }
};

static int total, total_changed, bufs;

static void init_regs( void )
{
   struct reg_names *tmp;
   int i;

   for (i = 0 ; i < Elements(regs) ; i++) {
      regs[i].closest = &reg_names[i];
      regs[i].idx = reg_names[i].idx;
   }

   for (i = 0, tmp = scalar_names ; i < 64 ; i++) {
      if (tmp[1].idx == i) tmp++;
      scalars[i].idx = i;
      scalars[i].closest = tmp;
      scalars[i].is_float = 1;
   }

   for (i = 0, tmp = vector_names ; i < 128*4 ; i++) {
      if (tmp[1].idx == i) tmp++;
      vectors[i].closest = tmp;
      vectors[i].is_float = 1;
      vectors[i].idx = i;
   }

   regs[Elements(regs)-1].idx = -1;
   scalars[Elements(scalars)-1].idx = -1;
   vectors[Elements(vectors)-1].idx = -1;
}

static int find_or_add_value( struct reg *reg, int val )
{
   int j;

   for ( j = 0 ; j < reg->nvalues ; j++)
      if ( val == reg->values[j].i )
	 return 1;

   if (j == reg->nalloc) {
      reg->nalloc += 5;
      reg->nalloc *= 2;
      reg->values = (union fi *) realloc( reg->values, 
					  reg->nalloc * sizeof(union fi) );
   }

   reg->values[reg->nvalues++].i = val;
   return 0;
}

static struct reg *lookup_reg( struct reg *tab, int reg )
{
   int i;

   for (i = 0 ; tab[i].idx != -1 ; i++) {
      if (tab[i].idx == reg)
	 return &tab[i];
   }

   fprintf(stderr, "*** unknown reg %d\n", reg);
   return 0;
}


static const char *get_reg_name( struct reg *reg )
{
   static char tmp[80];

   if (reg->idx == reg->closest->idx) 
      return reg->closest->name;

   sprintf(tmp, "%s+%d", 
	   reg->closest->name, 
	   reg->idx - reg->closest->idx);
	 
   return tmp;
}

static int print_int_reg_assignment( struct reg *reg, int data )
{
   int changed = (reg->current.i != data);
   int ever_seen = find_or_add_value( reg, data );
   
   if (VERBOSE || (NORMAL && (changed || !ever_seen)))
       fprintf(stderr, "   %s <-- 0x%x", get_reg_name(reg), data);
       
   if (NORMAL) {
      if (!ever_seen) 
	 fprintf(stderr, " *** BRAND NEW VALUE");
      else if (changed) 
	 fprintf(stderr, " *** CHANGED"); 
   }
   
   reg->current.i = data;

   if (VERBOSE || (NORMAL && (changed || !ever_seen)))
      fprintf(stderr, "\n");

   return changed;
}


static int print_float_reg_assignment( struct reg *reg, float data )
{
   int changed = (reg->current.f != data);
   int newmin = (data < reg->vmin);
   int newmax = (data > reg->vmax);

   if (VERBOSE || (NORMAL && (newmin || newmax || changed)))
      fprintf(stderr, "   %s <-- %.3f", get_reg_name(reg), data);

   if (NORMAL) {
      if (newmin) {
	 fprintf(stderr, " *** NEW MIN (prev %.3f)", reg->vmin);
	 reg->vmin = data;
      }
      else if (newmax) {
	 fprintf(stderr, " *** NEW MAX (prev %.3f)", reg->vmax);
	 reg->vmax = data;
      }
      else if (changed) {
	 fprintf(stderr, " *** CHANGED");
      }
   }

   reg->current.f = data;

   if (VERBOSE || (NORMAL && (newmin || newmax || changed)))
      fprintf(stderr, "\n");

   return changed;
}

static int print_reg_assignment( struct reg *reg, int data )
{
   if (reg->is_float)
      return print_float_reg_assignment( reg, *(float *)&data );
   else
      return print_int_reg_assignment( reg, data );
}

static int r200_emit_packets( 
   drmR200CmdHeader header,
   drmR200CmdBuffer *cmdbuf )
{
   int id = (int)header.packet.packet_id;
   int sz = packet[id].len;
   int *data = (int *)cmdbuf->buf;
   int i;
   
   if (sz * sizeof(int) > cmdbuf->bufsz) {
      fprintf(stderr, "Packet overflows cmdbuf\n");      
      return -EINVAL;
   }

   if (VERBOSE) 
      fprintf(stderr, "Packet 0 reg %s nr %d\n", packet[id].name, sz );

   for ( i = 0 ; i < sz ; i++) {
      struct reg *reg = lookup_reg( regs, packet[id].start + i*4 );
      if (print_reg_assignment( reg, data[i] ))
	 total_changed++;
      total++;
   }

   cmdbuf->buf += sz * sizeof(int);
   cmdbuf->bufsz -= sz * sizeof(int);
   return 0;
}


static int r200_emit_scalars( 
   drmR200CmdHeader header,
   drmR200CmdBuffer *cmdbuf )
{
   int sz = header.scalars.count;
   int *data = (int *)cmdbuf->buf;
   int start = header.scalars.offset;
   int stride = header.scalars.stride;
   int i;

   if (VERBOSE)
      fprintf(stderr, "emit scalars, start %d stride %d nr %d (end %d)\n",
	      start, stride, sz, start + stride * sz);

   if (start + stride * sz > 64) {
      fprintf(stderr, "emit scalars OVERFLOW %d/%d/%d\n", start, stride, sz);
      return -1;
   }

   for (i = 0 ; i < sz ; i++, start += stride) {
      struct reg *reg = lookup_reg( scalars, start );
      if (print_reg_assignment( reg, data[i] ))
	 total_changed++;
      total++;
   }
	 
   cmdbuf->buf += sz * sizeof(int);
   cmdbuf->bufsz -= sz * sizeof(int);
   return 0;
}


/* Check: inf/nan/extreme-size?
 * Check: table start, end, nr, etc.
 */
static int r200_emit_vectors( 
   drmR200CmdHeader header,
   drmR200CmdBuffer *cmdbuf )
{
   int sz = header.vectors.count;
   int *data = (int *)cmdbuf->buf;
   int start = header.vectors.offset;
   int stride = header.vectors.stride;
   int i,j;

   if (VERBOSE)
      fprintf(stderr, "emit vectors, start %d stride %d nr %d (end %d)\n",
	      start, stride, sz, start + stride * sz);

   if (start + stride * (sz/4) > 128) {
      fprintf(stderr, "emit vectors OVERFLOW %d/%d/%d\n", start, stride, sz);
      return -1;
   }

   for (i = 0 ; i < sz ;  start += stride) {
      int changed = 0;
      for (j = 0 ; j < 4 ; i++,j++) {
	 struct reg *reg = lookup_reg( vectors, start*4+j );
	 if (print_reg_assignment( reg, data[i] ))
	    changed = 1;
      }
      if (changed)
	 total_changed += 4;
      total += 4;
   }
	 

   cmdbuf->buf += sz * sizeof(int);
   cmdbuf->bufsz -= sz * sizeof(int);
   return 0;
}


static int print_vertex_format( int vfmt )
{
   if (NORMAL) {
      fprintf(stderr, "   %s(%x): %s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s",
	      "vertex format",
	      vfmt,
	      "xy,",
	      (vfmt & R200_CP_VC_FRMT_Z) ? "z," : "",
	      (vfmt & R200_CP_VC_FRMT_W0) ? "w0," : "",
	      (vfmt & R200_CP_VC_FRMT_FPCOLOR) ? "fpcolor," : "",
	      (vfmt & R200_CP_VC_FRMT_FPALPHA) ? "fpalpha," : "",
	      (vfmt & R200_CP_VC_FRMT_PKCOLOR) ? "pkcolor," : "",
	      (vfmt & R200_CP_VC_FRMT_FPSPEC) ? "fpspec," : "",
	      (vfmt & R200_CP_VC_FRMT_FPFOG) ? "fpfog," : "",
	      (vfmt & R200_CP_VC_FRMT_PKSPEC) ? "pkspec," : "",
	      (vfmt & R200_CP_VC_FRMT_ST0) ? "st0," : "",
	      (vfmt & R200_CP_VC_FRMT_ST1) ? "st1," : "",
	      (vfmt & R200_CP_VC_FRMT_Q1) ? "q1," : "",
	      (vfmt & R200_CP_VC_FRMT_ST2) ? "st2," : "",
	      (vfmt & R200_CP_VC_FRMT_Q2) ? "q2," : "",
	      (vfmt & R200_CP_VC_FRMT_ST3) ? "st3," : "",
	      (vfmt & R200_CP_VC_FRMT_Q3) ? "q3," : "",
	      (vfmt & R200_CP_VC_FRMT_Q0) ? "q0," : "",
	      (vfmt & R200_CP_VC_FRMT_N0) ? "n0," : "",
	      (vfmt & R200_CP_VC_FRMT_XY1) ? "xy1," : "",
	      (vfmt & R200_CP_VC_FRMT_Z1) ? "z1," : "",
	      (vfmt & R200_CP_VC_FRMT_W1) ? "w1," : "",
	      (vfmt & R200_CP_VC_FRMT_N1) ? "n1," : "");

   
      if (!find_or_add_value( &others[V_VTXFMT], vfmt ))
	 fprintf(stderr, " *** NEW VALUE");

      fprintf(stderr, "\n");
   }

   return 0;
}

static char *primname[0xf] = {
   "NONE",
   "POINT",
   "LINE",
   "LINE_STRIP",
   "TRI_LIST",
   "TRI_FAN",
   "TRI_STRIP",
   "TRI_TYPE_2",
   "RECT_LIST",
   "3VRT_POINT_LIST",
   "3VRT_LINE_LIST",
};

static int print_prim_and_flags( int prim )
{
   int numverts;
   
   if (NORMAL)
      fprintf(stderr, "   %s(%x): %s%s%s%s%s%s%s\n",
	      "prim flags",
	      prim,
	      ((prim & 0x30) == R200_CP_VC_CNTL_PRIM_WALK_IND) ? "IND," : "",
	      ((prim & 0x30) == R200_CP_VC_CNTL_PRIM_WALK_LIST) ? "LIST," : "",
	      ((prim & 0x30) == R200_CP_VC_CNTL_PRIM_WALK_RING) ? "RING," : "",
	      (prim & R200_CP_VC_CNTL_COLOR_ORDER_RGBA) ? "RGBA," : "BGRA, ",
	      (prim & R200_CP_VC_CNTL_MAOS_ENABLE) ? "MAOS," : "",
	      (prim & R200_CP_VC_CNTL_VTX_FMT_R200_MODE) ? "R200," : "",
	      (prim & R200_CP_VC_CNTL_TCL_ENABLE) ? "TCL," : "");

   if ((prim & 0xf) > R200_CP_VC_CNTL_PRIM_TYPE_3VRT_LINE_LIST) {
      fprintf(stderr, "   *** Bad primitive: %x\n", prim & 0xf);
      return -1;
   }

   numverts = prim>>16;
   
   if (NORMAL)
      fprintf(stderr, "   prim: %s numverts %d\n", primname[prim&0xf], numverts);

   switch (prim & 0xf) {
   case R200_CP_VC_CNTL_PRIM_TYPE_NONE:
   case R200_CP_VC_CNTL_PRIM_TYPE_POINT:
      if (numverts < 1) {
	 fprintf(stderr, "Bad nr verts for line %d\n", numverts);
	 return -1;
      }
      break;
   case R200_CP_VC_CNTL_PRIM_TYPE_LINE:
      if ((numverts & 1) || numverts == 0) {
	 fprintf(stderr, "Bad nr verts for line %d\n", numverts);
	 return -1;
      }
      break;
   case R200_CP_VC_CNTL_PRIM_TYPE_LINE_STRIP:
      if (numverts < 2) {
	 fprintf(stderr, "Bad nr verts for line_strip %d\n", numverts);
	 return -1;
      }
      break;
   case R200_CP_VC_CNTL_PRIM_TYPE_TRI_LIST:
   case R200_CP_VC_CNTL_PRIM_TYPE_3VRT_POINT_LIST:
   case R200_CP_VC_CNTL_PRIM_TYPE_3VRT_LINE_LIST:
   case R200_CP_VC_CNTL_PRIM_TYPE_RECT_LIST:
      if (numverts % 3 || numverts == 0) {
	 fprintf(stderr, "Bad nr verts for tri %d\n", numverts);
	 return -1;
      }
      break;
   case R200_CP_VC_CNTL_PRIM_TYPE_TRI_FAN:
   case R200_CP_VC_CNTL_PRIM_TYPE_TRI_STRIP:
      if (numverts < 3) {
	 fprintf(stderr, "Bad nr verts for strip/fan %d\n", numverts);
	 return -1;
      }
      break;
   default:
      fprintf(stderr, "Bad primitive\n");
      return -1;
   }	
   return 0;
}

/* build in knowledge about each packet type
 */
static int r200_emit_packet3( drmR200CmdBuffer *cmdbuf )
{
   int cmdsz;
   int *cmd = (int *)cmdbuf->buf;
   int *tmp;
   int i, stride, size, start;

   cmdsz = 2 + ((cmd[0] & R200_CP_PACKET_COUNT_MASK) >> 16);

   if ((cmd[0] & R200_CP_PACKET_MASK) != R200_CP_PACKET3 ||
       cmdsz * 4 > cmdbuf->bufsz ||
       cmdsz > R200_CP_PACKET_MAX_DWORDS) {
      fprintf(stderr, "Bad packet\n");
      return -EINVAL;
   }

   switch( cmd[0] & ~R200_CP_PACKET_COUNT_MASK ) {
   case R200_CP_PACKET3_NOP:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_NOP, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_NEXT_CHAR:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_NEXT_CHAR, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_PLY_NEXTSCAN:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_PLY_NEXTSCAN, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_SET_SCISSORS:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_SET_SCISSORS, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_3D_RNDR_GEN_INDX_PRIM:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_3D_RNDR_GEN_INDX_PRIM, %d dwords\n",
	      cmdsz);
      break;
   case R200_CP_PACKET3_LOAD_MICROCODE:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_LOAD_MICROCODE, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_WAIT_FOR_IDLE:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_WAIT_FOR_IDLE, %d dwords\n", cmdsz);
      break;

   case R200_CP_PACKET3_3D_DRAW_VBUF:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_3D_DRAW_VBUF, %d dwords\n", cmdsz);
      print_vertex_format(cmd[1]);
      print_prim_and_flags(cmd[2]);
      break;

   case R200_CP_PACKET3_3D_DRAW_IMMD:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_3D_DRAW_IMMD, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_3D_DRAW_INDX: {
      int neltdwords;
      if (NORMAL)
	 fprintf(stderr, "PACKET3_3D_DRAW_INDX, %d dwords\n", cmdsz);
      print_vertex_format(cmd[1]);
      print_prim_and_flags(cmd[2]);
      neltdwords = cmd[2]>>16;
      neltdwords += neltdwords & 1;
      neltdwords /= 2;
      if (neltdwords + 3 != cmdsz)
	 fprintf(stderr, "Mismatch in DRAW_INDX, %d vs cmdsz %d\n",
		 neltdwords, cmdsz);
      break;
   }
   case R200_CP_PACKET3_LOAD_PALETTE:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_LOAD_PALETTE, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_3D_LOAD_VBPNTR:
      if (NORMAL) {
	 fprintf(stderr, "PACKET3_3D_LOAD_VBPNTR, %d dwords\n", cmdsz);
	 fprintf(stderr, "   nr arrays: %d\n", cmd[1]);
      }

      if (cmd[1]/2 + cmd[1]%2 != cmdsz - 3) {
	 fprintf(stderr, "  ****** MISMATCH %d/%d *******\n",
		 cmd[1]/2 + cmd[1]%2 + 3, cmdsz);
	 return -EINVAL;
      }

      if (NORMAL) {
	 tmp = cmd+2;
	 for (i = 0 ; i < cmd[1] ; i++) {
	    if (i & 1) {
	       stride = (tmp[0]>>24) & 0xff;
	       size = (tmp[0]>>16) & 0xff;
	       start = tmp[2];
	       tmp += 3;
	    }
	    else {
	       stride = (tmp[0]>>8) & 0xff;
	       size = (tmp[0]) & 0xff;
	       start = tmp[1];
	    }
	    fprintf(stderr, "   array %d: start 0x%x vsize %d vstride %d\n",
		    i, start, size, stride );
	 }
      }
      break;
   case R200_CP_PACKET3_CNTL_PAINT:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_PAINT, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_CNTL_BITBLT:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_BITBLT, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_CNTL_SMALLTEXT:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_SMALLTEXT, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_CNTL_HOSTDATA_BLT:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_HOSTDATA_BLT, %d dwords\n", 
	      cmdsz);
      break;
   case R200_CP_PACKET3_CNTL_POLYLINE:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_POLYLINE, %d dwords\n", cmdsz);
      break;
   case R200_CP_PACKET3_CNTL_POLYSCANLINES:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_POLYSCANLINES, %d dwords\n", 
	      cmdsz);
      break;
   case R200_CP_PACKET3_CNTL_PAINT_MULTI:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_PAINT_MULTI, %d dwords\n", 
	      cmdsz);
      break;
   case R200_CP_PACKET3_CNTL_BITBLT_MULTI:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_BITBLT_MULTI, %d dwords\n", 
	      cmdsz);
      break;
   case R200_CP_PACKET3_CNTL_TRANS_BITBLT:
      if (NORMAL)
	 fprintf(stderr, "PACKET3_CNTL_TRANS_BITBLT, %d dwords\n", 
	      cmdsz);
      break;
   default:
      fprintf(stderr, "UNKNOWN PACKET, %d dwords\n", cmdsz);
      break;
   }
      
   cmdbuf->buf += cmdsz * 4;
   cmdbuf->bufsz -= cmdsz * 4;
   return 0;
}


/* Check cliprects for bounds, then pass on to above:
 */
static int r200_emit_packet3_cliprect( drmR200CmdBuffer *cmdbuf )
{   
   XF86DRIClipRectRec *boxes = (XF86DRIClipRectRec *)cmdbuf->boxes;
   int i = 0;

   if (NORMAL) {
      do {
	 if ( i < cmdbuf->nbox ) {
	    fprintf(stderr, "Emit box %d/%d %d,%d %d,%d\n",
		    i, cmdbuf->nbox,
		    boxes[i].x1, boxes[i].y1, boxes[i].x2, boxes[i].y2);
	 }
      } while ( ++i < cmdbuf->nbox );
   }

   if (cmdbuf->nbox == 1)
      cmdbuf->nbox = 0;

   return r200_emit_packet3( cmdbuf );
}


int r200SanityCmdBuffer( r200ContextPtr rmesa,
			   int nbox,
			   XF86DRIClipRectRec *boxes )
{
   int idx;
   drmR200CmdBuffer cmdbuf;
   drmR200CmdHeader header;
   static int inited = 0;

   if (!inited) {
      init_regs();
      inited = 1;
   }

   cmdbuf.buf = rmesa->store.cmd_buf;
   cmdbuf.bufsz = rmesa->store.cmd_used;
   cmdbuf.boxes = (drmClipRect *)boxes;
   cmdbuf.nbox = nbox;

   while ( cmdbuf.bufsz >= sizeof(header) ) {
		
      header.i = *(int *)cmdbuf.buf;
      cmdbuf.buf += sizeof(header);
      cmdbuf.bufsz -= sizeof(header);

      switch (header.header.cmd_type) {
      case R200_CMD_PACKET: 
	 if (r200_emit_packets( header, &cmdbuf )) {
	    fprintf(stderr,"r200_emit_packets failed\n");
	    return -EINVAL;
	 }
	 break;

      case R200_CMD_SCALARS:
	 if (r200_emit_scalars( header, &cmdbuf )) {
	    fprintf(stderr,"r200_emit_scalars failed\n");
	    return -EINVAL;
	 }
	 break;

      case R200_CMD_VECTORS:
	 if (r200_emit_vectors( header, &cmdbuf )) {
	    fprintf(stderr,"r200_emit_vectors failed\n");
	    return -EINVAL;
	 }
	 break;

      case R200_CMD_DMA_DISCARD:
	 idx = header.dma.buf_idx;
	 if (NORMAL)
	    fprintf(stderr, "R200_CMD_DMA_DISCARD buf %d\n", idx);
	 bufs++;
	 break;

      case R200_CMD_PACKET3:
	 if (r200_emit_packet3( &cmdbuf )) {
	    fprintf(stderr,"r200_emit_packet3 failed\n");
	    return -EINVAL;
	 }
	 break;

      case R200_CMD_PACKET3_CLIP:
	 if (r200_emit_packet3_cliprect( &cmdbuf )) {
	    fprintf(stderr,"r200_emit_packet3_clip failed\n");
	    return -EINVAL;
	 }
	 break;

      default:
	 fprintf(stderr,"bad cmd_type %d at %p\n", 
		   header.header.cmd_type,
		   cmdbuf.buf - sizeof(header));
	 return -EINVAL;
      }
   }

   if (NORMAL)
   {
      static int n = 0;
      n++;
      if (n == 10) {
	 fprintf(stderr, "Bufs %d Total emitted %d real changes %d (%.2f%%)\n",
		 bufs,
		 total, total_changed, 
		 ((float)total_changed/(float)total*100.0));
	 fprintf(stderr, "Total emitted per buf: %.2f\n",
		 (float)total/(float)bufs);
	 fprintf(stderr, "Real changes per buf: %.2f\n",
		 (float)total_changed/(float)bufs);

	 bufs = n = total = total_changed = 0;
      }
   }

   return 0;
}
