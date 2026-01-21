CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -O2 -g
LDFLAGS = 

# Source files
IFINFO_SRC = src/ifinfo.c src/common.c
SOCKINFO_SRC = src/sockinfo.c src/common.c
TCPCONN_SRC = src/tcpconn.c src/common.c

# Object files
IFINFO_OBJ = $(IFINFO_SRC:.c=.o)
SOCKINFO_OBJ = $(SOCKINFO_SRC:.c=.o)
TCPCONN_OBJ = $(TCPCONN_SRC:.c=.o)

# Targets
TARGETS = bin/ifinfo bin/sockinfo bin/tcpconn

.PHONY: all clean install

all: $(TARGETS)

bin/ifinfo: $(IFINFO_OBJ) | bin
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

bin/sockinfo: $(SOCKINFO_OBJ) | bin
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

bin/tcpconn: $(TCPCONN_OBJ) | bin
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

bin:
	mkdir -p bin

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf bin src/*.o

install: all
	install -d /usr/local/bin
	install -m 755 $(TARGETS) /usr/local/bin/
