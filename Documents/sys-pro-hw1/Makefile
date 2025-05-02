fss_console: fss_console.o
	gcc -o fss_console fss_console.o

worker: worker.o
	gcc -o worker worker.o

fss_manager: fss_manager.o | worker
	gcc -o fss_manager fss_manager.o

fss_console.o: fss_console.c 
	gcc -Wall -std=c11 -Wextra -pedantic -O2 -c fss_console.c

fss_manager.o: fss_manager.c 
	gcc -Wall -std=c11 -Wextra -pedantic -O2 -c fss_manager.c

worker.o: worker.c 
	gcc -Wall -std=c11 -Wextra -pedantic -O2 -c worker.c

clean:
	rm -f *.o fss_manager fss_console worker