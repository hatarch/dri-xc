#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include "xf86_OSproc.h"
#include "xf86_ansic.h"


#define MODPROBE_PATH_FILE      "/proc/sys/kernel/modprobe"
#define MAX_PATH                1024


/*
 * Load a Linux kernel module.
 * This is used by the DRI/DRM to load a DRM kernel module when
 * the X server starts.  It could be used for other purposes in the future.
 * Input:
 *    modName - name of the kernel module (Ex: "tdfx")
 * Return:
 *    0 for failure, 1 for success
 */
int xf86LoadKernelModule(const char *modName)
{
   char mpPath[MAX_PATH] = "";
   int fd = -1, status, n;
   pid_t pid;

   /* get the path to the modprobe program */
   fd = open(MODPROBE_PATH_FILE, O_RDONLY);
   if (fd >= 0) {
      int count = read(fd, mpPath, MAX_PATH - 1);
      if (count <= 0) {
         mpPath[0] = 0;
      }
      else if (mpPath[count - 1] == '\n') {
         mpPath[count - 1] = 0;  /* replaces \n with \0 */
      }
      close(fd);
      /* if this worked, mpPath will be "/sbin/modprobe" or similar. */
   }

   if (mpPath[0] == 0) {
      /* we failed to get the path from the system, use a default */
      xf86strcpy(mpPath, "/sbin/modprobe");
   }

   /*ErrorF(">>> pre-fork\n");*/

   /* now fork/exec the modprobe command */
   switch (pid = fork()) {
      case 0:  /* child */
         /*ErrorF(">>> execl begin\n");*/
         n = execl(mpPath, "modprobe", "-v", modName, NULL);
         /*ErrorF(">>> execl failed %d\n", n);*/
         if (n) {
            /*ErrorF(">>> n is true\n");*/
            exit(EXIT_FAILURE);  /* if we get here the child's exec failed */
         }
         else {
            /*ErrorF(">>> n is false\n");*/
            exit(0);
         }
         break;
      case -1:  /* fork failed */
         return 0;
      default:  /* fork worked */
         /*ErrorF(">>> waiting\n");*/
         if (waitpid(pid, &status, 0) == -1) {
            /*ErrorF(">>> waitpid failed\n");*/
            return 0;
         }
         /*
         ErrorF(">>> status = %d\n", status);
         ErrorF(">>> WIFEXITED(status) = %d\n", WIFEXITED(status));
         ErrorF(">>> WEXITSTATUS(status) = %d\n", WEXITSTATUS(status));
         */
         if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            /*ErrorF(">>> success\n");*/
            return 1;  /* success! */
         }
         else {
            /*ErrorF(">>> failure\n");*/
            return 0;
         }
   }

   /* never get here */
   /*ErrorF(">>> never get here\n");*/
   return 0;
}
