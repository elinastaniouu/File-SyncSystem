#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>   
#include <fcntl.h>    
#include <errno.h>  
#include <time.h>
#include <sys/types.h> 
#include <sys/stat.h> 


static void get_timestamp(char *buf, size_t buflen) {
    time_t now = time(NULL);
    struct tm tm_info;
    localtime_r(&now, &tm_info);
    strftime(buf, buflen, "[%Y-%m-%d %H:%M:%S]", &tm_info);
}


int main(int argc, char **argv){
    //handle parameters
    if (argc != 3 || strcmp(argv[1], "-l") != 0) {
        printf("-l + config_file name required.\n");
        exit(EXIT_FAILURE);
    }
    //open log file
    const char* console_logfile = argv[2];
    FILE* log_fd = fopen(console_logfile, "a");
    if (!log_fd) {
        perror("fopen console-logfile");
        exit(EXIT_FAILURE);
    }
    //open fifos
    int in_fd = open("fss_in", O_WRONLY );
    if (in_fd < 0) {
        perror("open fss_in");
        exit(EXIT_FAILURE);
    }
    int out_fd = open("fss_out", O_RDONLY);
    if (out_fd < 0) {
        perror("open fss_out");
        exit(EXIT_FAILURE);
    }
   
    while (1){
        char cmd[1024];
        fflush(stdout);
        //read command from stdin
        if (!fgets(cmd, sizeof(cmd), stdin)) {
            break; 
        }
        //log it to console log file
        char timestamp[64];
        get_timestamp(timestamp, sizeof(timestamp));
        fprintf(log_fd, "[%s] Command %s\n", timestamp, cmd);
        fflush(log_fd);
        //send it to manager via fss_in
        if (write(in_fd, cmd, strlen(cmd)) == -1) {
            perror("write to fss_in");
            continue;
        }
        //read command results via fss_out
        char response[1024];
        int n = read(out_fd, response, sizeof(response)-1);
        //log response
        if (n > 0) {
            response[n] = '\0';
            printf("%s", response);
            fprintf(log_fd, "%s", response);
        } else {
            perror("reading from fss_in\n");
        }
        if (strncmp(cmd, "shutdown", 8) == 0) {
            break;
        }
        //repeats until shutdown
    }

    fclose(log_fd);
    close(in_fd);
    close(out_fd);
    return 0;
}