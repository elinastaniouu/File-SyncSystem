
#ifndef PARENT_H  // Include guard to avoid multiple inclusions
#define PARENT_H
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <signal.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <unistd.h>
#include <semaphore.h>
#include <fcntl.h>
#define SHM_SIZE 100
#define NAME_SIZE 40
#define NUM_SEMS 3 
#define SEM_NAME "/semaphore"

typedef struct Entry {//δομή για αποθήκευση μεταδεδομένων διεργασιών παιδιών
    char *name; 
    char * sem;
    sem_t* s;
    int id;
} Entry;

char* choose_random_line(const char *);

void P(char* , char* , int , int);

#endif