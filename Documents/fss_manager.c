#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

void main(int argc, char **argv) {
    char *token;
    char line[256];
    char source[50];
    char target[50]; 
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
        printf("%s", line);
        token = strtok(line, "(),");
        if (token != NULL) {
            strcpy(source, token);
            if (write(log_filedes, "Added directory: ", 17) < 17){
                close(log_filedes);
                perror("write");
                return;
            }

            token = strtok(NULL, "(),");
            write(log_filedes, source, strlen(source));
            
        }
        if (token != NULL) {
            strcpy(target, token); 
            write(log_filedes, " ->", 3);
            write(log_filedes, target, strlen(target));
            write(log_filedes, "\n", 2);
        }
            write(log_filedes, "Monitoring started for: ", 24);
            write(log_filedes, source, strlen(source));
            write(log_filedes, "\n", 2);

        printf("First Name: %s\n", source);
        printf("Last Name: %s\n", target);
    }

    
    close(log_filedes);
    fclose(file); 
}