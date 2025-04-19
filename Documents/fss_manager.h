#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <sys/inotify.h>





typedef struct sync_info_mem_store {
    int wd;
    char *path;
} sync_info_mem_store;

void main(int argc, char **argv);

void print_timestamp(int );