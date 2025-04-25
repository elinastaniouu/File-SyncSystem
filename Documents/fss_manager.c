#include "fss_manager.h"


int current_workers = 0;
static volatile sig_atomic_t got_sigchld = 0;
int workers_limit = 5; //default
SyncNode *list_head = NULL;
q_node* head = NULL, *tail = NULL;


void enqueue(q_node* head, q_node* tail, sync_info_mem_store* data){
    q_node* pen_worker =  malloc(sizeof(q_node));
    if (!pen_worker) return;
    pen_worker->data = data;
    pen_worker->next = NULL;
    if (!tail){
        head = tail = pen_worker;
    } else {
        tail->next = pen_worker;
        tail = pen_worker;
    }
}

q_node* dequeue(q_node* head, q_node* tail){
    if (!head) return;
    q_node *temp = head;
    head = temp->next;
    if(!head) tail = NULL;
    return temp;
}

void add_sync_info(SyncNode *head_ref, sync_info_mem_store *data) {
    SyncNode *new_node = malloc(sizeof(SyncNode));
    if (!new_node) {
        fprintf(stderr, "malloc SyncNode failed: %s\n", strerror(errno));
        return;
    }
    new_node->data = data;
    new_node->next = head_ref;
    head_ref = new_node;
}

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

void log(int flag, int log_filedes){
    if (flag == 0 ){
        print_timestamp(STDOUT_FILENO);
        write(STDOUT_FILENO, " Added directory: ", 18);
        write(STDOUT_FILENO, source, strlen(source));
        write(STDOUT_FILENO, " ->", 3);
        write(STDOUT_FILENO, target, strlen(target));
        write(STDOUT_FILENO, "\n", 2);
        print_timestamp(log_filedes);
        write(log_filedes, " Monitoring started for: ", 25);
        write(log_filedes, source, strlen(source));
        write(log_filedes, "\n", 2);
        print_timestamp(log_filedes);
        write(log_filedes, " Added directory: ", 18);
        write(log_filedes, source, strlen(source));
        write(log_filedes, " ->", 3);
        write(log_filedes, target, strlen(target));
        write(log_filedes, "\n", 2);
        print_timestamp(log_filedes);
        write(log_filedes, " Monitoring started for: ", 25);
        write(log_filedes, source, strlen(source));
        write(log_filedes, "\n", 2);
    } 
    if (flag==1){
        print_timestamp(STDOUT_FILENO);
        write(STDOUT_FILENO, "Monitoring stopped for", 22);
        write(STDOUT_FILENO, source, strlen(source));
        write(STDOUT_FILENO, "/n", 2);
        print_timestamp(log_filedes);
        write(log_filedes, "Monitoring stopped for", 22);
        write(log_filedes, source, strlen(source));
        write(log_filedes, "/n", 2);
    }
    if (flag == 2){

    }
}

int spawn(sync_info_mem_store* entry_info){
    
    int p[2];
    if (pipe(p)==-1) { perror("pipe call"); exit(EXIT_FAILURE);}
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return -1; }
    if (pid == 0){ // child
        close(p[0]);
        dup2(p[1], STDOUT_FILENO);
        close(p[1]); 
        execl("./worker", "worker", entry_info->source, entry_info->target, entry_info->file, entry_info->op , NULL);
        perror("execl");
        exit(EXIT_FAILURE);
    } else { // parent logs 
        entry_info->sync_id = pid;
        entry_info->active_worker = 1;
        entry_info->last_sync = time(NULL);
        close(p[1]);
        int rsize=read(p[0],inbuf,100);
        inbuf[rsize] = '\0';          
        printf("%s\n", inbuf);        
        //close(p[0]); 
        //printf("%.*s\n",rsize,inbuf);
        /*print_timestamp(log_filedes);
        if (write(log_filedes, " Added directory: ", 18) < 18){
            close(log_filedes);
            perror("write");
            exit(EXIT_FAILURE);
        }
        write(log_filedes, source, strlen(source));
        write(log_filedes, " ->", 3);
        write(log_filedes, target, strlen(target));
        write(log_filedes, "\n", 2);
        print_timestamp(log_filedes);
        write(log_filedes, " Monitoring started for: ", 25);
        write(log_filedes, source, strlen(source));
        write(log_filedes, "\n", 2);*/
        current_workers++;
    }
    return 0 ;
}

void new_sync(char* source, char* target) {
    struct sync_info_mem_store * dir = malloc(sizeof(sync_info_mem_store));
    if (!dir) {
        fprintf(stderr, "malloc failed: %s\n", strerror(errno));
        continue;
    }
    //new watched directory gets watch desc
    int wd = inotify_add_watch(fd, source, IN_CREATE | IN_DELETE | IN_MODIFY);
    if (wd < 0) {
        fprintf(stderr, "Failed to watch %s: %s\n", source, strerror(errno));
        continue;
    }
    //parameter set
    strcpy(dir->source, source);
    strcpy(dir->dest, target);
    strcpy(dir->op, "FULL");
    strcpy(dir->name, "ALL");
    dir->wd = wd;
    dir->sync_id = 0;
    dir->active_worker = 0;
    dir->active_wd = 1;
    add_sync_info(dir);
    if (current_workers < workers_limit) {
        int k = spawn( dir);
        if (k != 0) exit(EXIT_FAILURE);
    } else {
        //no workers available, sync task gets queued
        enqueue(&head, &tail, dir);
    }
    return;
}

void add(char* source, char* target){
    SyncNode *temp = list_head;
    int flag = 0;
    while (temp != NULL) {
        sync_info_mem_store* temp_data = temp->data;
        if ((strcmp(temp_data->source, source )== 0) && (temp_data->wd != 0)) {
            flag = 1;
            break;
        }
        temp = temp->next;       
    }
    if (flag = 1) {
        print_timestamp(STDOUT_FILENO);
        write(STDOUT_FILENO, "Already in queue: ", 18);
        write(STDOUT_FILENO, source, strlen(source));
        write(STDOUT_FILENO, "\n", 2);
        return;
    }
    new_sync(source, target);
    //LOG!!!
    return;
}

void cancel(char * source){
    SyncNode *temp = list_head;
    int flag = 0;
    while (temp != NULL) {
        sync_info_mem_store* temp_data = temp->data;
        if (strcmp(temp_data->source, source )== 0) {
            flag = 1;
            break;
        }
        temp = temp->next;       
    }
    if (flag == 0) {
        print_timestamp(STDOUT_FILENO);
        write(STDOUT_FILENO, "Directory not monitored: ", 24);
        write(STDOUT_FILENO, source, strlen(source));
        write(STDOUT_FILENO, "\n", 2);
        return;
    }
    inotify_rm_watch(fd, temp_data->wd);
    temp_data->wd = 0;
    //LOG!!!!!!!
    return;
}

void status(char *source){
    SyncNode *temp = list_head;
    int flag = 0;
    while (temp != NULL) {
        sync_info_mem_store* temp_data = temp->data;
        if (strcmp(temp_data->source, source )== 0 && (temp_data->wd != 0)) {
            flag = 1;
            break;
        }
        temp = temp->next;       
    }
    if (flag == 0){
        print_timestamp(STDOUT_FILENO);
        write(STDOUT_FILENO, "Directory not monitored: ", 24);
        write(STDOUT_FILENO, source, strlen(source));
        write(STDOUT_FILENO, "\n", 2);
        return;
    } 
    char ts[20];
    format_timestamp(temp_data->last_sync, ts, sizeof(ts));
    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Status requested for: ", 22);
    write(STDOUT_FILENO, source, strlen(source));
    write(STDOUT_FILENO, "\n", 2);
    printf("Directory: %s\n", source);
    printf("Target: %s\n", temp_data->target);
    printf("Last Sync: %s\n", ts);
    //ERRORS!!!
    printf("Status: Active\n");
    return;
}

void sync(char * source) {
    SyncNode *temp = list_head;
    int flag = 0;
    while (temp != NULL) {
        sync_info_mem_store* temp_data = temp->data;
        if (strcmp(temp_data->source, source )== 0 && (temp_data->active_worker != 1)) {
            flag = 1;
            break;
        }
        temp = temp->next;       
    }
    if (flag ==0 ){
        print_timestamp(STDOUT_FILENO);
        write(STDOUT_FILENO, "Sync already in progress ", 25);
        write(STDOUT_FILENO, source, strlen(source));
        write(STDOUT_FILENO, "\n", 2);
        return;
    }
    strcpy(temp_data->op, "FULL");
    strcpy(temp_data->name, "ALL");
    print_timestamp(log_filedes);
    write(log_filedes, "Syncing directory: ", 18);
    write(log_filedes, source, strlen(source));
    write(log_filedes, " ->", 3);
    write(log_filedes, target, strlen(target));
    write(log_filedes, "\n", 2);
    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Syncing directory: ", 18);
    write(STDOUT_FILENO, source, strlen(source));
    write(STDOUT_FILENO, " ->", 3);
    write(STDOUT_FILENO, target, strlen(target));
    write(STDOUT_FILENO, "\n", 2);
    int k = spawn( temp->data); ////HERE!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
    if (k != 0) exit(EXIT_FAILURE); 
    int flag =0;
    log(flag);
    //LOG!!
    return;
}

void shutdown(){
    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Shutting down manager. . .\n", 28);
    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Waiting for all active workers to finish.\n", 42);
    int status;
    pid_t pid;
    while ((pid = waitpid(-1, &status, 0)) > 0) {
        current_workers--;
    }
    if (pid == -1 && errno != ECHILD) {
        perror("waitpid");
    }
    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Processing remaining queued tasks.\n", 36);
    h_node *node;
    while ((node = dequeue(head, tail)) != NULL) {
        free(node);
    }
    *tail = NULL;
    SyncNode *current = head;
    while (current) {
        sync_info_mem_store* info = current->data;
        inotify_rm_watch(fd, info->wd);
        SyncNode *tmp = current;
        current = current->next;
        free(tmp->data);
        free(tmp);
    }
    if (inotify_fd != -1) close(fd);
    print_timestamp(STDOUT_FILENO);
    write(STDOUT_FILENO, "Manager shutdown complete.\n", 28);
    return;
}

void print_timestamp(int fd) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char buffer[32];

    
    strftime(buffer, sizeof(buffer), "[%Y-%m-%d %H:%M:%S]", tm_info);
    write(fd, buffer, strlen(buffer)); 
}

static void wait_workers(int sig) {
    /*signal(SIGCHLD, wait_workers);
    int status;
    pid_t pid;
    while (pid = waitpid(-1, &status, NULL) > 0 ){
        current_workers--;

    }*/
    got_sigchld = 1;
}




void main(int argc, char **argv) {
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
    //int log_filedes =open(log_file, O_WRONLY | O_APPEND ) ; 
    int log_filedes = open(log_file, O_RDONLY | O_WRONLY | O_TRUNC);
    if (log_filedes ==  -1){
        perror("opening log file");
        exit(EXIT_FAILURE);
    }
    //setting up watching enviroment
    int fd = inotify_init();  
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

    struct stat sb;
    if (stat("fss_in", &sb) == 0) {&& errno != EEXIST
        //fifo exists
        if (unlink("fss_in") < 0) {
            perror("unlink fss_in");
            exit(EXIT_FAILURE);
        }
    }
    if (stat("fss_out", &sb) == 0) {
        // fifo exists
        if (unlink("fss_out") < 0) {
            perror("unlink fss_out");
            exit(EXIT_FAILURE);
        }
    }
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
    int cons_in = open("fss_in", O_RDONLY | O_NONBLOCK);
    if (cons_in < 0) { perror("open fss_in"); exit(EXIT_FAILURE); }

    int cons_out = open("fss_out", O_RDONLY | O_NONBLOCK);
    if( cons_out < 0) { perror("open fss_out"); exit(EXIT_FAILURE); }

    //reading file with directories line by line
    while (fgets(line, sizeof(line), file)) {  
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
        new_sync(source, target);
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
        if (got_sigchld) {
            got_sigchld = 0;
            while (1) {
                int status;
                pid_t dead_pid = waitpid(-1, &status, WNOHANG);
                if (dead_pid < 0) exit(EXIT_FAILURE);
                if (dead_pid == 0) break;
                current_workers--;
                SyncNode *current = list_head;
                while (current != NULL) {
                    sync_info_mem_store* temp = current->data;
                    if (dead_pid == temp->sync_id) {
                        temp->active_worker = 0;
                        break;
                    }
                    current = current->next;       
                }
                q_node * rem = dequeue(&head, &tail);
                sync_info_mem_store* new_sync = rem->data;
                int k = spawn( rem->data);
                if (k != 0) {
                    exit(EXIT_FAILURE);
                }
                free(rem);
            }
        }
        if (FD_ISSET(fd, &read_fd)) {
            char buffer[4096];
            int cont = read(fd, buffer, sizeof(buffer));
            if (cont == -1){
                perror("read");
                exit(EXIT_FAILURE);
            }
            int i = 0;
            while (i < cont) {
                struct inotify_event *event = (struct inotify_event *)&buffer[i];
                SyncNode *current = head;
                while (current != NULL) {
                    sync_info_mem_store* temp = current->data;
                    if (temp->wd == event->wd) {
                        strcpy(temp->name, event->name);
                        if (event->mask & IN_CREATE)
                            strcpy(temp->op, "ADDED");
                        if (event->mask & IN_DELETE)
                            strcpy(temp->op, "DELETED");
                        if (event->mask & IN_MODIFY)
                            strcpy(temp->op, "MODIFIED"); 
                        if (current_workers < workers_limit) {
                            int k = spawn(temp);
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
        if (FD_ISSET(cons_in, &read_fd)){
            char buff[1024];
            ssize_t n = read(cons_in, buff, sizeof(buff) - 1);
            if (n > 0){
                buff[n] = '\0';
                char* com = strtok(buff, " \n");
                if (!com) {
                    perror(strtok);
                    exit(EXIT_FAILURE);
                }
                if (strcmp(com, "add") == 0) {
                    char* s = strtok(NULL, " \n");
                    char *t = strtok(NULL, " \n");
                    new_sync(s, t);
                }
                else if (strcmp(com, "cancel") == 0) {
                    char* s = strtok(NULL, " \n");
                    cancel(s);

                } else if (strcmp(com, "status") == 0){
                    char* s = strtok(NULL, " \n");
                    status(s);
                } else if (strcmp(com, "sync") == 0){
                    char* s = strtok(NULL, " \n");
                    sync(s);
                } else if (strcmp(com, "shutdown") == 0){
                    shutdown();
                    break;
                } else {
                    printf("====NON VALID COMMAND, PLEASE TRY AGAIN====\n");
                }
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
    return;
}



