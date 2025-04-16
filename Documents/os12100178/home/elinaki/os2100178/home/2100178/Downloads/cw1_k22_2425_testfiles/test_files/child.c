#include "child.h"



void child_handler(int sig) {
    // συνάρτηση υπεύθυνη για την διαχείριση του σήματος τερματισμού και την ομαλό τερματισμό του παιδιού
    if (sig == SIGTERM) {
        exit(0);  
    }
}

void child(char* sem_name, int shmid){//διεργασία παιδί
   
    sem_t * sem = sem_open(sem_name, 0);//ανοίγει τον αρμόδιο σημαφόρο του οποίου έχει λάβει το όνομα ως όρισμα , και έχει δημιουργηθει απο τον γονέα
    if (sem == SEM_FAILED) {
        perror("sem_open failed in child");
        exit(1);
    }
    char* shm_ptr = (char *)shmat(shmid, NULL, 0);//attach στην κοινή μνήμη με τον γονέα
    
    if (shm_ptr == (char *)-1) {
        perror("shmat failed");
        return 1;
    }
    
    while(1){ 
        sem_wait(sem);//προσπαθεί να κατεβάσει τον σημαφόρο του προκειμένου να πάρει πρόσβαση στην κοινή μνήμη, μόνο όταν το επιλέξει τυχαία ο γονιός και κάνει post τον σημαφόρο του
        // θα τα καταφέρει
        printf("Line stored in shared memory: %s from child %d\n", shm_ptr, getpid());
    }
    signal(SIGTERM, child_handler);
   
    if (shmdt(shm_ptr) == -1) {//αποδέσμευση κατάλληλων πόρων
        perror("shmdt failed");
        return 1;
    }
    sem_close(sem);
    return;
}