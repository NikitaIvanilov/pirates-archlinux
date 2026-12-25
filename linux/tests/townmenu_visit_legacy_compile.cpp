// Compile the production VisitTown translation unit with PIRATES_MODERN disabled.
// Linux ships Miles 9.x, whose callback/handle names replace the Miles 6 names
// referenced by the legacy AudioDriver.h branch. These aliases exist only in this
// compile-check wrapper; production audio headers are deliberately unchanged.
#include <mss.h>

typedef HSAMPLE H3DSAMPLE;
typedef HDIGDRIVER H3DPOBJECT;
typedef AILSAMPLECB AIL3DSAMPLECB;

#include "../../src/town/TownMenu.cpp"
