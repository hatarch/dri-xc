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
 */

#include <X11/Xpoll.h>

#ifdef TRANS_SERVER
extern void           XFree86SMTWriteBufferEmptyEvent(void *, int);
extern XtransSmtSrv   *XF86SmtServerArea;
static fd_set         SmtClientsPending;
static int            SmtClientsPendingCount = 0;
static int            SmtClientsPendingInit  = 0;
static XtransConnInfo SmtClient[MAXCLIENTS];
static int            SmtClientCount         = 0;
#endif

#ifdef TRANS_CLIENT
extern void           XF86SmtDetach(XtransConnInfo);
#endif

#ifdef TRANS_CLIENT
/* If the server is sleeping, kick is before we go to sleep (i.e., before a
   select or poll.  There is a race condition here that is handled on the
   server side: the server first sets the sleeping flag, then looks for
   changes read/write pointers, and then goes to sleep.

   Also, if the write fails (e.g., because the pipe is full), we can
   usually ignore the error because all we care about is that the server
   wakes up from a select.  However, valid error information can be used by
   _XFlush to determine if the pipe has been closed unexpectedly. */
int
TRANS(SmtKickServer) (XtransConnInfo ciptr, int force)
{
    CARD32 zero = 0;

    if (!ciptr->smt_buf) return -1;
    
    PRMSG (2,"SmtkickServer(%d,%d) %d\n",
	   ciptr->fd, force, ciptr->smt_server->sleeping);

#if XF86SMT_STATS
    ++ciptr->smt_stats_possible_kicks;
#endif

				/* We want to err on the side of kicking
                                   too often, so the server will reset
                                   kickPending _after_ it reads the pipe.
                                   If it overwrites our 1 with a 0, that's
                                   ok -- we'll just kick again. */
    if (ciptr->smt_server->sleeping
	|| (force && !ciptr->smt_buf->kickPending)) {
#if XF86SMT_STATS
	++ciptr->smt_stats_actual_kicks;
#endif
	ciptr->smt_buf->kickPending = 1;
	return ciptr->smt_orig->Write(ciptr, (char *)&zero, sizeof(zero));
    }
    return 0;
}

/* Internal version of SmtWrite -- do actual write. */
static int
TRANS(SmtWriteInt) (XtransConnInfo ciptr, char *buf, int size)
{
    int rp    = ciptr->smt_buf->rp;
    int wp    = ciptr->smt_buf->wp;
    int avail = (rp + ciptr->smt_last - wp) % ciptr->smt_size;
    int total;
    int pend;
    int count;

    pend = total = (size > avail) ? avail : size;

    PRMSG (2,"SmtWriteInt(%d,%d) %d \n", ciptr->fd, size, total);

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
    ciptr->smt_buf->wp = wp;	/* Update write pointer */
    
    return total;
}

/* This emulates a writev on the shared-memory segment.  The only
   optimization is that the server is not kicked until all the data is
   written. */
static int
TRANS(SmtWritev) (XtransConnInfo ciptr, struct iovec *buf, int size)
{
    int  i;
    int  total = 0;
    int  len;
    int  count;
    char *base;
    
    PRMSG (2, "SmtWritev(%d,%x,%d)\n", ciptr->fd, buf, size);

    for (i = 0; i < size; i++) {
	for (len = buf[i].iov_len, base = buf[i].iov_base; len > 0;) {
	    count = TRANS(SmtWriteInt) (ciptr, base, len);
	    if (count < 0 && !total) return -1;
	    if (count <= 0) {
		TRANS(SmtKickServer)(ciptr, 0);
		return total;
	    }
	    len   -= count;
	    total += count;
	    base  += count;
	}
    }
    TRANS(SmtKickServer)(ciptr, 0);
    return total;
}

static int
TRANS(SmtWrite) (XtransConnInfo ciptr, char *buf, int size)
{
    int total;

    PRMSG (2,"SmtWrite(%d,%d)\n", ciptr->fd, size, 0);

    total = TRANS(SmtWriteInt) (ciptr, buf, size);
    TRANS(SmtKickServer)(ciptr, 0);
    return total;
}

int
TRANS(SmtInit) (XtransConnInfo ciptr, char *buf, int size,
		XtransSmtSrv *server, int eventBase, int errorBase)
{
    PRMSG (2,"SmtInit(%d,%p,%d)\n", ciptr->fd, buf, size);
    
    if (!TRANS(IsLocal)) return -1;
    
    ciptr->smt_buf            = (struct _XtransSmtBuf *)buf;
				/* Zero buffer because XAA can read off the
                                   end, and what it reads should be 0. */
    memset(ciptr->smt_buf, 0, size);
    ciptr->smt_buf->wp        = 0;
    ciptr->smt_buf->sendEvent = 0;
    ciptr->smt_server         = server;
				/* Pad by 4 bytes because the XAA bitmap
                                   routines can read off the end of the
                                   buffer.  */
    ciptr->smt_size           = size - (unsigned long)&((struct
							 _XtransSmtBuf
							 *)0)->data - 4;
    ciptr->smt_last           = ciptr->smt_size - 1;
    ciptr->smt_eventBase      = eventBase;
    ciptr->smt_errorBase      = errorBase;

#if XF86SMT_STATS
    ciptr->smt_stats_possible_kicks = 0;
    ciptr->smt_stats_actual_kicks   = 0;
    ciptr->smt_stats_event_requests = 0;
#endif
    return 0;
}

static int
TRANS(SmtClose) (XtransConnInfo ciptr)
{
    PRMSG (2, "SmtClose(%d)\n", ciptr->fd, 0, 0);

    XF86SmtDetach(ciptr);
    if (ciptr->smt_orig) {
	xfree(ciptr->transptr);
	ciptr->transptr   = ciptr->smt_orig;
	ciptr->smt_orig   = NULL;
    }
    ciptr->smt_server = NULL;
    ciptr->smt_buf    = NULL;
    ciptr->smt_size   = 0;

#if XF86SMT_STATS
    fprintf(stderr,
	    "XF86SMT Stats:\n"
	    "        Kicks: possible = %lu, actual = %lu (%lu%%)\n"
	    "        Event requests = %lu\n",
	    ciptr->smt_stats_possible_kicks,
	    ciptr->smt_stats_actual_kicks,
	    100 * ciptr->smt_stats_actual_kicks
	    / ciptr->smt_stats_possible_kicks,
	    ciptr->smt_stats_event_requests);
#endif

    return ciptr->transptr->Close ? ciptr->transptr->Close(ciptr) : 0;
}

int
TRANS(SmtOpen) (XtransConnInfo ciptr)
{
    PRMSG (2,"SmtOpen(%d)\n", ciptr->fd, 0, 0);
    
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
    
    return 0;
}

int
TRANS(SmtRequestEvent)(XtransConnInfo ciptr)
{
    PRMSG (2,"SmtRequestEvent(%d)\n", ciptr->fd, 0, 0);

#if XF86SMT_STATS
    ++ciptr->smt_stats_event_requests;
#endif
    ciptr->smt_buf->sendEvent = 1; /* Client sets, server resets */
    return TRANS(SmtKickServer)(ciptr, 0);
}

int
TRANS(SmtCheckEvent)(XtransConnInfo ciptr, int eventType)
{
				/* WARNING: We assume the first event is
                                   XF86SmtBufferEmptyEvent, so we can just
                                   test against eventBase.  Currently, SMT
                                   only uses one event, so this isn't a
                                   problem. */
    PRMSG (2,"SmtCheckEvent(%d) %d %d\n",
	   ciptr->fd, eventType, ciptr->smt_eventBase);
    return eventType == ciptr->smt_eventBase;
}

int
TRANS(SmtAvailable)(XtransConnInfo ciptr)
{
    if (!ciptr->smt_size) return 0;
    return (ciptr->smt_buf->rp + ciptr->smt_last - ciptr->smt_buf->wp)
	% ciptr->smt_size;
}

void *
TRANS(SmtGetClientBuf)(XtransConnInfo ciptr)
{
    return ciptr->smt_buf;
}

void *
TRANS(SmtGetServerBuf)(XtransConnInfo ciptr)
{
    return ciptr->smt_server;
}

#endif /* TRANS_CLIENT */

#ifdef TRANS_SERVER
int
TRANS(SmtClient)(XtransConnInfo ciptr)
{
    PRMSG (2,"SmtClient(%d)\n", ciptr->fd, 0, 0);
    return ciptr->smt_buf != NULL;
}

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

int
TRANS(SmtSelect) (int n, fd_set *read_fds, fd_set *write_fds,
		  fd_set *except_fds, struct timeval *timeout)
{
    struct timeval zero;
    int            retval;
    int            i;
    fd_set         overlap;
    int            count = 0;

    PRMSG (2,"SmtSelect(%d) %d\n", n, SmtClientsPendingCount, 0);

    if (XF86SmtServerArea && read_fds) {
	XF86SmtServerArea->sleeping = 1;
	if (!SmtClientsPendingCount) {
				/* Scan all SmtClients prior to sleep. */
	    for (i = 0; i < SmtClientCount; i++) {
		if (!SmtClient[i] || !SmtClient[i]->smt_buf) continue;
		if (SmtClient[i]->smt_rp != SmtClient[i]->smt_buf->wp
		    || SmtClient[i]->smt_buf->sendEvent) {
		    FD_SET(SmtClient[i]->fd, &SmtClientsPending);
		    ++SmtClientsPendingCount;
		}
	    }
	}
	
	if (SmtClientsPendingCount) {
				/* We have clients pending, but is the
                                   caller interested in any of them? */
	    XFD_ANDSET(&overlap, read_fds, &SmtClientsPending);
	    if (XFD_ANYSET(&overlap)) {
				/* Some are interesting, so we have to
                                   count them. */
		for (i = 0; i < howmany(XFD_SETSIZE, NFDBITS); i++) {
		    fd_mask tmp;
		    
		    for (tmp = overlap.fds_bits[i]; tmp; tmp >>= 1)
			if (tmp & 1) ++count;
		}
	    }
	}
    }
    
    if (count) {
	zero.tv_sec = zero.tv_usec = 0;
	XFD_UNSET(read_fds, &overlap);
	retval = Select(n, read_fds, write_fds, except_fds, &zero);
	if (retval < 0) {
	    retval = 0;
	    XFD_COPYSET(&overlap, read_fds);
	    if (write_fds)  FD_ZERO(write_fds);
	    if (except_fds) FD_ZERO(except_fds);
	} else {
	    XFD_ORSET(read_fds, read_fds, &overlap);
	}
	retval += count;
    } else {
	retval = Select(n, read_fds, write_fds, except_fds, timeout);
    }
    if (XF86SmtServerArea) XF86SmtServerArea->sleeping = 0;
    return retval;
}

static void
TRANS(SmtSendBufferEmptyEvent) (XtransConnInfo ciptr)
{
    PRMSG (2, "SmtSendBufferEmptyEvent(%d)\n", ciptr->fd, 0, 0);
#if XF86SMT_STATS
    ++ciptr->smt_stats_events_sent;
#endif
    ciptr->smt_buf->sendEvent = 0; /* Server resets, client sets */
    XFree86SMTWriteBufferEmptyEvent(ciptr->smt_client, ciptr->smt_counter++);
}

int
TRANS(SmtReadPointers) (XtransConnInfo ciptr, int gotnow,
			char **buffer, char **bufptr, int *bufcnt, int *size)
{
    int  rp    = ciptr->smt_rp;
    int  wp    = ciptr->smt_buf->wp;
    int  avail = (rp + ciptr->smt_last - wp) % ciptr->smt_size;
    int  total = ciptr->smt_last - avail;
    int  retval;
    int  errno_save;
    int  count;
    char trash[64];
    
    PRMSG (2, "SmtReadPointers wp=%d rp=%d smt_rp=%d\n",
	   ciptr->smt_buf->wp,
	   ciptr->smt_buf->rp,
	   ciptr->smt_rp);

    while ((retval = ciptr->smt_orig->Read(ciptr, trash, sizeof(trash)))
	   == sizeof(trash))
	;
    errno_save = errno;
    ciptr->smt_buf->kickPending = 0;
    
    if (!*buffer || !gotnow) {
	int flag = (ciptr->smt_buf->rp != rp);
	ciptr->smt_buf->rp = rp; /* Previous data no longer needed */
	if (flag && ciptr->smt_buf->sendEvent)
	    TRANS(SmtSendBufferEmptyEvent)(ciptr);
	*buffer = *bufptr = (char *)&ciptr->smt_buf->data[rp];
	*bufcnt = 0;
	*size   = ciptr->smt_last - rp + 1;
    } else {
	int free  = *bufptr - *buffer;
	int newrp = *bufptr - &ciptr->smt_buf->data[0];

	if (newrp == ciptr->smt_size) newrp = 0;

	if (free < 0 || free > ciptr->smt_last) {
	    PRMSG (2, "SmtReadPointers(%d) buffer = %p, bufptr = %p\n",
		   ciptr->fd, buffer, bufptr);
	    free = 0;
	}
	*buffer = *bufptr;
	*bufcnt = gotnow;
	*size  -= free;
	if (ciptr->smt_buf->rp != newrp) {
	    ciptr->smt_buf->rp = newrp;
	    if (ciptr->smt_buf->sendEvent)
		TRANS(SmtSendBufferEmptyEvent)(ciptr);
	}
    }

    if (!total) {
	if (retval > 0) {	/* Pipe is ok, but we have no bytes */
	    errno = EAGAIN;
	    return -1;
	} else {
	    errno = errno_save;
	    return retval;		/* Probably EAGAIN */
	}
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

    rp += total;	/* Can't read past end of buffer */
    if (rp == ciptr->smt_size) rp = 0;
    ciptr->smt_rp = rp;
    return total;
}

static int
TRANS(SmtRead) (XtransConnInfo ciptr, char *buf, int size)
{
    int  rp    = ciptr->smt_rp;
    int  wp    = ciptr->smt_buf->wp;
    int  avail = (rp + ciptr->smt_last - wp) % ciptr->smt_size;
    int  total = ciptr->smt_last - avail;
    int  retval;
    int  errno_save;
    int  pend;
    int  count;
    char trash[64];

    PRMSG (2,"SmtRead(%d,%d)\n", ciptr->fd, size, 0);

    while ((retval = ciptr->smt_orig->Read(ciptr, trash, sizeof(trash)))
	   == sizeof(trash))
	;
    errno_save = errno;
    ciptr->smt_buf->kickPending = 0;

    if (!total) {
	ciptr->smt_rp = ciptr->smt_buf->rp = rp; /* Update read pointer */
	if (ciptr->smt_buf->sendEvent) TRANS(SmtSendBufferEmptyEvent)(ciptr);
	if (retval > 0) {	/* Pipe is ok, but we have no bytes */
	    errno = EAGAIN;
	    return -1;
	} else {
	    errno = errno_save;
	    return retval;		/* Probably EAGAIN */
	}
    }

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
    ciptr->smt_rp = ciptr->smt_buf->rp = rp;	/* Update read pointer */
    
    if (ciptr->smt_buf->sendEvent) TRANS(SmtSendBufferEmptyEvent)(ciptr);
    return total;
}

int
TRANS(SmtInit) (XtransConnInfo ciptr, int size, int shmid,
		XID xid, void *client)
{
    int                i;
    
    PRMSG (2,"SmtInit(%d,%d,%p)\n", ciptr->fd, size, client);
    
    if (!TRANS(IsLocal)) return -1;
    
				/* Store client pointer in global list */
    if (!SmtClientCount) for (i = 0; i < MAXCLIENTS; i++) SmtClient[i] = NULL;
    for (i = 0; i < SmtClientCount; i++) if (!SmtClient[i]) break;
    if (i >= MAXCLIENTS) return -1; /* Error -- can't happen */
    SmtClient[i]    = ciptr;
    ciptr->smt_slot = i;
    if (i + 1 > SmtClientCount) SmtClientCount = i + 1;

    ciptr->smt_shmid            = shmid;
    ciptr->smt_xid              = xid;
    ciptr->smt_server           = XF86SmtServerArea;
    ciptr->smt_server->sleeping = 0;
    ciptr->smt_pending          = 0;
				/* Pad by 4 bytes because the XAA bitmap
                                   routines can read off the end of the
                                   buffer.  */
    ciptr->smt_size             = size - (unsigned long)&((struct
							   _XtransSmtBuf
							   *)0)->data - 4;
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
    
    return 0;
}

static int
TRANS(SmtClose) (XtransConnInfo ciptr)
{
    PRMSG (2,"SmtClose(%d)\n", ciptr->fd, 0, 0);
    
    FD_CLR(ciptr->fd, &SmtClientsPending);

    xfree(ciptr->transptr);
    ciptr->transptr            = ciptr->smt_orig;
    ciptr->smt_orig            = NULL;
    ciptr->smt_buf             = NULL;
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
TRANS(SmtOpen) (XtransConnInfo ciptr, char *buf)
{
    PRMSG (2,"SmtStart(%d,%p)\n", ciptr->fd, buf, 0);
    
    if (!TRANS(IsLocal)) return -1;
    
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
    ciptr->smt_buf->rp          = 0;

    return 0;
}

XID
TRANS(SmtGetClientId) (XtransConnInfo ciptr)
{
    return ciptr->smt_xid;
}

#endif /* TRANS_SERVER */
