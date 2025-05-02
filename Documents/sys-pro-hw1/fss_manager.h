#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <sys/inotify.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <limits.h> 
#include <linux/limits.h> 
//#include <poll.h>


#define FULL_SYNC_LOG 0
#define CANCEL_LOG 1
#define SYNC_LOG 2
#define CONFIG_LINE_MAX 1024



typedef struct sync_info_mem_store {
    int wd;
    pid_t sync_id;
    int active_worker;
    int report_fd;
    int error_count ;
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


void print_timestamp(int );
int print_timestamp_to_buffer(char *, int);
void enqueue(q_node** , q_node** , sync_info_mem_store* );
q_node* dequeue(q_node** , q_node**);
void add_sync_info(SyncNode **, sync_info_mem_store *); 
static inline int format_timestamp(time_t , char *, size_t );
int spawn(sync_info_mem_store* , int , int ,int);
int new_sync(char* , char* , int , int , int, int);
int add(char* , char* , int , int , int , int );
int cancel(char * , int , int , int );
void status(char *, int );
int sync(char * , int , int , int );
int shutdown(int , int , int );
static void handle_sigchld(int );
static int process_exec_report(int , int , const sync_info_mem_store *); 
//int main(int , char **) ;


