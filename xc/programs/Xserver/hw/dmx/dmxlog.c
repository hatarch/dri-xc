/* $XFree86$ */
/*
 * Copyright 2001 Red Hat Inc., Durham, North Carolina.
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

/* This isn't declared in any header files.  It should probably be in
 * Xserver/include/os.h  */
extern void VFatalError(const char *msg, va_list args);

static dmxLogLevel dmxCurrentLogLevel = dmxDebug;

dmxLogLevel
dmxSetLogLevel(dmxLogLevel newLevel)
{
    dmxLogLevel oldLevel = dmxCurrentLogLevel;
    if (newLevel < dmxDebug) newLevel = dmxDebug;
    if (newLevel > dmxFatal) newLevel = dmxFatal;
    dmxCurrentLogLevel = newLevel;
    return oldLevel;
}

dmxLogLevel
dmxGetLogLevel(void)
{
    return dmxCurrentLogLevel;
}

#if 0
void
dmxOpenLogFile(const char *filename)
{
}

void
dmxCloseLogFile(void)
{
}
#endif

void
dmxLog(dmxLogLevel logLevel, const char *format, ...)
{
    va_list    args;
    const char *type = "??";

    switch (logLevel) {
    case dmxDebug:   type = ".."; break;
    case dmxInfo:    type = "II"; break;
    case dmxWarning: type = "**"; break;
    case dmxError:   type = "!!"; break;
    case dmxFatal:   type = "Fatal Error"; break;
    }

    ErrorF("(%s) dmx: ", type);
    if (logLevel == dmxFatal || logLevel >= dmxCurrentLogLevel) {
        va_start(args, format);
        if (logLevel == dmxFatal) VFatalError(format, args);
        else VErrorF(format, args);
        va_end(args);
    }
}

void
dmxArgList(dmxLogLevel logLevel, int argc, char **argv)
{
    int i;
    for (i = 0; i < argc; i++)
        dmxLog(logLevel, "   Arg[%d] = \"%s\"\n", i, argv[i]);
}
