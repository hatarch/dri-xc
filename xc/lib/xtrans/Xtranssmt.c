/* $XFree86$ */
/*
 * Copyright 2000 Precision Insight, Inc., Cedar Park, Texas.
 * All rights reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 * 
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 * 
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR ANY CLAIM, DAMAGES OR
 * OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 *
 * Author: Rickard E. (Rik) Faith <faith@precisioninsight.com>
 *
 * NOTE: This file provides support for client-side access of the SMT
 * protocol.  This support has to be available to libX11 so that the SMT
 * connection can be brought up transparently for all connections (i.e.,
 * even though this is a protocol "extension", it should not have to be
 * linked into each application specially).
 */

#include <X11/Xpoll.h>

int
TRANS(SmtClient)(XtransConnInfo ciptr)
{
    PRMSG (2,"SmtClient(%d)\n", ciptr->fd, 0, 0);
    return ciptr->smt_size > 0;
}

#ifdef TRANS_CLIENT
int
TRANS(SmtKickServer)(XtransConnInfo ciptr, int always)
{
    int    rp   = ciptr->smt_buf->rp[ciptr->smt_buf->clientSet];
    int    wp   = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    CARD32 zero = 0;
    int    ret;

    if (!ciptr->smt_size) return -1;
    
    PRMSG (2,"SmtkickServer(%d,%d) %d\n",
	   ciptr->fd, always, ciptr->smt_server->sleeping);
    PRMSG (2, "   rp = %lu, wp = %lu, sendEvent = %lu\n",
	   rp, wp, ciptr->smt_buf->sendEvent);

#if XF86SMT_STATS
    ++ciptr->smt_stats_possible_kicks;
#endif
    if (/*always || */ciptr->smt_server->sleeping) {
#if XF86SMT_STATS
	++ciptr->smt_stats_actual_kicks;
#endif
	ret = ciptr->smt_orig->Write(ciptr, (char *)&zero, sizeof(zero));
	return ret;
    }
    return 0;
}

static int
TRANS(SmtWriteInt) (XtransConnInfo ciptr, char *buf, int size)
{
    int rp      = ciptr->smt_buf->rp[ciptr->smt_buf->clientSet];
    int wp      = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    int avail   = (rp + ciptr->smt_last - wp) % ciptr->smt_size;
    int total;
    int pend;
    int count;

    pend = total = (size > avail) ? avail : size;

    PRMSG (2,"SmtWriteInt(%d,%d) %d \n", ciptr->fd, size, total);
    PRMSG (2, "   rp = %d, wp = %d, avail = %d\n", rp, wp, avail);

    if (!avail) {
	errno = EAGAIN;		/* Fake non-blocking I/O */
	return -1;		/* SMT area full */
    }

    while (pend) {
				/* How much can be written before wrap? */
	count = (wp >= rp) ? ciptr->smt_size - wp : rp - wp - 1;

				/* But don't write more than we have */
	if (count > pend) count = pend;

				/* Write and update pointers */
	memcpy((void *)&ciptr->smt_buf->data[wp], buf, count);
	pend -= count;
	wp   += count;
	buf  += count;
	if (wp == ciptr->smt_size) wp = 0;
    }
    ciptr->smt_buf->wp[ciptr->smt_buf->clientSet] = wp;	/* Update wp */
    
    PRMSG (2, "   rp = %d, wp = %d, total = %d\n", rp, wp, total);

    if (!total
	|| rp < 0
	|| wp < 0
	|| rp > ciptr->smt_last
	|| wp > ciptr->smt_last)
	PRMSG (2, "   rp=%d, wp=%d, last=%d *******************************\n",
	       rp, wp, ciptr->smt_last);

    return total;
}

static int
TRANS(SmtWriteTotal) (XtransConnInfo ciptr, int orig, int total)
{
#if 0
    int ret;
#endif
    
    if (total <= 0) return total;

#if 0
#if 1
    ret = ciptr->smt_orig->Write(ciptr, (char *)&total, sizeof(total));
#else
    {
	struct {
	    int  total;
	    int  x[127];
	} d;
	d.total = total;
	ret = ciptr->smt_orig->Write(ciptr, (char *)&d, sizeof(d));
    }
#endif
    if (ret < 0) {
				/* Back out write */
	ciptr->smt_buf->wp = orig;
	return ret;
    }
    if (ret != 4) {
	PRMSG (1, "SmtWrite failed, ret = %d! *****************************\n",
	       ret, 0, 0);
    }
#else
				/* Only write to server if it's sleeping.
                                   There is a race here, but it's ok: if
                                   the server goes to sleep right away, and
                                   misses our Write, we'll fill up the
                                   buffer and then write unconditionally
                                   before we go to sleep.  This will avoid
                                   deadlock. */
    TRANS(SmtKickServer(ciptr, 0));
#endif
    
    return total;
}

static int
TRANS(SmtWritev) (XtransConnInfo ciptr, struct iovec *buf, int size)
{
    int  orig  = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    int  i;
    int  total = 0;
    int  len;
    int  count;
    char *base;
    
    PRMSG (2, "SmtWritev(%d,%x,%d) *************************************\n",
	   ciptr->fd, buf, size);

    for (i = 0; i < size; i++) {
	for (len = buf[i].iov_len, base = buf[i].iov_base; len > 0;) {
	    count = TRANS(SmtWriteInt) (ciptr, base, len);
	    if (count < 0 && !total) {
		int errno_save = errno;
		PRMSG (2,"   returning -1, errno = %d\n", errno_save, 0, 0);
		errno = errno_save;
		return -1;
	    }
	    if (count <= 0) {
		PRMSG (2,"   returning %d\n", total, 0, 0);
		return TRANS(SmtWriteTotal)(ciptr, orig, total);
	    }
	    len   -= count;
	    total += count;
	    base  += count;
	}
    }
    PRMSG (2,"   returning %d\n", total, 0, 0);
    return TRANS(SmtWriteTotal) (ciptr, orig, total);
}

static int
TRANS(SmtWrite) (XtransConnInfo ciptr, char *buf, int size)
{
    int orig  = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    int total;

    PRMSG (2,"SmtWrite(%d,%d)\n", ciptr->fd, size, 0);

    total = TRANS(SmtWriteInt) (ciptr, buf, size);
    return TRANS(SmtWriteTotal) (ciptr, orig, total);
}

static void StopMe2(void)
{
    PRMSG(1,"StopMe\n", 0, 0, 0);
}

int
TRANS(SmtSetWritePointer) (XtransConnInfo ciptr, char *pt)
{
    int have;
    int wp = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    int rp = ciptr->smt_buf->rp[ciptr->smt_buf->clientSet];
    
    if (pt < &ciptr->smt_buf->data[0]
	|| pt > &ciptr->smt_buf->data[ciptr->smt_last] + 1) {
	PRMSG (2, "SmtSetWritePointer pt (%p) not in valid range (%p-%p)\n",
	       pt,
	       &ciptr->smt_buf->data[0],
	       &ciptr->smt_buf->data[ciptr->smt_last]);
	return -1;
    }

#if 0
    {
	int  i;
	unsigned char *p = &ciptr->smt_buf->data[wp];
	have = (char *)pt - (char *)p;
	
	fprintf(stderr,"%4d (%p):", have, p);
	for (i = 0; i < (have < 16 ? have : 16); i++, ++p) {
	    fprintf(stderr, " %02x", *p);
	}
	fprintf(stderr,"\n");
	if (have <= 0) {
	    fprintf(stderr,"**********************************************\n");
	    fprintf(stderr,"pt = %p, wp = %p (%d)\n",
		    pt, &ciptr->smt_buf->data[wp], wp);
	    fprintf(stderr,"**********************************************\n");
	    StopMe2();
	}
    }
#endif


	   
    if (pt == &ciptr->smt_buf->data[ciptr->smt_last] + 1)
	ciptr->smt_buf->wp[ciptr->smt_buf->clientSet] = 0;
    else
	ciptr->smt_buf->wp[ciptr->smt_buf->clientSet]
	    = pt - &ciptr->smt_buf->data[0];

    PRMSG(2,"SmtSetWritePointer wp = %d, rp = %d, new wp = %d\n",
	  wp, rp, ciptr->smt_buf->wp[ciptr->smt_buf->clientSet]);
    if (wp < rp && ciptr->smt_buf->wp[ciptr->smt_buf->clientSet] > rp)
	StopMe2();

    return 0;
}

char *
TRANS(SmtGetWritePointer) (XtransConnInfo ciptr)
{
    int wp = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    
    PRMSG (2,"SmtGetWritePointer(%d) = %p (%d)\n",
	   ciptr->fd, (char *)&ciptr->smt_buf->data[wp], wp);

    return (char *)&ciptr->smt_buf->data[wp];
}

/* SmtGetMaxWritePointer is used for dpy->bufmax, which is a pointer to the
   byte that is just _after_ the last valid byte in the buffer. */
char *
TRANS(SmtGetMaxWritePointer) (XtransConnInfo ciptr)
{
    int rp = ciptr->smt_buf->rp[ciptr->smt_buf->clientSet];
    int wp = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    int m;

    if (rp <= 4)       m = ciptr->smt_last - 3;
    else if (wp >= rp) m = ciptr->smt_last + 1;
    else               m = rp - 4;
    
    PRMSG (2,"SmtGetMaxWritePointer(%d) = %p (%d)\n",
	   ciptr->fd, &ciptr->smt_buf->data[m], m);
    PRMSG (2,"  wp = %d, rp = %d\n", wp, rp, 0);
    
    return (char *)&ciptr->smt_buf->data[m];
}

char *
TRANS(SmtGetBufferPointer) (XtransConnInfo ciptr)
{
    PRMSG (2,"SmtGetBufferPointer(%d) = %p\n",
	   ciptr->fd, &ciptr->smt_buf->data[0], 0);
    return (char *)&ciptr->smt_buf->data[0];
}

int
TRANS(SmtWrapOk) (XtransConnInfo ciptr)
{
    PRMSG (2,"SmtWrapOk(%d) = %d\n",
	   ciptr->fd,
	   ciptr->smt_buf->clientSet == ciptr->smt_buf->serverSet, 0);
    return ciptr->smt_buf->clientSet == ciptr->smt_buf->serverSet
	&& ciptr->smt_buf->rp[ciptr->smt_buf->serverSet];
}

int
TRANS(SmtBeforeWrapPointer) (XtransConnInfo ciptr)
{
    int wp        = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    int rp        = ciptr->smt_buf->rp[ciptr->smt_buf->clientSet];
    int clientSet = (ciptr->smt_buf->clientSet ? 0 : 1);
		     
    PRMSG (2,"SmtBeforeWrapPointer(%d) client=%d server=%d\n",
	   ciptr->fd, ciptr->smt_buf->clientSet, ciptr->smt_buf->serverSet);
    PRMSG (2,"   wp=%d rp=%d\n", wp, rp, 0);

    ciptr->smt_buf->rp[clientSet] = rp;
    ciptr->smt_buf->wp[clientSet] = 0;

    return 0;
}

int
TRANS(SmtWrapPointer) (XtransConnInfo ciptr)
{
    int rp = ciptr->smt_buf->rp[ciptr->smt_buf->clientSet];
    int wp = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    
    PRMSG (2,"SmtWrapPointer(%d) wp=%d rp=%d ==============================\n",
	   ciptr->fd, wp, rp);

#if XF86SMT_STATS
    ++ciptr->smt_stats_wraps;
#endif
    ciptr->smt_buf->clientSet = (ciptr->smt_buf->clientSet ? 0 : 1);
    
    rp = ciptr->smt_buf->rp[ciptr->smt_buf->clientSet];
    wp = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    PRMSG (2,"   wp=%d rp=%d\n", wp, rp, 0);
    
    return 0;
}

static int
TRANS(SmtClose) (XtransConnInfo ciptr)
{
    PRMSG (1, "SmtClose(%d) ***********************************************\n",
           ciptr->fd, 0, 0);
    
    xfree(ciptr->transptr);
    ciptr->transptr        = ciptr->smt_orig;
    ciptr->smt_orig        = NULL;
				/* FIXME: detach segment here */
    ciptr->smt_buf         = NULL;
    ciptr->smt_size        = 0;

#if XF86SMT_STATS
    fprintf(stderr,
	    "XF86SMT Stats:\n"
	    "        Kicks: possible = %lu, actual = %lu (%lu%%)\n"
	    "        Event requests = %lu\n"
	    "        Wraps = %lu\n",
	    ciptr->smt_stats_possible_kicks,
	    ciptr->smt_stats_actual_kicks,
	    100 * ciptr->smt_stats_actual_kicks
	    / ciptr->smt_stats_possible_kicks,
	    ciptr->smt_stats_event_requests,
	    ciptr->smt_stats_wraps);
#endif
    
    return ciptr->transptr->Close ? ciptr->transptr->Close(ciptr) : 0;
}

int
TRANS(SmtStart) (XtransConnInfo ciptr, char *buf, int size,
		 XtransSmtSrv *server, int eventBase, int errorBase)
{
    PRMSG (2,"SmtStart(%d,%p,%d)\n", ciptr->fd, buf, size);
    
    if (!TRANS(IsLocal)) return -1;
    
    ciptr->smt_orig           = ciptr->transptr;
    ciptr->transptr           = xalloc(sizeof(*ciptr->transptr));
    if (!ciptr->transptr) {
	ciptr->transptr = ciptr->smt_orig;
	ciptr->smt_orig = NULL;
	return -1;
    }
    memcpy(ciptr->transptr, ciptr->smt_orig, sizeof(*ciptr->transptr));
    ciptr->transptr->Close    = TRANS(SmtClose);
    ciptr->transptr->Write    = TRANS(SmtWrite);
    ciptr->transptr->Writev   = TRANS(SmtWritev);
    
    ciptr->smt_buf            = (struct _XtransSmtBuf *)buf;
    ciptr->smt_buf->clientSet = 0;
    ciptr->smt_buf->wp[0]     = 0;
    ciptr->smt_buf->wp[1]     = 0;
    ciptr->smt_buf->sendEvent = 0;
    ciptr->smt_server         = server;
    ciptr->smt_size           = size - 128; /* FIXME!!!!!!! */
    ciptr->smt_last           = ciptr->smt_size - 1;
    ciptr->smt_eventBase      = eventBase;
    ciptr->smt_errorBase      = errorBase;

#if XF86SMT_STATS
    ciptr->smt_stats_possible_kicks = 0;
    ciptr->smt_stats_actual_kicks   = 0;
    ciptr->smt_stats_event_requests = 0;
    ciptr->smt_stats_wraps          = 0;
#endif
    return 0;
}

int
TRANS(SmtRequestEvent)(XtransConnInfo ciptr)
{
    PRMSG (2,"SmtRequestEvent(%d)\n", ciptr->fd, 0, 0);
    if (ciptr->smt_buf->sendEvent) {
	PRMSG (2, "SmtRequestEvent(%d): sendEvent = %d!\n",
	       ciptr->fd, ciptr->smt_buf->sendEvent, 0);
	return 0;
    }

#if XF86SMT_STATS
    ++ciptr->smt_stats_event_requests;
#endif
    ciptr->smt_buf->sendEvent = 1; /* Client sets */
    return TRANS(SmtKickServer)(ciptr, 1);
}

int
TRANS(SmtCheckEvent)(XtransConnInfo ciptr, int eventType)
{
				/* FIXME: X tries to do information hiding
                                   that makes getting at this value a bit
                                   ugly.  So, hardcode it for now until we
                                   know if SMT needs more events -- if not,
                                   we can assume there is only one event,
                                   with the value of eventBase. */
#define XF86SmtBufferEmptyEvent 0
    PRMSG (2,"SmtCheckEvent(%d) %d %d\n",
	   ciptr->fd,
	   eventType,
	   ciptr->smt_eventBase + XF86SmtBufferEmptyEvent);
    return eventType == ciptr->smt_eventBase + XF86SmtBufferEmptyEvent;
}

int
TRANS(SmtAvailable)(XtransConnInfo ciptr)
{
    if (!ciptr->smt_size) return 0;
    return (ciptr->smt_buf->rp + ciptr->smt_last - ciptr->smt_buf->wp)
	% ciptr->smt_size;
}

int
TRANS(SmtAvailableAtStart)(XtransConnInfo ciptr)
{
    int rp = ciptr->smt_buf->rp[ciptr->smt_buf->clientSet];
    int wp = ciptr->smt_buf->wp[ciptr->smt_buf->clientSet];
    
    if (!ciptr->smt_size) return 0;
    PRMSG (2,"SmtAvailableAtStart(%d) = %d (available = %d)\n",
	   ciptr->fd, rp ? rp : ciptr->smt_size, TRANS(SmtAvailable)(ciptr));
    if (rp > wp) return 0;
    return rp ? rp : 0;
}

#endif /* TRANS_CLIENT */

#ifdef TRANS_SERVER
static int
TRANS(SmtReadv) (XtransConnInfo ciptr, struct iovec *buf, int size)
{
    int  i;
    int  total = 0;
    int  len;
    int  count;
    char *base;
    
    PRMSG (2,"SmtReadv(%d,%x,%d) ******************************\n",
	   ciptr->fd, buf, size);

    for (i = 0; i < size; i++) {
	for (len = buf[i].iov_len, base = buf[i].iov_base; len > 0;) {
	    count = ciptr->transptr->Read(ciptr, base, len);
	    if (count < 0 && !total) return -1;
	    if (count <= 0)          return total;
	    len   -= count;
	    total += count;
	    base  += count;
	}
    }
    exit(1);			/* This routine is never used in the server */
    return total;
}

extern void           XFree86SMTWriteBufferEmptyEvent(void *, int);
extern XtransSmtSrv   *XF86SmtServerArea;
static fd_set         SmtClientsPending;
static int            SmtClientsPendingCount = 0;
static int            SmtClientsPendingInit  = 0;
static XtransConnInfo SmtClient[MAXCLIENTS];
static int            SmtClientCount         = 0;
static XtransConnInfo tmp;

int
TRANS(SmtSelect) (int n, fd_set *read_fds, fd_set *write_fds,
		  fd_set *except_fds, struct timeval *timeout)
{
    struct timeval zero;
    int            retval;
    int            i;

    PRMSG (2,"SmtSelect(%d) %d\n", n, SmtClientsPendingCount, 0);

#if 1
    if (!SmtClientsPendingCount && XF86SmtServerArea) {
	XF86SmtServerArea->sleeping = 1;
				/* Scan all SmtClients prior to sleep. */
	for (i = 0; i < SmtClientCount; i++) {
	    if (!SmtClient[i] || !SmtClient[i]->smt_buf) continue;
	    if (SmtClient[i]->smt_rp
		!= SmtClient[i]->smt_buf->wp[SmtClient[i]->smt_buf->serverSet]
		|| SmtClient[i]->smt_buf->sendEvent) {
		FD_SET(SmtClient[i]->fd, &SmtClientsPending);
		++SmtClientsPendingCount;
	    }
	}
	if (SmtClientsPendingCount) XF86SmtServerArea->sleeping = 0;
    }
#endif
    
    if (SmtClientsPendingCount) {
	zero.tv_sec = zero.tv_usec = 0;
	XFD_UNSET(read_fds, &SmtClientsPending);
	PRMSG (2, "  before special, avail = %d, pending = %d\n",
	       (tmp->smt_buf->rp[tmp->smt_buf->serverSet]
		+ tmp->smt_last
		- tmp->smt_buf->wp[tmp->smt_buf->serverSet])
	       % tmp->smt_size,
	       tmp->smt_pending, 0);
	retval = Select(n, read_fds, write_fds, except_fds, &zero);
	PRMSG (2, "  retval = %d\n", retval, 0, 0);
	if (retval < 0) retval = 0;
	XFD_ORSET(read_fds, read_fds, &SmtClientsPending);
	PRMSG (2,"  returns %d (retval = %d, avail = %d)\n",
	       retval + SmtClientsPendingCount, retval,
	       (tmp->smt_buf->rp[tmp->smt_buf->serverSet]
		+ tmp->smt_last
		- tmp->smt_buf->wp[tmp->smt_buf->serverSet])
	       % tmp->smt_size);
	return retval + SmtClientsPendingCount;
    } else {
	if (XF86SmtServerArea) XF86SmtServerArea->sleeping = 1;
	retval = Select(n, read_fds, write_fds, except_fds, timeout);
	if (XF86SmtServerArea) XF86SmtServerArea->sleeping = 0;
	return retval;
    }
}

static void
TRANS(SmtSendBufferEmptyEvent) (XtransConnInfo ciptr)
{
    int rp = ciptr->smt_buf->rp[ciptr->smt_buf->serverSet];
    int wp = ciptr->smt_buf->wp[ciptr->smt_buf->serverSet];
    
    PRMSG (2, "SmtSendBufferEmptyEvent wp=%d rp=%d smt_rp=%d\n",
	   wp, rp, ciptr->smt_rp);
#if XF86SMT_STATS
    ++ciptr->smt_stats_events_sent;
#endif
    ciptr->smt_buf->sendEvent = 0; /* Server resets */
    XFree86SMTWriteBufferEmptyEvent(ciptr->smt_client, ciptr->smt_counter++);
}

#if 0
int
TRANS(SmtSetPointers) (XtransConnInfo ciptr,
		       char **buffer, char *bufptr, int *size)
{
    int rp;

    if (bufptr < &ciptr->smt_buf->data[0]
	|| bufptr > &ciptr->smt_buf->data[ciptr->smt_last]) {
	PRMSG (1, "SmtSetPointers(%d) called with bad bufptr = %p\n",
	       ciptr->fd, bufptr);
	return;
    }
    
    rp = bufptr - &ciptr->smt_buf->data[0];
    ciptr->smt_buf->rp = rp;
    if (ciptr->smt_buf->sendEvent) TRANS(SmtSendBufferEmptyEvent)(ciptr);
}
#endif

int
TRANS(SmtReadPointers) (XtransConnInfo ciptr, int gotnow,
			char **buffer, char **bufptr, int *bufcnt, int *size)
{
    int  serverSet    = ciptr->smt_buf->serverSet;
    int  rp           = ciptr->smt_rp;
    int  wp           = ciptr->smt_buf->wp[serverSet];
    int  serv_avail   = (rp + ciptr->smt_last - wp) % ciptr->smt_size;
    int  total        = ciptr->smt_last - serv_avail;
    int  client_avail = (ciptr->smt_buf->rp[serverSet]
			 + ciptr->smt_last - wp) % ciptr->smt_size;
    int  retval;
    int  errno_save;
    int  count;
    char trash[1024];

    static debug = 2;

    debug -= ciptr->smt_wrapped;
    debug  = 3 - ciptr->smt_wrapped;
    
    PRMSG (debug, "SmtReadPointers wp=%d rp=%d smt_rp=%d\n",
	   ciptr->smt_buf->wp[serverSet],
	   ciptr->smt_buf->rp[serverSet],
	   ciptr->smt_rp);
    PRMSG (debug, "  wrapped = %d\n", ciptr->smt_wrapped, 0, 0);

#if 0
				/* New data? */
#if 1
    retval     = ciptr->smt_orig->Read(ciptr, (char *)&total, sizeof(total));
#else
    {
	struct {
	    int  total;
	    int  x[127];
	} d;
	retval     = ciptr->smt_orig->Read(ciptr, (char *)&d, sizeof(d));
	total = d.total;
    }
#endif
    errno_save = errno;
    if (retval <= 0) total = 0;
    else if (!total) {
	++ciptr->smt_sendEvent;
	PRMSG(debug, "  smt_sendEvent = %d\n", ciptr->smt_sendEvent, 0, 0);
    }
#else
				/* Clear pipe.  FIXME: this can be
                                   optimized away using a pair of counters
                                   in shared memory. */
    while ((retval = ciptr->smt_orig->Read(ciptr, trash, sizeof(trash))) > 0)
	;
    errno_save = errno;
#endif

    if (!*buffer || !gotnow || ciptr->smt_wrapped) {
	ciptr->smt_buf->rp[serverSet] = rp; /* Previous data not needed */
	if (serv_avail && ciptr->smt_buf->sendEvent)
	    TRANS(SmtSendBufferEmptyEvent)(ciptr);
	PRMSG(debug,"  %d %p -> %p\n",
	      rp, *buffer, &ciptr->smt_buf->data[rp]);
	PRMSG(debug,"  gotnow = %d, total = %d, *size = %d\n",
	      gotnow, total, *size);
	*buffer = *bufptr  = (char *)&ciptr->smt_buf->data[rp];
	*bufcnt            = 0;
	*size              = ciptr->smt_last - rp + 1;
	ciptr->smt_wrapped = 0;
    } else {
	int free = *bufptr - *buffer;
	if (free < 0 || free > ciptr->smt_last) {
	    PRMSG (debug, "SmtReadPointers(%d) buffer = %p, bufptr = %p\n",
		   ciptr->fd, buffer, bufptr);
	    free = 0;
	}
	*buffer = *bufptr;
	*bufcnt = gotnow;
	*size  -= free;
	ciptr->smt_buf->rp[serverSet] += free;
	if (ciptr->smt_buf->rp[serverSet] == ciptr->smt_size)
	    ciptr->smt_buf->rp[serverSet] = 0;
	if (ciptr->smt_buf->rp[serverSet] < 0
	    || ciptr->smt_buf->rp[serverSet] > rp) {
	    PRMSG (debug, "SmtReadPointers(%d) rp = %d, smt_rp = %d\n",
		   ciptr->fd, rp, ciptr->smt_rp);
	}
	if ((free || client_avail) && ciptr->smt_buf->sendEvent)
	    TRANS(SmtSendBufferEmptyEvent)(ciptr);
    }

		         		/* Space until end */
    count = (wp > rp) ? wp - rp : ciptr->smt_size - rp;

    if (total > count) {
	ciptr->smt_pending = total - count;
	total              = count;
    } else {
	ciptr->smt_pending = 0;
    }
    
    if (ciptr->smt_pending) {
	if (!FD_ISSET(ciptr->fd, &SmtClientsPending)) {
	    FD_SET(ciptr->fd, &SmtClientsPending);
	    ++SmtClientsPendingCount;
	}
    } else if (FD_ISSET(ciptr->fd, &SmtClientsPending)) {
	FD_CLR(ciptr->fd, &SmtClientsPending);
	--SmtClientsPendingCount;
    }

    if (!total) {
	if (retval > 0) {	/* Pipe is ok, but we have no bytes */
	    errno = EAGAIN;
	    return -1;
	} else {
	    PRMSG (debug, "   returning %d with errno = %d\n",
		   retval, errno_save, 0);
	    errno = errno_save;
	    return retval;		/* Probably EAGAIN */
	}
    }
    
    rp += total;	/* Can't read past end of buffer */
    if (rp == ciptr->smt_size) rp = 0;
    ciptr->smt_rp = rp;
    if (&ciptr->smt_buf->data[rp] - *bufptr != gotnow + total) {
	PRMSG(debug, "  gotnow + total = %d not %d (rp = %d)\n",
	      gotnow + total, (char *)&ciptr->smt_buf->data[rp] - *bufptr, rp);
    }
    return total;
}

static int
TRANS(SmtRead) (XtransConnInfo ciptr, char *buf, int size)
{
    int  serverSet = ciptr->smt_buf->serverSet;
    int  rp        = ciptr->smt_rp;
    int  wp        = ciptr->smt_buf->wp[serverSet];
    int  avail     = (rp + ciptr->smt_last - wp) % ciptr->smt_size;
    int  total     = ciptr->smt_last - avail;
    int  retval;
    int  errno_save;
    int  pend;
    int  count;
    char trash[1024];

    PRMSG (2,"SmtRead(%d,%d)\n", ciptr->fd, size, 0);

#if 0
				/* New data? */
#if 1
    retval     = ciptr->smt_orig->Read(ciptr, (char *)&total, sizeof(total));
#else
    {
	struct {
	    int  total;
	    int  x[127];
	} d;
	retval     = ciptr->smt_orig->Read(ciptr, (char *)&d, sizeof(d));
	total = d.total;
    }
#endif
    errno_save = errno;
    if (retval <= 0) total = 0;
    else if (!total) ++ciptr->smt_sendEvent;
#else
				/* Clear pipe.  FIXME: this can be
                                   optimized away using a pair of counters
                                   in shared memory.  It also can be
                                   optimized to only read once.*/
    while ((retval = ciptr->smt_orig->Read(ciptr, trash, sizeof(trash))) > 0)
	;
    errno_save = errno;
#endif

#if 0
				/* Old data? */
    total += ciptr->smt_pending;
#endif

    PRMSG (2, "   rp = %d, wp = %d, total = %d\n", rp, wp, total);

    ciptr->smt_wrapped = 0;
    if (!total) {
	PRMSG (2, "   total = %d, retval = %d, errno = %d\n",
	       total, retval, errno);
	ciptr->smt_rp = ciptr->smt_buf->rp[serverSet] = rp; /* Update rp */
	if (ciptr->smt_buf->sendEvent) TRANS(SmtSendBufferEmptyEvent)(ciptr);
	if (retval > 0) {	/* Pipe is ok, but we have no bytes */
	    errno = EAGAIN;
	    return -1;
	} else {
	    errno = errno_save;
	    return retval;		/* Probably EAGAIN */
	}
    }

				/* FIXME: Consider switching order here
                                   with !total. */
    if (total > size) {
	ciptr->smt_pending = total - size;
	total              = size;
    } else {
	ciptr->smt_pending = 0;
    }

    if (ciptr->smt_pending) {
	if (!FD_ISSET(ciptr->fd, &SmtClientsPending)) {
	    FD_SET(ciptr->fd, &SmtClientsPending);
	    ++SmtClientsPendingCount;
	}
    } else if (FD_ISSET(ciptr->fd, &SmtClientsPending)) {
	FD_CLR(ciptr->fd, &SmtClientsPending);
	--SmtClientsPendingCount;
    }

    for (pend = total; pend;) {
				/* How much can be read before wrap? */
	count = (wp > rp) ? wp - rp : ciptr->smt_size - rp;

				/* But don't read more than can be stored */
	if (count > pend) count = pend;

				/* Read and update pointers */
	memcpy(buf, (void *)&ciptr->smt_buf->data[rp], count);
	pend -= count;
	rp   += count;
	buf  += count;
	if (rp == ciptr->smt_size) rp = 0;
    }
    ciptr->smt_rp = ciptr->smt_buf->rp[serverSet] = rp;	/* Update rp */
    
    PRMSG (2, "   rp = %d, wp = %d, total = %d\n", rp, wp, total);

    if (rp < 0 || wp < 0 || rp > ciptr->smt_last || wp > ciptr->smt_last)
	PRMSG (2, "   rp=%d, wp=%d, last=%d *******************************\n",
	       rp, wp, ciptr->smt_last);

    if (ciptr->smt_buf->sendEvent) TRANS(SmtSendBufferEmptyEvent)(ciptr);
    return total;
}

int
TRANS(SmtWrapPointer) (XtransConnInfo ciptr)
{
    int serverSet                 = (ciptr->smt_buf->serverSet ? 0 : 1);
    
    PRMSG (2,"SmtWrapPointer rp=%d smt_rp=%d wp=%d ======================\n",
	   ciptr->smt_buf->rp[ciptr->smt_buf->serverSet],
	   ciptr->smt_rp,
	   ciptr->smt_buf->wp[ciptr->smt_buf->serverSet]);

    ciptr->smt_buf->serverSet     = serverSet;
    ciptr->smt_rp                 = 0;
    ciptr->smt_buf->rp[serverSet] = 0;
    ciptr->smt_wrapped            = 1;
     
    PRMSG (2,"  rp=%d smt_rp=%d wp=%d\n",
	   ciptr->smt_buf->rp[serverSet],
	   ciptr->smt_rp,
	   ciptr->smt_buf->wp[serverSet]);
    PRMSG (2,"  serverSet = %d, clientSet = %d, wrapped = %d\n",
	   ciptr->smt_buf->serverSet,
	   ciptr->smt_buf->clientSet,
	   ciptr->smt_wrapped);

    return 0;
}

static int
TRANS(SmtClose) (XtransConnInfo ciptr)
{
    PRMSG (1,"SmtClose(%d)\n", ciptr->fd, 0, 0);
    
    FD_CLR(ciptr->fd, &SmtClientsPending);

    xfree(ciptr->transptr);
    ciptr->transptr            = ciptr->smt_orig;
    ciptr->smt_orig            = NULL;
    ciptr->smt_buf             = NULL;
    ciptr->smt_size            = 0;
    SmtClient[ciptr->smt_slot] = NULL;

#if XF86SMT_STATS
    fprintf(stderr,
	    "XF86SMT Stats:\n"
	    "        Events sent= %lu\n",
	    ciptr->smt_stats_events_sent);
#endif    
    
    return ciptr->transptr->Close ? ciptr->transptr->Close(ciptr) : 0;
}

int
TRANS(SmtStart) (XtransConnInfo ciptr, char *buf, int size, void *client)
{
    int                i;
    
    PRMSG (1,"SmtStart(%d,%p,%d)\n", ciptr->fd, buf, size);
    
    if (!TRANS(IsLocal)) return -1;
    
				/* Store client pointer in global list */
    if (!SmtClientCount) for (i = 0; i < MAXCLIENTS; i++) SmtClient[i] = NULL;
    for (i = 0; i < SmtClientCount; i++) if (!SmtClient[i]) break;
    if (i >= MAXCLIENTS) return -1; /* Error -- can't happen */
    SmtClient[i]    = ciptr;
    ciptr->smt_slot = i;
    if (i + 1 > SmtClientCount) SmtClientCount = i + 1;

    ciptr->smt_orig             = ciptr->transptr;
    ciptr->transptr             = xalloc(sizeof(*ciptr->transptr));
    if (!ciptr->transptr) {
	ciptr->transptr            = ciptr->smt_orig;
	ciptr->smt_orig            = NULL;
	SmtClient[ciptr->smt_slot] = NULL;
	return -1;
    }
    memcpy(ciptr->transptr, ciptr->smt_orig, sizeof(*ciptr->transptr));
    ciptr->transptr->Close      = TRANS(SmtClose);
    ciptr->transptr->Read       = TRANS(SmtRead);
    ciptr->transptr->Readv      = TRANS(SmtReadv);
    
    ciptr->smt_buf              = (struct _XtransSmtBuf *)buf;
    ciptr->smt_buf->serverSet   = 0;
    ciptr->smt_buf->rp[0]       = 0;
    ciptr->smt_buf->rp[1]       = 0;
    ciptr->smt_rp               = 0;
    ciptr->smt_wrapped          = 0;
    ciptr->smt_server           = XF86SmtServerArea;
    ciptr->smt_server->sleeping = 0;
    ciptr->smt_pending          = 0;
    ciptr->smt_size             = size - 128; /* FIXME!!!!!!!! */
    ciptr->smt_last             = ciptr->smt_size - 1;
    ciptr->smt_client           = client;
    ciptr->smt_counter          = 0;

#if XF86SMT_STATS
    ciptr->smt_stats_events_sent = 0;
#endif
    
    if (!SmtClientsPendingInit) {
	FD_ZERO(&SmtClientsPending);
	SmtClientsPendingInit = 1;
    }
    
    tmp = ciptr;

    return 0;
}
#endif /* TRANS_SERVER */
