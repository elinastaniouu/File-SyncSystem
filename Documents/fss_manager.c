#include "fss_manager.h"


int current_workers = 0;
static volatile sig_atomic_t got_sigchld = 0;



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


void cleanup(SyncNode *head, int inotify_fd) {//??
    SyncNode *current = head;
    while (current) {
        inotify_rm_watch(inotify_fd, current->info->wd);
        SyncNode *tmp = current;
        current = current->next;
        free(tmp->data);
        free(tmp);
    }
    if (inotify_fd != -1) close(inotify_fd);
}

void print_timestamp(int fd) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char buffer[32];

    // Μορφή: [YYYY-MM-DD HH:MM:SS]
    strftime(buffer, sizeof(buffer), "[%Y-%m-%d %H:%M:%S]", tm_info);
    write(fd, buffer, strlen(buffer)); // Εκτυπώνει την ώρα με format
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

void spawn(sync_info_mem_store* entry_info){
    int p[2];
    if (pipe(p)==-1) { perror("pipe call"); exit(EXIT_FAILURE);}
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); exit(EXIT_FAILURE); }
    if (pid == 0){ // child
        close(p[0]);
        dup2(p[1], STDOUT_FILENO);
        close(p[1]); 
        execl("./worker", "worker", entry_info->source, entry_info->target, entry_info->file, entry_info->op , NULL);
        perror("execl");
        exit(EXIT_FAILURE);
    } else { // parent logs 
        close(p[1]);
        int rsize=read(p[0],inbuf,100);
        inbuf[rsize] = '\0';          // null-terminate to be safe
        printf("%s\n", inbuf);        // print what worker sends
        //close(p[0]); 
        printf("%.*s\n",rsize,inbuf);
        print_timestamp(log_filedes);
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
        write(log_filedes, "\n", 2);
        current_workers++;
    }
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
    int workers_limit = 5; //default
    SyncNode *head = NULL;
    q_node* head = NULL, *tail = NULL;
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
    int log_filedes =open(log_file, O_WRONLY | O_APPEND ) ; 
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

        if (current_workers < workers_limit) {
            
            add_sync_info(&head, dir);
            
            /*int p[2];
            if (pipe(p)==-1) { perror("pipe call"); exit(EXIT_FAILURE);}
            pid_t pid = fork();
            if (pid < 0) { perror("fork"); exit(EXIT_FAILURE); }
            if (pid == 0){ // child
                close(p[0]);
                dup2(p[1], STDOUT_FILENO);
                close(p[1]); 
                execl("./worker", "worker", source, target, "ALL", "FULL", NULL);
                perror("execl");
                exit(EXIT_FAILURE);
            } else { // parent logs 
                close(p[1]);
                rsize=read(p[0],inbuf,100);
                inbuf[rsize] = '\0';          // null-terminate to be safe
                printf("%s\n", inbuf);        // print what worker sends
                //close(p[0]); 
                printf("%.*s\n",rsize,inbuf);
                print_timestamp(log_filedes);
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
                write(log_filedes, "\n", 2);
                current_workers++;
            }*/
            spawn(dir);
        } else {
            //no workers available, sync task gets queued
            enqueue(head, tail, dir);
            exit(EXIT_SUCCESS);
        }

       
    }   
    //main sync loop
    while (1) {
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
                    if (event->mask & IN_CREATE)
                        printf("Created should exec");
                    if (event->mask & IN_DELETE)
                        printf("Deleted should exec");
                    if (event->mask & IN_MODIFY)
                        printf("Modified should exec");
                }
                current = current->next;       
            }
            i += sizeof(struct inotify_event) + event->len;
        }
        
    }

    
    close(log_filedes);
    fclose(file); 
}



