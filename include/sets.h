// This software is part of github.com/waynebhayes/libwayne, and is Copyright(C) Wayne B. Hayes 2025, under the GNU LGPL 3.0
// (GNU Lesser General Public License, version 3, 2007), a copy of which is contained at the top of the repo.
#ifdef __cplusplus
extern "C" {
#endif
#ifndef _SETS_H
#define _SETS_H
/* Blame this on Wayne Hayes, originally wayne@cs.toronto.edu, now wayne@ics.uci.edu
**
** A simple implementation of sets.  You allocate a SET by specifying the max
** number N of things that could be in the set; each possible element is
** represented by an unsigned from 0..N-1. Initually the SET is composed of
** an unsorted list of its elements, but if it gets too large (so that searching
** the list becomes expensive), then it's converted to a bit vector. Once a SET
** is converted to use BITVEC, the list is removed and we never convert back.
**
** You of course should not make your programs dependent on this implementation;
** you should act upon sets using *only* the defined functions.
**
** It is very space efficient, and reasonably time efficient, except for
** SetToArray in sets.c, which can be very slow for sparse sets inside a
** large SET structure.
**
** Any operations on more than one set *must* have both operands of the
** exact same size and type of set (this restriction may be relaxed in
** later implementations).
*/

#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "misc.h"
#include "bitvec.h"
//#include "mem-debug.h"

typedef unsigned SET_ELEMENT_TYPE;

// The minimum number of elements in our unsorted list
#define SET_MIN_LIST 2 // minimum number of elements in the list

/*
** IDEAS: OK, now with "crossover", the memory footprint is about as good as it can get... except for HUGE networks
** (eg 1.7M nodes in topcat), the crossover is ~60,000 and there are enough "hubs" with degree >10,000 that searching
** that unsorted list takes too long... so maybe we can sort it... but we don't want to sort it EVERY time something
** is inserted... so I think we'll need to add a new member called "numSorted", which is a previously sorted list
** on which we can use bseach, and from there until cardinality we'd append new elements and search them linearly,
** and have some criterion for when to resort the whole list. (Waiting for it to double is probably too long... maybe
** whenever it grows by... 128 members or 16%, whichever is greater?). Then use bsearch... or probably even better
** is to use interpolation search... though binary search is GUARANTEED to be log2(n), but interpolation can degrade
** to linear in the worst case... so maybe even dynamically decide which is better?
*/
typedef struct _setType {
    SET_ELEMENT_TYPE smallestElement,
	*list, // initially make the set an unsorted array of integers... NULL if we use BITVEC
	cardinality, // logical number of elements in the set (whether list or BITVEC)
	maxElem; // maximum number of elements the set can store (change only using SetResize).
    unsigned
	listSize, // physical list size, starts at SET_MIN_LIST and increases until crossover, then it's reset to zero
	crossover, // size (in bytes) at which BITVEC representation becomes more space efficient than unordered list
		// To force a BITVEC (almost) from the start, e.g. for a set that will end up full anyway, set
		// s->crossover = s->listSize right after SetAlloc: the set converts once its first SET_MIN_LIST
		// elements are in.  Don't use 0: SetAdd asserts listSize <= crossover.  (See fredDone in sorts.c.)
	numSorted; // the number of elements of the list that are sorted, ie., sorted from 0 to (numSorted-1) inclusive.
    BITVEC *bitvec; // NULL when using list, otherwise a pointer to the BITVEC being used
    // NOTE: the set may be upgraded at ANY time from list to BITVEC, even if below the crossover; use pointers to decide
} SET;

Boolean SetStartup(void); // always succeeds, but returns whether it did anything or not.
extern unsigned setBits, setBits_1;

/* allocate & return empty set capable of storing integers 0..n-1 inclusive */
#if 0 // use this in you want to use mem-debug to track where a set was allocated
SET *SetAlloc_fl(unsigned n, const char *file, const int line);
#define SetAlloc(n) SetAlloc_fl((n),__FILE__,__LINE__)
#else
SET *SetAlloc(unsigned n);
#endif
SET *SetResize(SET *s, unsigned new_n);
void SetFree(SET *set); /* free all memory used by a set */
SET *SetEmpty(SET *set);    /* make the set empty (set must be allocated )*/
//SET *SetFill(SET *set);    /* make the set FULL */
#define SetReset SetEmpty
#define SetMaxSize(s) ((s)->maxElem)
SET *SetCopy(SET *dst, SET *src);  /* if dst is NULL, it will be alloc'd */
SET *SetAdd(SET *set, unsigned element);    /* add single element to set */
SET *SetAddList(SET *set, ...); /* end list with (-1); uses varargs/stdarg */
SET *SetDelete(SET *set, unsigned element); /* delete a single element */
#define SetDel SetDelete
Boolean SetInSafe(const SET *set, unsigned element); /* boolean: 0 or 1 */
#define SetSmallestElement(S) (S->smallestElement)

// gcc and clang: portable SIMD (SSE2 on x86, NEON on ARM) via vector extensions. Compile with -DLIBWAYNE_NO_SIMD to use
// plain loops instead (same results, just slower). Also used only where the CPU really has 16-byte vectors: without
// them (eg 32-bit x86 without -msse2) gcc emulates the vectors in scalar code, which is no faster and warns (-Wpsabi).
#if defined(__GNUC__) && !LIBWAYNE_NO_SIMD && (defined(__SSE2__) || defined(__ARM_NEON) || defined(__aarch64__))
#define _LIBWAYNE_SIMD 1
typedef unsigned _UnsignedVec4 __attribute__((vector_size(16)));
typedef int _MaskVec4 __attribute__((vector_size(16))); // result of comparing two _UnsignedVec4s: each lane 0 or -1
// Unaligned load of a[0..3]; memcpy compiles to a single vector load.
static inline _UnsignedVec4 _UnsignedVec4Load(const unsigned *a) { _UnsignedVec4 v; memcpy(&v, a, sizeof(v)); return v; }
#endif

// Is e in a[lo..hi)? (a need not be sorted.) Compares 16 elements per step using SIMD, which is several times faster
// than a one-at-a-time loop on long lists (eg neighbor lists of hubs, or big SET lists).
static inline Boolean UnsignedArrayHas(const unsigned *a, unsigned lo, unsigned hi, unsigned e)
{
    unsigned i = lo;
#if _LIBWAYNE_SIMD
    const _UnsignedVec4 key = {e, e, e, e};
    for(; i + 16 <= hi; i += 16) {
	_MaskVec4 m = (_UnsignedVec4Load(a+i) == key) | (_UnsignedVec4Load(a+i+4) == key)
	    | (_UnsignedVec4Load(a+i+8) == key) | (_UnsignedVec4Load(a+i+12) == key);
	if(m[0] | m[1] | m[2] | m[3]) return true;
    }
#endif
    for(; i < hi; i++) if(a[i] == e) return true;
    return false;
}

// Is a[0..n) strictly increasing? Same SIMD approach as UnsignedArrayHas.
static inline Boolean UnsignedArrayStrictlyIncreasing(const unsigned *a, unsigned n)
{
    unsigned i = 1;
#if _LIBWAYNE_SIMD
    for(; i + 16 <= n; i += 16) { // compare a[i-1..i+14] against a[i..i+15]
	_MaskVec4 bad = (_UnsignedVec4Load(a+i-1) >= _UnsignedVec4Load(a+i))
	    | (_UnsignedVec4Load(a+i+3) >= _UnsignedVec4Load(a+i+4))
	    | (_UnsignedVec4Load(a+i+7) >= _UnsignedVec4Load(a+i+8))
	    | (_UnsignedVec4Load(a+i+11) >= _UnsignedVec4Load(a+i+12));
	if(bad[0] | bad[1] | bad[2] | bad[3]) return false;
    }
#endif
    for(; i < n; i++) if(a[i-1] >= a[i]) return false;
    return true;
}

// Is e in the sorted list[0..n)? Branch-free binary search: the loop always runs ~log2(n) times and the compiler turns
// the comparison into a conditional move, so there are no mispredicted branches (bsearch() mispredicts about half of
// its probes, and calls a comparison function through a pointer on each one). Same answer as bsearch() on a sorted list.
static inline Boolean _SetListBsearch(const SET_ELEMENT_TYPE *list, unsigned n, SET_ELEMENT_TYPE e)
{
    if(n == 0) return false;
    while(n > 1) { // invariant: if e is in the list at all, it's in list[0..n)
	unsigned half = n / 2;
	list = (list[half] <= e) ? list + half : list;
	n -= half;
    }
    return *list == e;
}

// Inline version of SetInSafe (minus its PARANOID_ASSERTS checks); SetIn uses it. The SET_ELEMENT_TYPE list is the
// sorted prefix list[0..numSorted) followed by an unsorted tail list[numSorted..cardinality).
static inline Boolean SetInInline(const SET *set, SET_ELEMENT_TYPE element)
{
    assert(element < set->maxElem);
    if(set->bitvec) {
	const unsigned bits = 8*sizeof(BITVEC_SEGMENT); // == bitvecBits, but a constant so the divide becomes a shift
	assert(element < set->bitvec->maxElem);
	return !!(set->bitvec->segment[element/bits] & (1U << (element%bits)));
    }
    assert(set->list && set->cardinality <= set->crossover);
    return (set->numSorted > 0 && _SetListBsearch(set->list, set->numSorted, element))
	|| UnsignedArrayHas(set->list, set->numSorted, set->cardinality, element);
}

#if PARANOID_ASSERTS
#define SetIn SetInSafe
#else
#define SetIn(set,e) SetInInline((set),(e))
#endif
SET *SetUnion(SET *C, SET *A, SET *B);  /* C = union of A and B */
SET *SetIntersect(SET *C, SET *A, SET *B);  /* C = intersection of A and B */
SET *SetXOR(SET *C, SET *A, SET *B);  /* C = XOR of A and B */
SET *SetComplement(SET *B, SET *A);  /* B = complement of A */
unsigned SetCardinality(const SET *A);    /* returns non-negative integer */
unsigned SetComputeCrossover(unsigned n); // returns the number of elements when BITVEC uses less RAM than an array
Boolean SetEq(SET *set1, SET *set2);
Boolean SetSubsetEq(SET *sub, SET *super); /* is sub <= super? */
#define SetSupersetEq(spr,sb) SetSubsetEq((sb),(spr))
Boolean SetSubsetProper(SET *sub, SET *super);	/* proper subset */
#define SetSupersetProper(spr,sub) SetSubsetProper((sub),(spr))

// Use the Principle of Inclusion-Exclusion (PIE) to count the number of distinct subsets of size k in the array of sets[]
//double SetPIEkCount(int k, unsigned nSets, SET *set[nSets]);

/*
** You allocate an array big enough to hold the number of elements,
** and this function will populate it with the actual integers that are
** members of the set.  So if the set contains, say {0,17,324}, array
** will have array[0]=0, array[1]=17, array[2]=324, array[3..*] unchanged,
** and the function returns the cardinality (ie, number of array elements
** populated)
*/
unsigned SetToArray(unsigned *array, const SET *set);
SET *SetFromArray(SET *s, int n, unsigned *array);
char *SetToString(int len, char s[], SET *set);

SET *SetPrimes(long n); /* return the set of all primes between 0 and n */
void SetPrint(SET *A); /* space-separated elements of the set, no newline */

// returns pointer array of set members using either s->list or SetToArray into array YOU pre-allocate
unsigned *SetSmartArray(unsigned *array, const SET *const s, const unsigned maxSize);

// These macros loop through members of a set. You must pre-declare both the member variable (an unsigned int),
// and the SET* variable. If you need the loop only once, just use FOREACH. However, note that there potentially
// involves a call to SetToArray, which can be expensive. Thus, if you're going to perform a loop over the EXACT
// SAME set multiple times (eg nested inside another loop), then it is more efficient to perform a FOREACH_DECLARE
// once, and then use FOREACH_LOOP for the recurring (nested) loop---and the parameters for the LOOP must be EXACTLY
// identical in name to those used in the DECLARE. Finally, note that since we use the name of the set in
// constructing internal temporary variables, the set name must be an actual VARIABLE NAME of a set, not an array member
// or structure reference. So for example, s cannot be (cluster->nodes) or a member of an array like Sets[i].
// In these these cases you'd need to declare a SET *s=cluster->nodes, or SET *s=Sets[i], etc.
#define FOREACH_DECLARE(m,s) unsigned __##s##_i, __##s##_member[SetCardinality(s)], *__##s##_list=SetSmartArray((s),__##s##_member, SetCardinality(s))
#define FOREACH_LOOP(m,s) for(__##s##_i=0;((m)=__##s##_list[__##s##_i],__##s##_i)<SetCardinality(s);__##s##_i++)
#define FOREACH(m,s) FOREACH_DECLARE(m,s); FOREACH_LOOP(m,s)


/* SMALL SETS: directly use a bit vector, without using BITVEC. Yes it
** violates orthogonality, but SSET and TSET have been around for decades
** and I don't want to mess with them when switching the basic SET to
** use combined BITVEC and unsorted list. - Wayne Hayes, April 2023.
*/

#define SMALL_SET_SIZE 64

#if SMALL_SET_SIZE == 128
    typedef __int128 SSET;
#elif SMALL_SET_SIZE == 64
    typedef unsigned long long SSET;    /* Small set */
#endif
#define SSET1 1ULL
#define SSET_NULLSET 0ULL
#define MAX_SSET (8*sizeof(SSET))

#define SSetEmpty(s) s = 0
#define SSetReset SSetEmpty
#define SSetAdd(s,e) (s |= (SSET1 << (e)))
#define SSetDelete(s,e) (s &= ~(SSET1 <<(e)))
#define SSetIn(s,e) ((s) & (SSET1 << (e)))
#define SSetEq(s1,s2) ((s1)==(s2))
#define SSetSubsetEq(sub,super) (((super)&(sub))==(sub))
#define SSetSupersetEq(a,b) SSetSubsetEq((b),(a))
#define SSetSubsetProper(sb,spr) (SSetSubsetEq((sb),(spr))&&!SSetEq((sb),(spr)))
#define SSetSupersetProper(spr,sb) SSetSubsetProper(sb,spr)
#define SSetUnion(a,b) ((a) | (b))
#define SSetIntersect(a,b) ((a) & (b))
#define SSetCountBits(s) (BitvecCountBits((s) & 0xffffffff) + BitvecCountBits((s) >> 32))
#define SSetCardinality SSetCountBits
SSET SSetFromArray(int n, unsigned *array);
unsigned SSetToArray(unsigned *array, SSET set);
char *SSetToString(int len, char s[], SSET set);

/* SSET dictionary - a set of small sets */
typedef struct _ssetDict SSETDICT;
SSETDICT *SSetDictAlloc(int init_size);
SSETDICT *SSetDictAdd(SSETDICT*, SSET);
Boolean SSetDictIn(SSETDICT*, SSET);
void SSetDictFree(SSETDICT*);

#ifndef TINY_SET_SIZE
#if long_width == 64
#define TINY_SET_SIZE 16
#else
#define TINY_SET_SIZE 8
#endif
#endif

#if TINY_SET_SIZE >= 64
    typedef SSET TSET;
    #define TSET1 SSET1
    #define TSET_NULLSET SSET_NULLSET
    #define MAX_TSET MAX_SSET

    #define TSetEmpty(s) SSetEmpty(s)
    #define TSetReset SSetEmpty
    #define TSetAdd(s,e) SSetAdd(s,e)
    #define TSetDelete(s,e) SSetDelete(s,e)
    #define TSetIn(s,e) SSetIn(s,e)
    #define TSetEq(s1,s2) SSetEq(s1,s2)
    #define TSetSubsetEq(sub,super) SSetSubsetEq(sub,super)
    #define TSetSupersetEq(a,b) SSetSupersetEq(a,b)
    #define TSetSubsetProper(sb,spr) SSetSubsetProper(sb,spr)
    #define TSetSupersetProper(spr,sb) SSetSupersetProper(spr,sb) 
    #define TSetUnion(a,b) SSetUnion(a,b)
    #define TSetIntersect(a,b) SSetIntersect(a,b)
    #define TSetCountBits(i) SSetCountBits(i) 
    #define TSetCardinality SSetCardinality 
    #define TSetFromArray SSetFromArray
    #define TSetToArray SSetToArray
    #define TSetToString SSetToString

#else
    #if TINY_SET_SIZE == 32
	typedef uint32_t TSET;
    #elif TINY_SET_SIZE == 16
	typedef uint16_t TSET;
    #elif TINY_SET_SIZE == 8
	typedef uint8_t TSET;
    #else
	#error unknown TINY_SET_SIZE
    #endif

    #define TSET1 ((TSET)1)
    #define TSET_NULLSET ((TSET)0)
    #define MAX_TSET (8*sizeof(TSET))

    #define TSetEmpty(s) (s) = 0
    #define TSetReset TSetEmpty
    #define TSetAdd(s,e) ((s) |= (TSET1 << (e)))
    #define TSetDelete(s,e) ((s) &= ~(TSET1 <<(e)))
    #define TSetIn(s,e) ((s) & (TSET1 << (e)))
    #define TSetEq(s1,s2) ((s1)==(s2))
    #define TSetSubsetEq(sub,super) (((super)&(sub))==(sub))
    #define TSetSupersetEq(a,b) TSetSubsetEq((b),(a))
    #define TSetSubsetProper(sb,spr) (TSetSubsetEq((sb),(spr))&&!TSetEq((sb),(spr)))
    #define TSetSupersetProper(spr,sb) TSetSubsetProper(sb,spr)
    #define TSetUnion(a,b) ((a) | (b))
    #define TSetIntersect(a,b) ((a) & (b))
    #define TSetCountBits(i) lookupBitCount[i]
    #define TSetCardinality TSetCountBits
    TSET TSetFromArray(int n, unsigned int *array);
    unsigned TSetToArray(unsigned int *array, TSET set);
    char *TSetToString(int len, char s[], TSET set);

#endif

#endif /* _SETS_H */
#ifdef __cplusplus
} // end extern "C"
#endif
