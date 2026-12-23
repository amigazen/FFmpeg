/*
 * posix.c - the few POSIX calls FFmpeg makes, on dos.library.
 * Descriptors 0-2 are the program's own input, output and error streams.
 * Any other is the dos.library handle itself, so there is no table to share
 * between threads, or between the FFmpeg libraries.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#define __USE_NEW_TIMEVAL__
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/dos.h>

#define FD_APPEND 0x40000000L     /* a BPTR never has this bit */
#define EPOCH_1978 252460800L     /* 1970 to the Amiga's 1978 */

static int dos_error(void)
{
    switch (IoErr()) {
    case ERROR_OBJECT_NOT_FOUND:
    case ERROR_DIR_NOT_FOUND:      errno = ENOENT;  break;
    case ERROR_OBJECT_EXISTS:      errno = EEXIST;  break;
    case ERROR_OBJECT_IN_USE:      errno = EBUSY;   break;
    case ERROR_NO_FREE_STORE:      errno = ENOMEM;  break;
    case ERROR_DISK_FULL:          errno = ENOSPC;  break;
    case ERROR_OBJECT_WRONG_TYPE:  errno = EISDIR;  break;
    case ERROR_DISK_WRITE_PROTECTED: errno = EROFS; break;
    case ERROR_READ_PROTECTED:
    case ERROR_WRITE_PROTECTED:
    case ERROR_DELETE_PROTECTED:   errno = EACCES;  break;
    default:                       errno = EIO;     break;
    }
    return -1;
}

static BPTR handle(int fd)
{
    BPTR h = 0;
    if (fd == 0)
        h = Input();
    else if (fd == 1 || fd == 2)
        h = Output();
    else if (fd > 2)
        h = fd & ~FD_APPEND;
    if (!h)
        errno = EBADF;
    return h;
}

int open(const char *name, int flags, ...)
{
    BPTR h;

    if ((flags & O_CREAT) && (flags & O_EXCL)) {
        h = Open((STRPTR)name, MODE_OLDFILE);
        if (h) {
            Close(h);
            errno = EEXIST;
            return -1;
        }
    }
    h = 0;
    if (!(flags & O_TRUNC))
        h = Open((STRPTR)name, MODE_OLDFILE);
    if (!h && (flags & (O_CREAT | O_TRUNC)))
        h = Open((STRPTR)name, MODE_NEWFILE);
    if (!h)
        return dos_error();
    return h | (flags & O_APPEND ? FD_APPEND : 0);
}

int close(int fd)
{
    BPTR h = handle(fd);
    if (!h)
        return -1;
    return fd <= 2 || Close(h) ? 0 : dos_error();
}

long read(int fd, void *buf, unsigned long n)
{
    BPTR h = handle(fd);
    long r;
    if (!h)
        return -1;
    r = Read(h, buf, (LONG)n);
    return r < 0 ? dos_error() : r;
}

long write(int fd, const void *buf, unsigned long n)
{
    BPTR h = handle(fd);
    long r;
    if (!h)
        return -1;
    if (fd > 2 && (fd & FD_APPEND))
        Seek(h, 0, OFFSET_END);
    r = Write(h, (APTR)buf, (LONG)n);
    return r < 0 ? dos_error() : r;
}

/* dos.library Seek returns the old position, so a second one reads the new. */
long lseek(int fd, long off, int whence)
{
    BPTR h = handle(fd);
    if (!h)
        return -1;
    if (Seek(h, off, whence == SEEK_SET ? OFFSET_BEGINNING :
                     whence == SEEK_CUR ? OFFSET_CURRENT : OFFSET_END) < 0)
        return dos_error();
    return Seek(h, 0, OFFSET_CURRENT);
}

static long file_size(BPTR h)
{
    long here = Seek(h, 0, OFFSET_END), size;
    if (here < 0)
        return -1;
    size = Seek(h, here, OFFSET_BEGINNING);
    return size;
}

int fstat(int fd, struct stat *st)
{
    BPTR h = handle(fd);
    long size;
    if (!h)
        return -1;
    st->st_mtime = 0;
    size = IsInteractive(h) ? -1 : file_size(h);
    st->st_mode = (size < 0 ? S_IFCHR : S_IFREG) | 0666;
    st->st_size = size < 0 ? 0 : size;
    return 0;
}

int stat(const char *name, struct stat *st)
{
    BPTR h = Open((STRPTR)name, MODE_OLDFILE);
    if (!h) {
        if (IoErr() != ERROR_OBJECT_WRONG_TYPE)
            return dos_error();
        st->st_mode = S_IFDIR | 0777;
        st->st_size = 0;
        st->st_mtime = 0;
        return 0;
    }
    st->st_mode = S_IFREG | 0666;
    st->st_size = file_size(h);
    st->st_mtime = 0;
    Close(h);
    return 0;
}

int access(const char *name, int mode)
{
    struct stat st;
    return stat(name, &st);
}

int unlink(const char *name)
{
    return DeleteFile((STRPTR)name) ? 0 : dos_error();
}

int rmdir(const char *name)
{
    return unlink(name);
}

int mkdir(const char *name, int mode)
{
    BPTR lock = CreateDir((STRPTR)name);
    if (!lock)
        return dos_error();
    UnLock(lock);
    return 0;
}

/* A handle has one owner, so a file cannot have two descriptors. */
int dup(int fd)
{
    if (handle(fd))
        errno = EMFILE;
    return -1;
}

int isatty(int fd)
{
    BPTR h = handle(fd);
    return h && IsInteractive(h) ? 1 : 0;
}

int usleep(unsigned long us)
{
    Delay((LONG)((us + 19999) / 20000));
    return 0;
}

int gettimeofday(struct timeval *tv, void *tz)
{
    struct DateStamp ds;
    DateStamp(&ds);
    tv->tv_sec = EPOCH_1978 + ds.ds_Days * 86400L + ds.ds_Minute * 60L +
                 ds.ds_Tick / TICKS_PER_SECOND;
    tv->tv_usec = (ds.ds_Tick % TICKS_PER_SECOND) * 20000L;
    return 0;
}

/* Fills in the XXXXXX, as POSIX does. */
int mkstemp(char *name)
{
    static unsigned long seq;
    struct DateStamp ds;
    char *x = name;
    int tries, i, fd;

    while (*x)
        x++;
    if (x - name < 6) {
        errno = EINVAL;
        return -1;
    }
    x -= 6;
    DateStamp(&ds);
    for (tries = 0; tries < 100; tries++) {
        unsigned long v = ds.ds_Minute * 3000UL + ds.ds_Tick + seq++ * 7919UL;
        for (i = 0; i < 6; i++, v /= 26)
            x[i] = (char)('a' + v % 26);
        fd = open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
        if (fd >= 0 || errno != EEXIST)
            return fd;
    }
    return -1;
}
