// 2.132 (docs/PERFORMANCE.md « Une erreur dans une tâche de fond »), Linux: the stack where each C++ exception is
// thrown, kept for the thread that threw it (Tasks.cpp reads it when the exception leaves a task). The program's
// own __cxa_throw comes first in the lookup of the symbols (the C++ library is a shared library there): it notes
// the stack, then calls the library's own, found once with dlsym(RTLD_NEXT). Nothing else changes for a throw.
// Windows does the same with a vectored exception handler (Tasks.cpp); other systems: nothing here.

#include <cstdlib>  // first: what defines __GLIBC__

#if defined(__linux__) && defined(__GLIBC__) && !defined(COSMIC_NO_THROW_HOOK)

#include <dlfcn.h>

#include <typeinfo>

namespace cosmic::task::detail {
void noteThrow(const char* typeName, int skip);
/// Called by installThrowStacks: what makes the linker keep this file from the static library.
bool throwHookLinked() { return true; }
}  // namespace cosmic::task::detail

namespace {
using CxaThrow = void (*)(void*, std::type_info*, void (*)(void*));
CxaThrow realThrow() {
    static CxaThrow real = reinterpret_cast<CxaThrow>(dlsym(RTLD_NEXT, "__cxa_throw"));
    return real;
}
thread_local int t_inside = 0;  // a throw while noting one (never expected): straight to the library
}  // namespace

extern "C" [[noreturn]] void __cxa_throw(void* object, std::type_info* type, void (*destroy)(void*)) {
    CxaThrow real = realThrow();
    if (!real) std::abort();  // no C++ library to throw with: nothing could be thrown anyway
    if (t_inside == 0) {
        ++t_inside;
        cosmic::task::detail::noteThrow(type ? type->name() : nullptr, 1);
        --t_inside;
    }
    real(object, type, destroy);
    __builtin_unreachable();
}

#endif
