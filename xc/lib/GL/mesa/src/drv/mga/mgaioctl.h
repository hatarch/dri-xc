#ifndef MGA_IOCTL_H
#define MGA_IOCTL_H

#include "mgalib.h"

GLbitfield mgaClear( GLcontext *ctx, GLbitfield mask, GLboolean all,
		     GLint cx, GLint cy, GLint cw, GLint ch ); 


void mgaSwapBuffers( mgaContextPtr mmesa ); 



mgaUI32 *mgaAllocVertexDwords( mgaContextPtr mmesa, int dwords );


void mgaGetVertexDmaBuffer( mgaContextPtr mmesa ); 
void mgaGetILoadBuffer( mgaContextPtr mmesa );

void mgaFireILoadLocked( mgaContextPtr mmesa, 
			 GLuint x, GLuint y, GLuint width, GLuint height, 
			 GLuint offset, GLuint maccess );

void mgaWaitAgeLocked( mgaContextPtr mmesa, int age );
void mgaWaitAge( mgaContextPtr mmesa, int age );
void mgaRegetLockQuiescent( mgaContextPtr mmesa );

void mgaFlushVertices( mgaContextPtr mmesa ); 
void mgaFlushVerticesLocked( mgaContextPtr mmesa );

/* upload texture
 */

void mgaDDFinish( GLcontext *ctx );

void mgaDDInitIoctlFuncs( GLcontext *ctx );
 

#endif
