CC := $(CROSS_COMPILE)gcc
CFLAGS := -Wall -Wextra -std=c11

.PHONY: all clean

all: libmessage.so hello

message.o: message.c message.h
	$(CC) $(CFLAGS) -fPIC -c $< -o $@

libmessage.so: message.o
	$(CC) $(CFLAGS) -shared $< -o $@

main.o: main.c message.h
	$(CC) $(CFLAGS) -c $< -o $@

hello: main.o libmessage.so
	$(CC) $(CFLAGS) main.o -L. -lmessage -Wl,-rpath,'$$ORIGIN' -o $@

clean:
	rm -f hello libmessage.so *.o
