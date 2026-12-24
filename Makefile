# Attempt to figure out what kind of machine we're on.
UNAME=$(shell uname -a | awk '{if(/CYGWIN/){V="CYGWIN"}else if(/Darwin/){if(/arm64/)V="arm64";else V="Darwin"}else if(/Linux/){V="Linux"}}END{if(V){print V;exit}else{print "unknown OS" > "/dev/stderr"; exit 1}}')

# Number of cores to use when invoking parallelism
ifndef CORES
    CORES := 2
endif

ifndef GCC_VER
    GCC_VER=$(shell echo $(UNAME) $(HOME) | awk '/Darwin/&&/Users.wayne/{V="-6"}END{if(V)print V;else{printf "using default gcc: " > "/dev/null"; exit 1}}')
endif
GCC=gcc$(GCC_VER) # gcc gcc-4.2 gcc-6 gcc-7 gcc-8 gcc-9 # Possibilities on Darwin
CXX=g++$(GCC_VER)
STACKSIZE=$(shell ($(GCC) -v 2>&1; uname -a) | awk '/CYGWIN/{print "-Wl,--stack,536870912"}/gcc-/{actualGCC=1}/Darwin/&&actualGCC{print "-Wl,-stack_size -Wl,0x5000000"}')
CC=$(GCC) $(OPT) $(GDB) $(DEBUG) -Wno-unused-variable -Wno-unused-but-set-variable -Wall -Wpointer-arith -Wcast-qual -Wcast-align -Wwrite-strings -Wstrict-prototypes -Wshadow $(PG) $(STACKSIZE)
LIBWAYNE_HOME:=$(shell dirname $(realpath $(firstword $(MAKEFILE_LIST))))

make-successful:
	touch make-started # create this file so it is OLDER than .a files
	make all
	mv make-started make-successful

all:
	@if [ -f do-not-make ]; then echo "not making; assuming they already exist"; ls -l libwayne*.a; else /bin/rm -f *.a; $(MAKE) libwayne_all; fi
	$(MAKE) testlib

libwayne_all: parallel
	/bin/rm -f *.a
	$(CC) -o bin/intSizes intSizes.c && ./bin/intSizes > include/intSizes.h
	# Make the pg versions (for profiling)
	$(MAKE) debug_clean
	$(MAKE) -j$(CORES) 'PG=-pg' debug && mv libwayne-g.a src/libwayne-pg-g/libwayne-pg-g.a
	$(MAKE) opt_clean
	$(MAKE) -j$(CORES) 'PG=-pg' opt && mv libwayne.a src/libwayne-pg/libwayne-pg.a
	$(MAKE) ndebug_clean
	$(MAKE) -j$(CORES) 'PG=-pg' ndebug && mv libwayne-nd.a src/libwayne-pg/libwayne-pg-nd.a
	# Make the non-pg versions (no profiling)
	$(MAKE) debug_clean
	$(MAKE) -j$(CORES) debug && mv libwayne-g.a src/libwayne-g/libwayne-g.a
	$(MAKE) opt_clean
	$(MAKE) -j$(CORES) opt && mv libwayne.a src/libwayne/libwayne.a
	$(MAKE) ndebug_clean
	$(MAKE) -j$(CORES) ndebug && mv libwayne-nd.a src/libwayne/libwayne-nd.a
	cp src/libwayne*/*.a src && cp src/*.a .

parallel: parallel.c
	$(CC) -o bin/parallel parallel.c

# Each test gets its .in file (if any) as both its argument and its stdin; tests without one read empty stdin.
# A test that crashes or exits nonzero stops the build; output that differs from tests/$x.out is reported by cmp.
testlib:
	export LIBWAYNE_HOME=$(LIBWAYNE_HOME); \
	for x in ebm covar stats hash raw_hashmap htree-test avltree-test bintree-test CI graph-sanity tinygraph-sanity graph-weighted graph-addedgelist-test circ_buf sim_anneal; do \
	    rm -f bin/$$x tests/$$x.o; \
	    ( cd tests; $(MAKE) $$x && mv $$x ../bin || exit 1; \
	      IN=/dev/null; ARG=; if [ -f $$x.in ]; then IN=$$x.in; ARG=$$x.in; fi; \
	      T=/tmp/$$x.test$$$$; \
	      ../bin/$$x $$ARG < $$IN > $$T 2>&1 || { echo "testlib: $$x FAILED (exit status $$?); last lines of its output:" >&2; tail -5 $$T >&2; rm -f $$T; exit 1; }; \
	      if [ -f $$x.out ]; then cmp $$T $$x.out; else wc < $$T; fi; \
	      rm -f $$T ) || exit 1; \
	done

# graph-addedgelist-errors-test deliberately Fatal()s (exit 1) on every valid invocation, since it
# demonstrates GraphAddEdgeList's input-validation failures--so it can't share testlib's generic
# "exit 0 == pass" loop above. Here, success means the program DID exit nonzero.
testlib-errors:
	export LIBWAYNE_HOME=$(LIBWAYNE_HOME); ( cd tests; $(MAKE) graph-addedgelist-errors-test; mv graph-addedgelist-errors-test ../bin; for c in 1 2; do ../bin/graph-addedgelist-errors-test $$c > /tmp/graph-addedgelist-errors-test.$$c 2>&1 && { echo "FAIL: case $$c of graph-addedgelist-errors-test unexpectedly succeeded" >&2; exit 1; }; echo "case $$c correctly failed as expected:"; cat /tmp/graph-addedgelist-errors-test.$$c; /bin/rm -f /tmp/graph-addedgelist-errors-test.$$c; done )

opt:
	$(MAKE) 'OPT=-O2' 'LIBOUT=libwayne.a' libwayne

debug:
	$(MAKE) 'GDB=-ggdb' 'DEBUG=-DDEBUG=1' 'LIBOUT=libwayne-g.a' libwayne

coverage-no-run:
	$(MAKE) 'GDB=--coverage -ggdb' 'OPT=-O0' 'DEBUG=-DDEBUG=1' 'LIBOUT=libwayne-g.a' libwayne

coverage:
	$(MAKE) coverage-no-run
	$(MAKE) 'CC=../bin/wgcc -ggdb --coverage' testlib

shared-opt:
	$(MAKE) 'OPT=-O2 -fPIC' 'LIBOUT=libwayne.a' libwayne

shared-debug:
	$(MAKE) 'OPT=-fPIC' 'GDB=-ggdb' 'DEBUG=-DDEBUG=1' 'LIBOUT=libwayne-g.a' libwayne

ndebug:
	$(MAKE) 'OPT=-O2' 'DEBUG=-DNDEBUG=1' 'LIBOUT=libwayne-nd.a' libwayne

libwayne:
	$(MAKE) $(LIBOUT)
	# add misc.o below since adding nothing fails on Mac M1, and misc.o is pretty much necessary for libwayne to work.
	[ "$(UNAME)" = Darwin ] || ar r $(LIBOUT) src/misc.o

debug_clean:
	@$(MAKE) 'GDB=-ggdb' 'DEBUG=-DDEBUG=1' 'LIBOUT=libwayne-g.a' raw_clean

opt_clean:
	@$(MAKE) 'OPT=-O2' 'LIBOUT=libwayne.a' raw_clean

ndebug_clean:
	@$(MAKE) 'OPT=-O2' 'LIBOUT=libwayne-nd.a' raw_clean

raw_clean:
	rm -f make-successful
	@/bin/rm -f src/*.[oa] $(LIBOUT)
	@cd C++; $(MAKE) clean

clean:
	rm -f make-successful
	@# The following is meant to remove the non-Windows binary, ie stats but not stats.exe.
	@/bin/rm -f bin/stats bin/raw_hashmap bin/hash
	@/bin/rm -f *.a
	@/bin/rm -f src/*.gc[nd][oa] tests/*.o tests/*.gc[nd][oa]
	@$(MAKE) debug_clean
	@$(MAKE) opt_clean

$(LIBOUT): src/$(LIBOUT)
	if ranlib src/$(LIBOUT); then :; else echo "ranlib failed but it's not crucial" >&2; fi
	cp -p src/$(LIBOUT) .

src/$(LIBOUT):
	cd src; $(MAKE) -f Makefile.all 'CC=$(CC)' 'LIBOUT=$(LIBOUT)' 'GDB=$(GDB)' '$(LIBOUT)'
