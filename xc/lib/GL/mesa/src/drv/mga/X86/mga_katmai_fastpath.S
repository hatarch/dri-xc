/* -*- mode: c -*-
 * SSE assembly for the MGA fastpath
 *
 * Gareth Hughes <gareth@valinux.com>
 */

#include "assyntax.h"

	SEG_TEXT

/*
 * static void render_vb_triangles( struct vertex_buffer *VB,
 *				    GLuint start,
 *				    GLuint count,
 *				    GLuint parity )
 */

/* Parameter offsets
 */
#define	OFFSET_VB	8
#define	OFFSET_START	12
#define	OFFSET_COUNT	16
#define	OFFSET_PARITY	20

/* Parameters
 */
#define ARG_VB		REGOFF( OFFSET_VB, EBP )
#define ARG_START	REGOFF( OFFSET_START, EBP )
#define ARG_COUNT	REGOFF( OFFSET_COUNT, EBP )
#define ARG_PARITY	REGOFF( OFFSET_PARITY, EBP )

/* Structure offsets
 */
#define GL_CTX_DRIVER_CTX 	584

#define VB_GL_CTX		0
#define VB_DRIVER_DATA		8
#define VB_ELT_PTR		144

#define ELT_DATA		0

#define MGA_VB_VERTS		24

/* Local variables
 */
#define J		REGOFF( -4, EBP )
#define COUNT		REGOFF( -8, EBP )
#define VERTS		REGOFF( -12, EBP )
#define ELT		REGOFF( -16, EBP )
#define MMESA		REGOFF( -20, EBP )
#define ELT_J2		REGOFF( -24, EBP )
#define ELT_J1		REGOFF( -28, EBP )
#define ELT_J0		REGOFF( -32, EBP )
#define VERT_E2		REGOFF( -36, EBP )
#define VERT_E1		REGOFF( -40, EBP )
#define VERT_E0		REGOFF( -44, EBP )


GLOBAL GLNAME( mga_render_vb_triangles_v8_sse )
EXTERN GLNAME( mgaAllocVertexDwords )

/*
 * mga_render_vb_triangles_v8_sse
 *
 * This is a sample implementation of an SSE-optmized vertex buffer
 * rendering function for the MGA fastpath.  It is not fully optimized
 * yet, as I wanted to be able to debug it after plugging it into the
 * MGA driver.  When this code is up and running inside the driver,
 * further optimizations like instruction reordering for maximum decoder
 * throughput and balancing of port usage will be carried out.
 */

ALIGNTEXT16
GLNAME( mga_render_vb_triangles_v8_sse ):

   PUSH_L( EBP )
   MOV_L( ESP, EBP )
   SUB_L( CONST( 48 ), ESP )

   PUSH_L( EDI )
   PUSH_L( ESI )
   PUSH_L( EBX )

   /* Load verts
    */
   MOV_L( ARG_VB, EDX )
   MOV_L( REGOFF( VB_DRIVER_DATA, EDX ), EAX )
   MOV_L( REGOFF( MGA_VB_VERTS, EAX ), EAX )
   MOV_L( EAX, VERTS )

   /* Load elt
    */
   MOV_L( REGOFF( VB_ELT_PTR, EDX ), EAX )
   MOV_L( REGIND( EAX ), EAX )			/* elt->data offset = 0 */
   MOV_L( EAX, ELT )

   /* Load mmesa
    */
   MOV_L( REGIND( EDX ), EAX )			/* VB->ctx offset = 0 */
   MOV_L( REGOFF( GL_CTX_DRIVER_CTX, EAX ), EAX )
   MOV_L( EAX, MMESA )

   /* Load j
    */
   MOV_L( ARG_START, ECX )
   ADD_L( CONST( 2 ), ECX )
   MOV_L( ECX, J )

   /* Load count
    */
   MOV_L( ARG_COUNT, EDX )
   CMP_L( EDX, ECX )
   JAE( LLBL( rvbt_v8sse_done ) )
   MOV_L( EDX, COUNT )

   MOV_L( VERTS, ESI )
   MOV_L( ELT, EBX )

   /*
    * Loop prologue
    *
    * Here we prime the element indices and vertex pointers for
    * the main loop.
    */

   /* Load elts 0
    */
   MOV_L( REGBISD( EBX, ECX, 4, -8 ), EAX )	/* len=4  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J2 )				/* len=3  uops=1  port=4,5 */

   MOV_L( REGBISD( EBX, ECX, 4, -4 ), EAX )	/* len=4  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J1 )				/* len=3  uops=1  port=4,5 */

   MOV_L( REGBIS( EBX, ECX, 4), EAX )		/* len=3  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J0 )				/* len=3  uops=1  port=4,5 */

   ADD_L( CONST( 3 ), ECX )			/* len=6  uops=1  port=0,1 */

   /* Load verts 0
    */
   MOV_L( ELT_J2, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E2 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   MOV_L( ELT_J1, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E1 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   MOV_L( ELT_J0, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E0 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   /* Load elts 1
    */
   MOV_L( REGBISD( EBX, ECX, 4, -8 ), EAX )	/* len=4  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J2 )				/* len=3  uops=1  port=4,5 */

   MOV_L( REGBISD( EBX, ECX, 4, -4 ), EAX )	/* len=4  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J1 )				/* len=3  uops=1  port=4,5 */

   MOV_L( REGBIS( EBX, ECX, 4 ), EAX )		/* len=3  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J0 )				/* len=3  uops=1  port=4,5 */

   ADD_L( CONST( 3 ), ECX )			/* len=6  uops=1  port=0,1 */
   MOV_L( ECX, J )				/* len=3  uops=1  port=4,5 */

ALIGNTEXT16ifNOP
LLBL( rvbt_v8sse_loop ):

   /* Allocate new vertex space
    * FIXME: When we optimize this code, this function call will
    * be moved outside this tight loop...
    */
   MOV_L( CONST( 24 ), EAX )
   PUSH_L( EAX )
   MOV_L( MMESA, EDI )
   PUSH_L( EDI )
   CALL( mgaAllocVertexDwords )
   MOV_L( EAX, EDI )
   ADD_L( CONST( 8 ), ESP )

   /* Vertex 0
    */
   MOV_L( J, ECX )				/* len=3  uops=1  port=2 */

   MOV_L( VERT_E2, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM0 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM1 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM0, REGIND( EDI ) )		/* len=3  uops=2  port=4,5 */
   MOVNTPS( XMM1, REGOFF( 16, EDI ) )		/* len=4  uops=2  port=4,5 */

   MOV_L( ELT_J2, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E2 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   MOV_L( REGBISD( EBX, ECX, 4, -8 ), EAX )	/* len=4  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J2 )				/* len=3  uops=1  port=4,5 */

   /* Vertex 1
    */
   MOV_L( VERT_E1, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM2 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM3 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM2, REGOFF( 32, EDI ) )		/* len=4  uops=2  port=4,5 */
   MOVNTPS( XMM3, REGOFF( 48, EDI ) )		/* len=4  uops=2  port=4,5 */

   MOV_L( ELT_J1, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E1 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   MOV_L( REGBISD( EBX, ECX, 4, -4 ), EAX )	/* len=4  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J1 )				/* len=3  uops=1  port=4,5 */

   /* Vertex 2
    */
   MOV_L( VERT_E0, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM4 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM5 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM4, REGOFF( 64, EDI ) )		/* len=4  uops=2  port=4,5 */
   MOVNTPS( XMM5, REGOFF( 80, EDI ) )		/* len=4  uops=2  port=4,5 */

   MOV_L( ELT_J0, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E0 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   MOV_L( REGBIS( EBX, ECX, 4 ), EAX )		/* len=3  uops=1  port=2 */
   SHL_L( CONST( 6 ), EAX )			/* len=3  uops=1  port=0 */
   MOV_L( EAX, ELT_J0 )				/* len=3  uops=1  port=4,5 */

   ADD_L( CONST( 3 ), ECX )			/* len=6  uops=1  port=0,1 */

   /* Check loop counter
    */
   MOV_L( COUNT, EDX )				/* len=3  uops=1  port=2 */
   MOV_L( ECX, J )				/* len=3  uops=1  port=4,5 */
   CMP_L( EDX, ECX )				/* len=2  uops=1  port=0,1 */
   JB( LLBL( rvbt_v8sse_loop ) )		/* len=6  uops=1  port=1 */

   /*
    * Loop epilogue
    */

LLBL( rvbt_v8sse_end ):

   /* Allocate new vertex space
    * FIXME: When we optimize this code, this function call will
    * be moved outside this tight loop...
    */
   MOV_L( CONST( 48 ), EAX )
   PUSH_L( EAX )
   MOV_L( MMESA, EDI )
   PUSH_L( EDI )
   CALL( mgaAllocVertexDwords )
   MOV_L( EAX, EDI )
   ADD_L( CONST( 8 ), ESP )

   /* Vertex 0
    */
   MOV_L( VERT_E2, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM0 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM1 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM0, REGIND( EDI ) )		/* len=3  uops=2  port=4,5 */
   MOVNTPS( XMM1, REGOFF( 16, EDI ) )		/* len=4  uops=2  port=4,5 */

   MOV_L( ELT_J2, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E2 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   /* Vertex 1
    */
   MOV_L( VERT_E1, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM2 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM3 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM2, REGOFF( 32, EDI ) )		/* len=4  uops=2  port=4,5 */
   MOVNTPS( XMM3, REGOFF( 48, EDI ) )		/* len=4  uops=2  port=4,5 */

   MOV_L( ELT_J1, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E1 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   /* Vertex 2
    */
   MOV_L( VERT_E0, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM4 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM5 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM4, REGOFF( 64, EDI ) )		/* len=4  uops=2  port=4,5 */
   MOVNTPS( XMM5, REGOFF( 80, EDI ) )		/* len=4  uops=2  port=4,5 */

   MOV_L( ELT_J0, EAX )				/* len=3  uops=1  port=2 */
   LEA_L( REGBI( ESI, EAX ), EDX )		/* len=3  uops=1  port=0 */
   MOV_L( EDX, VERT_E0 )			/* len=3  uops=1  port=4,5 */
   PREFETCHNTA( REGIND( EDX ) )			/* len=3  uops=1  port=2 */

   /* FIXME: We can get rid of this in the loop epilogue.
    */
   ADD_L( CONST( 96 ), EDI )			/* len=6  uops=1  port=0,1 */

   /* Vertex 0
    */
   MOV_L( VERT_E2, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM0 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM1 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM0, REGIND( EDI ) )		/* len=3  uops=2  port=4,5 */
   MOVNTPS( XMM1, REGOFF( 16, EDI ) )		/* len=4  uops=2  port=4,5 */

   /* Vertex 1
    */
   MOV_L( VERT_E1, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM2 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM3 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM2, REGOFF( 32, EDI ) )		/* len=4  uops=2  port=4,5 */
   MOVNTPS( XMM3, REGOFF( 48, EDI ) )		/* len=4  uops=2  port=4,5 */

   /* Vertex 2
    */
   MOV_L( VERT_E0, EDX )			/* len=3  uops=1  port=2 */
   MOVAPS( REGIND( EDX ), XMM4 )		/* len=3  uops=2  port=2 */
   MOVAPS( REGOFF( 16, EDX ), XMM5 )		/* len=4  uops=2  port=2 */
   MOVNTPS( XMM4, REGOFF( 64, EDI ) )		/* len=4  uops=2  port=4,5 */
   MOVNTPS( XMM5, REGOFF( 80, EDI ) )		/* len=4  uops=2  port=4,5 */

   /*
    * End loop epilogue
    */

LLBL( rvbt_v8sse_done ):

   SFENCE					/* len=3  uops=1  port=4,5 */
   LEA_L( REGOFF( -60, EBP ), ESP )		/* len=3  uops=1  port=0 */

   POP_L( EBX )					/* len=1  uops=1  port=0,1,2 */
   POP_L( ESI )					/* len=1  uops=1  port=0,1,2 */
   POP_L( EDI )					/* len=1  uops=1  port=0,1,2 */

   MOV_L( EBP, ESP )				/* len=2  uops=1  port=0,1 */
   POP_L( EBP )					/* len=1  uops=1  port=0,1,2 */
   RET
