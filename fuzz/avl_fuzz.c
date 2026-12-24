/*
Usage:
	avl_fuzz [--seed N] [--keys K] [--ops N] [--out FILE] [--sanity] [--replay FILE]

Fuzz mode generates a deterministic random sequence of insert/delete/lookup ops
(seeded), while executing and logging each in memory. Upon, failure it dumps
the op log to --out (binary) so the crash can be replicated using --replay

Dump format: see dump_ops
*/

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>

#include "avltree.h"

__attribute__((weak)) void avl_instr_print(void);
static int do_instr = 0;

static uint64_t rng_state;
static uint64_t rnd(void)
{
    uint64_t x = rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng_state = x;
    return x * 0x2545F4914F6CDD1DULL;
	// TODO: seed RNG with srand() and use rand() instead of this function
}

static const uint64_t MAGIC = 0x41564C465A5A554CULL; /* "AVLFZZUL" */

static uint32_t key_count = 1024; // keys are drawn from [0, key_count)
static uint8_t *op_types = NULL; // 0=insert, 1=delete, 2=lookup
static void *op_keys = NULL; // uint8/uint16/uint32 per key_count
static uint64_t op_count = 0;
static uint64_t op_cap = 0;
static uint8_t key_width = 2;
static const char *outfile = "fuzz-crash.bin";
static int sanity_every = 0; // 0 = never, else run full check every N ops
static int dump_on_ok = 0; // also dump the op log on clean completion
static int string_keys = 0; // use strcmp/strdup string keys
static char **key_pool = NULL; // string-key pool (deterministic)

static uint64_t get_key(const void *p, uint64_t i)
{
    switch (key_width) {
    case 1: return ((const uint8_t *)p)[i];
    case 2: return ((const uint16_t *)p)[i];
    default: return ((const uint32_t *)p)[i];
    }
}

static void set_key(void *p, uint64_t i, uint64_t k)
{
    switch (key_width) {
    case 1: ((uint8_t *)p)[i] = (uint8_t)k; break;
    case 2: ((uint16_t *)p)[i] = (uint16_t)k; break;
    default: ((uint32_t *)p)[i] = (uint32_t)k; break;
    }
}

static void dump_ops(void)
{
    int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    write(fd, &MAGIC, sizeof(MAGIC));
    write(fd, &key_count, sizeof(key_count));
    write(fd, &op_count, sizeof(op_count));
    write(fd, &key_width, sizeof(key_width));
    write(fd, op_types, op_count);
    write(fd, op_keys, op_count * key_width);
    close(fd);
}

static void crash_handler(int sig)
{
    dump_ops();
    _exit(128 + sig);
}

// Full structural check independent of assert(), so it works even with NDEBUG.
// Verifies BST ordering, balance factors, node count. Returns 0 on success, nonzero on corruption.
static int tree_count, tree_height_max_ok;
static int check_helper(AVLTREENODE *p, pCmpFcn cmp)
{
    int lh = 0, rh = 0;
    if (!p) return 0;
    if (p->left) {
        if (cmp(p->left->key, p->key) >= 0) { fprintf(stderr, "BST left violation\n"); dump_ops(); exit(3); }
        lh = check_helper(p->left, cmp);
    }
    if (getRight(p)) {
        if (cmp(p->key, getRight(p)->key) >= 0) { fprintf(stderr, "BST right violation\n"); dump_ops(); exit(3); }
        rh = check_helper(getRight(p), cmp);
    }
    tree_count++;
    if (lh - rh > 1 || rh - lh > 1) { fprintf(stderr, "height violation\n"); dump_ops(); exit(3); }
    if (getBalance(p) != rh - lh) { fprintf(stderr, "balance violation\n"); dump_ops(); exit(3); }
    return (lh > rh ? lh : rh) + 1;
}

static int sanity_check(AVLTREE *tree)
{
    tree_count = 0;
    check_helper(tree->root, tree->cmpKey);
    if (tree_count != (int)tree->n) { fprintf(stderr, "count violation %d != %u\n", tree_count, tree->n); dump_ops(); exit(3); }
    return 0;
}

static void run_op(AVLTREE *tree, uint8_t type, uint32_t key, foint *val)
{
    if (string_keys) {
        foint k = { .s = key_pool[key] };
        switch (type) {
        case 0: AvlTreeInsert(tree, k, k); break;
        case 1: AvlTreeDelete(tree, k); break;
        default: AvlTreeLookup(tree, k, val); break;
        }
        return;
    }
    foint k = { .i = (int)key };
    switch (type) {
    case 0: AvlTreeInsert(tree, k, k); break;
    case 1: AvlTreeDelete(tree, k); break;
    default: AvlTreeLookup(tree, k, val); break;
    }
}

static void build_key_pool(void)
{
    key_pool = Malloc(key_count * sizeof(char *));
    for (uint32_t i = 0; i < key_count; i++) {
        char buf[32];
        snprintf(buf, sizeof(buf), "k%09u", i);
        key_pool[i] = strdup(buf);
    }
}

static void fuzz(uint64_t seed, uint64_t ops)
{
    rng_state = seed ? seed : 1;
    op_count = 0;
    if (op_cap < ops) {
        op_types = Realloc(op_types, ops);
        op_keys = Realloc(op_keys, ops * key_width);
        op_cap = ops;
    }

    AVLTREE *tree = string_keys
        ? AvlTreeAlloc((pCmpFcn)strcmp, (pFointCopyFcn)strdup, (pFointFreeFcn)free, NULL, NULL)
        : AvlTreeAlloc(NULL, NULL, NULL, NULL, NULL);
    foint val;
    for (uint64_t i = 0; i < ops; i++) {
        uint64_t r = rnd() % 100;
        uint8_t type = (r < 40) ? 0 : (r < 80) ? 1 : 2;
        uint32_t key = (uint32_t)(rnd() % key_count);
        op_types[i] = type;
        set_key(op_keys, i, key);
        op_count = i + 1;
        run_op(tree, type, key, &val);
        if (sanity_every && ((i + 1) % sanity_every) == 0)
            sanity_check(tree);
    }
    sanity_check(tree);
    AvlTreeFree(tree);
    if (dump_on_ok) dump_ops();
    fprintf(stderr, "OK seed=%llu keys=%u ops=%llu\n",
            (unsigned long long)seed, key_count, (unsigned long long)ops);
}

static int replay(void)
{
    int fd = open(outfile, O_RDONLY);
    if (fd < 0) { perror("replay: open"); return 1; }
    uint64_t magic, nops;
    uint32_t keys;
    uint8_t width;
    if (read(fd, &magic, 8) != 8 || read(fd, &keys, 4) != 4 ||
        read(fd, &nops, 8) != 8 || read(fd, &width, 1) != 1) {
        fprintf(stderr, "replay: bad header\n"); close(fd); return 1;
    }
    if (magic != MAGIC) { fprintf(stderr, "replay: bad magic\n"); close(fd); return 1; }
    uint8_t *types = Malloc(nops);
    void *ks = Malloc(nops * width);
    if (read(fd, types, nops) != (ssize_t)nops ||
        read(fd, ks, nops * width) != (ssize_t)(nops * width)) {
        fprintf(stderr, "replay: truncated\n"); close(fd); return 1;
    }
    close(fd);

    key_width = width;
    AVLTREE *tree = string_keys
        ? AvlTreeAlloc((pCmpFcn)strcmp, (pFointCopyFcn)strdup, (pFointFreeFcn)free, NULL, NULL)
        : AvlTreeAlloc(NULL, NULL, NULL, NULL, NULL);
    foint val;
    for (uint64_t i = 0; i < nops; i++) {
        run_op(tree, types[i], (uint32_t)get_key(ks, i), &val);
        if (sanity_every && ((i + 1) % sanity_every) == 0)
            sanity_check(tree);
    }
    sanity_check(tree);
    AvlTreeFree(tree);
    Free(types);
    Free(ks);
    fprintf(stderr, "replay OK: %llu ops, %u keys\n", (unsigned long long)nops, keys);
    return 0;
}

int main(int argc, char *argv[])
{
    uint64_t seed = 1, ops = 5000000;
    int replay_mode = 0;

    for (int i = 1; i < argc; i++) {
		// TODO: use getopt_long in a loop
        if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) key_count = (uint32_t)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--ops") && i + 1 < argc) ops = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--out") && i + 1 < argc) outfile = argv[++i];
        else if (!strcmp(argv[i], "--sanity")) sanity_every = 10000;
        else if (!strcmp(argv[i], "--sanity-every") && i + 1 < argc) sanity_every = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--dump")) dump_on_ok = 1;
        else if (!strcmp(argv[i], "--instr")) do_instr = 1;
        else if (!strcmp(argv[i], "--string")) string_keys = 1;
        else if (!strcmp(argv[i], "--replay")) replay_mode = 1;
        else { fprintf(stderr, "bad arg: %s\n", argv[i]); return 2; }
    }

    if (key_count <= 256) key_width = 1;
    else if (key_count <= 65536) key_width = 2;
    else key_width = 4;

    if (string_keys) build_key_pool();

    if (replay_mode) return replay();

    signal(SIGSEGV, crash_handler);
    signal(SIGABRT, crash_handler);
    fuzz(seed, ops);
    if (do_instr && avl_instr_print) avl_instr_print();
    return 0;
}
