/* $XFree86: xc/lib/GL/mesa/src/drv/i810/i810ioctl.c,v 1.5 2001/03/21 16:14:21 dawes Exp $ */

#include <stdio.h>
#include <unistd.h>

#include "glheader.h"
#include "mtypes.h"
#include "macros.h"
#include "dd.h"
#include "swrast/swrast.h"

#include "mm.h"
#include "i810context.h"
#include "i810ioctl.h"
#include "i810state.h"

#include "drm.h"
#include <sys/ioctl.h>

static drmBufPtr i810_get_buffer_ioctl( i810ContextPtr imesa )
{
   drm_i810_dma_t dma;
   drmBufPtr buf;
   int retcode, i = 0;
   
   while (1) {
      retcode = ioctl(imesa->driFd, DRM_IOCTL_I810_GETBUF, &dma);

      if (dma.granted == 1 && retcode == 0) 
	 break;
      
      if (++i > 1000) {
	 ioctl(imesa->driFd, DRM_IOCTL_I810_FLUSH);
	 i = 0;
      }
   }

   buf = &(imesa->i810Screen->bufs->list[dma.request_idx]);
   buf->idx = dma.request_idx;
   buf->used = 0;
   buf->total = dma.request_size;

   if(imesa->i810Screen->use_copy_buf != 1) 
       buf->address = (drmAddress)dma.virtual;

   return buf;
}



#define DEPTH_SCALE ((1<<16)-1)

static void i810Clear( GLcontext *ctx, GLbitfield mask, GLboolean all,
		       GLint cx, GLint cy, GLint cw, GLint ch ) 
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   __DRIdrawablePrivate *dPriv = imesa->driDrawable;
   const GLuint colorMask = *((GLuint *) &ctx->Color.ColorMask);
   drm_i810_clear_t clear;
   int i;

   clear.flags = 0;
   clear.clear_color = imesa->ClearColor;
   clear.clear_depth = (GLuint) (ctx->Depth.Clear * DEPTH_SCALE);

   I810_FIREVERTICES( imesa );
	
   if ((mask & DD_FRONT_LEFT_BIT) && colorMask == ~0) {
      clear.flags |= I810_FRONT;
      mask &= ~DD_FRONT_LEFT_BIT;
   }

   if ((mask & DD_BACK_LEFT_BIT) && colorMask == ~0) {
      clear.flags |= I810_BACK;
      mask &= ~DD_BACK_LEFT_BIT;
   }

   if (mask & DD_DEPTH_BIT) {
      if (ctx->Depth.Mask) 
	 clear.flags |= I810_DEPTH;
      mask &= ~DD_DEPTH_BIT;
   }

   if (clear.flags) {
      LOCK_HARDWARE( imesa );

      /* flip top to bottom */
      cy = dPriv->h-cy-ch;
      cx += imesa->drawX;
      cy += imesa->drawY;

      for (i = 0 ; i < imesa->numClipRects ; ) 
      { 	 
	 int nr = MIN2(i + I810_NR_SAREA_CLIPRECTS, imesa->numClipRects);
	 XF86DRIClipRectRec *box = imesa->pClipRects;	 
	 drm_clip_rect_t *b = imesa->sarea->boxes;
	 int n = 0;

	 if (!all) {
	    for ( ; i < nr ; i++) {
	       GLint x = box[i].x1;
	       GLint y = box[i].y1;
	       GLint w = box[i].x2 - x;
	       GLint h = box[i].y2 - y;

	       if (x < cx) w -= cx - x, x = cx; 
	       if (y < cy) h -= cy - y, y = cy;
	       if (x + w > cx + cw) w = cx + cw - x;
	       if (y + h > cy + ch) h = cy + ch - y;
	       if (w <= 0) continue;
	       if (h <= 0) continue;

	       b->x1 = x;
	       b->y1 = y;
	       b->x2 = x + w;
	       b->y2 = y + h;
	       b++;
	       n++;
	    }
	 } else {
	    for ( ; i < nr ; i++) {
	       *b++ = *(drm_clip_rect_t *)&box[i];
	       n++;
	    }
	 }

	 imesa->sarea->nbox = n;
	 ioctl(imesa->driFd, DRM_IOCTL_I810_CLEAR, &clear);
      }

      UNLOCK_HARDWARE( imesa );
      imesa->upload_cliprects = GL_TRUE;
   }

   if (mask) 
      _swrast_Clear( ctx, mask, all, cx, cy, cw, ch );
}




/*
 * Copy the back buffer to the front buffer. 
 */
void i810CopyBuffer( const __DRIdrawablePrivate *dPriv ) 
{
   i810ContextPtr imesa;
   XF86DRIClipRectPtr pbox;
   int nbox, i, tmp;

   assert(dPriv);
   assert(dPriv->driContextPriv);
   assert(dPriv->driContextPriv->driverPrivate);

   imesa = (i810ContextPtr) dPriv->driContextPriv->driverPrivate;

   I810_FIREVERTICES( imesa );
   LOCK_HARDWARE( imesa );
   
   pbox = dPriv->pClipRects;
   nbox = dPriv->numClipRects;

   for (i = 0 ; i < nbox ; )
   {
      int nr = MIN2(i + I810_NR_SAREA_CLIPRECTS, dPriv->numClipRects);
      XF86DRIClipRectRec *b = (XF86DRIClipRectRec *)imesa->sarea->boxes;

      imesa->sarea->nbox = nr - i;

      for ( ; i < nr ; i++) 
	 *b++ = pbox[i];

      ioctl(imesa->driFd, DRM_IOCTL_I810_SWAP);
   }

   tmp = GET_ENQUEUE_AGE(imesa);
   UNLOCK_HARDWARE( imesa );

   /* multiarb will suck the life out of the server without this throttle:
    */
   if (GET_DISPATCH_AGE(imesa) < imesa->lastSwap) {
      i810WaitAge(imesa, imesa->lastSwap);
   }

   imesa->lastSwap = tmp;
   imesa->upload_cliprects = GL_TRUE;
}


/*
 * XXX implement when full-screen extension is done.
 */
void i810PageFlip( const __DRIdrawablePrivate *dPriv ) 
{
   (void) dPriv;
   _mesa_problem(NULL, "i810PageFlip should not be called!\n");
   return;
}


/* This waits for *everybody* to finish rendering -- overkill.
 */
void i810DmaFinish( i810ContextPtr imesa  ) 
{
   I810_FIREVERTICES( imesa );

   if (imesa->sarea->last_quiescent != imesa->sarea->last_enqueue) {     
      LOCK_HARDWARE( imesa );
      i810RegetLockQuiescent( imesa );
      UNLOCK_HARDWARE( imesa );
      imesa->sarea->last_quiescent = imesa->sarea->last_enqueue;
   }
}


void i810RegetLockQuiescent( i810ContextPtr imesa  ) 
{
   /* XXX I disabled this conditional.  Doing so fixes all the readpixels
    * problems.  The problem was that we'd sometimes read from the frame
    * buffer (via the span functions) before rendering was completed.
    * Taking out this conditional solves that problem.  (BrianP)
    *
   if (imesa->sarea->last_quiescent != imesa->sarea->last_enqueue) {
   */
      drmUnlock(imesa->driFd, imesa->hHWContext);
      i810GetLock( imesa, DRM_LOCK_QUIESCENT ); 
      imesa->sarea->last_quiescent = imesa->sarea->last_enqueue;
   /*
   }
   */
}

void i810WaitAgeLocked( i810ContextPtr imesa, int age  ) 
{
   int i = 0, j;

   while (++i < 5000) {
      ioctl(imesa->driFd, DRM_IOCTL_I810_GETAGE);
      if (GET_DISPATCH_AGE(imesa) >= age)
	 return;
      for (j = 0 ; j < 1000 ; j++)
	 ;
   }

   ioctl(imesa->driFd, DRM_IOCTL_I810_FLUSH);
}


void i810WaitAge( i810ContextPtr imesa, int age  ) 
{
   int i = 0, j;

   while (++i < 5000) {
      ioctl(imesa->driFd, DRM_IOCTL_I810_GETAGE);
      if (GET_DISPATCH_AGE(imesa) >= age)
	 return;
      for (j = 0 ; j < 1000 ; j++)
	 ;
   }

   i = 0;
   while (++i < 1000) {
      ioctl(imesa->driFd, DRM_IOCTL_I810_GETAGE);
      if (GET_DISPATCH_AGE(imesa) >= age)
	 return;
      usleep(1000);
   }

   LOCK_HARDWARE(imesa);
   ioctl(imesa->driFd, DRM_IOCTL_I810_FLUSH);
   UNLOCK_HARDWARE(imesa);
}




static int intersect_rect( drm_clip_rect_t *out,
			    drm_clip_rect_t *a,
			    drm_clip_rect_t *b )
{
   *out = *a;
   if (b->x1 > out->x1) out->x1 = b->x1;
   if (b->x2 < out->x2) out->x2 = b->x2;
   if (out->x1 >= out->x2) return 0;

   if (b->y1 > out->y1) out->y1 = b->y1;
   if (b->y2 < out->y2) out->y2 = b->y2;
   if (out->y1 >= out->y2) return 0;
   return 1;
}


static void emit_prim( i810ContextPtr imesa )
{
   GLuint prim = imesa->primnr++;
   GLuint dirty = imesa->dirty;   

   /* Make sure we keep a copy of the initial state.  
    */

   imesa->prim[prim].prim = imesa->hw_primitive;
   imesa->prim[prim].start = imesa->vertex_last_prim;
   imesa->prim[prim].finish = imesa->vertex_low;   
   imesa->prim[prim].dirty = dirty;

/*     fprintf(stderr, "emit prim %d\n", prim); */

   /* Copy some extra state, but don't necessarily emit it.
    */
   if (prim == 0) {
      dirty = I810_UPLOAD_CTX|I810_UPLOAD_BUFFERS;
      if (imesa->CurrentTexObj[0]) dirty |= I810_UPLOAD_TEX0;
      if (imesa->CurrentTexObj[1]) dirty |= I810_UPLOAD_TEX1;
   }


   if (dirty) 
   {
      GLuint state = imesa->statenr++;

      imesa->prim[prim].stateidx = state;

      if (dirty & I810_UPLOAD_BUFFERS) {
	 memcpy( imesa->state[state].BufferSetup, imesa->BufferSetup, 
		 sizeof(imesa->BufferSetup) );
      }	 

      if (dirty & I810_UPLOAD_CTX) {
	 memcpy( imesa->state[state].Setup, imesa->Setup, 
		 sizeof(imesa->Setup) );
      }

      if (dirty & I810_UPLOAD_TEX0) {
	 memcpy(imesa->state[state].TexSetup[0], 
		imesa->CurrentTexObj[0]->Setup,
		sizeof(imesa->CurrentTexObj[0]->Setup));
      }

      if (dirty & I810_UPLOAD_TEX1) {
	 GLuint *setup = imesa->state[state].TexSetup[1];

	 memcpy( setup,
		 imesa->CurrentTexObj[1]->Setup,
		 sizeof(imesa->CurrentTexObj[1]->Setup));

	 /* Could do better?
	  */
	 setup[I810_TEXREG_MI1] ^= (MI1_MAP_0 ^ MI1_MAP_1);
	 setup[I810_TEXREG_MLC] ^= (MLC_MAP_0 ^ MLC_MAP_1);
	 setup[I810_TEXREG_MLL] ^= (MLL_MAP_0 ^ MLL_MAP_1);
	 setup[I810_TEXREG_MCS] ^= (MCS_COORD_0 ^ MCS_COORD_1);
	 setup[I810_TEXREG_MF]  ^= (MF_MAP_0 ^ MF_MAP_1);
      }
      
      imesa->state_tex[0][state] = imesa->CurrentTexObj[0];
      imesa->state_tex[1][state] = imesa->CurrentTexObj[1];
      imesa->dirty = 0;
   }

   imesa->vertex_last_prim = imesa->vertex_low;
}


static void age_imesa( i810ContextPtr imesa, int age )
{
   int i;
   for (i = 0 ; i < imesa->statenr ; i++) {
      if (imesa->state_tex[0][i]) imesa->state_tex[0][i]->age = age;
      if (imesa->state_tex[1][i]) imesa->state_tex[1][i]->age = age;
   }
}

static void print_prims( i810ContextPtr imesa )
{
   drm_i810_sarea_t *sarea = imesa->sarea;
   int i;
 
   for (i = 0; i < sarea->primnr; i++) {
      fprintf(stderr, 
	      "sarea prim %d: hwprim %d start %d finish %d dirty %x\n",
	      i, 
	      sarea->prim[i].prim,
	      sarea->prim[i].start,
	      sarea->prim[i].finish,
	      sarea->prim[i].dirty);
      if (sarea->prim[i].dirty) {
	 int s = sarea->prim[i].stateidx;
	 int j;
	 if (sarea->prim[i].dirty & I810_UPLOAD_CTX) 
	    for (j = 0 ; j < I810_CTX_SETUP_SIZE ; j++) 
	       fprintf(stderr, "ctx %d: %x\n", j, 
		       sarea->state[s].Setup[j]);
	 if (sarea->prim[i].dirty & I810_UPLOAD_TEX0) 
	    for (j = 0 ; j < I810_DEST_SETUP_SIZE ; j++) 
	       fprintf(stderr, "buf %d: %x\n", j, 
		       sarea->state[s].BufferSetup[j]);
	 if (sarea->prim[i].dirty & I810_UPLOAD_TEX0) 
	    for (j = 0 ; j < I810_TEX_SETUP_SIZE ; j++) 
	       fprintf(stderr, "tex0 %d: %x\n", j, 
		       sarea->state[s].TexSetup[0][j]);
	 if (sarea->prim[i].dirty & I810_UPLOAD_TEX1) 
	    for (j = 0 ; j < I810_TEX_SETUP_SIZE ; j++) 
	       fprintf(stderr, "tex1 %d: %x\n", j, 
		       sarea->state[s].TexSetup[1][j]);
      }
   }
}





void i810FlushPrimsLocked( i810ContextPtr imesa )
{
   drm_clip_rect_t *pbox = (drm_clip_rect_t *)imesa->pClipRects;
   int nbox = imesa->numClipRects;
   drmBufPtr buffer = imesa->vertex_buffer;
   drm_i810_sarea_t *sarea = imesa->sarea;
   drm_i810_vertex_t vertex;
   int i;

/*     fprintf(stderr, "prims %d states %d dma %d\n",  */
/*  	   imesa->primnr, imesa->statenr, imesa->vertex_low); */


   /* Copy internal state buffer to sarea (will be fixed with per-context
    * mappings).
    */
   memcpy(sarea->state, 
	  imesa->state, 
	  imesa->statenr * sizeof(imesa->state[0]));

   memcpy(sarea->prim, 
	  imesa->prim, 
	  imesa->primnr * sizeof(imesa->prim[0]));	
   sarea->primnr = imesa->primnr;
	  
   if (0) print_prims(imesa);

   vertex.idx = buffer->idx;
   vertex.discard = 0;

   if (imesa->i810Screen->use_copy_buf) {
      vertex.copy_size = imesa->vertex_low;
      vertex.copy_address = buffer->address;
   }
   else {
      vertex.copy_size = 0;
      vertex.copy_address = 0;
   }

   if (!nbox) {
      sarea->primnr = 0;
      vertex.copy_size = 0;
   }
   else if (nbox > I810_NR_SAREA_CLIPRECTS) {      
      imesa->upload_cliprects = GL_TRUE;

      /* Have already ensured that sarea->state[0] is a full mirror of
       * the initial state...  This is also needed for recovery from
       * loss-of-context.
       */
      sarea->prim[0].dirty = I810_UPLOAD_CTX|I810_UPLOAD_BUFFERS;
      if (imesa->state_tex[0][0]) sarea->prim[0].dirty |= I810_UPLOAD_TEX0;
      if (imesa->state_tex[1][0]) sarea->prim[0].dirty |= I810_UPLOAD_TEX1;
   }

   if (!nbox || !imesa->upload_cliprects) 
   {
      if (nbox == 1) 
	 sarea->nbox = 0;
      else
	 sarea->nbox = nbox;

      vertex.discard = 1;	/* always have to discard because of mmap */
      ioctl(imesa->driFd, DRM_IOCTL_I810_VERTEX, &vertex);
      age_imesa(imesa, sarea->last_enqueue);
   }  
   else 
   {
      for (i = 0 ; i < nbox ; )
      {
	 int nr = MIN2(i + I810_NR_SAREA_CLIPRECTS, nbox);
	 drm_clip_rect_t *b = sarea->boxes;

	 if (imesa->scissor) {
	    sarea->nbox = 0;
	 
	    for ( ; i < nr ; i++) {
	       b->x1 = pbox[i].x1 - imesa->drawX;
	       b->y1 = pbox[i].y1 - imesa->drawY;
	       b->x2 = pbox[i].x2 - imesa->drawX;
	       b->y2 = pbox[i].y2 - imesa->drawY;

	       if (intersect_rect(b, b, &imesa->scissor_rect)) {
		  sarea->nbox++;
		  b++;
	       }
	    }

	    /* Culled?
	     */
	    if (!sarea->nbox) {
	       if (nr < nbox) continue;
	       sarea->primnr = 0;
	       vertex.copy_size = 0;
	    }
	 } else {
	    sarea->nbox = nr - i;
	    for ( ; i < nr ; i++, b++) {
	       b->x1 = pbox[i].x1 - imesa->drawX;
	       b->y1 = pbox[i].y1 - imesa->drawY;
	       b->x2 = pbox[i].x2 - imesa->drawX;
	       b->y2 = pbox[i].y2 - imesa->drawY;
	    }
	 }
	 
	 /* Finished with the buffer?
	  */
	 if (nr == nbox) 
	    vertex.discard = 1;	/* always have to discard */

	 ioctl(imesa->driFd, DRM_IOCTL_I810_VERTEX, &vertex);
	 age_imesa(imesa, sarea->last_enqueue);
	 vertex.copy_size = 0;
      }
   }

   /* Reset imesa vars:
    */
   imesa->vertex_buffer = 0;
   imesa->vertex_addr = 0;
   imesa->vertex_low = 0;
   imesa->vertex_high = 0;
   imesa->vertex_last_prim = 0;
   imesa->primnr = 0;
   imesa->statenr = 0;
   imesa->upload_cliprects = GL_FALSE;
}

void i810FlushPrimsGetBuffer( i810ContextPtr imesa )
{
   if (imesa->vertex_low != imesa->vertex_last_prim)  
      emit_prim( imesa );

   LOCK_HARDWARE(imesa);

   if (imesa->vertex_buffer) {
      i810FlushPrimsLocked( imesa );      

      if (imesa->vertex_buffer)
	 fprintf(stderr, "Didn't get rid of it\n");
   }

   imesa->vertex_buffer = i810_get_buffer_ioctl( imesa );
   imesa->vertex_high = imesa->vertex_buffer->total;
   imesa->vertex_addr = (char *)imesa->vertex_buffer->address;
   imesa->vertex_low = 4;	/* leave room for instruction header */
   imesa->vertex_last_prim = imesa->vertex_low;
   UNLOCK_HARDWARE(imesa);
}


void i810FlushPrims( i810ContextPtr imesa ) 
{
   if (imesa->vertex_buffer) {
      if (imesa->vertex_low != imesa->vertex_last_prim)  
	 emit_prim( imesa );

      LOCK_HARDWARE( imesa );
      i810FlushPrimsLocked( imesa );
      UNLOCK_HARDWARE( imesa );
   }
}


void i810EmitPrim( i810ContextPtr imesa )
{
   ASSERT(imesa->vertex_buffer);
   emit_prim( imesa );

   if (imesa->primnr == I810_MAX_PRIMS || imesa->statenr == I810_MAX_STATES) {
      LOCK_HARDWARE(imesa);
      i810FlushPrimsLocked(imesa);
      UNLOCK_HARDWARE(imesa);
   }
   else {
      if (imesa->vertex_low & 0x4) {
	 (void) i810AllocDmaLow( imesa, 4 );  /* alignment */
	 imesa->vertex_last_prim = imesa->vertex_low;
      }
      (void) i810AllocDmaLow( imesa, 4 );	    /* header */
      imesa->vertex_last_prim = imesa->vertex_low;
   }
}


int i810_check_copy(int fd)
{
   return(ioctl(fd, DRM_IOCTL_I810_DOCOPY));
}

static void i810Flush( GLcontext *ctx )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   I810_FIREVERTICES( imesa );
}

static void i810Finish( GLcontext *ctx  ) 
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   i810DmaFinish( imesa );
}

void i810InitIoctlFuncs( GLcontext *ctx )
{
   ctx->Driver.Flush = i810Flush;
   ctx->Driver.Clear = i810Clear;
   ctx->Driver.Finish = i810Finish;
}
