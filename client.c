#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <signal.h>
#include <pthread.h>
#include <getopt.h>
#include "stub.h"

int port, id, mode, num_threads;
char* ip;

int main(int argc, char *argv[]){
    if (argc != 9) {
        fprintf(stderr, "usage: ./client --ip [IP] --port [PORT] --mode [writer/reader] --threads [NUM_THREADS]\n");
        exit(EXIT_FAILURE);
    }

    // Check options
    char opt;
    while (1) {
        opt = getopt_long(argc, argv, "p:i:m:t:", long_options, NULL);
		if (opt == -1) break;

        switch(opt) {
            case 'p':
                port = atoi(optarg);
                break;

            case 'i':
                ip = optarg;
                break;

            case 'm':
                char* mode_char = optarg;

                if ((strcasecmp(mode_char, "writer") != 0) && (strcasecmp(mode_char, "reader") != 0)) {
                    fprintf(stderr, "ERROR: %s is not a valid mode (writer/reader)\n", mode_char);
                    exit(EXIT_FAILURE);
                } else {
                    if (strcasecmp(mode_char, "writer") == 0) {
                        mode = 0;
                    } else {
                        mode = 1;
                    }
                }
                break;
            
            case 't':
                num_threads = atoi(optarg);
                break;

            default:
                fprintf(stderr, "usage: ./client --ip [IP] --port [PORT] --mode [writer/reader] --threads [NUM_THREADS]\n");
                exit(EXIT_FAILURE);
                break;
        }
    }

    // Create client threads
    pthread_t *client_threads = malloc(sizeof(pthread_t) * num_threads);

    for (int i = 0; i < num_threads; i++) {
        client_thread_args_t *args = malloc(sizeof(client_thread_args_t));

        args->port = port;
        args->ip = ip;
        args->mode = mode;
        args->id = i + 1;

        if (pthread_create(&client_threads[i], NULL, connect_client_thread, (void *)args) != 0) {
            fprintf(stderr, "Could not create the thread");
            exit(EXIT_FAILURE);
        }
    }

    // Wait for all threads to end
    for (int i = 0; i < num_threads; i++) {
        pthread_join(client_threads[i], NULL);
    }

    free(client_threads);
}