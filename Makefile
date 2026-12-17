CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -s
PREFIX ?= /usr/local
DESTDIR ?=

all: turboqs turboqs_vm rvm pevm

turboqs: turboqs.c
	$(CC) $(CFLAGS) -o $@ turboqs.c

turboqs_vm: vm.c stdlib_data.h
	$(CC) $(CFLAGS) -o $@ vm.c

rvm: rvm.c vm.c stdlib_data.h
	$(CC) $(CFLAGS) -pthread -o $@ rvm.c

pevm: pevm.c vm.c stdlib_data.h
	$(CC) $(CFLAGS) -o $@ pevm.c

test: all typecheck
	./rvm testsimple.sld
	./rvm stdtest.sld > /dev/null
	./turboqs hello.sld -o /tmp/hello.out
	./pevm hello2.sld -o /tmp/hello2.exe
	@echo "all smoke tests passed"

typecheck: turboqs_vm rvm
	@fail=0; for f in typecheck/bad_*.sld; do \
	  if ./turboqs_vm $$f >/dev/null 2>&1; then echo "FAIL $$f accepted by turboqs_vm"; fail=1; fi; \
	  if ./rvm $$f >/dev/null 2>&1; then echo "FAIL $$f accepted by rvm"; fail=1; fi; \
	done; \
	if [ $$fail -eq 0 ]; then echo "typecheck: all bad programs rejected by both VMs"; else exit 1; fi

install: all
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp turboqs turboqs_vm rvm pevm $(DESTDIR)$(PREFIX)/bin/

clean:
	rm -f turboqs turboqs_vm rvm pevm

.PHONY: all test typecheck install clean
