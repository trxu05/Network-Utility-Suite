#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <signal.h>
#include <fcntl.h>

/* Error handling utilities */
#define ERR_EXIT(msg) do { \
    fprintf(stderr, "%s: %s (errno: %d)\n", msg, strerror(errno), errno); \
    exit(EXIT_FAILURE); \
} while(0)

#define ERR_RETURN(msg, ret) do { \
    fprintf(stderr, "%s: %s (errno: %d)\n", msg, strerror(errno), errno); \
    return ret; \
} while(0)

/* Robust I/O functions that handle EINTR and partial reads/writes */
ssize_t safe_read(int fd, void *buf, size_t count);
ssize_t safe_write(int fd, const void *buf, size_t count);

/* Memory management */
void *xmalloc(size_t size);
void *xcalloc(size_t nmemb, size_t size);
void *xrealloc(void *ptr, size_t size);

/* Socket utilities */
int create_tcp_socket(void);
int set_socket_nonblocking(int sockfd);
int set_socket_reuseaddr(int sockfd);
void close_socket(int *sockfd);

/* Address utilities */
const char *inet_addr_str(const struct sockaddr *sa, char *buf, size_t len);
int parse_address(const char *addr_str, struct sockaddr_storage *addr, int *addrlen);

#endif /* COMMON_H */
