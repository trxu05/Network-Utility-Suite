#include "common.h"
#include <sys/ioctl.h>

/* Robust read that handles EINTR and partial reads */
ssize_t safe_read(int fd, void *buf, size_t count) {
    ssize_t total_read = 0;
    ssize_t n;
    
    while (total_read < (ssize_t)count) {
        n = read(fd, (char *)buf + total_read, count - total_read);
        
        if (n < 0) {
            if (errno == EINTR) {
                /* Interrupted by signal, retry */
                continue;
            }
            /* Other error */
            return -1;
        }
        
        if (n == 0) {
            /* EOF */
            break;
        }
        
        total_read += n;
    }
    
    return total_read;
}

/* Robust write that handles EINTR and partial writes */
ssize_t safe_write(int fd, const void *buf, size_t count) {
    ssize_t total_written = 0;
    ssize_t n;
    
    while (total_written < (ssize_t)count) {
        n = write(fd, (char *)buf + total_written, count - total_written);
        
        if (n < 0) {
            if (errno == EINTR) {
                /* Interrupted by signal, retry */
                continue;
            }
            /* Other error */
            return -1;
        }
        
        if (n == 0) {
            /* Shouldn't happen, but handle gracefully */
            break;
        }
        
        total_written += n;
    }
    
    return total_written;
}

/* Memory allocation with error checking */
void *xmalloc(size_t size) {
    void *ptr = malloc(size);
    if (ptr == NULL && size > 0) {
        ERR_EXIT("malloc failed");
    }
    return ptr;
}

void *xcalloc(size_t nmemb, size_t size) {
    void *ptr = calloc(nmemb, size);
    if (ptr == NULL && nmemb > 0 && size > 0) {
        ERR_EXIT("calloc failed");
    }
    return ptr;
}

void *xrealloc(void *ptr, size_t size) {
    void *new_ptr = realloc(ptr, size);
    if (new_ptr == NULL && size > 0) {
        ERR_EXIT("realloc failed");
    }
    return new_ptr;
}

/* Create a TCP socket with error handling */
int create_tcp_socket(void) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        ERR_RETURN("socket creation failed", -1);
    }
    return sockfd;
}

/* Set socket to non-blocking mode */
int set_socket_nonblocking(int sockfd) {
    int flags = fcntl(sockfd, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    if (fcntl(sockfd, F_SETFL, flags | O_NONBLOCK) < 0) {
        return -1;
    }
    return 0;
}

/* Enable SO_REUSEADDR socket option */
int set_socket_reuseaddr(int sockfd) {
    int opt = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        return -1;
    }
    return 0;
}

/* Close socket and set pointer to -1 */
void close_socket(int *sockfd) {
    if (sockfd != NULL && *sockfd >= 0) {
        close(*sockfd);
        *sockfd = -1;
    }
}

/* Convert sockaddr to string representation */
const char *inet_addr_str(const struct sockaddr *sa, char *buf, size_t len) {
    if (sa == NULL || buf == NULL || len == 0) {
        return NULL;
    }
    
    switch (sa->sa_family) {
        case AF_INET: {
            struct sockaddr_in *sin = (struct sockaddr_in *)sa;
            if (inet_ntop(AF_INET, &sin->sin_addr, buf, len) == NULL) {
                return NULL;
            }
            return buf;
        }
        case AF_INET6: {
            struct sockaddr_in6 *sin6 = (struct sockaddr_in6 *)sa;
            if (inet_ntop(AF_INET6, &sin6->sin6_addr, buf, len) == NULL) {
                return NULL;
            }
            return buf;
        }
        default:
            snprintf(buf, len, "unknown family %d", sa->sa_family);
            return buf;
    }
}

/* Parse address string into sockaddr_storage */
int parse_address(const char *addr_str, struct sockaddr_storage *addr, int *addrlen) {
    struct addrinfo hints, *res;
    int ret;
    
    if (addr_str == NULL || addr == NULL || addrlen == NULL) {
        return -1;
    }
    
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_NUMERICHOST | AI_NUMERICSERV;
    
    ret = getaddrinfo(addr_str, NULL, &hints, &res);
    if (ret != 0) {
        return -1;
    }
    
    if (res == NULL) {
        return -1;
    }
    
    memcpy(addr, res->ai_addr, res->ai_addrlen);
    *addrlen = res->ai_addrlen;
    
    freeaddrinfo(res);
    return 0;
}
