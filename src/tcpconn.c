/*
 * tcpconn - TCP Connection Lifecycle Management Tool
 * 
 * Demonstrates proper TCP connection establishment, data transfer with
 * partial read/write handling, interrupted syscall recovery, and clean
 * resource management.
 */

#include "common.h"
#include <sys/select.h>
#include <sys/time.h>

#define BUFFER_SIZE 4096
#define DEFAULT_TIMEOUT 5

struct connection {
    int sockfd;
    struct sockaddr_storage addr;
    socklen_t addrlen;
    int connected;
};

static void usage(const char *progname) {
    fprintf(stderr, "Usage: %s [OPTIONS]\n", progname);
    fprintf(stderr, "Options:\n");
    fprintf(stderr, "  -s, --server PORT    Run as server listening on PORT\n");
    fprintf(stderr, "  -c, --connect HOST:PORT  Connect to HOST:PORT\n");
    fprintf(stderr, "  -m, --message MSG    Send message (client mode)\n");
    fprintf(stderr, "  -t, --timeout SEC    Connection timeout (default: %d)\n", DEFAULT_TIMEOUT);
    fprintf(stderr, "  -h, --help           Show this help\n");
}

static int parse_host_port(const char *str, struct sockaddr_storage *addr, int *addrlen) {
    char *host_str = NULL;
    char *port_str = NULL;
    char *copy = NULL;
    struct addrinfo hints, *res, *rp;
    int ret;
    
    if (str == NULL || addr == NULL || addrlen == NULL) {
        return -1;
    }
    
    copy = xmalloc(strlen(str) + 1);
    strcpy(copy, str);
    
    /* Find colon separator */
    port_str = strchr(copy, ':');
    if (port_str == NULL) {
        free(copy);
        return -1;
    }
    
    *port_str = '\0';
    port_str++;
    host_str = copy;
    
    if (*host_str == '\0' || *port_str == '\0') {
        free(copy);
        return -1;
    }
    
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    
    ret = getaddrinfo(host_str, port_str, &hints, &res);
    free(copy);
    
    if (ret != 0) {
        fprintf(stderr, "getaddrinfo failed: %s\n", gai_strerror(ret));
        return -1;
    }
    
    /* Use first result */
    for (rp = res; rp != NULL; rp = rp->ai_next) {
        memcpy(addr, rp->ai_addr, rp->ai_addrlen);
        *addrlen = rp->ai_addrlen;
        freeaddrinfo(res);
        return 0;
    }
    
    freeaddrinfo(res);
    return -1;
}

static int connect_with_timeout(int sockfd, const struct sockaddr *addr, 
                                socklen_t addrlen, int timeout_sec) {
    fd_set writefds;
    struct timeval timeout;
    int ret;
    int error;
    socklen_t errorlen;
    
    /* Set socket to non-blocking for timeout */
    if (set_socket_nonblocking(sockfd) < 0) {
        return -1;
    }
    
    /* Attempt connection */
    ret = connect(sockfd, addr, addrlen);
    if (ret == 0) {
        /* Connected immediately */
        return 0;
    }
    
    if (errno != EINPROGRESS) {
        return -1;
    }
    
    /* Wait for connection with timeout */
    FD_ZERO(&writefds);
    FD_SET(sockfd, &writefds);
    
    timeout.tv_sec = timeout_sec;
    timeout.tv_usec = 0;
    
    ret = select(sockfd + 1, NULL, &writefds, NULL, &timeout);
    if (ret <= 0) {
        if (ret == 0) {
            errno = ETIMEDOUT;
        }
        return -1;
    }
    
    /* Check if connection succeeded */
    errorlen = sizeof(error);
    if (getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &error, &errorlen) < 0) {
        return -1;
    }
    
    if (error != 0) {
        errno = error;
        return -1;
    }
    
    return 0;
}

static int server_mode(int port) {
    int listenfd = -1;
    int connfd = -1;
    struct sockaddr_in servaddr;
    char buffer[BUFFER_SIZE];
    ssize_t n;
    int ret;
    
    printf("Starting TCP server on port %d\n", port);
    
    /* Create socket */
    listenfd = create_tcp_socket();
    if (listenfd < 0) {
        ERR_EXIT("socket creation failed");
    }
    
    /* Set socket options */
    if (set_socket_reuseaddr(listenfd) < 0) {
        close_socket(&listenfd);
        ERR_EXIT("setsockopt SO_REUSEADDR failed");
    }
    
    /* Bind to address */
    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = INADDR_ANY;
    servaddr.sin_port = htons(port);
    
    ret = bind(listenfd, (struct sockaddr *)&servaddr, sizeof(servaddr));
    if (ret < 0) {
        close_socket(&listenfd);
        ERR_EXIT("bind failed");
    }
    
    /* Listen for connections */
    ret = listen(listenfd, 5);
    if (ret < 0) {
        close_socket(&listenfd);
        ERR_EXIT("listen failed");
    }
    
    printf("Listening for connections...\n");
    
    /* Accept connection */
    connfd = accept(listenfd, NULL, NULL);
    if (connfd < 0) {
        close_socket(&listenfd);
        ERR_EXIT("accept failed");
    }
    
    printf("Connection accepted\n");
    
    /* Receive data with proper partial read handling */
    printf("Receiving data...\n");
    while ((n = safe_read(connfd, buffer, sizeof(buffer) - 1)) > 0) {
        buffer[n] = '\0';
        printf("Received (%zd bytes): %s\n", n, buffer);
        
        /* Echo back */
        if (safe_write(connfd, buffer, n) < 0) {
            fprintf(stderr, "Write failed: %s\n", strerror(errno));
            break;
        }
    }
    
    if (n < 0) {
        fprintf(stderr, "Read error: %s\n", strerror(errno));
    }
    
    printf("Connection closed\n");
    
    /* Clean up resources */
    close_socket(&connfd);
    close_socket(&listenfd);
    
    return EXIT_SUCCESS;
}

static int client_mode(const char *host_port, const char *message, int timeout_sec) {
    int sockfd = -1;
    struct sockaddr_storage addr;
    int addrlen;
    char buffer[BUFFER_SIZE];
    ssize_t n;
    int ret;
    
    printf("Connecting to %s (timeout: %d seconds)\n", host_port, timeout_sec);
    
    /* Parse address */
    if (parse_host_port(host_port, &addr, &addrlen) < 0) {
        fprintf(stderr, "Failed to parse address: %s\n", host_port);
        return EXIT_FAILURE;
    }
    
    /* Create socket */
    sockfd = create_tcp_socket();
    if (sockfd < 0) {
        ERR_EXIT("socket creation failed");
    }
    
    /* Connect with timeout */
    ret = connect_with_timeout(sockfd, (struct sockaddr *)&addr, addrlen, timeout_sec);
    if (ret < 0) {
        close_socket(&sockfd);
        ERR_EXIT("connect failed");
    }
    
    printf("Connected successfully\n");
    
    /* Send message if provided */
    if (message != NULL) {
        size_t msg_len = strlen(message);
        printf("Sending message (%zu bytes)...\n", msg_len);
        
        if (safe_write(sockfd, message, msg_len) < 0) {
            fprintf(stderr, "Write failed: %s\n", strerror(errno));
            close_socket(&sockfd);
            return EXIT_FAILURE;
        }
        
        printf("Message sent\n");
        
        /* Receive response with proper partial read handling */
        printf("Waiting for response...\n");
        n = safe_read(sockfd, buffer, sizeof(buffer) - 1);
        if (n > 0) {
            buffer[n] = '\0';
            printf("Response (%zd bytes): %s\n", n, buffer);
        } else if (n < 0) {
            fprintf(stderr, "Read error: %s\n", strerror(errno));
        } else {
            printf("Connection closed by peer\n");
        }
    }
    
    /* Clean shutdown */
    shutdown(sockfd, SHUT_WR);
    
    /* Clean up resources */
    close_socket(&sockfd);
    
    printf("Connection closed\n");
    
    return EXIT_SUCCESS;
}

int main(int argc, char *argv[]) {
    int server_port = 0;
    const char *connect_addr = NULL;
    const char *message = NULL;
    int timeout_sec = DEFAULT_TIMEOUT;
    int i;
    
    if (argc < 2) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }
    
    /* Parse command line arguments */
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--server") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: -s requires PORT argument\n");
                return EXIT_FAILURE;
            }
            server_port = atoi(argv[++i]);
            if (server_port <= 0) {
                fprintf(stderr, "Error: Invalid port number\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "-c") == 0 || strcmp(argv[i], "--connect") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: -c requires HOST:PORT argument\n");
                return EXIT_FAILURE;
            }
            connect_addr = argv[++i];
        } else if (strcmp(argv[i], "-m") == 0 || strcmp(argv[i], "--message") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: -m requires MESSAGE argument\n");
                return EXIT_FAILURE;
            }
            message = argv[++i];
        } else if (strcmp(argv[i], "-t") == 0 || strcmp(argv[i], "--timeout") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: -t requires SECONDS argument\n");
                return EXIT_FAILURE;
            }
            timeout_sec = atoi(argv[++i]);
            if (timeout_sec <= 0) {
                fprintf(stderr, "Error: Invalid timeout value\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return EXIT_SUCCESS;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }
    
    /* Run in appropriate mode */
    if (server_port > 0) {
        return server_mode(server_port);
    } else if (connect_addr != NULL) {
        return client_mode(connect_addr, message, timeout_sec);
    } else {
        fprintf(stderr, "Error: Must specify either -s or -c\n");
        usage(argv[0]);
        return EXIT_FAILURE;
    }
}
