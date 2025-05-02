#include "fss_manager.h"


int current_workers = 0;
static volatile sig_atomic_t got_sigchld = 0;
int workers_limit = 5; //default
SyncNode *list_head = NULL;
q_node* head = NULL, *tail = NULL;


//prints timestamp to stdout
void print_timestamp(int fd) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char buffer[32];

    
    strftime(buffer, sizeof(buffer), "[%Y-%m-%d %H:%M:%S]", tm_info);
    write(fd, buffer, strlen(buffer)); 
}
//prints timestamp to a buffer
int print_timestamp_to_buffer(char *buffer, int len) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    
    return strftime(buffer, len, "[%Y-%m-%d %H:%M:%S]", tm_info);
}
//adds sync_info_mem_store task to queue
void enqueue(q_node** head, q_node** tail, sync_info_mem_store* data){
    q_node* pen_worker =  malloc(sizeof(q_node));
    if (!pen_worker) return;
    pen_worker->data = data;
    pen_worker->next = NULL;
    if (!(*tail)){
        *head = *tail = pen_worker;
    } else {
        (*tail)->next = pen_worker;
        (*tail) = pen_worker;
    }
}
//removes sync_info_mem_store task from queue
q_node* dequeue(q_node** head, q_node** tail){
    if (!(*head)) return NULL;
    q_node *temp = *head;
    *head = temp->next;
    if(!(*head)) (*tail) = NULL;
    return temp;
}
//adds sync_info_mem_store element to linked list containing all the synced directories 
void add_sync_info(SyncNode **head_ref, sync_info_mem_store *data) {
    SyncNode *new_node = malloc(sizeof(SyncNode));
    if (!new_node) {
        fprintf(stderr, "malloc SyncNode failed: %s\n", strerror(errno));
        return;
    }
    new_node->data = data;
    new_node->next = *head_ref;
    *head_ref = new_node;
}
//given time(NULL) prints readable time
static inline int format_timestamp(time_t t, char *buf, size_t buflen) {
    if (buflen < 20) {
        errno = ERANGE;
        return -1;
    }

    struct tm tm_info;
    if (!localtime_r(&t, &tm_info)) {
        // localtime_r only fails if tm pointer is null, which won't happen here
        errno = EINVAL;
        return -1;
    }

    if (strftime(buf, buflen, "%Y-%m-%d %H:%M:%S", &tm_info) == 0) {
        // buffer too small or encoding error
        errno = EINVAL;
        return -1;
    }

    return 0;
}

// creates worker and updates sync_info_mem_store data entries
int spawn(sync_info_mem_store* entry_info, int sync_flag, int cons_in, int cons_out){
    int p[2];
    if (pipe(p)==-1) { perror("pipe call"); return -1;}
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return -1; }
    if (pid == 0){ // child
        close(cons_in);
        close(cons_out);
        close(p[0]);
        dup2(p[1], STDOUT_FILENO);
        close(p[1]); 
        execl("./worker", "worker", entry_info->source, entry_info->dest, entry_info->file, entry_info->op , NULL);
        perror("execl");
        return -1;
        } else { // parent logs 
        entry_info->sync_id = pid;
        entry_info->active_worker = 1;
        entry_info->last_sync = time(NULL);
        entry_info->report_fd    = p[0]; 
        close(p[1]);      
        if (sync_flag == 0) current_workers++;
    }
    return 0 ;
}
//handles new sync calls spawn() if workers available, if not enqueues task
int new_sync(char* source, char* target, int fd, int log_filedes, int cons_in, int cons_out) {
    char timestamp[600] = {0};
    char timestamp2[300] = {0};
    char out_msg[256] = {0};
    char out_msg2[256] = {0};
    struct sync_info_mem_store * dir = malloc(sizeof(sync_info_mem_store));
    if (!dir) {
        perror("Malloc");
        fprintf(stderr, "malloc failed: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    //new watched directory gets watch desc
    int wd = inotify_add_watch(fd, source, IN_CREATE | IN_DELETE | IN_MODIFY);
    if (wd < 0) {
        perror("Inotify add watch");
        exit(EXIT_FAILURE);
    }
    //parameter set
    strcpy(dir->source, source);
    strcpy(dir->dest, target);
    strcpy(dir->op, "FULL");
    strcpy(dir->file, "ALL");
    //useful for finding wich directory has been changed via inotify event laater
    dir->wd = wd;
    //last wroker pid is being saved later for correct reaping of the childen
    dir->sync_id = 0;
    dir->active_worker = 0;
    //used for exec report
    dir->report_fd = -1;
    dir->error_count = -1;
    add_sync_info(&list_head, dir);
    
    int i = print_timestamp_to_buffer(timestamp, sizeof(timestamp));
    sprintf(out_msg, " Added directory: %s -> %s\n", source, target);
    strcat(timestamp, out_msg);
    
    int k = print_timestamp_to_buffer(timestamp2, sizeof(timestamp2));
    sprintf(out_msg2, "Monitoring started for:%s\n", source);
    strcat(timestamp2, out_msg2);
    
    strcat(timestamp, timestamp2);

    write(log_filedes, timestamp, strlen(timestamp));

    printf("%s\n", timestamp);
    if (current_workers < workers_limit) {
        fflush(stdout);
        int k = spawn( dir, 0, cons_in, cons_out);
        if (k != 0) return -1;
    } else {
        //no workers available, sync task gets queued
        enqueue(&head, &tail, dir);
    }
    return 0;
}
//executes add console command
int add(char* source, char* target, int fd, int cons_out, int log_filedes, int cons_in){
    //only used for message printing
    char timestamp[600];
    char timestamp2[300];
    char out_msg[256];
    char out_msg2[256];
    SyncNode *temp = list_head;
    int flag = 0;
    while (temp != NULL) {
        sync_info_mem_store* temp_data = temp->data;
        if ((strcmp(temp_data->source, source )== 0) ) {
            flag = 1;
            break;
        }
        temp = temp->next;       
    }
    //if source is being watched already , we cannot add a different target dir so return
    if (flag == 1) {   
        int size = sizeof(timestamp);
        int i = print_timestamp_to_buffer(timestamp, size);
        sprintf(out_msg, "Already in queue: %s\n", source);
        strcat(timestamp, out_msg);
        write(cons_out, timestamp, strlen(timestamp));
        write(STDOUT_FILENO, timestamp, strlen(timestamp));

        return 0;
    }
    //message logging & printing
    int size = sizeof(timestamp);
    int i = print_timestamp_to_buffer(timestamp, size);
    sprintf(out_msg, " Added directory: %s -> %s\n", source, target);
    strcat(timestamp, out_msg);

    int size2 = sizeof(timestamp2);
    int k = print_timestamp_to_buffer(timestamp2, size2);
    sprintf(out_msg2, "%s\n", source);
    strcat(timestamp2, out_msg2);

    strcat(timestamp, timestamp2);
    //schedules new sync 
    write(cons_out, timestamp, strlen(timestamp));
    int ex = new_sync(source, target, fd, log_filedes, cons_in, cons_out);
    if (ex != 0) return -1;
    return 0;
}
//executes cancel command from console
int cancel(char * source, int cons_out, int log_filedes, int fd){
    char out_msg[256];
    char timestamp[600];
    SyncNode *temp = list_head;
    sync_info_mem_store* temp_data;
    int flag = 0;
    while (temp != NULL) {
        temp_data = temp->data;
        if (strcmp(temp_data->source, source )== 0) {
            flag = 1;
            break;
        }
        temp = temp->next;       
    }
    if (flag == 0) {
        int size1 = sizeof(timestamp);
        int i = print_timestamp_to_buffer(timestamp, size1);
        sprintf(out_msg, " Directory not monitored: %s\n", source);
        strcat(timestamp, out_msg);
        write(STDOUT_FILENO, timestamp, strlen(timestamp));
        write(cons_out, timestamp, strlen(timestamp));
        return 0;
    }
    //if sayed directory is being watched, removes watch and prints & logs 
    if (inotify_rm_watch(fd, temp_data->wd) == -1) {
        perror("inotify_rm_watch");
        return -1;
    }
    //indicator that the directory is not watched anymore 
    temp_data->wd = 0;
    int size2 = sizeof(timestamp);
    int i = print_timestamp_to_buffer(timestamp, size2);
    sprintf(out_msg, " Monitoring stopped for: %s\n", source);
    strcat(timestamp, out_msg);
    write(STDOUT_FILENO, timestamp, strlen(timestamp));
    write(log_filedes, timestamp, strlen(timestamp));
    write(cons_out, timestamp, strlen(timestamp));
    return 0;
}
//executes status console command
void status(char *source, int cons_out){
    char out_msg[1024];
    char timestamp[1200];
    SyncNode *temp = list_head;
    sync_info_mem_store* temp_data;
    int flag = 0;
    while (temp != NULL) {
        temp_data = temp->data;
        if (strcmp(temp_data->source, source )== 0 && (temp_data->wd != 0)) {
            flag = 1;
            break;
        }
        temp = temp->next;       
    }
    if (flag == 0){
        int size1 = sizeof(timestamp);
        int i = print_timestamp_to_buffer(timestamp, size1);
        sprintf(out_msg, " Directory not monitored: %s\n", source);
        strcat(timestamp, out_msg);
        write(STDOUT_FILENO, timestamp, strlen(timestamp));
        write(cons_out, timestamp, strlen(timestamp));
        return;
    } 
    char ts[20];
    format_timestamp(temp_data->last_sync, ts, sizeof(ts));
    int size = sizeof(timestamp);
    print_timestamp_to_buffer(timestamp, size);
    if (temp_data->wd == 0) 
        sprintf(out_msg," Status requested for %s\nDirectory: %s\nTarget: %s\nLast Sync: %s\nErrors: %d\nStatus: Inactive\n",source, source, temp_data->dest, ts, temp_data->error_count);
    else
        sprintf(out_msg," Status requested for %s\nDirectory: %s\nTarget: %s\nLast Sync: %s\nErrors: %d\nStatus: Active\n", source, source, temp_data->dest, ts, temp_data->error_count);
    
    strcat(timestamp, out_msg);   
    write(STDOUT_FILENO,timestamp, strlen(timestamp)); 
    write(cons_out,timestamp, strlen(timestamp)); 

    return;
}

int sync(char * source, int cons_out, int log_filedes, int cons_in) {
    char out_msg[1024];
    char timestamp[1200];
    char out_msg2[1024];
    char timestamp2[1200];
    SyncNode *temp = list_head;
    sync_info_mem_store* temp_data;
    char target[PATH_MAX];
    int flag = 0;
    while (temp != NULL) {
        temp_data = temp->data;
        if (strcmp(temp_data->source, source )== 0 ) {
            
            strcpy(target, temp_data->dest);
            //if directory is not watched right now OR it is watched but with no active worker at this moment
            if (((temp_data->active_worker == 0) && (temp_data->wd == 0) )|| ((temp_data->active_worker == 0) && (temp_data->wd != 0))) {
                flag = 1;
            } else if ((temp_data->wd != 0) && (temp_data->active_worker == 1)) {//if it is being watched and a worker is currently syncing it
                flag = 2;
            }
            break;
        }
        temp = temp->next;       
    }
    if (flag ==2 ){ 
        int size1 = sizeof(timestamp);
        int i = print_timestamp_to_buffer(timestamp, size1);
        sprintf(out_msg, " Sync already in progress %s\n", source);
        strcat(timestamp, out_msg);
        write(STDOUT_FILENO, timestamp, strlen(timestamp));
        write(cons_out, timestamp, strlen(timestamp));

        int status;
        pid_t ret = waitpid(temp_data->sync_id, &status, 0); // wait for specific pid of worker referring to that dir
        if (ret < 0){
            char *err = "ERROR IN WAITING SYNC PROCESS TO END.\n";
            write(cons_out, err, strlen(err));
            return -1;
        }
        return 0;
    }
    if (flag == 0){ 
        char *not_found = "Source not found.\n";
        write(STDOUT_FILENO, not_found, strlen(not_found));
        write(cons_out, not_found, strlen(not_found));
        return 0;
    }
    strcpy(temp_data->op, "FULL");
    strcpy(temp_data->file, "ALL");
    // syncing new directory, we dont need new sync why we have already saved info for source
    int size1 = sizeof(timestamp);
    print_timestamp_to_buffer(timestamp, size1);
    sprintf(out_msg, " Syncing directory: %s -> %s\n", source, target);
    strcat(timestamp, out_msg);
    write(STDOUT_FILENO, timestamp, strlen(timestamp));
    write(log_filedes, timestamp, strlen(timestamp));
    write(cons_out, timestamp, strlen(timestamp));
    int k = spawn(temp_data, 1, cons_in, cons_out);
    if (k<0) {
        char *err = "ERROR IN SPAWN.\n";
        write(cons_out, err, strlen(err));
        return -1;
    }
    //waiting for the sync to end
    int status;
    pid_t ret = waitpid(temp_data->sync_id, &status, 0);
    int error_count = process_exec_report( temp_data->report_fd ,log_filedes, temp_data);
    temp_data->error_count = error_count;
    if (ret < 0){
        char *err = "ERROR IN WAITING PROCESS OF SYNC TO END.\n";
        write(cons_out, err, strlen(err));
        return -1;
    }
    int size2 = sizeof(timestamp2);
    print_timestamp_to_buffer(timestamp2, size2);
    sprintf(out_msg2, " Sync completed %s -> %s Errors:%d\n", source, target, error_count);
    strcat(timestamp2, out_msg2);
    write(STDOUT_FILENO, timestamp2, strlen(timestamp2));
    write(log_filedes, timestamp2, strlen(timestamp2));
    write(cons_out, timestamp2, strlen(timestamp2));

    
    return 0;
}
//executes shutdown command from console
int shutdown(int fd, int cons_out, int log_filedes){
    char out_msg[1024];
    char timestamp[1200];
    char ts[64];

    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Shutting down manager. . .\n", 28);
    int size1 = sizeof(timestamp);
    print_timestamp_to_buffer(timestamp, size1);
    sprintf(out_msg, " Shutting down manager. . .\n");
    strcat(timestamp, out_msg);

    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Waiting for all active workers to finish.\n", 42);
    
    int size2 = sizeof(ts);
    print_timestamp_to_buffer(ts, size2);
    strcat(timestamp, ts);
    sprintf(out_msg, " Waiting for all active workers to finish.\n");
    strcat(timestamp, out_msg);
    
    int status;
    pid_t pid;
    //waits for rem workers to end , also reports
    while ((pid = waitpid(-1, &status, 0)) > 0) {
        SyncNode *current = list_head;
        while (current != NULL) {
            sync_info_mem_store* temp = current->data;
            if (pid == temp->sync_id) {
                temp->active_worker = 0;
                int errors = process_exec_report(temp->report_fd,
                    log_filedes,
                    temp);

                if (errors < 0){
                    exit(EXIT_FAILURE);
                }
                temp->error_count = errors;
                close(temp->report_fd); 
                temp->report_fd = -1;
                //break;
            }
            
            current = current->next;       
        }
        current_workers--;
    }
    if (pid == -1 && errno != ECHILD) {
        perror("waitpid");
        return -1;
    }
    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Processing remaining queued tasks.\n", 36);
    int size3 = sizeof(ts);
    print_timestamp_to_buffer(ts, size3);
    strcat(timestamp, ts);
    sprintf(out_msg, " Processing remaining queued tasks.\n");
    strcat(timestamp, out_msg);
    //frees data structs
    q_node *node;
    while ((node = dequeue(&head, &tail)) != NULL) {
        free(node);
    }
    tail = NULL;
    SyncNode *current = head;
    while (current) {
        sync_info_mem_store* info = current->data;
        inotify_rm_watch(fd, info->wd);
        SyncNode *tmp = current;
        current = current->next;
        free(tmp->data);
        free(tmp);
    }
    if (fd != -1) close(fd);
    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Manager shutdown complete.\n", 28);
    int size4 = sizeof(ts);
    print_timestamp_to_buffer(ts, size4);
    strcat(timestamp, ts);
    sprintf(out_msg, " Manager shutdown complete.\n");
    strcat(timestamp, out_msg);

    write(cons_out, timestamp, strlen(timestamp));
    return 0;
}

//signal handler 
static void handle_sigchld(int sig) {
    got_sigchld = 1;
}



   
static int
process_exec_report(int pipefd, int log_filedes, const sync_info_mem_store *info) {
    char buf[4096];
    size_t total = 0;
    ssize_t n;

    
    while ((n = read(pipefd, buf + total, sizeof(buf) - total - 1)) > 0) {
        total += n;
        buf[total] = '\0';
        if (strstr(buf, "EXEC_REPORT_END"))
            break;
    }
    if (n < 0) {
        perror("read worker report");
        return -1;
    }

    
    char *status_line  = strstr(buf, "STATUS:");
    char *details_line = strstr(buf, "DETAILS:");
    char *errors_line  = strstr(buf, "ERRORS:");

    
    char result[32] = "UNKNOWN";
    if (status_line) {
        sscanf(status_line, "STATUS: %31s", result);
    }

    //parse details
    char details[256] = "";
    if (details_line) {
        char *eol = strchr(details_line, '\n');
        if (eol) *eol = '\0';
        strcpy(details, details_line + strlen("DETAILS: "));
    }

    //parse errors, counting them
    int err_count = 0;
    if (errors_line) {
        strcat(details, " ; Errors:");
        for (char *p = errors_line + strlen("ERRORS:"); ; ) {
            //skip whitespace 
            while (*p && (*p=='\n' || *p==' ' || *p=='-')) p++;
            // stop at end or before theend marker
            if (!*p || strstr(p, "EXEC_REPORT_END")) break;
            //find end of this error line
            char *eol = strchr(p, '\n');
            size_t len = eol ? (size_t)(eol - p) : strlen(p);
            strncat(details, " [", 2);
            strncat(details, p, len);
            strncat(details, "]", 1);
            err_count++;
            p = eol ? eol : p + len;
        }
    }

    
    char timestamp[32];
    int size4 = sizeof(timestamp);
    print_timestamp_to_buffer(timestamp, size4);
    dprintf(log_filedes,
            "%s [%s] [%s] [%d] [%s] [%s] [%s]\n",
            timestamp,
            info->source,
            info->dest,
            info->sync_id,
            info->op,
            result,
            details);

    return err_count;
}




int main(int argc, char **argv) {
    char *token;
    char line[CONFIG_LINE_MAX];
    char source[PATH_MAX];
    char target[PATH_MAX]; 
    char inbuf[100];
    char config_file[PATH_MAX] = {0};
    char log_file[PATH_MAX] = {0};
    int rsize;
    int opt;
    //handle the input parameters
    while ((opt = getopt(argc, argv, "l:c:n:")) != -1) {
        switch (opt) {
            case 'l':
                strncpy(log_file, optarg, PATH_MAX);
                break;
            case 'c':
                strncpy(config_file, optarg, PATH_MAX);
                break;
            case 'n':
                workers_limit = atoi(optarg);
                break;
            default:
                fprintf(stderr, "Usage: %s -l <log_file> -c <config_file> -n <worker_limit>\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }
    //error handling input errors
    if (strlen(config_file) == 0 || strlen(log_file) == 0) { 
        fprintf(stderr, "Input error.\n");
        exit(EXIT_FAILURE);
    }

    // opening file with source and target directories 
    FILE *file = fopen(config_file, "r");  
    if (file == NULL) {
        perror("opening file config_file");
        exit(EXIT_FAILURE);
    }
    // opening log file
    int log_filedes = open(log_file, O_RDONLY | O_WRONLY | O_TRUNC);
    if (log_filedes ==  -1){
        perror("opening log file");
        exit(EXIT_FAILURE);
    }
    //setting up watching enviroment
    int fd = inotify_init1(IN_NONBLOCK);
    if (fd == -1) {
        perror("inotify_init");
        exit(EXIT_FAILURE);
    }
    //initialise signal handling parameters
    struct sigaction sa; 
    sa.sa_handler = handle_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGCHLD, &sa, NULL);

    unlink("fss_in");
    unlink("fss_out");
    //creating named pipes used for communicating with console 
    if (mkfifo("fss_in", 0666) < 0) {
        perror("mkfifo fss_in"); 
        exit(EXIT_FAILURE);
    }

    if (mkfifo("fss_out", 0666) < 0) {
        perror("mkfifo fss_out"); 
        exit(EXIT_FAILURE);
    }
    // creating file descriptors for console named pipes
   int cons_in = open("fss_in", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (cons_in < 0) { perror("open fss_in"); exit(EXIT_FAILURE); }
    
        

    int cons_out = open("fss_out", O_WRONLY| O_CLOEXEC);
    if( cons_out < 0) { perror("open fss_out"); exit(EXIT_FAILURE); }


    //reading file with directories line by line
    while (fgets(line, sizeof(line), file)) {  
        if (line[0] == '\n') 
                continue;  
        
        token = strtok(line, "(),\n ");
        if (token == NULL){
            perror("strtok");
            exit(1);
        }
        //getting the source
        strcpy(source, token); 
        token = strtok(NULL, "(),\n ");
        if (token == NULL){
            perror("strtok");
            exit(1);
        }
        
        //getting the target
        strcpy(target, token); 
        
        //every watched directory gets profiled   
        int code = new_sync(source, target, fd, log_filedes, cons_in, cons_out);

        if (code != 0){
            exit(EXIT_FAILURE);
        }
    }   
    //main sync loop
    while (1) {
        //initialising file descriptors set for select()
        fd_set read_fd;
        FD_ZERO(&read_fd);
        //our application depends on wether inotify fd or console in fd is filled with data
        //our set consists of them 
        FD_SET(fd, &read_fd);
        FD_SET(cons_in, &read_fd);
        int max_fd = (fd > cons_in ? fd : cons_in) + 1;
        
        //no intresting fds for writing, no timeout, no exceptions
        
        int ready = select(max_fd, &read_fd, NULL, NULL, NULL);
        if (ready < 0 && errno != EINTR) {
            //select did not work, but not bc a signal occured
            perror("select");
            exit(EXIT_FAILURE);
        }
        //each time the loop runs , if a worker has finished the got sigchld flag is equal to 1
        //thanks to the handler
        if (got_sigchld) {
            got_sigchld = 0;
            int status;
            pid_t dead_pid ;
            //reap dead workers and read exec report
            while ((dead_pid = waitpid(-1, &status, WNOHANG)) > 0){
                if (dead_pid < 0) exit(EXIT_FAILURE);
                if (dead_pid == 0) break;
                current_workers--;
                SyncNode *current = list_head;
                while (current != NULL) {
                    sync_info_mem_store* temp = current->data;
                    if (dead_pid == temp->sync_id) {
                        temp->active_worker = 0;
                        int errors = process_exec_report(temp->report_fd,
                            log_filedes,
                            temp);

                        if (errors < 0){
                            exit(EXIT_FAILURE);
                        }
                        temp->error_count = errors;
                        close(temp->report_fd); 
                        temp->report_fd = -1;
                        
                    }
                    
                    current = current->next;       
                }
                //if the queue is not empty , bc a worker died launch a new one
                if ( (head != NULL) && (tail != NULL)) {
                    q_node * rem = dequeue(&head, &tail);
                    sync_info_mem_store* new_sync = rem->data;
                    int k = spawn( rem->data, 0, cons_in, cons_out);
                    if (k != 0) {
                        exit(EXIT_FAILURE);
                    }
                    free(rem);
                }
            }
            if (dead_pid < 0 && errno != ECHILD) {
                perror("waitpid");
                exit(EXIT_FAILURE);
            }
            
        }
        
        //read inotify events, if no event has occured moves forward bc of NONBLOCK flag on inotify_init1
        if (FD_ISSET(fd, &read_fd)) {
            char buffer[4096];
        
            int cont = read(fd, buffer, sizeof(buffer));
            
            int i = 0;
            while (i < cont) {
                struct inotify_event *event = (struct inotify_event *)&buffer[i];

                SyncNode *current = list_head;

                while (current != NULL) {
                    sync_info_mem_store* temp = current->data;
                    //find wich dir has changed via saved wd on the list
                    if (temp->wd == event->wd) {
                        strcpy(temp->file, event->name);
                        if (event->mask & IN_CREATE)
                            strcpy(temp->op, "ADDED");
                        if (event->mask & IN_DELETE)
                            strcpy(temp->op, "DELETED");
                        if (event->mask & IN_MODIFY)
                            strcpy(temp->op, "MODIFIED"); 
                        //handle the change  
                        if (current_workers < workers_limit) {
                            int k = spawn(temp, 0, cons_in, cons_out);
                            if (k!=0){
                                exit(EXIT_FAILURE);
                            }
                        }else{
                            enqueue(&head, &tail, temp);
                        }
                        break;
                    }
                    current = current->next;       
                }
                i += sizeof(struct inotify_event) + event->len;
            }

        }
        //read console command 
        if (FD_ISSET(cons_in, &read_fd)){
            char buff[1024];
            ssize_t n = read(cons_in, buff, sizeof(buff) - 1);
            if (n > 0){
                buff[n] = '\0';
                char* com = strtok(buff, " \n");
                if (!com) {
                    char *s = "ERROR IN STRTOK.\n";
                    write(cons_out, s, strlen(s));
                    perror(strtok);
                    exit(EXIT_FAILURE);
                }
                //call specific func corresponding to command
                if (strcmp(com, "add") == 0) {
                    char* s = strtok(NULL, " \n");
                    char *t = strtok(NULL, " \n");
                    int ret = add(s, t, fd, cons_out, log_filedes, cons_in);
                    if (ret != 0) {
                        char* error_msg = "add did not work.\n";
                        write(cons_out, error_msg, strlen(error_msg)); }
                }
                else if (strcmp(com, "cancel") == 0) {
                    char* s = strtok(NULL, " \n");
                    int ret = cancel(s, cons_out, log_filedes, fd);
                    if (ret != 0) {
                        char* error_msg = "cancel did not work.\n";
                        write(cons_out, error_msg, strlen(error_msg)); }

                } else if (strcmp(com, "status") == 0){
                    char* s = strtok(NULL, " \n");
                    status(s, cons_out);
                } else if (strcmp(com, "sync") == 0){
                    char* s = strtok(NULL, " \n");
                    int ret = sync(s, cons_out, log_filedes, cons_in);
                    if (ret != 0) {
                        char* error_msg = "sync did not work.\n";
                        write(cons_out, error_msg, strlen(error_msg)); }

                } else if (strcmp(com, "shutdown") == 0){
                    int ret = shutdown(fd, cons_out, log_filedes);
                    if (ret != 0) {
                        char* error_msg = "unidentified behaviour in shutdown.\n";
                        write(cons_out, error_msg, strlen(error_msg)); }
                    break;
                } else {
                    char *s = "ERROR, UNKOWN COMMAND.\n";
                    write(cons_out, s, strlen(s));
                }
            } else {//if no available command loop again to catch possible inotify events pr sigchld
                continue;
            }
        }
    
    }
        
        
        
    
    close(cons_in);
    close(cons_out);
    //close(fd);
    close(log_filedes);
    fclose(file); 
    unlink("fss_in");
    unlink("fss_out");
    return 0;
}



