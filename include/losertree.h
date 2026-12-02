// This software is part of github.com/waynebhayes/libwayne, and is Copyright(C) Wayne B. Hayes 2025, under the GNU LGPL 3.0
// (GNU Lesser General Public License, version 3, 2007), a copy of which is contained at the top of the repo.
#ifdef __cplusplus
extern "C" {
#endif
#ifndef _LOSERTREE_H
#define _LOSERTREE_H

/*
Loser-tree (tournament-tree) routines for K-way merging: like a heap, but
specialized to the case where each of K sorted streams offers one value at a
time, so the number of leaves is fixed.  LoserAlloc makes a tree with K leaves,
one per stream.  As with qsort(3) and the sorts in sorts.h, you supply a
comparison function taking two (const void*), and the tree's values are
(const void*) too: typically the address of each stream's current element, so a
merge needs no wrapper and can hand the comparison function of a sort straight
to the tree.  (To merge plain ints, give the tree their addresses.)

Compared with a smallest-at-top HEAP used for the same job, taking the
smallest value and moving to the next one in its stream costs one comparison
per level (about log2(K)) instead of about two, and a finished stream costs no
comparisons at all.  What it cannot do is what a heap can: insert at any time,
or delete an arbitrary entry.  Only the winner (the smallest value) can be
replaced or removed.

Usage:
    LOSERTREE *t = LoserAlloc(K, compare);
    for(i=0; i<K; i++) if(stream i is not empty) LoserSet(t, i, addressOfItsFirstElement);
    LoserBuild(t);
    while((i = LoserWinner(t)) >= 0)
    {
	... use LoserPeek(t), the smallest, which belongs to stream i ...
	if(stream i has a next element) LoserAdvance(t, addressOfItsNextElement);
	else LoserRemoveWinner(t);
    }
    LoserFree(t);

STABILITY: ties are broken inside the tree, in favour of the LOWER-numbered
stream, so if you number the streams in input order the merge is stable and
your comparison function need not break ties itself (it should return 0 for
equal values).
*/

#ifndef _PFNCMPFCN
#define _PFNCMPFCN
typedef int (*pfnCmpFcn)(const void*, const void*);	/* same as in sorts.h and search.h */
#endif

typedef struct _losertreetype
{
    int K;		// number of leaves
    int winner;		// leaf holding the smallest value (meaningful only after LoserBuild)
    pfnCmpFcn Cmp;
    const void **value;	// value[leaf]
    char *alive;	// alive[leaf]: does this stream still have a value?
    int *loser;		// loser[node], nodes 1..K-1; leaf i is at position K+i
} LOSERTREE;

LOSERTREE *LoserAlloc(int K, pfnCmpFcn);	/* K leaves, all empty */
void    LoserSet(LOSERTREE*, int leaf, const void *);	/* give a stream its first value; before LoserBuild only */
void    LoserBuild(LOSERTREE*);	/* play all the initial matches; about K comparisons */
int     LoserWinner(LOSERTREE*);	/* leaf holding the smallest value, or -1 if all are empty */
const void *LoserPeek(LOSERTREE*);	/* the smallest value, or NULL if all are empty */
void    LoserAdvance(LOSERTREE*, const void *);	/* the winner's stream moves on: its new value (not smaller than the old one) */
void    LoserRemoveWinner(LOSERTREE*);	/* the winner's stream is finished; it now loses every match for free */
void    LoserFree(LOSERTREE*);	/* free the whole tree */
int     LoserSanityCheck(LOSERTREE*);	/* for debugging: does any stored loser beat the winner? */

#endif  /* _LOSERTREE_H */
#ifdef __cplusplus
} // end extern "C"
#endif
