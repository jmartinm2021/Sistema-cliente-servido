#ifndef STUB_H
#define STUB_H

#include <getopt.h>

#ifdef DEBUG
    #define DEBUG_PRINTF(...) printf("DEBUG: "__VA_ARGS__)
#else
    #define DEBUG_PRINTF(...)
#endif

#define MAX_THREADS 600
#define MESSAGE_SIZE 128
#define MAX_BACKLOG 2024
#define FILENAME "server_output.txt"
#define BUFFER_SIZE 32

extern struct option long_options[];

typedef struct {
    char *ip;
    int port;
    int mode;
    int id;
} client_thread_args_t;

typedef struct {
    int client_socket;
    int priority;
    int ratio;
} server_thread_args_t;

enum operations {
    WRITE = 0,
    READ
};

struct request {
    enum operations action;
    unsigned int id;
};

struct response {
    enum operations action;
    unsigned int counter;
    long latency_time;
};

void create_server(int port, int priority, int ratio);

void init_file();

int read_file();

int write_file();

void *connect_client_thread(void *arg);

void send_request_to_server(int mode, int socket, int id);

void receive_response_from_server(int mode, int socket, int id);

void *client_handler(void *arg);

struct response receive_request_from_client(int socket, int priority, int ratio);

void send_response_to_client(int socket, struct response res);

#endif  // STUB_H