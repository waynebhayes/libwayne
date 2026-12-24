// This software is part of github.com/waynebhayes/libwayne, and is Copyright(C) Wayne B. Hayes 2025, under the GNU LGPL 3.0
// (GNU Lesser General Public License, version 3, 2007), a copy of which is contained at the top of the repo.
#ifdef __cplusplus
extern "C" {
#endif
#include "losertree.h"
#include "misc.h"
#include <stdlib.h>
#include <assert.h>

/* Loser-tree routines; see losertree.h for how to use them.
**
** Layout: leaves are numbered 0..K-1 and sit at tree positions K..2K-1; the
** parent of position p is p/2, so positions 1..K-1 are the internal nodes,
** and this works for any K, not only powers of two.  Each internal node
** stores the LOSER of the match played there; the winner of the whole
** tournament is kept apart, in t->winner.  After the winner's stream moves on,
** only the matches on its path to the root are replayed: one comparison per level.
*/

/* does leaf x beat leaf y?  A leaf with no value loses without a comparison;
** equal values go to the lower-numbered leaf, which makes merges stable.
*/
static int Beats(const LOSERTREE *t, int x, int y)
{
    if(!t->alive[x]) return 0;
    if(!t->alive[y]) return 1;
    int c = t->Cmp(t->value[x], t->value[y]);
    return c < 0 || (c == 0 && x < y);
}

LOSERTREE *LoserAlloc(int K, pfnCmpFcn Cmp)
{
    assert(K >= 0);
    LOSERTREE *t = Malloc(sizeof(LOSERTREE));
    t->K = K;
    t->winner = -1;
    t->Cmp = Cmp;
    t->value = Malloc(sizeof(t->value[0]) * (K + 1));
    t->alive = Calloc(K + 1, 1);
    t->loser = Malloc(sizeof(int) * (K + 1));
    return t;
}

void LoserSet(LOSERTREE *t, int leaf, const void *v)
{
    assert(leaf >= 0 && leaf < t->K);
    t->value[leaf] = v;
    t->alive[leaf] = 1;
}

void LoserBuild(LOSERTREE *t)
{
    int K = t->K, node;
    if(K == 0) { t->winner = -1; return; }
    int *win = Malloc(sizeof(int) * 2 * K); // win[p]: the winner of the subtree at position p
    for(node = 0; node < K; node++) win[K + node] = node;
    for(node = K - 1; node >= 1; node--)
    {
	int a = win[2*node], b = win[2*node + 1];
	if(Beats(t, a, b)) { t->loser[node] = b; win[node] = a; }
	else               { t->loser[node] = a; win[node] = b; }
    }
    t->winner = K == 1 ? 0 : win[1];
    free(win);
}

int LoserWinner(LOSERTREE *t)
{
    if(t->K == 0 || t->winner < 0 || !t->alive[t->winner]) return -1;
    return t->winner;
}

/* the winner's stream has changed: replay its path to the root */
static void Replay(LOSERTREE *t)
{
    int node, winner = t->winner;
    for(node = (t->K + winner) / 2; node >= 1; node /= 2)
	if(Beats(t, t->loser[node], winner))
	{
	    int tmp = winner; winner = t->loser[node]; t->loser[node] = tmp;
	}
    t->winner = winner;
}

const void *LoserPeek(LOSERTREE *t)
{
    int w = LoserWinner(t);
    return w < 0 ? NULL : t->value[w];
}

void LoserAdvance(LOSERTREE *t, const void *v)
{
    assert(LoserWinner(t) >= 0);
    t->value[t->winner] = v;
    Replay(t);
}

void LoserRemoveWinner(LOSERTREE *t)
{
    assert(LoserWinner(t) >= 0);
    t->alive[t->winner] = 0;
    Replay(t);
}

void LoserFree(LOSERTREE *t)
{
    free(t->loser);
    free(t->alive);
    free(t->value);
    free(t);
}

/* no stored loser may beat the overall winner */
int LoserSanityCheck(LOSERTREE *t)
{
    int node;
    if(t->K == 0) return 1;
    for(node = 1; node < t->K; node++)
	if(Beats(t, t->loser[node], t->winner)) return 0;
    return 1;
}
#ifdef __cplusplus
} // end extern "C"
#endif
