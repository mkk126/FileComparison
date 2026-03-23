CC = gcc
CFLAGS = -Wall -Wextra -std=c11
LDFLAGS = -lm

compare: compare.o
	$(CC) compare.o -o compare $(LDFLAGS)

compare.o: compare.c
	$(CC) $(CFLAGS) -c compare.c

clean:
	rm -f compare compare.o