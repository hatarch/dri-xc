
/*
 * i810BackToFront
 *
 * Blit the visible rectangles from the back buffer to the screen
 * Can't really do this from a direct context - don't have the clip
 * info, and getting it would be a lot slower than just sending a
 * request to the server to do the blit there.
 *
 * drawable -- front buffer 
 * buf      -- back buffer
 */
int i810BackToFront(DrawablePtr drawable, 
		    struct i810_dest_buffer *buf) 
{
   RegionPtr		prgnClip;
   BoxPtr		pbox;
   int 			i,nbox;
   int 			ofs, xorg, yorg, pitch;

   if ( !xf86VTSema ) {
      i810Error("BackToFront(): !xf86VTSema\n");
      return BadMatch;	/* Is this really an error? */
   }

   if ( drawable->width != buf->Width || 
	drawable->height != buf->Height || 
	drawable->type != DRAWABLE_WINDOW ) {
      i810Error("BackToFront(): bad drawable\n");
      return BadMatch;
   }

   prgnClip = &((WindowPtr)drawable)->clipList;
   pbox = REGION_RECTS(prgnClip);
   nbox = REGION_NUM_RECTS(prgnClip);
   if( !nbox ) return Success;

   xorg = drawable->x;
   yorg = drawable->y;
   pitch = buf->Pitch;
   ofs = buf->MemBlock->ofs; 

   {
      unsigned int BR13 = ((vga256InfoRec.displayWidth * vgaBytesPerPixel) |
			   (0xCC << 16));


      for (i=0; i < nbox; i++, pbox++) {
	 int x = pbox->x1 - xorg;
	 int y = pbox->y1 - yorg;
	 int w = pbox->x2 - pbox->x1;
	 int h = pbox->y2 - pbox->y1;

	 int start = ofs + x*vgaBytesPerPixel + y*pitch;
	 int dst = ((pbox->x1 + pbox->y1 * vga256InfoRec.displayWidth) * 
		    vgaBytesPerPixel);

	 {
	    BEGIN_BATCH( 6 );
	    OUT_BATCH( BR00_BITBLT_CLIENT | BR00_OP_SRC_COPY_BLT | 0x4 );
	    OUT_BATCH( BR13 );	/* dest pitch, rop */

	    OUT_BATCH( (h << 16) | (w * vgaBytesPerPixel));
	    OUT_BATCH( dst );

	    OUT_BATCH( pitch );	/* src pitch */
	    OUT_BATCH( start );
	    ADVANCE_BATCH();
	 }
      }
   }
  
   return Success;   
}


/*
 * ClearBox
 * Add hardware commands to draw a filled box for the
 * debugging display.
 */
static void ClearBox( int x, int y, int w, int h, int r, int g, int b ) 
{
   int start = (i810DB->MemBlock->ofs + 
		y * i810DB->Pitch + 
		x * vgaBytesPerPixel);

   BEGIN_BATCH(6);
   
   OUT_BATCH( BR00_BITBLT_CLIENT | BR00_OP_COLOR_BLT | 0x3 );
   OUT_BATCH( BR13_SOLID_PATTERN | 
	      (0xF0 << 16) |
	      i810DB->Pitch );
   OUT_BATCH( (h << 16) | (w * vgaBytesPerPixel));
   OUT_BATCH( start );
   OUT_BATCH( i810PackColor( i810DB->Format, r, g, b, 0 ) );
   OUT_BATCH( 0 );

   if (0) 
      fprintf(stderr, "box %d,%x %dx%d col %x (%d,%d,%d)\n", x,y,w,h,
	      i810PackColor( i810DB->Format, r, g, b, 0 ), r, g, b);

   ADVANCE_BATCH();

   
}


/*
 * performanceBoxes
 * Draw some small boxesin the corner of the buffer
 * based on some performance information
 */
void i810PerformanceBoxes( int is_direct ) {
   int		w, t;
	
   if ( !i810glx.boxes ) 
      return;


   /* draw a box to show we are active, so if it is't seen
      it means that it is completely software based rendering  */
   /* draw a purple box if we are direct rendering */
   if ( is_direct ) {			/* purple = direct (client dma) rendering */
      ClearBox( 4, 4, 8, 8, 255, 0, 255 );
   } else if ( i810glx.dmaDriver ) {	/* white = server dma rendering */
      ClearBox( 4, 4, 8, 8, 255, 255, 255 );
   } else {				/* grey = servery PDMA */
      ClearBox( 4, 4, 8, 8, 128, 128, 128 );
   }
	
   /* draw a red box if we had to wait for drawing to complete 
      (software render or texture swap) */
   if ( i810glx.c_drawWaits ) {
      ClearBox( 16, 4, 8, 8, 255, 0, 0 );
      i810glx.c_drawWaits = 0;
   }
	
   /* draw a blue box if the register protection signal was hit */
   if ( i810glx.c_signals ) {
      ClearBox( 28, 4, 8, 8, 0, 0, 255 );
      i810glx.c_signals = 0;
   }
	
   /* draw a yellow box if textures were swapped */
   if ( i810glx.c_textureSwaps ) {
      ClearBox( 40, 4, 8, 8, 255, 255, 0 );
      i810glx.c_textureSwaps = 0;
   }
	
	
   /* draw a green box if we had to wait for dma to complete (full utilization) 
      on the previous frame */
   if ( !i810glx.hardwareWentIdle ) {
      ClearBox( 64, 4, 8, 8, 0, 255, 0 );
   }
   i810glx.hardwareWentIdle = 0;
	
   /* show buffer utilization */
   if ( i810glx.c_dmaFlush > 1 ) {
      /* draw a solid bar if we flushed more than one buffer */
      ClearBox( 4, 16, 252, 4, 255, 32, 32 );
   } else {
      /* draw bars to represent the utilization of primary and secondary buffers */
      ClearBox( 4, 16, 252, 4, 32, 32, 32 );
      t = i810glx.dma_buffer->mem.Size;
      w = 252 * i810glx.dma_buffer->head / t;
      if ( w < 1 ) {
	 w = 1;
      }
      ClearBox( 4, 16, w, 4, 196, 128, 128 );
   }
   i810glx.c_dmaFlush = 0;
}

static void i810SendDmaFlush( void )
{
   BEGIN_BATCH(2);
   OUT_BATCH( INST_PARSER_CLIENT | INST_OP_FLUSH );
   OUT_BATCH( 0 );
   ADVANCE_BATCH();
}


/*
 * Copy the back buffer to the front buffer.  If there's no back buffer
 * this is a no-op.  Only called in indirect contexts.
 */
static void i810ServerSwapBuffers( XSMesaBuffer b )
{
   /* make sure mesa gives us everything */
   if (i810Ctx && i810Ctx->gl_ctx)
      glFlush();

   if ( !b->db_state ) {
      /* not double buffered, so do nothing */
   } else {
      ValidateGC(b->frontbuffer, b->cleargc);
      if ( b->backimage ) {

	 struct i810_dest_buffer *buf = 
	    (struct i810_dest_buffer *)b->backimage->devPriv;

	 if ( buf && buf->Drawable ) {

	    /* flush the last primitive */
	    i810FinishPrimitive();

	    /* Drop a flush op into the dma stream */
	    i810SendDmaFlush();

	    /* diagnostic drawing tools */
	    i810PerformanceBoxes( 0 );

	    /* hardware accelerated back to front blit */	
	    i810BackToFront( (DrawablePtr)b->frontbuffer,buf );

	    /* make sure all dma is going to get executed if
	     * everything has gone well, this will be the only flush
	     * each frame 
	     */
	    i810DmaFlush();

	 } else {
	    /* Use backimage's dimension (not buffer's) */
	    (*b->cleargc->ops->PutImage)((DrawablePtr)b->frontbuffer,
					 b->cleargc,
					 b->frontbuffer->depth,
					 0, 0,
					 b->backimage->width, 
					 b->backimage->height,
					 0, ZPixmap, b->backimage->data);
	 }
      } else {
	 /* Copy pixmap to window on server */
	 (*b->cleargc->ops->CopyArea)((DrawablePtr)b->backpixmap,
				      b->frontbuffer,
				      b->cleargc,
				      0, 0, b->width, b->height,
				      0, 0);
      }
   }
  
   /* report performance counters */
   i810Msg(10, "swapBuffers: c_triangles:%i  c_lines:%i c_points:%i c_setup:%i c_textures:%i\n", 
	   i810glx.c_triangles, i810glx.c_lines, i810glx.c_points, i810glx.c_setupPointers,
	   i810glx.c_textureSwaps );
   i810glx.c_triangles = 0;
   i810glx.c_lines = 0;
   i810glx.c_points = 0;
   i810glx.c_setupPointers = 0;
   i810Msg(10, "---------------------------------------------------------\n" );
}
