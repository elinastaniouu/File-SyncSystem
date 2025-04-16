#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv){
    printf("=====I AM WORKER.=====\n");
    printf("Source is: %s \n", argv[1]);
    printf("Target is: %s \n", argv[2]);
    return 0;
}