/* $XFree86$ */
/*
 * Copyright 2002 Red Hat Inc., Durham, North Carolina.
 *
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation on the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the
 * next paragraph) shall be included in all copies or substantial
 * portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NON-INFRINGEMENT.  IN NO EVENT SHALL RED HAT AND/OR THEIR SUPPLIERS
 * BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
 * ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

/*
 * Authors:
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include "dmx.h"
#include "dmxsigio.h"
#include "dmxevents.h"
#include "dmxlocal.h"
#include <signal.h>
#include <unistd.h>
#include <sys/fcntl.h>

static int  dmxFdCount      = 0;
static Bool dmxInputEnabled = TRUE;

static void dmxSigioHandler(int sig)
{
    int          i;
    DMXInputInfo *dmxInput;

    for (i = 0, dmxInput = &dmxInputs[0]; i < dmxNumInputs; i++, dmxInput++)
        if (dmxInput->kbd->sigioState == DMX_ACTIVESIGIO)
            dmxInput->kbd->read(dmxInput->kbd->private,
                                dmxEnqueueEvent,
                                dmxCheckSpecialKeys,
                                dmxInput);
}

void dmxSigioBlock(void)
{
    sigset_t s;

    sigemptyset(&s);
    sigaddset(&s, SIGIO);
    sigprocmask(SIG_BLOCK, &s, 0);
}

void dmxSigioUnblock(void)
{
    sigset_t s;

    sigemptyset(&s);
    sigaddset(&s, SIGIO);
    sigprocmask(SIG_UNBLOCK, &s, 0);
}

static void dmxSigioHook(void)
{
    struct sigaction a;
    sigset_t         s;

    memset(&a, 0, sizeof(a));
    a.sa_handler = dmxSigioHandler;
    sigemptyset(&a.sa_mask);
    sigaddset(&a.sa_mask, SIGIO);
    sigaddset(&a.sa_mask, SIGALRM);
    sigaddset(&a.sa_mask, SIGVTALRM);
    sigaction(SIGIO, &a, 0);
    
    sigemptyset(&s);
    sigprocmask(SIG_SETMASK, &s, 0);
}

static void dmxSigioUnhook(void)
{
    struct sigaction a;

    memset (&a, 0, sizeof(a));
    a.sa_handler = SIG_IGN;
    sigemptyset(&a.sa_mask);
    sigaction(SIGIO, &a, 0);
}

static void dmxSigioAdd(DMXInputInfo *dmxInput)
{
    int flags;
    int fd = dmxInput->kbd->sigioFd;

    switch (dmxInput->kbd->sigioState) {
    case DMX_NOSIGIO:     return;
    case DMX_USESIGIO:    dmxInput->kbd->sigioState = DMX_ACTIVESIGIO; break;
    case DMX_ACTIVESIGIO: return;
    }

    fcntl(fd, F_SETOWN, getpid());
    flags = fcntl(fd, F_GETFL);
    flags |= O_ASYNC|O_NONBLOCK;
    fcntl(fd, F_SETFL, flags);
    
    AddEnabledDevice(fd);

    if (++dmxFdCount == 1) dmxSigioHook();
}

static void dmxSigioRemove(DMXInputInfo *dmxInput)
{
    int flags;
    int fd = dmxInput->kbd->sigioFd;

    switch (dmxInput->kbd->sigioState) {
    case DMX_NOSIGIO:     return;
    case DMX_USESIGIO:    return;
    case DMX_ACTIVESIGIO: dmxInput->kbd->sigioState = DMX_USESIGIO; break;
    }

    RemoveEnabledDevice(fd);
    
    flags = fcntl(fd, F_GETFL);
    flags &= ~(O_ASYNC|O_NONBLOCK);
    fcntl(fd, F_SETFL, flags);

    if (!--dmxFdCount) dmxSigioUnhook();
}

void dmxSigioEnableInput(void)
{
    int              i;
    DMXInputInfo     *dmxInput;

    dmxInputEnabled = TRUE;
    for (i = 0, dmxInput = &dmxInputs[0]; i < dmxNumInputs; i++, dmxInput++)
        dmxSigioAdd(dmxInput);
}

void dmxSigioDisableInput(void)
{
    int              i;
    DMXInputInfo     *dmxInput;

    dmxInputEnabled = FALSE;
    for (i = 0, dmxInput = &dmxInputs[0]; i < dmxNumInputs; i++, dmxInput++)
        dmxSigioRemove(dmxInput);
}

void dmxSigioRegister(DMXInputInfo *dmxInput, int fd)
{
    dmxInput->kbd->sigioState = DMX_USESIGIO;
    dmxInput->kbd->sigioFd    = fd;
    if (dmxInputEnabled) dmxSigioAdd(dmxInput);
}

void dmxSigioUnregister(DMXInputInfo *dmxInput)
{
    if (dmxInput->kbd->sigioState == DMX_NOSIGIO) return;
    dmxSigioRemove(dmxInput);
    dmxInput->kbd->sigioState = DMX_NOSIGIO;
}
