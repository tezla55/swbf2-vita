
#ifndef STAGE4_IO_H
#define STAGE4_IO_H
#include <stdint.h>
#include <stddef.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif
#ifndef _O_BINARY
#define _O_BINARY 0
#define _O_TEXT 0
#endif
#define _open open
#define _close close
#define _read read
#define _write write
#define _lseek lseek
#define _commit fsync
#define _access access
#define _unlink unlink
int _filelength(int fd);

typedef struct _finddata_t _finddata_t;
typedef struct _wfinddata_t _wfinddata_t;

#ifndef _A_SUBDIR
#define _A_NORMAL 0x00
#define _A_RDONLY 0x01
#define _A_HIDDEN 0x02
#define _A_SYSTEM 0x04
#define _A_SUBDIR 0x10
#define _A_ARCH 0x20
#endif

struct _finddata_t
{
    unsigned int attrib;
    long time_create;
    long time_access;
    long time_write;
    long size;
    char name[260];
};
intptr_t _findfirst(const char* spec, struct _finddata_t* data);
int _findnext(intptr_t handle, struct _finddata_t* data);
int _findclose(intptr_t handle);
#ifdef __cplusplus
}
#endif
#endif
