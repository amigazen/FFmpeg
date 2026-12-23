#ifndef AMIGAOS3_UNISTD_H
#define AMIGAOS3_UNISTD_H
#include <sys/types.h>
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
int close(int fd);
long read(int fd, void *buf, unsigned long n);
long write(int fd, const void *buf, unsigned long n);
long lseek(int fd, long off, int whence);
int access(const char *name, int mode);
int unlink(const char *name);
int rmdir(const char *name);
int dup(int fd);
int isatty(int fd);
int mkstemp(char *name);
int usleep(unsigned long us);
#endif
