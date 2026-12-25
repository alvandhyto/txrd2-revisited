// Sine, cosine, tangent and arc tangent as the game works them out (docs/specs/physics.md §1.3): the freely published
// single-precision "fdlibm" routines, on the console's arithmetic and with constants cut off the same way.
#pragma once

#include "base/ee_float.hpp"

namespace txrd2r::ee {

Real sin(Real angle);
Real cos(Real angle);
Real tan(Real angle);
Real atan(Real x);
Real atan2(Real y, Real x);
Real floor(Real x);
// Up to a half either way; beyond that the game's own last bit is not promised.
Real asin(Real x);
// From -1 to 1. Outside, where the C library has no answer, the console's 0 / 0 is its largest number.
Real acos(Real x);
// For x above 0 and an answer between 2^-126 and 2^128.
Real pow(Real x, Real y);

} // namespace txrd2r::ee
