CC = cc
CFLAGS = -O0 -g -no-pie -Wall

all: searchme

searchme: searchme.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f searchme
