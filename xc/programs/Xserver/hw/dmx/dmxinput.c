/* $XFree86$ */
/*
 * Copyright 2001,2002 Red Hat Inc., Durham, North Carolina.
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
 *   David H. Dawes <dawes@xfree86.org>
 *   Kevin E. Martin <kem@redhat.com>
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include "inputstr.h"
#include "input.h"

#include "dmx.h"
#include "dmxlog.h"
#include "dmxinput.h"
#include "dmxdummy.h"
#include "dmxbeinput.h"
#include "dmxconsole.h"
#include "dmxlocal.h"

Bool LegalModifier(unsigned int key, DevicePtr pDev)
{
    return TRUE;
}

void InitInput(int argc, char **argv)
{
    int          i;
    DMXInputInfo *dmxInput;

    if (!dmxNumInputs)
        dmxLog(dmxFatal, "InitInput: no inputs specified\n");
    
    for (i = 0, dmxInput = &dmxInputs[0]; i < dmxNumInputs; i++, dmxInput++) {
        dmxLogInput(dmxInput, "\n");
        if (!strcmp(dmxInput->name, "console")) dmxConsoleInitInput(dmxInput);
        else if (!strcmp(dmxInput->name, "dummy")) dmxDummyInitInput(dmxInput);
        else if (!strncmp(dmxInput->name, "local", 5))
            dmxLocalInitInput(dmxInput);
        else dmxBackEndInitInput(dmxInput);
    }
}

void ProcessInputEvents()
{
    int          i;
    DMXInputInfo *dmxInput;

                                /* FIXME: if possible, don't poll every
                                 * input */
    for (i = 0, dmxInput = &dmxInputs[0]; i < dmxNumInputs; i++, dmxInput++)
        if (dmxInput->processInputEvents)
            dmxInput->processInputEvents(dmxInput);
}
