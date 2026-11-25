CC = cc
CFLAGS = -O0 -g -fno-stack-protector -fno-pie -no-pie

vuln: vuln.c
	$(CC) $(CFLAGS) -static -o vuln vuln.c

clean:
	rm -f vuln core.* core testdata.out

.PHONY: clean
