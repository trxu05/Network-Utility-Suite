# Low-Level Network Utility Suite

A collection of low-level networking utilities written in C using POSIX APIs for inspecting network interfaces, sockets, and managing TCP connection lifecycles on Linux systems.

## Features

This suite demonstrates:
- **POSIX API usage**: Direct use of `socket()`, `getifaddrs()`, `/proc/net` interfaces
- **Robust I/O handling**: Proper handling of partial reads/writes and interrupted syscalls (EINTR)
- **Resource management**: Explicit memory and socket lifecycle management
- **Error propagation**: Comprehensive error handling and reporting
- **Connection state inspection**: Runtime socket and connection state analysis

## Utilities

### `ifinfo` - Network Interface Inspector

Inspects and displays network interface configuration and statistics using POSIX `getifaddrs()` API.

**Usage:**
```bash
./bin/ifinfo              # List all interfaces
./bin/ifinfo eth0         # Show specific interface
```

**Features:**
- Displays interface flags (UP, RUNNING, BROADCAST, etc.)
- Shows IP addresses, netmasks, and broadcast addresses
- Displays interface statistics (packets, bytes, errors)

### `sockinfo` - Socket and Connection State Inspector

Inspects runtime socket state and active TCP connections by parsing `/proc/net/tcp`.

**Usage:**
```bash
./bin/sockinfo            # List all active TCP connections
./bin/sockinfo 3          # Inspect specific socket file descriptor
```

**Features:**
- Parses `/proc/net/tcp` to show active connections
- Displays local/remote addresses and ports
- Shows TCP connection states (ESTABLISHED, LISTEN, TIME_WAIT, etc.)
- Can inspect individual socket file descriptors

### `tcpconn` - TCP Connection Lifecycle Manager

Demonstrates proper TCP connection establishment, data transfer with partial read/write handling, and clean resource management.

**Usage:**
```bash
# Server mode
./bin/tcpconn -s 8080

# Client mode
./bin/tcpconn -c localhost:8080 -m "Hello, Server!"
./bin/tcpconn -c 192.168.1.100:8080 -m "Test message" -t 10
```

**Features:**
- Server mode: Listens for connections and echoes data back
- Client mode: Connects to remote host with configurable timeout
- Handles partial reads/writes correctly
- Recovers from interrupted syscalls (EINTR)
- Proper connection shutdown and resource cleanup

## Building

```bash
make
```

This will create three executables in the `bin/` directory:
- `bin/ifinfo`
- `bin/sockinfo`
- `bin/tcpconn`

## Technical Highlights

### Robust I/O Handling

The `safe_read()` and `safe_write()` functions in `common.c` demonstrate proper handling of:
- **Partial reads/writes**: Loops until all data is transferred
- **Interrupted syscalls**: Automatically retries on `EINTR`
- **Error propagation**: Returns appropriate error codes

### Memory Management

All memory allocations use wrapper functions (`xmalloc`, `xcalloc`, `xrealloc`) that:
- Check for allocation failures
- Provide consistent error handling
- Ensure predictable behavior on out-of-memory conditions

### Resource Cleanup

Socket file descriptors are managed with:
- Explicit `close_socket()` wrapper that nullifies file descriptors
- Proper shutdown sequences (SHUT_WR before close)
- Error handling that ensures cleanup even on failure paths

### POSIX Compliance

The code uses standard POSIX APIs:
- `getifaddrs()` for interface enumeration
- `/proc/net` filesystem for connection state
- Standard socket APIs (`socket`, `bind`, `listen`, `accept`, `connect`)
- `select()` for timeout handling

## Requirements

- **Primary target**: Linux system (uses `/proc/net` and Linux-specific features)
- GCC compiler with C11 support
- POSIX-compliant system
- The code includes compatibility defines for macOS/BSD, but full functionality requires Linux

## License

This is a demonstration project showcasing low-level systems programming skills.
