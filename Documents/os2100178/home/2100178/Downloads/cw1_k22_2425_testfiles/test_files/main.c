#include <sys/ipc.h>   
#include <sys/shm.h>   
#include <stdio.h>     
#include <stdlib.h> 
#include "parent.h"  
#include "child.h"


void main(int argc,char *argv[]){//εκκίνηση διεργασίας Π
    int shmid;

	//δημιουργία κοινής μνήμης
	shmid = shmget(IPC_PRIVATE, SHM_SIZE, IPC_CREAT | 0666);
    if (shmid == -1) {
        perror("shmget failed");
        return 1;
    }
    int M = atoi(argv[3]);
    P(argv[1], argv[2], M, shmid);

    // διαγραφή κοινής μνήμης 
    if (shmctl(shmid, IPC_RMID, NULL) == -1) {
        perror("shmctl failed");
        return 1;
    }
}