#include <stdio.h>      
#include <stdlib.h>     
#include <string.h>     
#include <unistd.h>     
#include <fcntl.h>      
#include <errno.h>      
#include <time.h>       
#include <sys/types.h>   
#include <sys/stat.h>    
#include <dirent.h>      
#include <limits.h>     
#include <linux/limits.h>     

#define FULL 1
#define SINGLE 0
#define MAX_ERR_LEN    (PATH_MAX + 128)
#define MAX_ERROR_MSGS 1024
#define BUF_SIZE 4096
//useful for exec report
int error_count = 0;
int files_copied = 0;
int files_skipped = 0;


static char error_msgs[MAX_ERROR_MSGS][MAX_ERR_LEN];
//constructs single error messages for report
void error_mess(const char *msg) {
    if (error_count < MAX_ERROR_MSGS) {
        strncpy(error_msgs[error_count], msg, MAX_ERR_LEN-1);
        error_msgs[error_count][MAX_ERR_LEN-1] = '\0';
    }
    error_count++;
}

//constructs exec report
void exec_report(int flag, char * filename) {
    printf("EXEC_REPORT_START\n");
    if (flag == FULL){
        if (files_copied == 0 && error_count > 0) {
            printf("STATUS: ERROR\n");
        }
        else if (error_count > 0) {
            printf("STATUS: PARTIAL\n");
        }
        else {
            printf("STATUS: SUCCESS\n");
        }

        printf("DETAILS: %d files copied, %d skipped\n",
            files_copied, files_skipped);
        
    }
    if (flag == SINGLE) {
       if (error_count == 0)  {
            printf("STATUS: SUCCESS\n");
        } else {
            printf("STATUS: ERROR\n");
        }                   
    
        printf("DETAILS: File: %s\n", filename);
    }
    if (error_count > 0) {
        printf("ERRORS:\n");
        int limit = error_count < MAX_ERROR_MSGS ? error_count : MAX_ERROR_MSGS;
        for (int i = 0; i < limit; i++) {
            printf("- %s\n", error_msgs[i]);
        }
    }
    printf("EXEC_REPORT_END\n");
    
    fflush(stdout);
}



int main(int argc, char **argv){
    
    char* source = argv[1];
    char* target = argv[2];
    char *name = argv[3];
    char *op = argv[4];
    struct stat src_stat;
    
    if ((strcmp(argv[3], "ALL") == 0) && (strcmp(argv[4], "FULL") == 0)) {
        //checks parameters & error handling
        //for each error constructs a message to add to exec report and modifies error_count
        if (stat(source, &src_stat) < 0 || !S_ISDIR(src_stat.st_mode)) {
            error_count++;
            char tmp[MAX_ERR_LEN];
            snprintf(tmp, sizeof(tmp), "Source '%s': %s", source, strerror(errno));
            error_mess(tmp);
            exec_report(FULL, NULL);
            return EXIT_FAILURE;
        }
        struct stat st;
        
        if (stat(target, &st) == -1) {
            if (mkdir(target, 0755) < 0) {
                error_count++;
                char tmp[MAX_ERR_LEN];
                snprintf(tmp, sizeof(tmp), "Creating target '%s': %s", target, strerror(errno));
                error_mess(tmp);
                exec_report(FULL, NULL);
                return EXIT_FAILURE;
            }
        }
        DIR *dir = opendir(source);
        if (!dir) {
            error_count++;
            char tmp[MAX_ERR_LEN];
            snprintf(tmp, sizeof(tmp), "Opening source '%s': %s", source, strerror(errno));            
            error_mess(tmp);
            exec_report(FULL, NULL);
            exit(EXIT_FAILURE);
        }
        char src_path[PATH_MAX];
        char dest_path[PATH_MAX];
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
                continue;

            
            //constructs file names & eroor handling
            snprintf(src_path, PATH_MAX, "%s/%s", source, entry->d_name);
            snprintf(dest_path, PATH_MAX, "%s/%s", target, entry->d_name);
            
            struct stat stat_buf;
            if (lstat(src_path, &stat_buf) == -1) {
                error_count++;
                files_skipped++;
                char tmp[MAX_ERR_LEN];
                snprintf(tmp, sizeof(tmp), "Stat '%s': %s", src_path, strerror(errno));
                error_mess(tmp);
                continue;
            }
            //opens them
            int src_fd = open(src_path, O_RDONLY);
            if (src_fd < 0) {
                error_count++;
                files_skipped++;
                char tmp[MAX_ERR_LEN];
                snprintf(tmp, sizeof(tmp), "Open '%s': %s", src_path, strerror(errno));
                error_mess(tmp);
                continue;
            }

            int tgt_fd = open(dest_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (tgt_fd < 0) {
                error_count++;
                files_skipped++;
                char tmp[MAX_ERR_LEN];
                snprintf(tmp, sizeof(tmp), "Create '%s': %s", dest_path, strerror(errno));
                error_mess(tmp);
                close(src_fd);
                continue;
            }
            //actual copying takes place, files_copied gets updated if copying was successful , if error occurs in write adds to error count and crafts message
            char buf[BUF_SIZE];
            int n;
            while ((n = read(src_fd, buf, sizeof(buf))) > 0) {
                ssize_t written = 0, total = 0;
                while (total < n) {
                    written = write(tgt_fd, buf + total, n - total);
                    if (written < 0) {
                        error_count++;
                        char tmp[MAX_ERR_LEN];
                        snprintf(tmp, sizeof(tmp), "Write '%s': %s", dest_path, strerror(errno));
                        error_mess(tmp);
                        break;
                    }
                    total += written;
                }
            }
            close(src_fd);
            close(tgt_fd);
            if (n >= 0) files_copied++;
            
        }
        exec_report(FULL, NULL);
        closedir(dir);
        return EXIT_SUCCESS;
    }
    char src_path[PATH_MAX];
    char dest_path[PATH_MAX];

    snprintf(src_path, sizeof(src_path), "%s/%s", source, name);
    snprintf(dest_path, sizeof(dest_path), "%s/%s", target, name);
    //case deleted
    if (strcmp(op, "DELETED") == 0) {
        if (unlink(dest_path) < 0) {
            char tmp[MAX_ERR_LEN];
            snprintf(tmp, sizeof(tmp), "Delete '%s': %s", name, strerror(errno));
            error_mess(tmp);
        }
        exec_report(SINGLE, name);
        return EXIT_SUCCESS;
    }
    //added or modified handled the same way with full sync just without the koop, for one file only
    int src_fd = open(src_path, O_RDONLY);
    if (src_fd < 0) {
        char tmp[MAX_ERR_LEN];
        snprintf(tmp, sizeof(tmp), "Open '%s': %s", src_path, strerror(errno));
        error_mess(tmp);
        exec_report(SINGLE, name);
        return EXIT_FAILURE;
    }

    int tgt_fd = open(dest_path, O_WRONLY|O_CREAT|O_TRUNC, 0644);
    if (tgt_fd < 0) {
        char tmp[MAX_ERR_LEN];
        snprintf(tmp, sizeof(tmp), "Create '%s': %s", dest_path, strerror(errno));
        error_mess(tmp);
        close(src_fd);
        exec_report(SINGLE, name);
        return EXIT_FAILURE;
    }

    char buf[BUF_SIZE];
    int n;
    while ((n = read(src_fd, buf, sizeof(buf))) > 0) {
        int written = 0, total = 0;
        while (total < n) {
            written = write(tgt_fd, buf + total, n - total);
            if (written < 0) {
                char tmp[MAX_ERR_LEN];
                snprintf(tmp, sizeof(tmp), "Write '%s': %s", dest_path, strerror(errno));
                error_mess(tmp);
                break;
            }
            total += written;
        }
    }
    close(src_fd);
    close(tgt_fd);

    if (n < 0) {
        exec_report(SINGLE, name);
        return EXIT_FAILURE;
    } else {
        files_copied = 1;
        exec_report(SINGLE, name);
        return EXIT_SUCCESS;
    }

    
    return EXIT_FAILURE;
}