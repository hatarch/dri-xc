#ifndef I810_DIRECT_H
#define I810_DIRECT_H

#include "xsmesa.h"

extern int __glx_is_server;

extern int i810GLXVendorPrivate( ClientPtr client,
				XSMesaContext ctx, 
				xGLXVendorPrivateReq *stuff );


extern int i810GLXAllowDirect( ClientPtr client );


extern void i810ClientGetGeometry( DrawablePtr b );

#endif




