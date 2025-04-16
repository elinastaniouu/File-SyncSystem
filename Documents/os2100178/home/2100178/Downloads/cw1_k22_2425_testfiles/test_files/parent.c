#include "parent.h"
#define SHM_SIZE 100

char* choose_random_line(const char *filename) {//συνάρτηση υπεύθυνη για την επιλογή τυχαίας γραμμής
//απο το αρχείο κειμένου που δίνεται ως όρισμα στην main
    FILE *f;
    size_t lineno = 0;
    size_t selectlen;
    char selected[256]; 
    char current[256];
    selected[0] = '\0'; 

    f = fopen(filename, "r"); 
    while (fgets(current, sizeof(current), f)) {
        if (drand48() < 1.0 / ++lineno) {
            strcpy(selected, current);
        }
    }
    fclose(f);
    selectlen = strlen(selected);
    if (selectlen > 0 && selected[selectlen-1] == '\n') {
        selected[selectlen-1] = '\0';
    }
    return strdup(selected);
}


void P(char* file_name, char* book, int M, int shmid){ //συνάρτηση που αναπαριστά την διεργασία γονέα- Ρ
    FILE *file;
    char line[64];
    char sem_name[NAME_SIZE] = "/semaphore";
    char index[5];//array απο char που θα χρειαστεί στο formatting των ονομάτων των σεμαφόρων
    char* s = "S";
    char* step= NULL ;
    char* process = NULL;
    char* command = NULL;
    char* word = NULL;
    char* filename = file_name;
    int count; 
    int processes = 1;// ενεργές διεργασίες παιδιά
    int sem_count  = 1;
    
    Entry **entries = (Entry **)malloc(M* sizeof(Entry *)); //αρχικοποίηση δομής στην οποία θα αποθηκεύονται μεταδεδομένα για τις διεργασίες παιδιά, με αριθμό που παίρνουμε ως όρισμα 
    //στην συνάρτηση main 
   
    sem_t** sem = (sem_t**)malloc(M* sizeof(sem_t*)); //αρχικοποίηση array σεμαφόρων
    pid_t parent_id = getpid();
    
    if (sprintf(index, "%d", processes) < 0 ){//χαρακτήρας που θα ρποστείθεται στο τέλος των ονομάτων των σεμαφόρων
        printf("ERROR\n");
        return;
    }
    
    strncat(sem_name, index, 5);
    printf("SEM NAME %s\n", sem_name);
    sem[0] = sem_open( sem_name, O_CREAT | O_EXCL, 0644, 1); //αρχικοποίηση του πρώτου σεμαφόρου (του γονέα) και πρόσθεση του στο array σεμαφόρων  
    if (sem[0] ==  SEM_FAILED){
        perror("sem_init failed");
        //exit(1);
    }
    
    char* shm_ptr = (char *)shmat(shmid, NULL, 0);//attach στο memory segment που δημιουργήθηκε στην main
    if (shm_ptr == (char *)-1) {
        perror("shmat failed");
        return 1;
    }

    file = fopen(filename, "r");
    
    if (file == NULL) {
        printf("Error opening file %s\n", filename);
        return 1;  
    }
    

    while (fgets(line, sizeof(line), file) != NULL) //για κάθε γραμμή του αρχείου εντολών
    {
       
        word = strtok(line, " ");   // χώριζει την γραμμή ανάλογα με spaces, ώστε να πάρουμε κάθε λέξη
        count = 0;
    
        while (word != NULL) {
            if (count == 0){//ανάλογα με τον αριθμό της επανάληψης η λέξη που παίρνουμε αποθηκεύεται στη αντίστοιχη μεταβλητή
                step = word;
                printf("STEP : %s\n", step);
            }
            if (count == 1){
                process = word;
                printf("PROCESS : %s\n", process);
            }
            if (count == 2){ 
                command = word;
                printf("COMMAND: %s\n", command);
            }
            if (strcmp(word, "T") == 0 && processes > 1){//Αν η εντολή είναι να τερματίσουμε μια διεργασία παιδί
                for (int i =0; i < processes - 1; i++){//ψάχνουμε την διεργασία που πρέπει να τερματίσει στον πίνακα που περιέχει μεταδεδομένα διεργασιών παιδιών
                    if( strcmp(entries[i]->name, process) == 0){//βρίσκουμε το όνομα της και κάνουμε unlink τον σεμαφόρο της
                        if (sem_unlink(entries[i]->sem) == -1) {
                            perror ("sem_unlink");
                        }
                        printf("Parent sending SIGTERM to child (PID: %d)\n", entries[i]->id);//τερματίζουμε την διεργασία παιδί
                        kill(entries[i]->id, SIGTERM);
                        waitpid(entries[i]->id, NULL, 0);  // Wait for the specific child process
                        for (int j = i; j< processes - 1; j++){//προσαρμόζουμε τον πίνακα με τα μεταδεδομένα των διεργασιών παιδιών
                            entries[j] = entries[j+1];
                            entries[j+1] = NULL;
                        }
                        processes--;
                        break;
                    } 
                }
            }

            if (strcmp(word, "S") == 0 && processes - 1< M){
                sem_count++;
                processes++;
                char* l = choose_random_line(book);//εφόσον πρέπει να εκκινήσουμε μια καινούργια διεργασία , στέλνουμε και μια γραμμή σε μια απο τις ενεργές
                sem_wait(sem[0]);//επειδή ο γονέας έχει πρόσβαση-βάζει κάτι στην κοινή μνήμη , κατεβάζουμε τον σημαφόρο του για μπλοκάρουν τα παιδιά που πάνε να διαβάσουν
                strncpy(shm_ptr, l, SHM_SIZE);
                sem_post(sem[0]);
                
                printf("Line read from file: %s", l);
                printf("\n");


                snprintf(sem_name, NAME_SIZE, "%s%d", SEM_NAME, sem_count);//δημιουργούμε το όνομα του σεμαφόρου
                sem[processes - 1] = sem_open( sem_name, O_CREAT | O_EXCL, 0644, 0); //τον εισάγουμε στο array με τους ενεργούς σημαφόρους
                if (sem[processes - 1] ==  SEM_FAILED){//
                    printf("CREATION OF %d SEMAPHORE FAILED.\n", sem[processes -1]);
                }

                pid_t pid = fork();

                if (pid == -1) {
                    perror("Fork failed");
                    return 1;
                }
                Entry * new_entry;
                if (pid == 0) { 
                   child(sem_name, shmid);//αν το fork πετύχει καλούμε την συνάρτηση παιδί αρμόδια για τις ενέργειες του παιδιού
                } else {
                    Entry * new_entry = malloc(sizeof(Entry)); //εισάγουμε τα μεταδεδομένα της διεργασίας παιδί στον ανάλογο πίνακα
                    new_entry->name = malloc(NAME_SIZE*sizeof(char)); 
                    new_entry->sem = malloc(NAME_SIZE*sizeof(char)); 
                    strcpy(new_entry->name,process);
                    strcpy(new_entry->sem,sem_name);
                    new_entry->id = pid;
                    new_entry->s = sem[processes - 1];
                    entries[processes - 2] = new_entry;

                    for (int i =0; i < processes - 1; i++){
                        printf("PROCESS NAME: %s ,SEM NAME : %s PROCESS ID: %d\n", entries[i]->name, entries[i]->sem, entries[i]->id);
                    }
                    int size = processes - 1;  
                    srand(time(NULL)); // επιλέγουμε τυχαία μια απο τις διεργασίες παιδιά και ανεβάζουμε τον σεμαφόρο της , έτσι ώστε εκείνη να καταφέρει να ξεμπλοκαριστεί

                    
                    int random_index = rand() % size;
                    sem_post(entries[random_index]->s); 
                }

                if (getpid() != parent_id) {//φροντίζουμε το παιδί να μην συνεχίσει να εκτελεί τον κώδικα του γονέα
                    break;
                }
            }
            count++;
            
            word = strtok(NULL, " \n");  // προχωράμε στην επόμενη λέξη της γραμμής
        }
         if (getpid() != parent_id) {//φροντίζουμε το παιδί να μην συνεχίσει να εκτελεί τον κώδικα του γονέα
                    break;
        }
    }

    for (int i =0; i < processes - 1; i++){//εαν τυχόν έχουν παραμείνει ζωντανές διεργασίες παιδιά τις τερματίζουμε ομαλά
        kill(entries[i]->id, SIGTERM);
        waitpid(entries[i]->id, NULL, 0);
        sem_unlink(entries[i]->sem);//επίσης κάνουμε unlink τους αντίστοιχους σημαφόρους
    }
    
    if (getpid() == parent_id){//κατάλληλες αποδεσμεύσεις μνήμης
        if (shmdt(shm_ptr) == -1) {
            perror("shmdt failed");
            return 1;
        }
        for (int i = 0; i < M; i++){
            free(entries[i]);
        }
        free(entries);
        free(sem);
        sem_unlink("/semaphore1");
    }
    fclose(file);
        
}



