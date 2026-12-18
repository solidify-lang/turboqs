CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -s
PREFIX ?= /usr/local
DESTDIR ?=

all: turboqs turboqs_vm rvm pevm solid

turboqs: turboqs.c
	$(CC) $(CFLAGS) -o $@ turboqs.c

turboqs_vm: vm.c stdlib_data.h
	$(CC) $(CFLAGS) -o $@ vm.c

rvm: rvm.c vm.c stdlib_data.h
	$(CC) $(CFLAGS) -pthread -o $@ rvm.c

pevm: pevm.c vm.c stdlib_data.h
	$(CC) $(CFLAGS) -o $@ pevm.c

solid: solid.c vm.c stdlib_data.h
	$(CC) $(CFLAGS) -o $@ solid.c

test: all typecheck
	./rvm testsimple.sld
	./rvm stdtest.sld > /dev/null
	./turboqs_vm extmain.sld > /dev/null
	./rvm extmain.sld > /dev/null
	./turboqs hello.sld -o hello.out
	./pevm hello2.sld -o hello2.exe
	@echo "all smoke tests passed"

membench: membench.c
	$(CC) -O2 -o membench membench.c

leakcheck:
	sh tools/build-leakwatch.sh
	./tools/leakwatch check --suite turboqs

bench: turboqs_vm rvm membench
	@for p in bench.sld bench32.sld sieve.sld sorttest.sld systems.sld; do \
	  echo "== $$p =="; \
	  ./membench ./turboqs_vm $$p | tail -1 | sed 's/^/  stack VM  /'; \
	  ./membench ./rvm $$p | tail -1 | sed 's/^/  register VM /'; \
	done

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

.PHONY: all test typecheck membench bench leakcheck install clean
