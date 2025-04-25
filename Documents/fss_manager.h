#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <sys/inotify.h>
#include <sys/select.h>
#include <signal.h>
#include <limits.h> 


#define CONFIG_LINE_MAX (PATH_MAX * 2 + 2)



typedef struct sync_info_mem_store {
    int wd;
    pid_t sync_id;
    int active_worker;
    int active_wd;
    char source[PATH_MAX];
    char dest[PATH_MAX];
    char file[PATH_MAX];
    char op[20];
    time_t last_sync;
} sync_info_mem_store;

typedef struct q_node {
    sync_info_mem_store* data;
    struct q_node* next;
} q_node;

typedef struct SyncNode {
    sync_info_mem_store *data;
    struct SyncNode *next;
} SyncNode;

void enqueue(q_node* , q_node* , sync_info_mem_store* );

q_node* dequeue(q_node* , q_node* );

void add_sync_info(SyncNode **, sync_info_mem_store *);

void cleanup(SyncNode *, int );

void print_timestamp(int );

static void wait_workers(int );

void main(int argc, char **argv);

