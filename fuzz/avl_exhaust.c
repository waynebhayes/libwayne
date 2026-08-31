/*
Exhaustive reachability test for the b == NULL branch in AvlTreeDelete.
Enumerates every structurally-distinct AVL tree on n keys for n = 1..MAXN and, for
each tree, deletes every key from a fresh clone, checking how often different branches are executed.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "avltree.h"

#define MAXN 18
#define MAXH 10

static long long cnt[MAXH + 1][MAXN + 1];

static int maxi(int a, int b) { return a > b ? a : b; }

// TODO: remove void from arguments wherever we actually mean no arguments
static void compute_counts(void)
{
    memset(cnt, 0, sizeof(cnt));
    for (int h = 0; h <= MAXH; h++)
    for (int n = 0; n <= MAXN; n++)
    {
		// TODO: dont use a series of continues, just use normal if/else logic instead for lines 31-33, 39, and 42-44
		// also do the same for gen_idx
        if (n == 0) { cnt[h][n] = (h == 0); continue; }
        if (n == 1) { cnt[h][n] = (h == 1); continue; }
        if (h < 2) continue;
        for (int l = 0; l <= n - 1; l++)
        {
            int r = n - 1 - l;
            for (int hl = 0; hl <= MAXH; hl++)
            {
                if (!cnt[hl][l]) continue;
                for (int hr = 0; hr <= MAXH; hr++)
                {
                    if (!cnt[hr][r]) continue;
                    if (maxi(hl, hr) != h - 1) continue;
                    if (hl - hr > 1 || hr - hl > 1) continue;
                    cnt[h][n] += cnt[hl][l] * cnt[hr][r];
                }
            }
        }
    }
}

static int cur_key;
static void assign_keys(AVLTREENODE *p)
{
    if (!p) return;
    assign_keys(p->left);
    p->key = (foint){.i = cur_key++};
    assign_keys(getRight(p));
}

static int verify(AVLTREENODE *p, int *ok)
{
    if (!p) return 0;
    int lh = verify(p->left, ok);
    int rh = verify(getRight(p), ok);
    if (getBalance(p) != rh - lh) { *ok = 0; }
    if (lh - rh > 1 || rh - lh > 1) { *ok = 0; }
    return (lh > rh ? lh : rh) + 1;
}

static AVLTREENODE *clone(const AVLTREENODE *p)
{
    if (!p) return NULL;
    AVLTREENODE *q = Calloc(1, sizeof(AVLTREENODE));
    q->key = p->key; q->info = p->info;
    q->left = clone(p->left);
    q->right = clone(getRight((AVLTREENODE *)p));
    setBalance(q, getBalance((AVLTREENODE *)p));
    return q;
}

static void free_tree(AVLTREENODE *p)
{
    if (!p) return;
    free_tree(p->left);
    free_tree(getRight(p));
    free(p);
}

static long long per_n[MAXN + 1];
static unsigned long long trees_checked = 0, deletes_checked = 0;
static int hits = 0;

static void process_tree(AVLTREENODE *root, int n)
{
    trees_checked++;
    per_n[n]++;
    for (int k = 0; k < n && !hits; k++)
    {
        AVLTREE *tree = AvlTreeAlloc(NULL, NULL, NULL, NULL, NULL);
        tree->root = clone(root);
        tree->n = n;
        AvlTreeDelete(tree, (foint){.i = k});
        deletes_checked++;
        free_tree(tree->root);
        free(tree);
    }
}

// Build structure #idx (0-based, in the same combo order as compute_counts) of
// height h with n nodes into *slot.
static int gen_idx(int h, int n, long long idx, AVLTREENODE **slot)
{
    if (n == 0) { *slot = NULL; return (idx == 0); }
    for (int l = 0; l <= n - 1; l++)
    {
        int r = n - 1 - l;
        for (int hl = 0; hl <= MAXH; hl++)
        {
            if (!cnt[hl][l]) continue;
            for (int hr = 0; hr <= MAXH; hr++)
            {
                if (!cnt[hr][r]) continue;
                if (maxi(hl, hr) != h - 1) continue;
                if (hl - hr > 1 || hr - hl > 1) continue;
                long long combos = cnt[hl][l] * cnt[hr][r];
                if (idx < combos)
                {
                    long long li = idx / cnt[hr][r];
                    long long ri = idx % cnt[hr][r];
                    AVLTREENODE *node = Calloc(1, sizeof(AVLTREENODE));
                    *slot = node;
                    gen_idx(hl, l, li, &node->left);
                    gen_idx(hr, r, ri, &node->right);
                    setBalance(node, hr - hl);
                    return 1;
                }
                idx -= combos;
            }
        }
    }
    return 0;
}

int main(void)
{
    compute_counts();
    printf("AVL tree counts by size:\n  n: trees\n");
    for (int n = 1; n <= MAXN; n++)
    {
        long long total = 0;
        for (int h = 0; h <= MAXH; h++) total += cnt[h][n];
        printf("  %2d: %lld\n", n, total);
    }
    for (int n = 1; n <= MAXN && !hits; n++)
    {
        long long total = 0;
        for (int h = 0; h <= MAXH; h++) total += cnt[h][n];
        for (int h = 1; h <= MAXH && !hits; h++)
        {
            for (long long idx = 0; idx < cnt[h][n] && !hits; idx++)
            {
                AVLTREENODE *root = NULL;
                if (!gen_idx(h, n, idx, &root)) { fprintf(stderr, "gen_idx fail h=%d n=%d idx=%lld\n", h, n, idx); return 2; }
                int ok = 1;
                cur_key = 0;
                assign_keys(root);
                verify(root, &ok);
                if (!ok) { fprintf(stderr, "BUILD ERROR: non-AVL tree h=%d n=%d idx=%lld\n", h, n, idx); return 2; }
                process_tree(root, n);
                free_tree(root);
            }
        }
        printf("  n=%2d: %lld trees done (cumulative %llu deletes)\n", n, total, deletes_checked);
        fflush(stdout);
    }
    for (int i = 1; i <= MAXN; i++)
    {
        long long total = 0;
        for (int h = 0; h <= MAXH; h++) total += cnt[h][i];
        printf("  n=%2d processed=%lld of %lld\n", i, per_n[i], total);
    }
    return 0;
}
