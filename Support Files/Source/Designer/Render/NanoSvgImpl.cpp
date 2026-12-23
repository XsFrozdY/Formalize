// NanoSVG's implementation, in a file of its own (third-party code: its warnings are not ours).
// Visual C++ reports code-generation warnings such as C4702 (unreachable code) by the warning
// state at the end of the file, so a push/pop around the include can't silence them: here
// they are off for this whole file, which holds nothing else.
#if defined(__clang__)
#pragma clang diagnostic ignored "-Weverything"
#elif defined(_MSC_VER)
#pragma warning(disable : 4702 4244 4456 4457 4100 4701 4703 4996)
#pragma warning(push, 0)
#endif
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#define NANOSVG_IMPLEMENTATION
#include <nanosvg.h>
#define NANOSVGRAST_IMPLEMENTATION   // (the self-test looks at exported pictures)
#include <nanosvgrast.h>
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#endif
