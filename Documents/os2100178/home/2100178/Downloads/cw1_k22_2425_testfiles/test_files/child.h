#ifndef CHILD_H  // Include guard to avoid multiple inclusions
#define CHILD_H

#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <semaphore.h>

void child_handler(int );

void child(char*, int);

#endif