// SPDX-License-Identifier: MIT
/* booleos/user/lib/include/errno.h - BooleOS C library (Phase 34-A0, docs/sdk.md). */
#ifndef NOS_ERRNO_STD_H
#define NOS_ERRNO_STD_H

#include "nos_errno.h"

extern int errno;

#define EPERM        NOS_EPERM
#define ENOENT       NOS_ENOENT
#define EIO          NOS_EIO
#define EBADF        NOS_EBADF
#define EAGAIN       NOS_EAGAIN
#define ENOMEM       NOS_ENOMEM
#define EBUSY        NOS_EBUSY
#define EEXIST       NOS_EEXIST
#define ENODEV       NOS_ENODEV
#define ENOTDIR      NOS_ENOTDIR
#define EISDIR       NOS_EISDIR
#define EINVAL       NOS_EINVAL
#define EMFILE       NOS_EMFILE
#define ENOSPC       NOS_ENOSPC
#define EPIPE        NOS_EPIPE
#define ERANGE       NOS_ERANGE
#define ENOTEMPTY    NOS_ENOTEMPTY
#endif
