/* Vertex formats can use this file to build common fallback triggers.
 *
 * 
 */

static void TAG(ArrayElement)( GLint i )
{
   FALLBACK;
   glArrayElement( i );
}

static void TAG(EvalCoord1f)( GLfloat a )
{
   FALLBACK;
   glEvalCoord1f( a );
}

static void TAG(EvalCoord1fv)( const GLfloat *v )
{
   FALLBACK;
   glEvalCoord1fv( v );
}

static void TAG(EvalCoord2f)( GLfloat a, GLfloat b )
{
   FALLBACK;
   glEvalCoord2f( a, b );
}

static void TAG(EvalCoord2fv)( const GLfloat *v )
{
   FALLBACK;
   glEvalCoord2fv( v );
}

static void TAG(EvalPoint1)( GLint a )
{
   FALLBACK;
   glEvalPoint1( a );
}

static void TAG(EvalPoint2)( GLint a, GLint b )
{
   FALLBACK;
   glEvalPoint2( a, b );
}

static void TAG(CallList)( GLuint i )
{
   FALLBACK;
   glCallList( i );
}

static void TAG(MultiTexCoord3fARB)( GLenum target, GLfloat a,
				     GLfloat b, GLfloat c )
{
   FALLBACK;
   glMultiTexCoord3fARB( target, a, b, c );
}

static void TAG(MultiTexCoord3fvARB)( GLenum target, const GLfloat *tc )
{
   FALLBACK;
   glMultiTexCoord3fvARB( target, tc );
}

static void TAG(MultiTexCoord4fARB)( GLenum target, GLfloat a,
				     GLfloat b, GLfloat c, GLfloat d )
{
   FALLBACK;
   glMultiTexCoord4fARB( target, a, b, c, d );
}

static void TAG(MultiTexCoord4fvARB)( GLenum target, const GLfloat *tc )
{
   FALLBACK;
   glMultiTexCoord4fvARB( target, tc );
}

static void TAG(TexCoord3fv)( const GLfloat *tc )
{
   FALLBACK;
   glTexCoord3fv(tc);
}

static void TAG(TexCoord3f)( GLfloat a, GLfloat b, GLfloat c )
{
   FALLBACK;
   glTexCoord3f( a, b, c );
}

static void TAG(TexCoord4fv)( const GLfloat *tc )
{
   FALLBACK;
   glTexCoord4fv(tc);
}

static void TAG(TexCoord4f)( GLfloat a, GLfloat b, 
			     GLfloat c, GLfloat d )
{
   FALLBACK;
   glTexCoord4f( a, b, c, d );
}

static void TAG(Vertex4fv)( const GLfloat *obj )
{
   FALLBACK;
   glVertex4fv( obj );
}

static void TAG(Vertex4f)( GLfloat a, GLfloat b, 
			   GLfloat c, GLfloat d )
{
   FALLBACK;
   glVertex4f( a, b, c, d );
}

static void TAG(NewList)( GLint i, GLenum mode )
{
   FALLBACK;
   glNewList( i, mode );
}

static void TAG(DrawArrays)( GLenum mode, GLint start, GLsizei count )
{
   FALLBACK;
   glDrawArrays( mode, start, count );
}

static void TAG(DrawElements)( GLenum mode, GLsizei count, GLenum type, 
			       const void *indices )
{
   FALLBACK;
   glDrawElements( mode, count, type, indices);
}

static void TAG(DrawRangeElements)( GLenum mode, GLuint start,
				    GLuint end, GLsizei count,
				    GLenum type, const void *indices )
{
   FALLBACK;
   glDrawRangeElements( mode, start, end, count, type, indices );
}

static void TAG(EvalMesh1)(GLenum mode, GLint i1, GLint i2)
{
   FALLBACK;
   glEvalMesh1( mode, i1, i2 );
}

static void TAG(EvalMesh2)( GLenum mode, GLint i1, GLint i2, 
			    GLint j1, GLint j2 )
{
   FALLBACK;
   glEvalMesh2( mode, i1, i2, j1, j2 );
}


/* Hack from hell:
 * Call or reference this function to stop unused symbol warnings...
 */
static void TAG(silence_compiler)( void )
{
   (void)TAG(ArrayElement);
   (void)TAG(EvalCoord1f);
   (void)TAG(EvalCoord1fv);
   (void)TAG(EvalCoord2f);
   (void)TAG(EvalCoord2fv);
   (void)TAG(EvalPoint1);
   (void)TAG(EvalPoint2);
   (void)TAG(CallList);
   (void)TAG(MultiTexCoord3fARB);
   (void)TAG(MultiTexCoord3fvARB);
   (void)TAG(MultiTexCoord4fARB);
   (void)TAG(MultiTexCoord4fvARB);
   (void)TAG(TexCoord3fv);
   (void)TAG(TexCoord3f);
   (void)TAG(TexCoord4fv);
   (void)TAG(TexCoord4f);
   (void)TAG(Vertex4fv);
   (void)TAG(Vertex4f);
   (void)TAG(NewList);
   (void)TAG(DrawArrays);
   (void)TAG(DrawElements);
   (void)TAG(DrawRangeElements);
   (void)TAG(EvalMesh1);
   (void)TAG(EvalMesh2);
}

#undef TAG
#undef FALLBACK

