
#ifndef STAGE4_DIRECT_H
#define STAGE4_DIRECT_H
#include <unistd.h>
#include <sys/stat.h>
#ifdef __cplusplus
extern "C" {
#endif
#define _getcwd getcwd
#define _chdir chdir
int _mkdir(const char*);
#ifdef __cplusplus
}
#endif
#endif
