#ifndef FXDDTEX_H
#define FXDDTEX_H


#include "texutil.h"


extern void fxPrintTextureData(tfxTexInfo * ti);

extern void fxTexGetFormat(GLenum, GrTextureFormat_t *, GLint *,
                           MesaIntTexFormat *, GLint *, GLboolean);

extern void fxTexGetInfo(const GLcontext *, int, int, GrLOD_t *,
                         GrAspectRatio_t *,
                         float *, float *, int *, int *, int *, int *);

extern GLboolean fxDDTexImage2D(GLcontext * ctx, GLenum target, GLint level,
                                GLenum format, GLenum type,
                                const GLvoid * pixels,
                                const struct gl_pixelstore_attrib *packing,
                                struct gl_texture_object *texObj,
                                struct gl_texture_image *texImage,
                                GLboolean * retainInternalCopy);

extern GLboolean fxDDTexSubImage2D(GLcontext * ctx, GLenum target,
                                   GLint level, GLint xoffset, GLint yoffset,
                                   GLsizei width, GLsizei height,
                                   GLenum format, GLenum type,
                                   const GLvoid * pixels,
                                   const struct gl_pixelstore_attrib *packing,
                                   struct gl_texture_object *texObj,
                                   struct gl_texture_image *texImage);

extern GLvoid *fxDDGetTexImage(GLcontext * ctx, GLenum target, GLint level,
                               const struct gl_texture_object *texObj,
                               GLenum * formatOut, GLenum * typeOut,
                               GLboolean * freeImageOut);

extern void fxDDTexEnv(GLcontext *, GLenum, GLenum, const GLfloat *);

extern void fxDDTexParam(GLcontext *, GLenum, struct gl_texture_object *,
                         GLenum, const GLfloat *);

extern void fxDDTexBind(GLcontext *, GLenum, struct gl_texture_object *);

extern void fxDDTexDel(GLcontext *, struct gl_texture_object *);

extern GLboolean fxDDIsTextureResident(GLcontext *ctx,
                                       struct gl_texture_object *t);

extern void fxDDTexPalette(GLcontext *, struct gl_texture_object *);

extern void fxDDTexUseGlbPalette(GLcontext *, GLboolean);


#endif
