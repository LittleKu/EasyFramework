/**
 * @file      : multi_ref_impl.h
 * @author    : LittleKu<kklvzl@gmail.com>
 * @date      : 2026-12-09 01:17:28
 * @brief     : 
 */
#ifndef LIBEF_WRAPPER_MULTI_REF_IMPL_H_
#define LIBEF_WRAPPER_MULTI_REF_IMPL_H_

#include <atomic>
#include <concepts>
#include <type_traits>

#include "libef/include/libef.h"

namespace libef {

namespace detail {

// Both paths to IBaseRef converge only when Interface uses the virtual base.
template <typename Interface>
struct VirtualRefPath : virtual IBaseRef {};

#if defined(__GNUC__) && !defined(__clang__)
// GCC warns about the ambiguity that this probe is designed to detect.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winaccessible-base"
#endif
template <typename Interface>
struct VirtualRefProbe : Interface, VirtualRefPath<Interface> {};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

template <typename Interface>
concept VirtualRefInterface =
    std::derived_from<Interface, IBaseRef> &&
    !std::same_as<std::remove_cv_t<Interface>, IBaseRef> &&
    !std::is_final_v<Interface> &&
    std::is_convertible_v<VirtualRefProbe<Interface>*, IBaseRef*>;

// Each listed interface must be reachable through exactly one listed base.
// For example, listing a derived interface already includes its parent.
template <typename Interface, typename... Bases>
inline constexpr bool kHasSingleInterfacePath =
    (0u + ... + std::is_base_of_v<Interface, Bases>) == 1;

}  // namespace detail

// Interfaces must share IBaseRef as a public virtual base. The shared count
// starts at zero. Grant the first reference before publishing an interface.
template <detail::VirtualRefInterface... Interfaces>
  requires (sizeof...(Interfaces) > 0) &&
           (detail::kHasSingleInterfacePath<Interfaces, Interfaces...> && ...)
class MultiRefImpl : public Interfaces... {
 public:
  void AddRef() const override {
    ref_count_.fetch_add(1, std::memory_order_relaxed);
  }

  bool Release() const override {
    if (!ReleaseRef()) {
      return false;
    }
    delete this;
    return true;
  }

 protected:
  ~MultiRefImpl() override = default;

  // Drops one reference without deleting the object. A custom Release() must
  // finish destruction when this returns true.
  [[nodiscard]] bool ReleaseRef() const {
    return ref_count_.fetch_sub(1, std::memory_order_acq_rel) == 1;
  }

 private:
  mutable std::atomic_int ref_count_{0};
};

}  // namespace libef

#endif  // LIBEF_WRAPPER_MULTI_REF_IMPL_H_
