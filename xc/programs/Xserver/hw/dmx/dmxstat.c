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

#include <sys/time.h>
#include "dmx.h"
#include "dmxstat.h"
#include "dmxlog.h"

struct _DMXStatInfo {
    unsigned long syncCount;
    unsigned long oldSyncCount;

    int           pos;
    int           count;
    unsigned long usec[DMX_STAT_LENGTH];
    
    unsigned long bins[DMX_STAT_BINS];
};

static OsTimerPtr dmxStatTimer;
static int        dmxStatInterval;
static int        dmxStatDisplays;

/* This is only useful for intervals < about 4 sec */
static unsigned long usec(struct timeval *stop, struct timeval *start)
{
    return (stop->tv_sec - start->tv_sec) * 1000000
        + stop->tv_usec - start->tv_usec;
}

static unsigned long avg(DMXStatInfo *stat)
{
    unsigned long sum;
    int           i;

    if (!stat->count) return 0;

    for (i = 0, sum = 0; i < stat->count; i++) sum += stat->usec[i];
    return sum / stat->count;
}

void dmxStatActivate(const char *interval, const char *displays)
{
    dmxStatInterval = (interval ? atoi(interval) : 1) * 1000;
    dmxStatDisplays = (displays ? atoi(displays) : 0);

    if (dmxStatInterval < 1000) dmxStatInterval = 1000;
    if (dmxStatDisplays < 0) dmxStatDisplays = 0;
}

DMXStatInfo *dmxStatAlloc(void)
{
    DMXStatInfo *pt = malloc(sizeof(*pt));
    memset(pt, 0, sizeof(*pt));
    return pt;
}

void dmxStatFree(DMXStatInfo *pt)
{
    if (pt) free(pt);
}

void dmxStatSync(DMXScreenInfo *dmxScreen,
                 struct timeval *stop, struct timeval *start)
{
    DMXStatInfo   *stat   = dmxScreen->stat;
    unsigned long elapsed = usec(stop, start);
    unsigned long thresh;
    int           i;

    ++stat->syncCount;
    if (stat->count != DMX_STAT_LENGTH) ++stat->count;
    if (++stat->pos >= DMX_STAT_LENGTH) stat->pos = 0;
    stat->usec[stat->pos] = elapsed;
    for (i = 0, thresh = 10; i < DMX_STAT_BINS-1; i++) {
        if (elapsed < thresh) {
            ++stat->bins[i];
            break;
        }
        thresh *= 10;
    }
    if (i == DMX_STAT_BINS-1) ++stat->bins[i];
#if 0
    if (stat->syncCount < 20) {
        dmxLog(dmxDebug, "%lu count=%d pos=%d elapsed=%lu bin=%d\n",
               stat->syncCount, stat->count, stat->pos, elapsed, i);
    }
#endif
}

static CARD32 dmxStatCallback(OsTimerPtr timer, CARD32 time, pointer arg)
{
    int         i, j;
    static int  header = 0;
    int         limit = dmxNumScreens;

    if (!dmxNumScreens) {
        header = 0;
        return DMX_STAT_INTERVAL;
    }

    if (!header++ || !(header % 10)) {
        dmxLog(dmxDebug,
               "Scr SyncCount    Sync/s   us/Sync | "
               "  <10us  <100us    <1ms   <10ms  <100ms     <1s     >1s\n");
    }

    if (dmxStatDisplays && dmxStatDisplays < limit) limit = dmxStatDisplays;
    for (i = 0; i < limit; i++) {
        DMXScreenInfo *dmxScreen = &dmxScreens[i];
        DMXStatInfo   *stat      = dmxScreen->stat;
        
        if (!stat) continue;

        dmxLog(dmxDebug, "%3d %9lu %9lu %9lu |",
               i,
               stat->syncCount,
               (stat->syncCount - stat->oldSyncCount) * 1000 / dmxStatInterval,
               avg(stat));
        for (j = 0; j < DMX_STAT_BINS; j++)
            dmxLogCont(dmxDebug, " %7lu", stat->bins[j]);
        dmxLogCont(dmxDebug, "\n");

                                /* Reset/clear */
        stat->oldSyncCount = stat->syncCount;
        for (j = 0; j < DMX_STAT_BINS; j++) stat->bins[j] = 0;
    }
    return DMX_STAT_INTERVAL;
}

void dmxStatInit(void)
{
    if (dmxStatInterval)
        dmxStatTimer = TimerSet(NULL, 0,
                                dmxStatInterval, dmxStatCallback, NULL);
}

void dmxSync(DMXScreenInfo *dmxScreen)
{
    if (!dmxStatInterval) {
        XSync(dmxScreen->display, False);
    } else {
        struct timeval start, stop;
        
        gettimeofday(&start, 0);
        XSync(dmxScreen->display, False);
        gettimeofday(&stop, 0);
        dmxStatSync(dmxScreen, &stop, &start);
    }
}
