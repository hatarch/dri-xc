/* $XFree86: xc/lib/GL/dri/dri_mesa_init.c,v 1.2 1999/06/27 14:07:23 dawes Exp $ */
/**************************************************************************

Copyright 1998-1999 Precision Insight, Inc., Cedar Park, Texas.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sub license, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice (including the
next paragraph) shall be included in all copies or substantial portions
of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT.
IN NO EVENT SHALL PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 * $PI: xc/lib/GL/dri/dri_mesa_init.c,v 1.5 1999/06/21 05:13:54 martin Exp $
 */

#ifdef GLX_DIRECT_RENDERING

#ifdef GLX_USE_DLOPEN
#include <stdio.h>
#include <dlfcn.h>
#endif
#include "dri_mesa.h"
#include "dri_xmesaapi.h"
#include "dri_mesa_init.h"


int dlopen_error;

#ifdef GLX_USE_DLOPEN
static void *resolveSymbol(void *handle, char *name)
{
    char *error;
    void *func;

    func = dlsym(handle, name);
    if ((error = dlerror()) != NULL) {
	fputs(error, stderr);
	fputs("\n", stderr);
	dlopen_error = True;
	return NULL;
    }

    return func;
}
#endif

void *driMesaInitAPI(char *name, __XMESAapi *XMesaAPI)
{
    void *handle = (void *)NULL;
#ifdef GLX_USE_DLOPEN
    char libname[256];

    dlopen_error = False;

    if (name) {
	snprintf(libname, 256, "%s_dri.so", name);
    } else {
	return NULL;
    }

    handle = dlopen(libname, RTLD_NOW);
    if (!handle) {
	fputs(dlerror(), stderr);
	fputs("\n", stderr);
	return NULL;
    }

    XMesaAPI->InitDriver = resolveSymbol(handle, "XMesaInitDriver");
    XMesaAPI->ResetDriver = resolveSymbol(handle, "XMesaResetDriver");
    XMesaAPI->CreateVisual = resolveSymbol(handle, "XMesaCreateVisual");
    XMesaAPI->DestroyVisual = resolveSymbol(handle, "XMesaDestroyVisual");
    XMesaAPI->CreateContext = resolveSymbol(handle, "XMesaCreateContext");
    XMesaAPI->DestroyContext = resolveSymbol(handle, "XMesaDestroyContext");
    XMesaAPI->CreateWindowBuffer =
	resolveSymbol(handle, "XMesaCreateWindowBuffer");
    XMesaAPI->CreatePixmapBuffer =
	resolveSymbol(handle, "XMesaCreatePixmapBuffer");
    XMesaAPI->DestroyBuffer = resolveSymbol(handle, "XMesaDestroyBuffer");
    XMesaAPI->SwapBuffers = resolveSymbol(handle, "XMesaSwapBuffers");
    XMesaAPI->MakeCurrent = resolveSymbol(handle, "XMesaMakeCurrent");

#else

    XMesaAPI->InitDriver = XMesaInitDriver;
    XMesaAPI->ResetDriver = XMesaResetDriver;
    XMesaAPI->CreateVisual = XMesaCreateVisual;
    XMesaAPI->DestroyVisual = XMesaDestroyVisual;
    XMesaAPI->CreateContext = XMesaCreateContext;
    XMesaAPI->DestroyContext = XMesaDestroyContext;
    XMesaAPI->CreateWindowBuffer = XMesaCreateWindowBuffer;
    XMesaAPI->CreatePixmapBuffer = XMesaCreatePixmapBuffer;
    XMesaAPI->DestroyBuffer = XMesaDestroyBuffer;
    XMesaAPI->SwapBuffers = XMesaSwapBuffers;
    XMesaAPI->MakeCurrent = XMesaMakeCurrent;

    handle = (void *)1;
#endif

    if (dlopen_error) {
	return NULL;
    }

    return handle;
}

void driMesaDestroyAPI(void *handle)
{
#ifdef GLX_USE_DLOPEN
    if (handle) dlclose(handle);
#endif
}

#endif
