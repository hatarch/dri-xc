/**************************************************************************

Copyright 2000 Silicon Integrated Systems Corp, Inc., HsinChu, Taiwan.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sub license, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice (including the
next paragraph) shall be included in all copies or substantial portions
of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT.
IN NO EVENT SHALL PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/
/* $XFree86: xc/lib/GL/mesa/src/drv/sis/sis_linefunc.h,v 1.5 2000/09/26 15:56:48 tsi Exp $ */

/*
 * Authors:
 *    Sung-Ching Lin <sclin@sis.com.tw>
 *    Keith Whitwell <keithw@valinux.com>
 */

static inline void TAG(mmio_vertex)( float *MMIOBase, sisVertexPtr *v, int i ) 
{
   MMIOBase[(REG_3D_TSXa+(i)*0x30)/4] = v->v.x;
   MMIOBase[(REG_3D_TSYa+(i)*0x30)/4] = v->v.y;
   MMIOBase[(REG_3D_TSZa+(i)*0x30)/4] = v->v.z;

   if (SIS_STATES & (SIS_TEXTURE0|SIS_TEXTURE1|SIS_FOG|SIS_SPEC)) {
      MMIOBase[(REG_3D_TSWGa+(i)*0x30)/4] = v->v.w;

      ((DWORD *) MMIOBase)[(REG_3D_TSARGBa+(i)*0x30)/4] = *(DWORD *)v->v.color;

      if (SIS_STATES & SIS_FOG) {
      }

      if (SIS_STATES & SIS_SPEC) {
      }

      if (SIS_STATES & SIS_TEXTURE0) {
	 MMIOBase[(REG_3D_TSUAa+(i)*0x30)/4] = v->v.u0;
	 MMIOBase[(REG_3D_TSVAa+(i)*0x30)/4] = v->v.v0;
      }

      if (SIS_STATES & SIS_TEXTURE1)
      {
	 MMIOBase[(REG_3D_TSUBa+(i)*0x30)/4] = v->v.u1;
	 MMIOBase[(REG_3D_TSVBa+(i)*0x30)/4] = v->v.u2;
      }
   }
   else {
      ((DWORD *) MMIOBase)[(REG_3D_TSARGBa+(i)*0x30)/4] = *(DWORD *)v->tv.color;
   }
}


static void TAG (sis_mmio_line) (GLcontext * ctx, 
				 sisVertexPtr v0, 
				 sisVertexPtr v1 )
{
  XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
  __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;
  float *MMIOBase = (float *) GET_IOBase (hwcx);

  mWait3DCmdQueue (10 * 2 + 1);
  ((DWORD *) MMIOBase)[REG_3D_PrimitiveSet / 4] = hwcx->dwPrimitiveSet;
  TAG(mmio_vertex) (MMIOBase, vert0, 0);
  TAG(mmio_vertex) (MMIOBase, vert1, 1);
}



static void TAG (sis_mmio_tri) (GLcontext * ctx, 
				sisVertexPtr v0,
				sisVertexPtr v1,
				sisVertexPtr v2 )
{
  XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
  __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;
  float *MMIOBase = (float *) GET_IOBase (hwcx);
  
  mWait3DCmdQueue (10 * 3 + 1);
  ((DWORD *) MMIOBase)[REG_3D_PrimitiveSet / 4] = hwcx->dwPrimitiveSet;
  SIS_MMIO_WRITE_VERTEX (v0, 0);
  SIS_MMIO_WRITE_VERTEX (v1, 1);
  SIS_MMIO_WRITE_VERTEX (v2, 2);
}



static void TAG(init_mmio)( void )
{
   setup_tab[IND].line = TAG(sis_mmio_line);
   setup_tab[IND].triangle = TAG(sis_mmio_tri);
}

