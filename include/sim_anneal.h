// This software is part of github.com/waynebhayes/libwayne, and is Copyright(C) Wayne B. Hayes 2025, under the GNU LGPL 3.0
// (GNU Lesser General Public License, version 3, 2007), a copy of which is contained at the top of the repo.
#ifdef __cplusplus
extern "C" {
#endif
#ifndef _SIM_ANNEAL_H
#define _SIM_ANNEAL_H

#include <math.h>
#include "misc.h"

typedef double (*pScoreFunc)(Boolean global, const foint); // user-provided function pointer that scores a solution

// User-provided functions of this type are called both to incrementally change the current solution to a new one,
// and later to indicate whether the new solution was accepted.
// In the former case, a new solution should be generated iff moveOrAccept is actually true, and return the resulting solution.
// In the latter case, moveOrAccept is true iff the move was accepted, and the user's code should act accordingly and return
// either the unchanged solution or the newly accepted one.
typedef double (*pMoveFunc)(const foint solution);
typedef Boolean  (*pAcceptFunc)(const Boolean accept, const foint solution); // returns whether it ACTUALLY accepted
typedef void  (*pReportFunc)(int iter, foint f);


#define PBAD_CIRC_BUF 1000

typedef struct _sim_anneal {
    unsigned long iter, maxIters;
    int direction, pBadBufPos, pBadBufLen;
    int prevPctDone; // last percentage SimAnnealRun reported; per-annealer so a second run reports from 0% again
    double temperature, tInitial, tDecay, pBadBuf[PBAD_CIRC_BUF], pBadSum, currentScore, pBadStart, pBadEnd;
    double tolerance; // >0: iterations per temperature are chosen adaptively (see SimAnnealSetTolerance); 0: fixed maxIters
    unsigned long batchSize; // iterations per batch when tolerance>0; 0 means sqrt(maxIters) (at least 100)
    foint currentSolution;
    pMoveFunc Move;
    pAcceptFunc Accept;
    pScoreFunc Score;
    pReportFunc Report;
} SIM_ANNEAL;

// direction < 0 to minimize, > 0 to maximize
SIM_ANNEAL *SimAnnealAlloc(double direction, foint initSol, pMoveFunc Move, pScoreFunc, pAcceptFunc Accept,
    unsigned long maxIters, double pBadStart, double pBadEnd, pReportFunc Report);
Boolean SimAnnealSetSchedule(SIM_ANNEAL *sa, double tInitial, double tDecay);

// Instead of spending exactly maxIters iterations spread evenly over the temperature schedule, spend however many
// iterations each temperature needs for the score to settle there (SANA's "-tolerance"; see SANA.cpp,
// runUsingConfidenceIntervals). Temperatures where the score is still changing get many iterations; temperatures where
// it is flat (very hot, or nearly frozen) get few. tolerance is the target *relative* precision of the final score, and
// must be > 0 (0 would mean infinite precision, so the run would never end): smaller is more careful and slower. This
// mode is off unless you call this function. When on, maxIters no longer sets the run length; it's only used for the
// default batchSize. Set batchSize=0 for that default (sqrt(maxIters), at least 100).
void SimAnnealSetTolerance(SIM_ANNEAL *sa, double tolerance, unsigned long batchSize);
void SimAnnealAutoSchedule(SIM_ANNEAL *sa); // to automatically create schedule
int SimAnnealRun(SIM_ANNEAL *sa); // returns >0 if success, 0 if not done and can continue, <0 if error
foint SimAnnealSol(SIM_ANNEAL *sa);
void SimAnnealFree(SIM_ANNEAL *sa);

#endif  /* _SIM_ANNEAL_H */

#ifdef __cplusplus
} // end extern "C"
#endif
