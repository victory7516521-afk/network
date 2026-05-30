CC      = gcc
CFLAGS  = -Wall -Wextra -pthread -O2 -I src
LDFLAGS = -pthread
TARGET  = minihttpd

SRCS = src/main.c src/server.c src/http_parser.c \
       src/http_response.c src/static_handler.c src/cgi_handler.c src/utils.c
OBJS = $(SRCS:.c=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(TARGET) src/*.o
