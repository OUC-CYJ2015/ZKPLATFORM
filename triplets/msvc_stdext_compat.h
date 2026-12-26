#pragma once
#ifdef __cplusplus
// VS 2026 (MSVC 19.53 / toolset 14.53) removed the legacy stdext checked
// array iterators that Qt 6.5.3 still references in qcompilerdetection.h.
// Provide minimal pass-through shims so Qt 6.5.3 headers compile cleanly
// with the same toolset used by the prebuilt vcpkg dependencies.
#include <cstddef>
#include <iterator>

namespace stdext {

template <class _It>
[[nodiscard]] constexpr _It make_checked_array_iterator(_It __first, std::size_t) noexcept
{
    return __first;
}

template <class _It>
[[nodiscard]] constexpr _It make_unchecked_array_iterator(_It __first) noexcept
{
    return __first;
}

} // namespace stdext
#endif // __cplusplus
