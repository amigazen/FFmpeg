#ifndef AMIGAOS3_SYS_STAT_H
#define AMIGAOS3_SYS_STAT_H
#include <sys/types.h>
#define S_IFMT  0170000
#define S_IFIFO 0010000
#define S_IFCHR 0020000
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_ISDIR(m)  (((m) & S_IFMT) == S_IFDIR)
#define S_ISREG(m)  (((m) & S_IFMT) == S_IFREG)
#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_ISCHR(m)  (((m) & S_IFMT) == S_IFCHR)
struct stat {
    unsigned long st_mode;
    long st_size;
    long st_mtime;
};
int stat(const char *name, struct stat *st);
int fstat(int fd, struct stat *st);
int mkdir(const char *name, int mode);
#endif
