
static void TAG(WriteRGBASpan)( const GLcontext *ctx, 
				GLuint n, GLint x, GLint y, 
				const GLubyte rgba[][4], 
				const GLubyte mask[] )
{
   GLuint i;
   LOCAL_VARS;

   HW_LOCK;
   y = Y_FLIP(y);

   if (mask)
   {
      for (i=0;i<n;i++,x++)
	 if (mask[i])
	    WRITE_RGBA( x, y, rgba[i][0], rgba[i][1], rgba[i][2], rgba[i][3] );
   }
   else
   {
      for (i=0;i<n;i++,x++)
	 WRITE_RGBA( x, y, rgba[i][0], rgba[i][1], rgba[i][2], rgba[i][3] );
   }

   HW_UNLOCK;
}

static void TAG(WriteRGBSpan)( const GLcontext *ctx,
			       GLuint n, GLint x, GLint y,
			       const GLubyte rgb[][3], 
			       const GLubyte mask[] )
{
   GLuint i;
   LOCAL_VARS;

   HW_LOCK;
   y = Y_FLIP(y);
   if (mask)
   {
      for (i=0;i<n;i++,x++)
	 if (mask[i])
	    WRITE_RGBA( x, y, rgb[i][0], rgb[i][1], rgb[i][2], 0 );
   }
   else
   {
      for (i=0;i<n;i++,x++)
	 WRITE_RGBA( x, y, rgb[i][0], rgb[i][1], rgb[i][2], 0 );
   }
   HW_UNLOCK;
}

static void TAG(WriteRGBAPixels)( const GLcontext *ctx,
			       GLuint n, 
			       const GLint x[], 
			       const GLint y[],
			       const GLubyte rgba[][4], 
			       const GLubyte mask[] )
{
   GLuint i;
   LOCAL_VARS;

   HW_LOCK;
   for (i=0;i<n;i++)
   {
      if (mask[i])
	 WRITE_RGBA( x[i], Y_FLIP(y[i]), 
		     rgba[i][0], rgba[i][1], rgba[i][2], rgba[i][3] );
   }
   HW_UNLOCK;
}


static void TAG(WriteMonoRGBASpan)( const GLcontext *ctx,	
				    GLuint n, GLint x, GLint y, 
				    const GLubyte mask[] )
{
   GLuint i;
   LOCAL_VARS;
   INIT_MONO_PIXEL(p);

   HW_LOCK;
   y = Y_FLIP( y );

   for (i=0;i<n;i++,x++)
      if (mask[i])
	 WRITE_PIXEL( x, y, p );
   
   HW_UNLOCK;
}


static void TAG(WriteMonoRGBAPixels)( const GLcontext *ctx,
				      GLuint n, 
				      const GLint x[], const GLint y[],
				      const GLubyte mask[] ) 
{
   GLuint i;
   LOCAL_VARS;
   INIT_MONO_PIXEL(p);

   HW_LOCK;
   for (i=0;i<n;i++)
      if (mask[i])
	 WRITE_PIXEL( x[i], Y_FLIP(y[i]), p );

   HW_UNLOCK;
}



/*
 * Read a horizontal span of color pixels.
 */
static void TAG(ReadRGBASpan)( const GLcontext *ctx,
			       GLuint n, GLint x, GLint y,
			       GLubyte rgba[][4])
{
   GLuint i;
   LOCAL_VARS;

   HW_LOCK;

   y = Y_FLIP(y);

   for (i=0;i<n;i++)
      READ_RGBA( rgba[i], x+i, y );

   HW_UNLOCK;
}

static void TAG(ReadRGBAPixels)( const GLcontext *ctx,
				 GLuint n, const GLint x[], const GLint y[],
				 GLubyte rgba[][4], const GLubyte mask[] )
{
   GLuint i;
   LOCAL_VARS;

   HW_LOCK;
   for (i=0;i<n;i++)
      if (mask[i])
	 READ_RGBA( rgba[i], x[i], Y_FLIP( y[i] ) );
   HW_UNLOCK;
}




#undef HW_LOCK
#undef HW_UNLOCK
#undef LOCAL_VARS
#undef INIT_MONO_PIXEL
#undef Y_FLIP
#undef WRITE_PIXEL
#undef WRITE_RGBA
#undef READ_RGBA
#undef TAG
