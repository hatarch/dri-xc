#ifndef MGA_IOCTL_H
#define MGA_IOCTL_H

#include "i810context.h"


GLuint *i810AllocPrimitiveVerts( i810ContextPtr mmesa, int dwords );

void i810GetGeneralDmaBuffer( i810ContextPtr mmesa ); 

void i810FlushVertices( i810ContextPtr mmesa ); 
void i810FlushVerticesLocked( i810ContextPtr mmesa );

void i810FlushGeneralLocked( i810ContextPtr imesa );

void i810DmaFinish( i810ContextPtr imesa );

void i810DDInitIoctlFuncs( GLcontext *ctx );


#endif
