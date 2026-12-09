#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <signal.h>
#include <getopt.h>
#include "stub.h"

int port, priority;
int ratio = -1;
char* ip;

int main(int argc, char *argv[]){
    if (argc < 5) {
        fprintf(stderr, "usage: ./server --port [PORT] --priority [writer/reader] --ratio [RATIO]\n");
        exit(EXIT_FAILURE);
    }

    // Check options
    char opt;
    while (1) {
        opt = getopt_long(argc, argv, "p:y:r", long_options, NULL);
		if (opt == -1) break;

        switch(opt) {
            case 'p':
                port = atoi(optarg);
                break;

            case 'y':
                char* priority_char = optarg;

                if ((strcasecmp(priority_char, "writer") != 0) && (strcasecmp(priority_char, "reader") != 0)) {
                    fprintf(stderr, "ERROR: %s is not a valid priority (writer/reader)\n", priority_char);
                    exit(EXIT_FAILURE);
                } else {
                    if (strcasecmp(priority_char, "writer") == 0) {
                        priority = 0;
                    } else {
                        priority = 1;
                    }
                }

                break;
            
            case 'r':
                ratio = atoi(optarg);
                break;

            default:
                fprintf(stderr, "usage: ./server --port [PORT] --priority [writer/reader]\n");
                exit(EXIT_FAILURE);
                break;
        }
    }

    create_server(port, priority, ratio);
}