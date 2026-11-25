CC = cc
CFLAGS = -O0 -g

compressr: compressr.c codec.c codec.h
	$(CC) $(CFLAGS) -o compressr compressr.c codec.c

clean:
	rm -f compressr

.PHONY: clean
