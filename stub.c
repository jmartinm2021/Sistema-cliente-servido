#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <getopt.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <pthread.h>
#include <semaphore.h>
#include "stub.h"
#include <time.h>
#include <fcntl.h>

struct option long_options[] = {
    {"port", required_argument, NULL, 'p'},
    {"priority", required_argument, NULL, 'y'},
    {"ip", required_argument, NULL, 'i'},
    {"mode", required_argument, NULL, 'm'},
    {"threads", required_argument, NULL, 't'},
    {"ratio", required_argument, NULL, 'r'},
    {NULL, 0, NULL, 0}
};

static int writer_count = 0, reader_count = 0, writer_pass = 0, reader_pass = 0;
static int readers_allowed_by_ratio = 0, readers_waittt = 0, writers_allowed_by_ratio = 0;
static FILE *file = NULL;

sem_t accept_sem;

pthread_mutex_t writer_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t reader_mutex = PTHREAD_MUTEX_INITIALIZER;

pthread_mutex_t writer_counter_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t reader_counter_mutex = PTHREAD_MUTEX_INITIALIZER;

pthread_cond_t readers_wait = PTHREAD_COND_INITIALIZER;
pthread_cond_t writers_wait = PTHREAD_COND_INITIALIZER;


void get_current_time(char* time_string, size_t size) {
    struct timespec ts;

    clock_gettime(CLOCK_REALTIME, &ts);

    long micro = ts.tv_nsec / 1000;

    snprintf(time_string, size, "%ld.%06ld", ts.tv_sec, micro);
}

void init_file() {
    // Create file with value = 0
    if (file == NULL) {
        file = fopen(FILENAME, "r+");

        if (file == NULL) {
            file = fopen(FILENAME, "w+");
            if (file == NULL) {
                printf("Error creating or opening the file\n");
                exit(1);
            }

            int fd = fileno(file);
            pwrite(fd, "0", 1, 0);
            fsync(fd);
        }
    }
}

int read_file() {
    // Get value
    int fd = fileno(file);
    char buffer[BUFFER_SIZE];
    
    ssize_t bytes_read = pread(fd, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        return 0;
    }
    
    buffer[bytes_read] = '\0';
    int value = atoi(buffer);
    
    return value;
}

int write_file() {
    // Get value
    int value = read_file();

    value++;

    char new_value[BUFFER_SIZE];
    int length = snprintf(new_value, sizeof(new_value), "%d", value);
    
    // Write value
    int fd = fileno(file);
    pwrite(fd, new_value, length, 0);
    fsync(fd);
    
    return value;
}

void create_server(int port, int priority, int ratio) {
    sem_init(&accept_sem, 1, MAX_THREADS);

    init_file();

    int tcp_socket;

    // Delete buffering
    setbuf(stdout, NULL);

    struct sockaddr_in servaddr;
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = INADDR_ANY;
    servaddr.sin_port = htons(port);

    // Create TCP socket + IPv4
    tcp_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (tcp_socket < 0) {
        fprintf(stderr, "Socket creation failed\n");
        exit(EXIT_FAILURE);
    }
    DEBUG_PRINTF("Socket successfully created...\n");

    // Reuse host
    int enable = 1;
    if (setsockopt(tcp_socket,SOL_SOCKET,
        SO_REUSEADDR, &enable, sizeof(int)) < 0) {

        fprintf(stderr, "setsockopt failed\n");
        exit(EXIT_FAILURE);
    }

    // Bind
    if (bind(tcp_socket, (struct sockaddr *)&servaddr,
        sizeof(servaddr)) < 0) {
  
        fprintf(stderr, "bind failed\n");
        exit(EXIT_FAILURE);
    }
    DEBUG_PRINTF("Socket successfully binded...\n");

    // Listen
    if (listen(tcp_socket, MAX_BACKLOG) < 0) {
        fprintf(stderr, "listen failed\n");
        exit(EXIT_FAILURE);
    }
    DEBUG_PRINTF("Server listening...\n");

    fflush(stdout);
    
    pthread_t server_threads[MAX_THREADS];
    int thread_index = 0;

    // Accept clients
    while (1) {
        // Max 600 threads
        sem_wait(&accept_sem);

        struct sockaddr_in cliaddr;
        socklen_t cliaddr_len = sizeof(cliaddr);

        int client_sock = accept(tcp_socket,
            (struct sockaddr *)&cliaddr, &cliaddr_len);

        if (client_sock < 0) { 
            fprintf(stderr, "Accept failed"); 
            continue; 
        }

        server_thread_args_t *args = malloc(sizeof(server_thread_args_t));
        args->client_socket = client_sock;
        args->priority = priority;
        args->ratio = ratio;

        // Create threds
        pthread_create(&server_threads[thread_index], NULL,
            client_handler, (void *)args);
        pthread_detach(server_threads[thread_index]);
        thread_index++;
    }
}

void *connect_client_thread(void *arg) {
    client_thread_args_t *args = (client_thread_args_t *)arg;
    
    int tcp_socket;

    // Delete buffering
    setbuf(stdout, NULL);

    struct sockaddr_in servaddr;
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(args->port);
    servaddr.sin_addr.s_addr = inet_addr(args->ip);

    // Create TCP socket + IPv4
    tcp_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (tcp_socket < 0) {
        fprintf(stderr, "Failed to create the socket\n");

        exit(EXIT_FAILURE);
    }

    DEBUG_PRINTF("Socket successfully created...\n");

    // Conect to server
    if (connect(
        tcp_socket,
        (struct sockaddr *)&servaddr,
        sizeof(servaddr)) < 0) {

        fprintf(stderr, "Connection failed");
        exit(EXIT_FAILURE);
    }
    
    DEBUG_PRINTF("connected to the server...\n");

    if (args->mode == WRITE) {
        DEBUG_PRINTF("Soy WRITER, id %d\n", args->id);
    } else {
        DEBUG_PRINTF("Soy READER, id %d\n", args->id);
    }

    send_request_to_server(args->mode, tcp_socket, args->id);
    receive_response_from_server(args->mode, tcp_socket, args-> id);

    close(tcp_socket);
    free(args);

    pthread_exit(NULL);
}

void send_request_to_server(int mode, int socket, int id) {
    struct request req;

    req.id = id;

    if (mode == WRITE) {
        req.action = WRITE;
    } else {
        req.action = READ;
    }

    send(socket, &req, sizeof(req), 0);
}

void receive_response_from_server(int mode, int socket, int id) {
    struct response res;

    int bytes_received;
    
    bytes_received = recv(socket, &res, sizeof(res), 0);

    if (bytes_received <= 0) {
        fprintf(stderr, "Error receiving request or connection closed\n");
        close(socket);
        return;
    }

    // Prints trace
    if (res.action == WRITE) {
        fprintf(stdout, "[Cliente #%d] Escritor, contador=%d, tiempo=%ld ns.\n",
            id, res.counter, res.latency_time);
    } else {
        fprintf(stdout, "[Cliente #%d] Lector, contador=%d, tiempo=%ld ns.\n",
            id, res.counter, res.latency_time);
    }
}

void *client_handler(void *arg) {
    server_thread_args_t *args = (server_thread_args_t *)arg;

    struct response res = receive_request_from_client(args->client_socket,
        args->priority, args->ratio);

    send_response_to_client(args->client_socket, res);

    close(args->client_socket);

    free(args);
    
    // +1 sem
    sem_post(&accept_sem);

    pthread_exit(NULL);
}

struct response receive_request_from_client(int socket, int priority, int ratio) {
    struct request req;
    struct response res;
    struct timespec start, end;
    int bytes_received;

    bytes_received = recv(socket, &req, sizeof(req), 0);

    if (bytes_received <= 0) {
        fprintf(stderr, "Error receiving request or connection closed\n");
        close(socket);
        exit(EXIT_FAILURE);
    }

    char time_string[30];
    double total_ns = 0;

    res.action = req.action;
    res.counter = 0;
    res.latency_time = 0;

    if (priority == WRITE) {
        if (req.action == WRITE) {
            // Writer counter (counting writers WAITING)
            pthread_mutex_lock(&writer_counter_mutex);
            writer_count++;
            pthread_mutex_unlock(&writer_counter_mutex);
            
            // Start chrono
            clock_gettime(CLOCK_MONOTONIC, &start);

            pthread_mutex_lock(&writer_mutex);

            // End chrono
            clock_gettime(CLOCK_MONOTONIC, &end);
            total_ns = (end.tv_sec - start.tv_sec) * 1000000000.0 +
                (end.tv_nsec - start.tv_nsec);
            
            res.counter = write_file();
            res.latency_time = total_ns;

            // Print trace
            get_current_time(time_string, sizeof(time_string));
            printf("[%s][Escritor #%d] modifica contador con valor %d\n",
                time_string, req.id, res.counter);
            
            // Wait [75 - 150ms]
            int delay = (rand() % 75001) + 75000;
            usleep(delay);
            
            pthread_mutex_lock(&writer_counter_mutex);

            writer_count--;
            writer_pass++;

            // Last writer finished -> signal all readers waiting
            if (writer_count == 0) {
                pthread_cond_broadcast(&readers_wait);
            } else if (ratio != -1 && writer_pass % ratio == 0) {
                readers_allowed_by_ratio = 1;
                pthread_cond_broadcast(&readers_wait);
            }
            pthread_mutex_unlock(&writer_counter_mutex);
            pthread_mutex_unlock(&writer_mutex);
            
        } else {
            // Start chrono
            clock_gettime(CLOCK_MONOTONIC, &start);

            pthread_mutex_lock(&reader_mutex);

            // Writers waiting -> readers wait
            while (writer_count > 0 && readers_allowed_by_ratio == 0) {
                pthread_cond_wait(&readers_wait, &reader_mutex);
            }

            if (readers_allowed_by_ratio > 0) {
                readers_allowed_by_ratio = 0;  // Consumir el permiso
            }

            // End chrono
            clock_gettime(CLOCK_MONOTONIC, &end);
            total_ns = (end.tv_sec - start.tv_sec) * 1000000000.0 + 
                (end.tv_nsec - start.tv_nsec);

            // Reader counter (counting readers WORKING)
            reader_count++;

            pthread_mutex_lock(&reader_counter_mutex);
            reader_count++;
            if (reader_count == 1) {
                pthread_mutex_lock(&writer_mutex);  // Tomar writer_mutex
            }
            pthread_mutex_unlock(&reader_counter_mutex);

            pthread_mutex_unlock(&reader_mutex);

            res.counter = read_file();
            res.latency_time = total_ns;

            // Print trace
            get_current_time(time_string, sizeof(time_string));
            printf("[%s][Lector #%d] lee contador con valor %d\n", 
                time_string, req.id, res.counter);

            // Wait [75 - 150ms]
            int delay = (rand() % 75001) + 75000;
            usleep(delay);

            pthread_mutex_lock(&reader_counter_mutex);
            reader_count--;
            // Last reader finished -> signal all writers waiting
            if (reader_count == 0) {
                pthread_mutex_unlock(&writer_mutex);
            }
            pthread_mutex_unlock(&reader_counter_mutex);
        }
    } else {
        if (req.action == WRITE) {
            // Start chrono
            clock_gettime(CLOCK_MONOTONIC, &start);

            pthread_mutex_lock(&writer_mutex);

            // Readers waiting -> writer wait
            while (reader_count > 0 && writers_allowed_by_ratio == 0) {
                pthread_cond_wait(&writers_wait, &writer_mutex);
            }

            if (writers_allowed_by_ratio > 0) {
                writers_allowed_by_ratio = 0;  // Consumir el permiso
            }

            // Writer counter (counting writers WORKING)
            pthread_mutex_lock(&writer_counter_mutex);
            writer_count++;
            pthread_mutex_unlock(&writer_counter_mutex);

            // End chrono
            clock_gettime(CLOCK_MONOTONIC, &end);
            total_ns = (end.tv_sec - start.tv_sec) * 1000000000.0 +
                (end.tv_nsec - start.tv_nsec);

            res.counter = write_file();
            res.latency_time = total_ns;

            // Print trace
            get_current_time(time_string, sizeof(time_string));
            printf("[%s][Escritor #%d] modifica contador con valor %d\n",
                time_string, req.id, res.counter);
            
            // Wait [75 - 150ms]
            int delay = (rand() % 75001) + 75000;
            usleep(delay);
            
            pthread_mutex_lock(&writer_counter_mutex);
            writer_count--;
            if (writer_count == 0) {
                readers_waittt = 0;
                pthread_cond_broadcast(&readers_wait);
            }
            // Wake up all readers (last writer left, critical section free)
            pthread_cond_broadcast(&readers_wait);
            pthread_mutex_unlock(&writer_counter_mutex);

            pthread_mutex_unlock(&writer_mutex);
        } else {
            // Start chrono
            clock_gettime(CLOCK_MONOTONIC, &start);

            // Writer working -> readers wait
            pthread_mutex_lock(&reader_mutex);
            while (writer_count > 0) {
                pthread_cond_wait(&readers_wait, &reader_mutex);
            }
            
            // Reader counter (counting readers WAITING)
            pthread_mutex_lock(&reader_counter_mutex);
            while (readers_waittt == 1) {
                pthread_cond_wait(&readers_wait, &reader_counter_mutex);
            }
    
            reader_count++;
            reader_pass++;

            if(ratio != -1 && reader_pass % ratio == 0) {
                writers_allowed_by_ratio = 1;
                pthread_cond_broadcast(&writers_wait);
                readers_waittt = 1;
            }
            pthread_mutex_unlock(&reader_counter_mutex);

            pthread_mutex_unlock(&reader_mutex);
            // End chrono
            clock_gettime(CLOCK_MONOTONIC, &end);
            total_ns = (end.tv_sec - start.tv_sec) * 1000000000.0 +
                (end.tv_nsec - start.tv_nsec);

            res.counter = read_file();
            res.latency_time = total_ns;

            // Print trace
            get_current_time(time_string, sizeof(time_string));
            printf("[%s][Lector #%d] lee contador con valor %d\n",
                time_string, req.id, res.counter);

            // Wait [75 - 150ms]
            int delay = (rand() % 75001) + 75000;
            usleep(delay);

            pthread_mutex_lock(&reader_counter_mutex);
            reader_count--;
            // Last reader finished -> signal all writers waiting
            if (reader_count == 0) {
                pthread_cond_broadcast(&writers_wait);
            }
            pthread_mutex_unlock(&reader_counter_mutex);
        }
    }
    
    return res;
}

void send_response_to_client(int socket, struct response res) {
    send(socket, &res, sizeof(res), 0);
}