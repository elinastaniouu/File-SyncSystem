#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void main(int argc, char **argv){
    if (argc != 3 || strcmp(argv[1], "-l") != 0) {
        printf("-l + config_file name required.\n");
        exit(EXIT_FAILURE);
    }

    const char* console_logfile = argv[2];
    FILE* log_fd = fopen(console_logfile, "a");
    if (!log_fd) {
        perror("fopen console-logfile");
        exit(EXIT_FAILURE);
    }

    int in_fd = open("fss_in", O_WRONLY);
    if (in_fd < 0) {
        perror("open fss_in");
        exit(EXIT_FAILURE);
    }

    int out_fd = open("fss_out" O_RDONLY);
    if (out_fd < 0) {
        perror("open fss_out");
        exit(EXIT_FAILURE);
    }

    while (1){
        fflush(stdout);
        if (!fgets(cmd, sizeof(cmd), stdin)) {
            break; // EOF (Ctrl+D)
        }
        char timestamp[64];
        get_timestamp(timestamp, sizeof(timestamp));
        fprintf(log_fd, "[%s] Command %s\n", timestamp, cmd);
        fflush(log_fd);

        if (write(in_fd, cmd, strlen(cmd)) == -1) {
            perror("write to fss_in");
            continue;
        }

        int n = read(out_fd, response, sizeof(response)-1);

        if (n > 0) {
            response[n] = '\0';
            printf("%s", response);
            fprintf(logf, "%s", response);
        } else {
            perror("reading from fss_in\n");
        }
        if (strncmp(cmd, "shutdown", 8) == 0) {
            break;
        }
    }

    fclose(log_fd);
    close(in_fd);
    close(out_fd);
}