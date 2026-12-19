/*************************************************************************
 *  TinyFugue - programmable mud client
 *  Copyright (C) 1993, 1994, 1995, 1996, 1997, 1998, 1999, 2002, 2003, 2004, 2005, 2006-2007 Ken Keys
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/
/* $Id: tfselect.h,v 35000.15 2007/01/13 23:12:39 kkeys Exp $ */

#ifndef TFSELECT_H
#define TFSELECT_H


#include <sys/select.h>

extern int tfselect(int nfds, fd_set *readers, fd_set *writers,
    fd_set *excepts, struct timeval *timeout);


#endif /* TFSELECT_H */
