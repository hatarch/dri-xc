
static void TAG(ArrayElement)( GLint i )
{
   OPERATION;
   REPLAY(ArrayElement)( i );
}

static void TAG(Begin)( GLenum mode )
{
   OPERATION;
   REPLAY(Begin)( mode );
}

static void TAG(CallList)( GLuint i )
{
   OPERATION;
   REPLAY(CallList)( i );
}


static void TAG(Color3f)( GLfloat a, GLfloat b, GLfloat c )
{
   OPERATION;
   REPLAY(Color3f)( a, b, c );
}

static void TAG(Color3fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(Color3fv)( v );
}

static void TAG(Color3ub)( GLubyte a, GLubyte b, GLubyte c )
{
   OPERATION;
   REPLAY(Color3ub)( a, b, c );
}

static void TAG(Color3ubv)( const GLubyte *v )
{
   OPERATION;
   REPLAY(Color3ubv)( v );
}

static void TAG(Color4f)( GLfloat a, GLfloat b, GLfloat c, GLfloat d )
{
   OPERATION;
   REPLAY(Color4f)( a, b, c, d );
}

static void TAG(Color4fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(Color4fv)( v );
}

static void TAG(Color4ub)( GLubyte a, GLubyte b, GLubyte c, GLubyte d )
{
   OPERATION;
   REPLAY(Color4ub)( a, b, c, d );
}

static void TAG(Color4ubv)( const GLubyte *v )
{
   OPERATION;
   REPLAY(Color4ubv)( v );
}

static void TAG(EdgeFlag)( GLboolean b )
{
   OPERATION;
   REPLAY(EdgeFlag)( b );
}

static void TAG(EdgeFlagv)( const GLboolean *v )
{
   OPERATION;
   REPLAY(EdgeFlagv)( v );
}

static void TAG(End)( void )
{
   OPERATION;
   REPLAY(End)();
}



static void TAG(EvalCoord1f)( GLfloat a )
{
   OPERATION;
   REPLAY(EvalCoord1f)( a );
}

static void TAG(EvalCoord1fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(EvalCoord1fv)( v );
}

static void TAG(EvalCoord2f)( GLfloat a, GLfloat b )
{
   OPERATION;
   REPLAY(EvalCoord2f)( a, b );
}

static void TAG(EvalCoord2fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(EvalCoord2fv)( v );
}

static void TAG(EvalPoint1)( GLint a )
{
   OPERATION;
   REPLAY(EvalPoint1)( a );
}

static void TAG(EvalPoint2)( GLint a, GLint b )
{
   OPERATION;
   REPLAY(EvalPoint2)( a, b );
}

static void TAG(FogCoordfEXT)( GLfloat a )
{
   OPERATION;
   REPLAY(FogCoordfEXT)( a );
}

static void TAG(FogCoordfvEXT)( const GLfloat *v );
{
   OPERATION;
   REPLAY(FogCoordfvEXT)( v );
}

static void TAG(Indexi)( GLint a )
{
   OPERATION;
   REPLAY(Indexi)( a);
}

static void TAG(Indexiv)( const GLint *v )
{
   OPERATION;
   REPLAY(Indexiv)( v );
}

static void TAG(Materialfv)( GLenum face, GLenum pname, const GLfloat *v )
{
   OPERATION;
   REPLAY(Materialfv)( face, pname, v );
}

static void TAG(MultiTexCoord1fARB)( GLenum target, GLfloat a )
{
   OPERATION;
   REPLAY(MultiTexCoord1fARB)( target, a );
}

static void TAG(MultiTexCoord1fvARB)( GLenum target, const GLfloat *v )
{
   OPERATION;
   REPLAY(MultiTexCoord1fvARB)( target, v );
}

static void TAG(MultiTexCoord2fARB)( GLenum target, GLfloat a, GLfloat b )
{
   OPERATION;
   REPLAY(MultiTexCoord2fARB)( target, a, b );
}

static void TAG(MultiTexCoord2fvARB)( GLenum target, const GLfloat *v )
{
   OPERATION;
   REPLAY(MultiTexCoord2fvARB)( target, v );
}

static void TAG(MultiTexCoord3fARB)( GLenum target, GLfloat a,
				     GLfloat b, GLfloat c )
{
   OPERATION;
   REPLAY(MultiTexCoord3fARB)( target, a, b, c );
}

static void TAG(MultiTexCoord3fvARB)( GLenum target, const GLfloat *tc )
{
   OPERATION;
   REPLAY(MultiTexCoord3fvARB)( target, tc );
}

static void TAG(MultiTexCoord4fARB)( GLenum target, GLfloat a,
				     GLfloat b, GLfloat c, GLfloat d )
{
   OPERATION;
   REPLAY(MultiTexCoord4fARB)( target, a, b, c, d );
}

static void TAG(MultiTexCoord4fvARB)( GLenum target, const GLfloat *tc )
{
   OPERATION;
   REPLAY(MultiTexCoord4fvARB)( target, tc );
}


static void TAG(Normal3f)( GLfloat, GLfloat, GLfloat )
{
   OPERATION;
   REPLAY(Normal3f)( a, b, c );
}

static void TAG(Normal3fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(Normal3fv)( v );
}

static void TAG(SecondaryColor3fEXT)( GLfloat a, GLfloat b, GLfloat c )
{
   OPERATION;
   REPLAY(SecondaryColor3fEXT)( a, b, c );
}

static void TAG(SecondaryColor3fvEXT)( const GLfloat *v )
{
   OPERATION;
   REPLAY(SecondaryColor3fvEXT)( v );
}

static void TAG(SecondaryColor3ubEXT)( GLubyte a, GLubyte b, GLubyte c )
{
   OPERATION;
   REPLAY(SecondaryColor3ubEXT)( a, b, c );
}

static void TAG(SecondaryColor3ubvEXT)( const GLubyte *v )
{
   OPERATION;
   REPLAY(SecondaryColor3ubvEXT)( v );
}

static void TAG(TexCoord1f)( GLfloat a )
{
   OPERATION;
   REPLAY(TexCoord1f)( a );
}

static void TAG(TexCoord1fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(TexCoord1fv)( v );
}

static void TAG(TexCoord2f)( GLfloat a, GLfloat b )
{
   OPERATION;
   REPLAY(TexCoord2f)( a, b );
}

static void TAG(TexCoord2fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(TexCoord2fv)( v );
}

static void TAG(TexCoord3fv)( const GLfloat *tc )
{
   OPERATION;
   REPLAY(TexCoord3fv)(tc);
}

static void TAG(TexCoord3f)( GLfloat a, GLfloat b, GLfloat c )
{
   OPERATION;
   REPLAY(TexCoord3f)( a, b, c );
}

static void TAG(TexCoord4fv)( const GLfloat *tc )
{
   OPERATION;
   REPLAY(TexCoord4fv)(tc);
}

static void TAG(TexCoord4f)( GLfloat a, GLfloat b, 
			     GLfloat c, GLfloat d )
{
   OPERATION;
   REPLAY(TexCoord4f)( a, b, c, d );
}

static void TAG(Vertex2f)( GLfloat a, GLfloat b )
{
   OPERATION;
   REPLAY(Vertex2f)( a, b );
}

static void TAG(Vertex2fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(Vertex2fv)( v );
}

static void TAG(Vertex3f)( GLfloat, GLfloat, GLfloat )
{
   OPERATION;
   REPLAY(Vertex3f)( a, b, c );
}

static void TAG(Vertex3fv)( const GLfloat *v )
{
   OPERATION;
   REPLAY(Vertex3fv)( v );
}

static void TAG(Vertex4fv)( const GLfloat *obj )
{
   OPERATION;
   REPLAY(Vertex4fv)( obj );
}

static void TAG(Vertex4f)( GLfloat a, GLfloat b, 
			   GLfloat c, GLfloat d )
{
   OPERATION;
   REPLAY(Vertex4f)( a, b, c, d );
}

/*  static void TAG(NewList)( GLint i, GLenum mode ) */
/*  { */
/*     OPERATION; */
/*     REPLAY(NewList)( i, mode ); */
/*  } */

static void TAG(DrawArrays)( GLenum mode, GLint start, GLsizei count )
{
   OPERATION;
   REPLAY(DrawArrays)( mode, start, count );
}

static void TAG(DrawElements)( GLenum mode, GLsizei count, GLenum type, 
			       const void *indices )
{
   OPERATION;
   REPLAY(DrawElements)( mode, count, type, indices);
}

static void TAG(DrawRangeElements)( GLenum mode, GLuint start,
				    GLuint end, GLsizei count,
				    GLenum type, const void *indices )
{
   OPERATION;
   REPLAY(DrawRangeElements)( mode, start, end, count, type, indices );
}

static void TAG(Rectf)( GLfloat, GLfloat, GLfloat, GLfloat )
{
   OPERATION;
   REPLAY(Rectf)();
}


static void TAG(EvalMesh1)(GLenum mode, GLint i1, GLint i2)
{
   OPERATION;
   REPLAY(EvalMesh1)( mode, i1, i2 );
}

static void TAG(EvalMesh2)( GLenum mode, GLint i1, GLint i2, 
			    GLint j1, GLint j2 )
{
   OPERATION;
   REPLAY(EvalMesh2)( mode, i1, i2, j1, j2 );
}


static void TAG(init)( void )
{
   INIT(ArrayElement);
   INIT(Begin);
   INIT(CallList);
   INIT(Color3f);
   INIT(Color3fv);
   INIT(Color3ub);
   INIT(Color3ubv);
   INIT(Color4f);
   INIT(Color4fv);
   INIT(Color4ub);
   INIT(Color4ubv);
   INIT(EdgeFlag);
   INIT(EdgeFlagv);
   INIT(End);
   INIT(EvalCoord1f);
   INIT(EvalCoord1fv);
   INIT(EvalCoord2f);
   INIT(EvalCoord2fv);
   INIT(EvalPoint1);
   INIT(EvalPoint2);
   INIT(FogCoordfEXT);
   INIT(FogCoordfvEXT);
   INIT(Indexi);
   INIT(Indexiv);
   INIT(Materialfv);
   INIT(MultiTexCoord1fARB);
   INIT(MultiTexCoord1fvARB);
   INIT(MultiTexCoord2fARB);
   INIT(MultiTexCoord2fvARB);
   INIT(MultiTexCoord3fARB);
   INIT(MultiTexCoord3fvARB);
   INIT(MultiTexCoord4fARB);
   INIT(MultiTexCoord4fvARB);
   INIT(Normal3f);
   INIT(Normal3fv);
   INIT(SecondaryColor3fEXT);
   INIT(SecondaryColor3fvEXT);
   INIT(SecondaryColor3ubEXT);
   INIT(SecondaryColor3ubvEXT);
   INIT(TexCoord1f);
   INIT(TexCoord1fv);
   INIT(TexCoord2f);
   INIT(TexCoord2fv);
   INIT(TexCoord3f);
   INIT(TexCoord3fv);
   INIT(TexCoord4f);
   INIT(TexCoord4fv);
   INIT(Vertex2f);
   INIT(Vertex2fv);
   INIT(Vertex3f);
   INIT(Vertex3fv);
   INIT(Vertex4f);
   INIT(Vertex4fv);


/*     INIT(NewList); */
   INIT(Rectf);
   INIT(DrawArrays);
   INIT(DrawElements);
   INIT(DrawRangeElements);
   INIT(EvalMesh1);
   INIT(EvalMesh2);
}

#undef TAG
#undef OPERATION

