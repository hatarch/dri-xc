/* xc/lib/GL/dri/dri_glx.c */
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
 *   Brian Paul <brian@precisioninsight.com>
 *
 * xc/lib/GL/dri/dri_glx.c
 */

#ifdef GLX_DIRECT_RENDERING

#include <unistd.h>
#include <Xlibint.h>
#include <Xext.h>
#include <extutil.h>
#include "glxclient.h"
#include "xf86dri.h"
#include "sarea.h"
#ifdef BRIAN
#include <stdio.h>
#include <dlfcn.h>
#include "dri_glx.h"
#endif



/* Display methods */
/*void *driCreateDisplay(Display *dpy, __DRIdisplay *pdisp);*/
static void driDestroyDisplay(Display *dpy, void *private);


/*****************************************************************/


/*****************************************************************/

#ifdef BRIAN
typedef void *(*CreateScreenFunc)(Display *dpy, int scrn, __DRIscreen *psc,
                                  int numConfigs, __GLXvisualConfig *config);

#define DEFAULT_LIB_DIR "/usr/X11R6/lib/modules"

/*
 * Initialize two arrays:  an array of createScreen function pointers
 * and an array of dlopen library handles.  Arrays are indexed by
 * screen number.
 * We use the DRI in order to find the driCreateScreen function
 * exported by each screen on a display.
 */
static void Find_CreateScreensFuncs(Display *dpy,
                                    CreateScreenFunc *createFuncs,
                                    void **libraryHandles)
{
    const int numScreens = ScreenCount(dpy);
    int scrn;

    for (scrn = 0; scrn < numScreens; scrn++) {
       int directCapable;
       Bool b;
       int driverMajor, driverMinor, driverPatch;
       char *driverName = NULL;

       /* defaults */
       createFuncs[scrn] = NULL;
       libraryHandles[scrn] = NULL;

       if (!XF86DRIQueryDirectRenderingCapable(dpy, scrn, &directCapable)) {
          continue;
       }
       if (!directCapable) {
          continue;
       }

       /*
        * Use DRI to find the device driver for use on screen number 'scrn'.
        */
       b = XF86DRIGetClientDriverName(dpy, scrn, &driverMajor, &driverMinor,
                                      &driverPatch, &driverName);
       if (!b) {
          continue;
       }


       /*
        * dlopen the driver module and call its driCreateScreen function.
        */
       {
          char realDriverName[100];
          void *handle;
          CreateScreenFunc createScreenFunc;
          char *libDir;

          libDir = getenv("DRI_MODULES_DIR");
          if (!libDir)
             libDir = DEFAULT_LIB_DIR;

          sprintf(realDriverName, "%s/%s_dri.so", libDir, driverName);
          printf("OPEN %s\n", realDriverName);

          handle = dlopen(realDriverName, RTLD_LAZY);
          if (!handle) {
             printf("dlopen failed: %s\n", dlerror());
             continue;
          }

          createScreenFunc = (CreateScreenFunc) dlsym(handle, "driCreateScreen");
          if (createScreenFunc) {
             /* success! */
             printf("got driCreateScreen\n");
             createFuncs[scrn] = createScreenFunc;
             libraryHandles[scrn] = handle;
          }
          else {
             printf("dri_glx.c error: did not get driCreateScreen\n");
             dlclose(handle);
          }
       }
    }
}

#endif


void *driCreateDisplay(Display *dpy, __DRIdisplay *pdisp)
{
#ifdef BRIAN
    const int numScreens = ScreenCount(dpy);
#endif
    __DRIdisplayPrivate *pdpyp;
    int eventBase, errorBase;
    int major, minor, patch;

    if (!XF86DRIQueryExtension(dpy, &eventBase, &errorBase)) {
	return NULL;
    }

    if (!XF86DRIQueryVersion(dpy, &major, &minor, &patch)) {
	return NULL;
    }

    pdpyp = (__DRIdisplayPrivate *)Xmalloc(sizeof(__DRIdisplayPrivate));
    if (!pdpyp) {
	return NULL;
    }

    pdpyp->major = major;
    pdpyp->minor = minor;
    pdpyp->patch = patch;

    pdisp->destroyDisplay = driDestroyDisplay;
#ifdef BRIAN
    pdisp->createScreen = (CreateScreenFunc *) Xmalloc(numScreens * sizeof(void *));
    pdisp->libraryHandles = (void **) Xmalloc(numScreens * sizeof(void*));
    Find_CreateScreensFuncs(dpy, pdisp->createScreen, pdisp->libraryHandles);
    /* xxx temporary */
#if 000
    pdisp->createScreen[0] = driCreateScreen;
    pdisp->libraryHandles[0] = NULL;
#endif
#else
    pdisp->createScreen   = driCreateScreen;
#endif

    return (void *)pdpyp;
}


static void driDestroyDisplay(Display *dpy, void *private)
{
    __DRIdisplayPrivate *pdpyp = (__DRIdisplayPrivate *)private;
#ifdef BRIAN0
    int numScreens = ScreenCount(dpy);
    int i;

    for (i = 0; i < numScreens; i++) {
       if (pdisp->libraryHandles[i])
          dlclose(pdisp->libraryHandles[i]);
    }
    Xfree(pdisp->createScreen);
    Xfree(pdisp->libraryHandles);
#endif

    if (pdpyp)
	Xfree(pdpyp);
}


#endif
