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

#ifdef TRANS_CLIENT
static int
TRANS(SmtWritev) (XtransConnInfo ciptr, struct iovec *buf, int size)
{
    int  i;
    int  total = 0;
    int  len;
    int  count;
    char *base;
    
    PRMSG (2, "SmtWritev(%d,%x,%d) *************************************\n",
	   ciptr->fd, buf, size);

    for (i = 0; i < size; i++) {
	for (len = buf[i].iov_len, base = buf[i].iov_base; len > 0;) {
	    count = ciptr->transptr->Write(ciptr, base, len);
	    if (count < 0 && !total) {
		int errno_save = errno;
		PRMSG (2,"returning -1, errno = %d\n", errno_save, 0, 0);
		errno = errno_save;
		return -1;
	    }
	    if (count <= 0) {
		PRMSG (2,"returning %d\n", total, 0, 0);
		return total;
	    }
	    len   -= count;
	    total += count;
	    base  += count;
	}
    }
    PRMSG (2,"  wrote %d **************************************************\n",
	   total, 0, 0);
    return total;
}

static int
TRANS(SmtWrite) (XtransConnInfo ciptr, char *buf, int size)
{
    int rp    = ciptr->smt_buf->rp;
    int wp    = ciptr->smt_buf->wp;
    int orig  = wp;
    int avail = (rp + ciptr->smt_last - wp) % ciptr->smt_size;
    int total;
    int pend;
    int count;
    int ret;

    pend = total = (size > avail) ? avail : size;

    PRMSG (2,"SmtWrite(%d,%d) %d \n", ciptr->fd, size, total);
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
    ciptr->smt_buf->wp = wp;	/* Update write pointer */
    
    PRMSG (2, "   rp = %d, wp = %d, total = %d\n",
	   ciptr->smt_buf->rp, ciptr->smt_buf->wp, total);

    if (!total
	|| ciptr->smt_buf->rp < 0
	|| ciptr->smt_buf->wp < 0
	|| ciptr->smt_buf->rp > ciptr->smt_last
	|| ciptr->smt_buf->wp > ciptr->smt_last)
	PRMSG (2, "   rp=%d, wp=%d, last=%d *******************************\n",
	       ciptr->smt_buf->rp, ciptr->smt_buf->wp, ciptr->smt_last);

    ret = ciptr->smt_orig->Write(ciptr, (char *)&total, sizeof(total));
    if (ret < 0) {
				/* Back out write */
	ciptr->smt_buf->wp = orig;
	return ret;
    }
    if (ret != sizeof(total)) {
	PRMSG (1, "SmtWrite failed, ret = %d! *****************************\n",
	       ret, 0, 0);
    }
    
    return total;
}

static int
TRANS(SmtClose) (XtransConnInfo ciptr)
{
    PRMSG (1, "SmtClose(%d) ***********************************************\n",
           ciptr->fd, 0, 0);
    if (ciptr->smt_orig) {
	memcpy(ciptr->transptr, ciptr->smt_orig, sizeof(*ciptr->smt_orig));
	xfree(ciptr->smt_orig);
	ciptr->smt_orig = NULL;
    }
    return 0;
}

int
TRANS(SmtStart) (XtransConnInfo ciptr, char *buf, int size,
		 int eventBase, int errorBase)
{
    PRMSG (2,"SmtStart(%d,%p,%d)\n", ciptr->fd, buf, size);
    if (!TRANS(IsLocal)) return -1;
    ciptr->smt_buf          = (struct _XtransSmtBuf *)buf;
    ciptr->smt_buf->wp      = 0;
    ciptr->smt_size         = size - 128; /* FIXME!!!!!!! */
    ciptr->smt_last         = ciptr->smt_size - 1;
    ciptr->smt_orig         = xalloc(sizeof(*ciptr->smt_orig));
    ciptr->smt_eventBase    = eventBase;
    ciptr->smt_errorBase    = errorBase;
    memcpy(ciptr->smt_orig, ciptr->transptr, sizeof(*ciptr->smt_orig));
    ciptr->transptr->Close  = TRANS(SmtClose);
    ciptr->transptr->Write  = TRANS(SmtWrite);
    ciptr->transptr->Writev = TRANS(SmtWritev);
    return 0;
}

int
TRANS(SmtRequestEvent)(XtransConnInfo ciptr)
{
    unsigned long zero = 0;	/* FIXME, should be CARD32 */
    int           ret;
    
    PRMSG (2,"SmtRequestEvent(%d)\n", ciptr->fd, 0, 0);
    if (!ciptr->smt_orig->Write) return -1;
    ret = ciptr->smt_orig->Write (ciptr, (char *)&zero, sizeof(zero));
    if (ret >= 0 && ret != sizeof(zero)) {
	PRMSG (1,"SmtRequestEvent(%d) returns %d **************************\n",
	       ciptr->fd, ret, 0);
    }
    return ret;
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
TRANS(SmtUsing)(XtransConnInfo ciptr)
{
    PRMSG (2,"SmtUsing(%d)\n", ciptr->fd, 0, 0);
    return ciptr->smt_size > 0;
}

int
TRANS(SmtAvailable)(XtransConnInfo ciptr)
{
    if (!ciptr->smt_size) return 0;
    return (ciptr->smt_buf->rp + ciptr->smt_last - ciptr->smt_buf->wp)
	% ciptr->smt_size;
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

extern XFree86SMTWriteBufferEmptyEvent(void *, int);
static fd_set SmtClientsPending;
static int    SmtClientsPendingCount = 0;
static int    SmtClientsPendingInit  = 0;
static XtransConnInfo tmp;

int
TRANS(SmtSelect) (int n, fd_set *read_fds, fd_set *write_fds,
		  fd_set *except_fds, struct timeval *timeout)
{
    struct timeval zero;
    int            retval;

    PRMSG (2,"SmtSelect(%d) %d\n", n, SmtClientsPendingCount, 0);
    
    if (SmtClientsPendingCount) {
	zero.tv_sec = zero.tv_usec = 0;
	XFD_UNSET(read_fds, &SmtClientsPending);
	PRMSG (2, "  before special, avail = %d, pending = %d\n",
	       (tmp->smt_buf->rp + tmp->smt_last - tmp->smt_buf->wp)
	       % tmp->smt_size,
	       tmp->smt_pending, 0);
	retval = Select(n, read_fds, write_fds, except_fds, &zero);
	PRMSG (2, "  retval = %d\n", retval, 0, 0);
	if (retval < 0) retval = 0;
	XFD_ORSET(read_fds, read_fds, &SmtClientsPending);
	PRMSG (2,"  returns %d (retval = %d, avail = %d)\n",
	       retval + SmtClientsPendingCount, retval,
	       (tmp->smt_buf->rp + tmp->smt_last - tmp->smt_buf->wp)
	       % tmp->smt_size);
	return retval + SmtClientsPendingCount;
    } else {
	return Select(n, read_fds, write_fds, except_fds, timeout);
    }
}

static void
TRANS(SmtSendBufferEmptyEvent) (XtransConnInfo ciptr)
{
    PRMSG (2, "SmtSendBufferEmptyEvent(%d) %d\n",
	   ciptr->fd, ciptr->smt_counter, 0);
    XFree86SMTWriteBufferEmptyEvent(ciptr->smt_client, ciptr->smt_counter++);
    ciptr->smt_sendEvent = 0;
}

static int
TRANS(SmtRead) (XtransConnInfo ciptr, char *buf, int size)
{
    int rp    = ciptr->smt_buf->rp;
    int wp    = ciptr->smt_buf->wp;
    int total;
    int retval;
    int errno_save;
    int pend;
    int count;

    PRMSG (2,"SmtRead(%d,%d)\n", ciptr->fd, size, 0);

				/* New data? */
    retval     = ciptr->smt_orig->Read(ciptr, (char *)&total, sizeof(total));
    errno_save = errno;
    if (retval <= 0) total = 0;
    else if (!total) ++ciptr->smt_sendEvent;
    
				/* Old data? */
    total += ciptr->smt_pending;

    PRMSG (2, "   rp = %d, wp = %d, total = %d\n", rp, wp, total);

    if (!total) {
	PRMSG (2, "   total = %d, retval = %d, errno = %d\n",
	       total, retval, errno);
	if (ciptr->smt_sendEvent) TRANS(SmtSendBufferEmptyEvent)(ciptr);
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
    ciptr->smt_buf->rp = rp;	/* Update read pointer */
    
    PRMSG (2, "   rp = %d, wp = %d, total = %d\n",
	   ciptr->smt_buf->rp, ciptr->smt_buf->wp, total);

    if (ciptr->smt_buf->rp < 0
	|| ciptr->smt_buf->wp < 0
	|| ciptr->smt_buf->rp > ciptr->smt_last
	|| ciptr->smt_buf->wp > ciptr->smt_last)
	PRMSG (2, "   rp=%d, wp=%d, last=%d *******************************\n",
	       ciptr->smt_buf->rp, ciptr->smt_buf->wp, ciptr->smt_last);

    if (ciptr->smt_pending) {
	if (!FD_ISSET(ciptr->fd, &SmtClientsPending)) {
	    FD_SET(ciptr->fd, &SmtClientsPending);
	    ++SmtClientsPendingCount;
	}
    } else if (FD_ISSET(ciptr->fd, &SmtClientsPending)) {
	FD_CLR(ciptr->fd, &SmtClientsPending);
	--SmtClientsPendingCount;
    }
    if (ciptr->smt_sendEvent) TRANS(SmtSendBufferEmptyEvent)(ciptr);
    return total;
}

static int
TRANS(SmtClose) (XtransConnInfo ciptr)
{
    PRMSG (1,"SmtClose(%d)\n", ciptr->fd, 0, 0);
    if (ciptr->smt_orig) {
	FD_CLR(ciptr->fd, &SmtClientsPending);
	memcpy(ciptr->transptr, ciptr->smt_orig, sizeof(*ciptr->smt_orig));
	xfree(ciptr->smt_orig);
	ciptr->smt_orig = NULL;
    }
    return 0;
}

int
TRANS(SmtStart) (XtransConnInfo ciptr, char *buf, int size, void *client)
{
    PRMSG (1,"SmtStart(%d,%p,%d,...\n", ciptr->fd, buf, size);
    if (!TRANS(IsLocal)) return -1;
    ciptr->smt_buf         = (struct _XtransSmtBuf *)buf;
    ciptr->smt_buf->rp     = 0;
    ciptr->smt_pending     = 0;
    ciptr->smt_size        = size - 128; /* FIXME!!!!!!!! */
    ciptr->smt_last        = ciptr->smt_size - 1;
    ciptr->smt_orig        = xalloc(sizeof(*ciptr->smt_orig));
    ciptr->smt_client      = client;
    ciptr->smt_sendEvent   = 0;
    ciptr->smt_counter     = 0;
    memcpy(ciptr->smt_orig, ciptr->transptr, sizeof(*ciptr->smt_orig));
    ciptr->transptr->Close = TRANS(SmtClose);
    ciptr->transptr->Read  = TRANS(SmtRead);
    ciptr->transptr->Readv = TRANS(SmtReadv);
    if (!SmtClientsPendingInit) {
	FD_ZERO(&SmtClientsPending);
	SmtClientsPendingInit = 1;
    }
    tmp = ciptr;
    return 0;
}
#endif /* TRANS_SERVER */
