#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

void print_timestamp(int fd);

void main(int argc, char **argv) {
    char *token;
    char line[100];
    char source[50];
    char target[50]; 
    char inbuf[100];
    int rsize;
    int current_workers = 0;
    int workers_limit = atoi(argv[3]);
    FILE *file = fopen(argv[1], "r"); 
    if (file == NULL) {
        perror("Error opening file");
        return;
    }
    int log_filedes =open(argv[2], O_WRONLY | O_APPEND ) ;
    if (log_filedes ==  -1){
        perror("opening log file");
        exit(1);
    }
    //int bytes1, bytes2, bytes3;
    while (fgets(line, sizeof(line), file)) {
        //printf("%s", line);
        token = strtok(line, "(),");
        if (token == NULL){
            perror("strtok");
            exit(1);
        }
        strcpy(source, token);
        token = strtok(NULL, "(),");
        if (token == NULL){
            perror("strtok");
            exit(1);
        }
        strcpy(target, token);
        if (current_workers < workers_limit) {
            int p[2];
            if (pipe(p)==-1) { perror("pipe call"); exit(1);}
            pid_t pid = fork();
            if (pid == 0){
                close(p[0]);
                dup2(p[1], STDOUT_FILENO);
                execl("./worker", "worker", source, target, NULL, NULL, NULL);

            } else {
                rsize=read(p[0],inbuf,100);
                printf("%.*s\n",rsize,inbuf);
                print_timestamp(log_filedes);
                if (write(log_filedes, " Added directory: ", 18) < 18){
                    close(log_filedes);
                    perror("write");
                    return;
                }
                write(log_filedes, source, strlen(source));
                write(log_filedes, " ->", 3);
                write(log_filedes, target, strlen(target));
                write(log_filedes, "\n", 2);
                print_timestamp(log_filedes);
                write(log_filedes, " Monitoring started for: ", 25);
                write(log_filedes, source, strlen(source));
                write(log_filedes, "\n", 2);
            }
        } else {
            return;
        }
        //printf("First Name: %s\n", source);
        //printf("Last Name: %s\n", target);
    }

    
    close(log_filedes);
    fclose(file); 
}

void print_timestamp(int fd) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char buffer[32];

    // Μορφή: [YYYY-MM-DD HH:MM:SS]
    strftime(buffer, sizeof(buffer), "[%Y-%m-%d %H:%M:%S]", tm_info);
    write(fd, buffer, strlen(buffer)); // Εκτυπώνει την ώρα με format
}