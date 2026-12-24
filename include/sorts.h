// This software is part of github.com/waynebhayes/libwayne, and is Copyright(C) Wayne B. Hayes 2025, under the GNU LGPL 3.0
// (GNU Lesser General Public License, version 3, 2007), a copy of which is contained at the top of the repo.
#ifdef __cplusplus
extern "C" {
#endif
#ifndef _SORTS_H
#define _SORTS_H

#include <assert.h>
#include <alloca.h>
#include <stdlib.h> /* to ensure our definition of SortFcn matches theirs */

typedef int (*pfnCmpFcn)(const void*, const void*);

/*
** The sort function type returns the number times memcpy was called to move
** a data item during sorting. (Except QuickSort, which just calls the
** system qsort, so we don't know how many copies were performed.)
** Otherwise, the interface is exactly like the system qsort.
*/
typedef int SortFcn(void *, size_t nel, size_t width, pfnCmpFcn);

/* some sort functions. MergeSort and BookendSort are the stable nlogn ones. */
extern SortFcn
    QuickSort,	    /* nlogn, in-place.  I just call the stdlib qsort */
    CombSort,	    /* simple, in-place nlogn sort; see BYTE Apr 1991 */
    HeapSort,	    /* nlogn, in-place. */
    MergeSort,	    /* nlogn, but requires n*w extra space. */
    InsertionSort,  /* n^2 insertion sort, in-place. */
    BookendSortClassic,    /* The endgame of Wayne's "Garage Sort" method: nlogn, stable, O(n) extra space. */
    BookendSort,    /* Uber-Bookend, which has 2 variants: fast and lean, and picks between them at runtime */
    FredSort;       /* Fredrickson's O(n^2 log n) space*time algorithm */
/* BookendSort: bookends made of blocks.  Stable; about 2 copies per record with a
** workspace of n*w bytes plus O(sqrt(n)) spare blocks (form FAST), else almost in
** place (form LEAN: only the O(sqrt(n)) spare blocks, about 3 copies).  It picks FAST when the
** workspace can be had and is no larger than BookendMaxExtra bytes.  The Form
** variant forces one or the other, for testing.
*/
enum { BB_AUTO, BB_FAST, BB_LEAN };
extern size_t BookendMaxExtra;
extern int BookendSortForm(void *, size_t nel, size_t width, pfnCmpFcn, int form);
extern void InsertionSortInt(int A[],size_t k);
/*
** PointerSort is useful for sorting large data items.  In that case, it's
** more efficient to create an array of pointers, sort the pointers, and
** then copy the elements back in one O(n) operation.  This is what
** PointerSort does, in a black-box fashion.  It uses 4*n bytes extra
** space for pointers.  You have to tell it which SortFcn above to use.
** (One of the above.)
*/
#if 0
#define PointerSort(Sort,a,n,w,compare) Sort(a,n,w,compare)
#else
extern int PointerSort(SortFcn, void *, size_t nel, size_t width, pfnCmpFcn);
#endif

#endif  /* _SORTS_H */
#ifdef __cplusplus
} // end extern "C"
#endif
