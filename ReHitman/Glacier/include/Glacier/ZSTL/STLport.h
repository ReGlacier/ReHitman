#pragma once

// Scope STLport's historical namespace macro and remove its std redirection
// before returning to project/native headers.
#define _STL stlp
#define _STLP_DONT_THROW_RANGE_ERRORS 1
#define _STLP_NO_EXTENSIONS 1

#include <stlport/map>
#include <stlport/set>
#include <stlport/vector>
// Native headers precede STLport wrappers on the target. Load this explicitly:
// _string_fwd.h's bare <iosfwd> would otherwise miss stlp::char_traits.
#include <stlport/iosfwd>
#include <stlport/string>
#include <stlport/algorithm>
#include <stlport/exception.h>

#undef std
#undef _STL

// stlport/exception.h only forwards to the native <exception>. The original engine ran
// STLport in its own-namespace mode, which re-exposed the standard exception base through
// the STLport namespace; restore that so engine code can use stlp::exception.
namespace stlp
{
    using std::exception;
}
