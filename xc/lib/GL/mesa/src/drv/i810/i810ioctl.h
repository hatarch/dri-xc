/* $XFree86: xc/lib/GL/mesa/src/drv/i810/i810ioctl.h,v 1.5 2000/10/24 22:45:01 dawes Exp $ */

#ifndef I810_IOCTL_H
#define I810_IOCTL_H

#include "i810context.h"


void i810EmitPrim( i810ContextPtr imesa );
void i810FlushPrims( i810ContextPtr mmesa ); 
void i810FlushPrimsLocked( i810ContextPtr mmesa );
void i810FlushPrimsGetBuffer( i810ContextPtr imesa );

void i810WaitAgeLocked( i810ContextPtr imesa, int age );
void i810WaitAge( i810ContextPtr imesa, int age );
void i810DmaFinish( i810ContextPtr imesa );
void i810RegetLockQuiescent( i810ContextPtr imesa );
void i810InitIoctlFuncs( GLcontext *ctx );
void i810CopyBuffer( const __DRIdrawablePrivate *dpriv );
void i810PageFlip( const __DRIdrawablePrivate *dpriv );
int i810_check_copy(int fd);

/* Can accomodate several state changes and primitive changes without
 * actually firing the buffer.
 */ 
#define I810_STATECHANGE(imesa, flag)				\
do {								\
   if (0) { fprintf(stderr, "I810_STATECHANGE in %s", __FUNCTION__);	\
            i810PrintDirty("", flag);	}				\
   if (imesa->vertex_low != imesa->vertex_last_prim)		\
      i810EmitPrim(imesa);					\
   imesa->dirty |= flag;					\
} while (0)							\


/* Fire the buffer no matter what.
 */
#define I810_FIREVERTICES(imesa)				\
do {								\
   if (imesa->vertex_buffer) {					\
      if (0) fprintf(stderr, "I810_FIREVERTICES in %s\n",	\
		     __FUNCTION__);				\
      i810FlushPrims(imesa);					\
   }								\
} while (0)

static __inline GLuint *i810AllocDmaLow( i810ContextPtr imesa, int bytes )
{
/*     fprintf(stderr, "%s: addr %x low %x high %x bytes %x\n",  */
/*  	   __FUNCTION__,  */
/*  	   imesa->vertex_addr, */
/*  	   imesa->vertex_low, imesa->vertex_high, bytes ); */

   if (imesa->vertex_low + bytes > imesa->vertex_high) 
      i810FlushPrimsGetBuffer( imesa );

   {
      GLuint *start = (GLuint *)(imesa->vertex_addr + imesa->vertex_low);
/*        fprintf(stderr, "alloc %d bytes low %d in %s\n", */
/*  		     bytes, imesa->vertex_low, __FUNCTION__);  */
      imesa->vertex_low += bytes;
      return start;
   }
}

#endif
