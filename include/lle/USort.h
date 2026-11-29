// port: the sort the game was built with (the Dinkum C++ Library 2.33's sort(first, last[, predicate])), spelled out
// as EEAIRandomShuffle (ee/EEAIRandom.h) spells out its random_shuffle. std::sort leaves the order of equal elements
// to the library, and the simulation depends on that order (the computer player takes the first of the nearest
// tiles, the first of the equally good sites), so the game sorts with this on every library: the original's exact
// sequence of comparisons and moves. The shape: an introsort. Ranges of more than 16 are partitioned around a median
// of three (a heap sort once the recursion has halved its budget to nothing) and left unsorted below 17; one
// insertion sort over the whole range finishes.
#ifndef LLE_USORT_H
#define LLE_USORT_H

#include <algorithm>
#include <functional>
#include <iterator>

const long kUSortSmall = 16;                // a range this short is left to the insertion sort

// Puts inValue in its place among the sorted elements before inLast (no bound: an element not after it is there)
template<class _RI, class _Ty, class _Pr> inline void USortInsert(_RI inLast, _Ty inValue, _Pr inPredicate)
{
    for (_RI theAt = inLast; inPredicate(inValue, *--theAt); inLast = theAt)
        *inLast = *theAt;
    *inLast = inValue;
}

template<class _RI, class _Pr> inline void USortInsertion(_RI inFirst, _RI inLast, _Pr inPredicate)
{
    typedef typename std::iterator_traits<_RI>::value_type _Ty;
    if (inFirst == inLast)
        return;
    for (_RI theAt = inFirst; ++theAt != inLast; ) {
        _Ty theValue = *theAt;
        if (!inPredicate(theValue, *inFirst))
            USortInsert(theAt, theValue, inPredicate);
        else {
            _RI theEnd = theAt;
            std::copy_backward(inFirst, theAt, ++theEnd);
            *inFirst = theValue;
        }
    }
}

// The heap's sift: inValue goes up from the hole at inHole, not above inTop
template<class _RI, class _Pd, class _Ty, class _Pr> inline void USortPushHeap(_RI inFirst, _Pd inHole, _Pd inTop, _Ty inValue,
                                                                             _Pr inPredicate)
{
    for (_Pd theParent = (inHole - 1) / 2; inTop < inHole && inPredicate(*(inFirst + theParent), inValue);
         theParent = (inHole - 1) / 2) {
        *(inFirst + inHole) = *(inFirst + theParent);
        inHole = theParent;
    }
    *(inFirst + inHole) = inValue;
}

// The hole at inHole sinks to the bottom of the heap of inCount elements (the larger child up each time), then
// inValue is sifted up from there
template<class _RI, class _Pd, class _Ty, class _Pr> inline void USortAdjustHeap(_RI inFirst, _Pd inHole, _Pd inCount, _Ty inValue,
                                                                               _Pr inPredicate)
{
    _Pd theTop = inHole;
    _Pd theChild = 2 * inHole + 2;
    for (; theChild < inCount; theChild = 2 * theChild + 2) {
        if (inPredicate(*(inFirst + theChild), *(inFirst + (theChild - 1))))
            --theChild;
        *(inFirst + inHole) = *(inFirst + theChild);
        inHole = theChild;
    }
    if (theChild == inCount) {
        *(inFirst + inHole) = *(inFirst + (theChild - 1));
        inHole = theChild - 1;
    }
    USortPushHeap(inFirst, inHole, theTop, inValue, inPredicate);
}

template<class _RI, class _Pr> inline void USortHeap(_RI inFirst, _RI inLast, _Pr inPredicate)
{
    typedef typename std::iterator_traits<_RI>::value_type _Ty;
    typedef typename std::iterator_traits<_RI>::difference_type _Pd;
    _Pd theCount = inLast - inFirst;
    if (2 <= theCount) {
        for (_Pd theHole = theCount / 2; 0 < theHole; ) {
            --theHole;
            USortAdjustHeap(inFirst, theHole, theCount, _Ty(*(inFirst + theHole)), inPredicate);
        }
    }
    for (; 1 < inLast - inFirst; --inLast) {
        _Ty theValue = *(inLast - 1);
        *(inLast - 1) = *inFirst;
        USortAdjustHeap(inFirst, _Pd(0), _Pd(inLast - 1 - inFirst), theValue, inPredicate);
    }
}

// Splits the range around the median of its first, middle and last elements; returns where the upper part starts
template<class _RI, class _Pr> inline _RI USortPartition(_RI inFirst, _RI inLast, _Pr inPredicate)
{
    typedef typename std::iterator_traits<_RI>::value_type _Ty;
    _RI theMiddle = inFirst + (inLast - inFirst) / 2;
    if (inPredicate(*theMiddle, *inFirst))
        std::iter_swap(inFirst, theMiddle);
    if (inPredicate(*(inLast - 1), *theMiddle))
        std::iter_swap(theMiddle, inLast - 1);
    if (inPredicate(*theMiddle, *inFirst))
        std::iter_swap(inFirst, theMiddle);
    _Ty thePivot = *theMiddle;
    for (; ; ++inFirst) {
        for (; inPredicate(*inFirst, thePivot); ++inFirst)
            ;
        for (; inPredicate(thePivot, *--inLast); )
            ;
        if (inLast <= inFirst)
            return inFirst;
        std::iter_swap(inFirst, inLast);
    }
}

template<class _RI, class _Pd, class _Pr> inline void USortParts(_RI inFirst, _RI inLast, _Pd inIdeal, _Pr inPredicate)
{
    while (kUSortSmall < inLast - inFirst) {
        if (inIdeal == 0) {
            USortHeap(inFirst, inLast, inPredicate);
            break;
        }
        _RI theMiddle = USortPartition(inFirst, inLast, inPredicate);
        inIdeal /= 2;
        USortParts(inFirst, theMiddle, inIdeal, inPredicate);
        inFirst = theMiddle;
    }
}

template<class _RI, class _Pr> inline void USort(_RI inFirst, _RI inLast, _Pr inPredicate)
{
    typedef typename std::iterator_traits<_RI>::value_type _Ty;
    if (inLast - inFirst <= kUSortSmall)
        USortInsertion(inFirst, inLast, inPredicate);
    else {
        USortParts(inFirst, inLast, inLast - inFirst, inPredicate);
        USortInsertion(inFirst, inFirst + kUSortSmall, inPredicate);
        for (inFirst = inFirst + kUSortSmall; inFirst != inLast; ++inFirst)
            USortInsert(inFirst, _Ty(*inFirst), inPredicate);
    }
}

template<class _RI> inline void USort(_RI inFirst, _RI inLast)
{
    USort(inFirst, inLast, std::less<typename std::iterator_traits<_RI>::value_type>());
}

#endif
