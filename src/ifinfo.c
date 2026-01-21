/*
 * ifinfo - Network Interface Information Utility
 * 
 * Inspects and displays network interface configuration and state
 * using POSIX getifaddrs() API.
 */

#include "common.h"
#include <ifaddrs.h>
#include <sys/ioctl.h>
#include <net/if.h>
#ifdef __linux__
#include <linux/if_link.h>
#else
/* macOS/BSD compatibility - define flags if not available */
#ifndef IFF_UP
#define IFF_UP 0x1
#define IFF_RUNNING 0x40
#define IFF_LOOPBACK 0x8
#define IFF_BROADCAST 0x2
#define IFF_POINTOPOINT 0x10
#define IFF_MULTICAST 0x800
#endif
#endif

struct iface_info {
    char name[IF_NAMESIZE];
    int flags;
    struct sockaddr *addr;
    struct sockaddr *netmask;
    struct sockaddr *broadcast;
    struct iface_info *next;
};

static void print_interface_info(struct ifaddrs *ifa) {
    char addr_buf[INET6_ADDRSTRLEN];
    char netmask_buf[INET6_ADDRSTRLEN];
    char broadcast_buf[INET6_ADDRSTRLEN];
    
    printf("Interface: %s\n", ifa->ifa_name);
    printf("  Flags: 0x%x", ifa->ifa_flags);
    
    if (ifa->ifa_flags & IFF_UP) printf(" UP");
    if (ifa->ifa_flags & IFF_RUNNING) printf(" RUNNING");
    if (ifa->ifa_flags & IFF_LOOPBACK) printf(" LOOPBACK");
    if (ifa->ifa_flags & IFF_BROADCAST) printf(" BROADCAST");
    if (ifa->ifa_flags & IFF_POINTOPOINT) printf(" POINTOPOINT");
    if (ifa->ifa_flags & IFF_MULTICAST) printf(" MULTICAST");
    printf("\n");
    
    if (ifa->ifa_addr != NULL) {
        const char *addr_str = inet_addr_str(ifa->ifa_addr, addr_buf, sizeof(addr_buf));
        if (addr_str != NULL) {
            printf("  Address: %s\n", addr_str);
        }
    }
    
    if (ifa->ifa_netmask != NULL) {
        const char *netmask_str = inet_addr_str(ifa->ifa_netmask, netmask_buf, sizeof(netmask_buf));
        if (netmask_str != NULL) {
            printf("  Netmask: %s\n", netmask_str);
        }
    }
    
    if (ifa->ifa_broadaddr != NULL) {
        const char *broadcast_str = inet_addr_str(ifa->ifa_broadaddr, broadcast_buf, sizeof(broadcast_buf));
        if (broadcast_str != NULL) {
            printf("  Broadcast: %s\n", broadcast_str);
        }
    }
    
#ifdef __linux__
    if (ifa->ifa_data != NULL) {
        struct rtnl_link_stats *stats = (struct rtnl_link_stats *)ifa->ifa_data;
        printf("  Statistics:\n");
        printf("    RX packets: %lu\n", stats->rx_packets);
        printf("    TX packets: %lu\n", stats->tx_packets);
        printf("    RX bytes: %lu\n", stats->rx_bytes);
        printf("    TX bytes: %lu\n", stats->tx_bytes);
        printf("    RX errors: %lu\n", stats->rx_errors);
        printf("    TX errors: %lu\n", stats->tx_errors);
    }
#endif
    
    printf("\n");
}

int main(int argc, char *argv[]) {
    struct ifaddrs *ifaddrs_list = NULL;
    struct ifaddrs *ifa = NULL;
    int ret;
    const char *filter_name = NULL;
    
    if (argc > 1) {
        filter_name = argv[1];
    }
    
    /* Get list of network interfaces using POSIX getifaddrs() */
    ret = getifaddrs(&ifaddrs_list);
    if (ret < 0) {
        ERR_EXIT("getifaddrs failed");
    }
    
    printf("Network Interface Information\n");
    printf("============================\n\n");
    
    /* Iterate through interfaces */
    for (ifa = ifaddrs_list; ifa != NULL; ifa = ifa->ifa_next) {
        /* Filter by interface name if specified */
        if (filter_name != NULL && strcmp(ifa->ifa_name, filter_name) != 0) {
            continue;
        }
        
        print_interface_info(ifa);
    }
    
    /* Clean up resources */
    freeifaddrs(ifaddrs_list);
    
    return EXIT_SUCCESS;
}
