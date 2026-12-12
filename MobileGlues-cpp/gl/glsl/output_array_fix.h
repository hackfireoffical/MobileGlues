// MobileGlues - gl/glsl/output_array_fix.h
// Licensed under the GNU Lesser General Public License v2.1
// SPDX-License-Identifier: LGPL-2.1-only
#ifndef MG_OUTPUT_ARRAY_FIX_H
#define MG_OUTPUT_ARRAY_FIX_H
#include <string>

// Some ESSL compilers (Mali among them) reject a fragment output array that is
// indexed by anything but a constant ("S0015: Outputs declared as arrays may
// only be indexed by a constant integral expression"). This rewrites such an
// array into one plain output per element, backed by an ordinary global array
// that is copied out at the end of main(). Shaders whose output arrays are only
// indexed by constants are returned unchanged.
std::string fixDynamicOutputArrays(const std::string& essl);

#endif
