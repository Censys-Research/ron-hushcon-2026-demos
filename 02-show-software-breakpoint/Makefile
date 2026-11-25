CC      = cc
CFLAGS  = -O0 -g -no-pie
LDLIBS  =

all: breakpoint_demo

breakpoint_demo: breakpoint_demo.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f breakpoint_demo

.PHONY: all clean
