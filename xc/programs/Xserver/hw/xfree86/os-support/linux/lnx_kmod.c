#include <sys/utsname.h>
#include <stdlib.h>
#include "xf86_OSproc.h"
#include "xf86_ansic.h"


/*
 * Load a Linux kernel module.
 * This is used by the DRI/DRM to load a DRM kernel module when
 * the X server starts.  It could be used for other purposes in the future.
 * This function will build a complete path/filename by prefixing
 * "/lib/modules/<kernel-version>/" onto the given pathname.
 * Input:
 *    pathname - partial path/filename of the module.
 *               Example: "misc/tdfx.o"
 * Return:
 *    0 for failure, 1 for success
 */
int xf86LoadKernelModule(const char *pathname)
{
   char cmd[2000];
   struct utsname unameInfo;
   int i;

   if (uname(&unameInfo))
      return 0;

   snprintf(cmd, 1999, "insmod /lib/modules/%s/%s",
            unameInfo.release, pathname);

   /* Check for any '../' sequences.  If so, return failure. */
   if (xf86strstr(cmd, "../"))
      return 0;

   if (system(cmd))
      return 0;
   else
      return 1;
}
