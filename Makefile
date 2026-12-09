all: server client

DEBUG ?= 0

DEBUG_FLAG = 

ifeq ($(DEBUG), 1)
    DEBUG_FLAG = -DDEBUG
endif

stub.o: stub.c
	gcc -Wall -Wvla -Wshadow -lpthread $(DEBUG_FLAG) -c stub.c -o stub.o

server.o: server.c 
	gcc -Wall -Wvla -Wshadow $(DEBUG_FLAG) -c server.c -o server.o

client.o: client.c 
	gcc -Wall -Wvla -Wshadow $(DEBUG_FLAG) -c client.c -o client.o

server: server.o stub.o
	gcc server.o stub.o -o server

client: client.o stub.o
	gcc client.o stub.o -o client

clean:
	rm -rf *.o client server
	