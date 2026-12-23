/* AC's errno.h (same codes) plus the POSIX codes FFmpeg names. */
#ifndef ERRNO_H
#define ERRNO_H 1
extern int errno;
#define ENOENT 1
#define EBADF 2
#define ENOMEM 3
#define EEXIST 4
#define EINVAL 5
#define EMFILE 6
#define ENOTTY 7
#define EACCES 8
#define ERANGE 9
#define EDOM 10
#define EINTR 11
#define EBUSY 12
#define EAGAIN 13
#define ESRCH 14
#define EDEADLK 15
#define ETIMEDOUT 16
#define ENOSYS 17
#define EPERM 18
#define EOVERFLOW 19
#define EILSEQ 20
#define EIO 21
#define ENOSPC 22
#define EROFS 23
#define ENOTDIR 24
#define EISDIR 25
/* not in AC's header */
#define E2BIG 101
#define ECHILD 102
#define EFAULT 103
#define EFBIG 104
#define EMLINK 105
#define ENAMETOOLONG 106
#define ENFILE 107
#define ENODEV 108
#define ENOEXEC 109
#define ENOLCK 110
#define ENOTEMPTY 111
#define ENXIO 112
#define EPIPE 113
#define ESPIPE 114
#define EXDEV 115
#endif
