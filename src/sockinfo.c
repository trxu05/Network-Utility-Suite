/*
 * sockinfo - Socket and Connection State Inspector
 * 
 * Inspects runtime socket state and active connections using /proc/net
 * and socket file descriptors.
 */

#include "common.h"
#include <dirent.h>
#include <limits.h>

#define PROC_NET_TCP "/proc/net/tcp"
#define PROC_NET_UDP "/proc/net/udp"
#define PROC_NET_TCP6 "/proc/net/tcp6"
#define PROC_NET_UDP6 "/proc/net/udp6"

struct socket_entry {
    int local_port;
    int remote_port;
    char local_addr[INET6_ADDRSTRLEN];
    char remote_addr[INET6_ADDRSTRLEN];
    char state[16];
    int inode;
};

static const char *tcp_state_str(int state) {
    switch (state) {
        case 1: return "ESTABLISHED";
        case 2: return "SYN_SENT";
        case 3: return "SYN_RECV";
        case 4: return "FIN_WAIT1";
        case 5: return "FIN_WAIT2";
        case 6: return "TIME_WAIT";
        case 7: return "CLOSE";
        case 8: return "CLOSE_WAIT";
        case 9: return "LAST_ACK";
        case 10: return "LISTEN";
        case 11: return "CLOSING";
        default: return "UNKNOWN";
    }
}

static int parse_hex_ip_port(const char *str, char *ip_buf, size_t ip_len, int *port) {
    unsigned int addr_hex;
    unsigned int port_val;
    
    /* /proc/net/tcp format: AABBCCDD:PORT where AABBCCDD is IPv4 in hex (network byte order) */
    if (sscanf(str, "%08X:%04X", &addr_hex, &port_val) != 2) {
        return -1;
    }
    
    /* Convert from network byte order to dotted decimal */
    snprintf(ip_buf, ip_len, "%u.%u.%u.%u", 
             (addr_hex >> 0) & 0xFF,
             (addr_hex >> 8) & 0xFF,
             (addr_hex >> 16) & 0xFF,
             (addr_hex >> 24) & 0xFF);
    
    *port = (int)port_val;
    return 0;
}

static int parse_tcp_line(const char *line, struct socket_entry *entry) {
    char local[64], remote[64];
    int state, inode;
    int ret;
    
    ret = sscanf(line, "%*d: %63s %63s %x %*x:%*x %*x:%*x %*x %d",
                 local, remote, &state, &inode);
    
    if (ret < 4) {
        return -1;
    }
    
    if (parse_hex_ip_port(local, entry->local_addr, sizeof(entry->local_addr), 
                          &entry->local_port) < 0) {
        return -1;
    }
    
    if (parse_hex_ip_port(remote, entry->remote_addr, sizeof(entry->remote_addr), 
                          &entry->remote_port) < 0) {
        return -1;
    }
    
    strncpy(entry->state, tcp_state_str(state), sizeof(entry->state) - 1);
    entry->state[sizeof(entry->state) - 1] = '\0';
    entry->inode = inode;
    
    return 0;
}

static void print_socket_entry(const struct socket_entry *entry) {
    printf("  Local:  %s:%d\n", entry->local_addr, entry->local_port);
    printf("  Remote: %s:%d\n", entry->remote_addr, entry->remote_port);
    printf("  State:  %s\n", entry->state);
    printf("  Inode:  %d\n", entry->inode);
    printf("\n");
}

static int read_proc_net(const char *path, const char *title) {
    FILE *fp;
    char *line = NULL;
    size_t len = 0;
    ssize_t nread;
    struct socket_entry entry;
    int count = 0;
    
    fp = fopen(path, "r");
    if (fp == NULL) {
        fprintf(stderr, "Warning: Could not open %s: %s\n", path, strerror(errno));
        return 0;
    }
    
    printf("%s\n", title);
    printf("%s\n", strrchr(title, ' ') ? strrchr(title, ' ') + 1 : title);
    for (int i = 0; i < 50; i++) printf("=");
    printf("\n\n");
    
    /* Skip header line */
    if (getline(&line, &len, fp) == -1) {
        fclose(fp);
        free(line);
        return 0;
    }
    
    while ((nread = getline(&line, &len, fp)) != -1) {
        if (parse_tcp_line(line, &entry) == 0) {
            print_socket_entry(&entry);
            count++;
        }
    }
    
    free(line);
    fclose(fp);
    
    return count;
}

static void inspect_socket_fd(int sockfd) {
    struct sockaddr_storage addr;
    socklen_t addrlen;
    char addr_buf[INET6_ADDRSTRLEN];
    int port;
    int optval;
    socklen_t optlen;
    
    printf("Socket File Descriptor Inspection (fd=%d)\n", sockfd);
    printf("==========================================\n\n");
    
    /* Get local address */
    addrlen = sizeof(addr);
    if (getsockname(sockfd, (struct sockaddr *)&addr, &addrlen) == 0) {
        const char *addr_str = inet_addr_str((struct sockaddr *)&addr, addr_buf, sizeof(addr_buf));
        if (addr.ss_family == AF_INET) {
            port = ntohs(((struct sockaddr_in *)&addr)->sin_port);
        } else if (addr.ss_family == AF_INET6) {
            port = ntohs(((struct sockaddr_in6 *)&addr)->sin6_port);
        } else {
            port = 0;
        }
        printf("Local Address: %s:%d\n", addr_str ? addr_str : "unknown", port);
    }
    
    /* Get remote address (if connected) */
    addrlen = sizeof(addr);
    if (getpeername(sockfd, (struct sockaddr *)&addr, &addrlen) == 0) {
        const char *addr_str = inet_addr_str((struct sockaddr *)&addr, addr_buf, sizeof(addr_buf));
        if (addr.ss_family == AF_INET) {
            port = ntohs(((struct sockaddr_in *)&addr)->sin_port);
        } else if (addr.ss_family == AF_INET6) {
            port = ntohs(((struct sockaddr_in6 *)&addr)->sin6_port);
        } else {
            port = 0;
        }
        printf("Remote Address: %s:%d\n", addr_str ? addr_str : "unknown", port);
    }
    
    /* Get socket options */
    optlen = sizeof(optval);
    if (getsockopt(sockfd, SOL_SOCKET, SO_TYPE, &optval, &optlen) == 0) {
        printf("Socket Type: %s\n", optval == SOCK_STREAM ? "SOCK_STREAM" : 
                                     optval == SOCK_DGRAM ? "SOCK_DGRAM" : "UNKNOWN");
    }
    
    optlen = sizeof(optval);
    if (getsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &optval, &optlen) == 0) {
        printf("SO_REUSEADDR: %s\n", optval ? "enabled" : "disabled");
    }
    
    printf("\n");
}

int main(int argc, char *argv[]) {
    int count;
    
    printf("Socket and Connection State Inspector\n");
    printf("=====================================\n\n");
    
    /* Read TCP connections from /proc/net/tcp */
    count = read_proc_net(PROC_NET_TCP, "Active TCP Connections (IPv4)");
    printf("Total IPv4 TCP connections: %d\n\n", count);
    
    /* If a socket file descriptor is provided, inspect it */
    if (argc > 1) {
        int sockfd = atoi(argv[1]);
        if (sockfd > 0) {
            inspect_socket_fd(sockfd);
        }
    }
    
    return EXIT_SUCCESS;
}
