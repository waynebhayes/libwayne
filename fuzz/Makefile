CC := gcc
INC := -I../include
WARN := -Wall -Wextra -Wno-unused-parameter
LIBS := -L.. -l:libwayne-g.a -lpthread -lm

all: avl_fuzz avl_fuzz-dbg avl_fuzz-instr avl_exhaust

avl_fuzz: avl_fuzz.c
	cd ../ && $(MAKE) clean && $(MAKE) coverage-no-run
	rm -f avl_fuzz.gcda avl_fuzz.gcno
	$(CC) -g --coverage $(INC) $(WARN) -o $@ $^ $(LIBS)

# exhaustive: every AVL tree (1..18 nodes) x every single-node deletion;
# links the coverage-instrumented libwayne-g.a so gcov can prove what
# branches in AvlTreeDelete are hit
avl_exhaust: avl_exhaust.c
	cd ../ && $(MAKE) clean && $(MAKE) coverage-no-run
	rm -f avl_exhaust.gcda avl_exhaust.gcno
	$(CC) -g --coverage $(INC) $(WARN) -o $@ $^ $(LIBS)

# run the enumerator under gcov and report src/avltree.c branch coverage
coverage: avl_exhaust
	rm -f ../src/*.gcda
	./avl_exhaust
	cd ../src && gcov avltree.c

fuzz_coverage: avl_fuzz
	rm -f ../src/*.gcda
	./avl_fuzz --seed "`echo $$RANDOM`" --keys 10000 --ops 10000000
	cd ../src && gcov avltree.c

clean:
	rm -f avl_fuzz avl_fuzz-dbg avl_exhaust *.gcda *.gcno
