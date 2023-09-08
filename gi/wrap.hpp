#ifndef GI_WRAP_HPP
#define GI_WRAP_HPP

#include "base.hpp"
#include "string.hpp"

#if GI_OPTIONAL
#if __cplusplus >= 201703L
#define GI_OPTIONAL_STRING 1
#define GI_OPTIONAL_CONTAINER 1
#include <optional>
#endif
#endif

namespace gi
{
// object/boxed conversion
template<typename CType, typename TransferType,
    typename CppType = typename traits::cpptype<CType *>::type,
    typename Enable =
        typename std::enable_if<traits::is_wrapper<CppType>::value>::type>
inline typename std::remove_const<CppType>::type
wrap(CType *v, const TransferType &t, const direction_t &w = direction_out)
{
  // should be called with a concrete transfer subtype
  static_assert(!std::is_same<TransferType, transfer_t>::value, "");
  // the class wrap only has to deal with non-const class type
  typedef typename std::remove_const<CppType>::type TNC;
  return CppType::template wrap<TNC>(v, t.value, w.value);
}

// special case; wrap an owned box with full transfer
template<typename CType,
    typename CppType = typename traits::cpptype<CType *>::type,
    typename Enable =
        typename std::enable_if<traits::is_boxed<CppType>::value>::type,
    typename TNC = typename std::remove_const<CppType>::type>
inline TNC
wrap(CType *v, const transfer_full_t &, const direction_t & = direction_out)
{
  return CppType::template wrap<TNC>(v);
}

// special case; wrap a unowned box (that is, transfer none) to the Ref type
template<typename CType,
    typename CppType = typename traits::cpptype<CType *>::type,
    typename Enable =
        typename std::enable_if<traits::is_boxed<CppType>::value>::type,
    typename RefType = typename traits::reftype<
        typename std::remove_const<CppType>::type>::type>
inline RefType
wrap(CType *v, const transfer_none_t &, const direction_t & = direction_out)
{
  // unowned and no copy in all cases
  return RefType::template wrap<RefType>(v);
}

// special case; unwrap a floating ref as output (only for GObject)
// (see also e.g. https://bugzilla.gnome.org/show_bug.cgi?id=693393)
template<typename T,
    typename std::remove_reference<T>::type::BaseObjectType * = nullptr,
    typename std::enable_if<!traits::is_reftype<T>::value>::type * = nullptr>
inline typename traits::ctype<T>::type
unwrap(T &&v, const transfer_none_t &, const direction_out_t &)
{
  static_assert(traits::is_object<typename std::decay<T>::type>::value,
      "transfer floating on non-GObject");
  // add a floating ref
  return (typename traits::ctype<T>::type)v.gobj_float_();
}

// likewise special case; unwrap a ref holder in case of transfer none
// but do not allow a transfer none for owning box
// (as the owning wrapper might destruct and then there is nothing left)
template<typename T,
    typename std::remove_reference<T>::type::BaseObjectType * = nullptr,
    typename std::enable_if<traits::is_reftype<T>::value>::type * = nullptr>
inline typename traits::ctype<T>::type
unwrap(T &&v, const transfer_none_t &, const direction_out_t &)
{
  return v.gobj_();
}

template<typename T,
    typename std::remove_reference<T>::type::BaseObjectType * = nullptr>
inline typename traits::ctype<T>::type
unwrap(T &&v, const transfer_none_t &, const direction_in_t &)
{
  return v.gobj_();
}

namespace detail
{
// lvalue
template<typename T,
    typename std::enable_if<!traits::is_boxed<T>::value>::type * = nullptr>
inline typename traits::ctype<T>::type
unwrap(const T &v, const transfer_full_t &, const direction_t &, std::true_type)
{
  // no implicit copy for boxed; should end up in other case
  static_assert(!traits::is_boxed<T>::value, "boxed copy");
  return v.gobj_copy_();
}

// rvalue
template<typename T,
    typename std::enable_if<!traits::is_reftype<T>::value>::type * = nullptr>
inline typename traits::ctype<T>::type
unwrap(T &&v, const transfer_full_t &, const direction_t &, std::false_type)
{
  // in case of wrapper/object;
  // release only provided on base case with void* return
  return (typename traits::ctype<T>::type)v.release_();
}

} // namespace detail

template<typename T, typename std::decay<T>::type::BaseObjectType * = nullptr>
inline typename traits::ctype<T>::type
unwrap(T &&v, const transfer_full_t &t, const direction_t &d = direction_dummy)
{
  // universal reference dispatch
  return detail::unwrap(
      std::forward<T>(v), t, d, std::is_lvalue_reference<T>());
}

// container types
template<typename T, typename Transfer,
    typename std::decay<T>::type::_detail::DataType * = nullptr>
inline typename std::decay<T>::type::_detail::DataType
unwrap(T &&v, const Transfer &t, const direction_t &d = direction_dummy)
{
  // universal reference dispatch
  return std::forward<T>(v)._unwrap(t, d);
}

// to wrap a container, the target wrapped type needs to be explicitly specified
// (in particular the contained element type)
// (target type should be decay'ed type)

// generic case, let wrap take care of it (usually no target type is needed)
template<typename TargetType, typename CType, typename Transfer,
    typename Direction,
    decltype(wrap(std::declval<typename std::decay<CType>::type>(), Transfer(),
        Direction())) * = nullptr>
TargetType
wrap_to(CType v, const Transfer &t, const Direction &d)
{
  static_assert(traits::is_decayed<TargetType>::value, "");
  return wrap(v, t, d);
}

// container case
template<typename TargetType, typename CType, typename Transfer,
    typename TargetType::_detail::DataType * = nullptr>
TargetType
wrap_to(CType v, const Transfer &t, const direction_t & = direction_dummy)
{
  static_assert(traits::is_decayed<TargetType>::value, "");
  return TargetType::template _wrap<TargetType>(v, t);
}

// container size case
template<typename TargetType, typename CType, typename Transfer,
    typename TargetType::_detail::DataType * = nullptr>
TargetType
wrap_to(
    CType v, int s, const Transfer &t, const direction_t & = direction_dummy)
{
  static_assert(traits::is_decayed<TargetType>::value, "");
  return TargetType::template _wrap<TargetType>(v, s, t);
}

#if 0
// string conversion
inline std::string
wrap(const char *v, const transfer_none_t &,
    const direction_t & = direction_dummy)
{
  return detail::make_string(v);
}

// actually should not accept const input (as it makes no sense for full
// transfer) but let's go the runtime way and not mind that too much (code
// generation will warn though)
inline std::string
wrap(const char *v, const transfer_full_t &,
    const direction_t & = direction_dummy)
{
  // a custom type that would allow direct mem transfer might be nice
  // but that might be too nifty and create yet-another-string-type
  std::string s;
  if (v) {
    s = v;
    g_free((char *)v);
  }
  return s;
}
#else
// string conversion
inline gi::cstring_v
wrap(const char *v, const transfer_none_t &,
    const direction_t & = direction_dummy)
{
  return cstring_v(v);
}

// actually should not accept const input (as it makes no sense for full
// transfer) but let's go the runtime way and not mind that too much (code
// generation will warn though)
inline gi::cstring
wrap(const char *v, const transfer_full_t &,
    const direction_t & = direction_dummy)
{
  // as said, never mind const
  return cstring{(char *)v, transfer_full};
}
#endif

// return const here;
// + wrapped function call is force-casted anyway
// + transfer full on callback return is not allowed in this case
inline const gchar *
unwrap(const std::string &v, const transfer_none_t &,
    const direction_t & = direction_dummy)
{
  return v.c_str();
}

inline const gchar *
unwrap(const detail::optional_string &v, const transfer_none_t &,
    const direction_t & = direction_dummy)
{
  return v.empty() ? nullptr : v.c_str();
}

template<typename Transfer>
inline const gchar *
unwrap(const detail::cstr<Transfer> &v, const transfer_none_t &,
    const direction_t & = direction_dummy)
{
  return v.c_str();
}

inline gchar *
unwrap(const std::string &v, const transfer_full_t &,
    const direction_t & = direction_dummy)
{
  return g_strdup(v.c_str());
}

inline gchar *
unwrap(const detail::optional_string &v, const transfer_full_t &,
    const direction_t & = direction_dummy)
{
  return v.empty() ? nullptr : g_strdup(v.c_str());
}

template<typename Transfer>
inline gchar *
unwrap(const gi::detail::cstr<Transfer> &v, const transfer_full_t &,
    const direction_t & = direction_dummy)
{
  return g_strdup(v.c_str());
}

inline gchar *
unwrap(gi::cstring &&v, const transfer_full_t &,
    const direction_t & = direction_dummy)
{
  return v.release_();
}

#if GI_OPTIONAL_STRING
template<typename T>
using optional = std::optional<T>;

// similarly so for a nullable char*
// that is, one that has been explicitly marked as such
inline gi::optional<std::string>
wrap(const char *v, const transfer_none_t &, const direction_opt_t &)
{
  if (v) {
    return std::string(v);
  } else {
    return {};
  }
}

inline gi::optional<std::string>
wrap(const char *v, const transfer_full_t &, const direction_opt_t &)
{
  // a custom type that would allow direct mem transfer might be nice
  // but that might be too nifty and create yet-another-string-type
  if (v) {
    std::string s = v;
    g_free((char *)v);
    return s;
  } else {
    return {};
  }
}

inline const gchar *
unwrap(const gi::optional<std::string> &v, const transfer_none_t &,
    const direction_t & = direction_dummy)
{
  return v ? v.value().c_str() : nullptr;
}

inline const gchar *
unwrap(const gi::optional<std::string> &v, const transfer_full_t &,
    const direction_t & = direction_dummy)
{
  return v ? g_strdup(v.value().c_str()) : nullptr;
}
#else
// ensure gi::optional is always defined
// but it is a no-op unless C++17 with --optional
template<typename T>
using optional = T;
// NOTE above methods not needed in this case
// either they will fallback to a more general wrap (direction_t)
// or the unwrap would conflict (as the type is not really different
#endif

// enum conversion
template<typename T,
    typename std::enable_if<std::is_enum<T>::value>::type * = nullptr>
inline typename traits::cpptype<T>::type
wrap(T v, const transfer_t & = transfer_dummy,
    const direction_t & = direction_dummy)
{
  return (typename traits::cpptype<T>::type)v;
}

template<typename T,
    typename std::enable_if<std::is_enum<T>::value>::type * = nullptr>
inline typename traits::ctype<T>::type
unwrap(T v, const transfer_t & = transfer_dummy,
    const direction_t & = direction_dummy)
{
  return (typename traits::ctype<T>::type)v;
}

// plain basic pass along
template<typename T,
    typename std::enable_if<traits::is_basic<T>::value>::type * = nullptr>
inline T
wrap(T v, const transfer_t & = transfer_dummy,
    const direction_t & = direction_dummy)
{
  return v;
}

template<typename T,
    typename std::enable_if<traits::is_basic<T>::value>::type * = nullptr>
inline T
unwrap(T v, const transfer_t & = transfer_dummy,
    const direction_t & = direction_dummy)
{
  return v;
}

// callback conversion
// async or destroy-notify;
// signature forces copy, and std::move is used in unwrap call
template<typename T,
    typename std::remove_reference<T>::type::CallbackWrapperType * = nullptr>
inline typename std::remove_reference<T>::type::CallbackWrapperType
unwrap(T &&v, const transfer_t & = transfer_dummy)
{
  return typename std::remove_reference<T>::type::CallbackWrapperType(
      std::forward<T>(v));
}

// call or destroy-notify scope
template<typename T>
inline typename std::remove_reference<T>::type::template wrapper_type<false> *
unwrap(T &&v, const scope_t &)
{
  return new
      typename std::remove_reference<T>::type::template wrapper_type<false>(
          std::forward<T>(v));
}

// async scope
template<typename T>
inline typename std::remove_reference<T>::type::template wrapper_type<true> *
unwrap(T &&v, const scope_async_t &)
{
  return new
      typename std::remove_reference<T>::type::template wrapper_type<true>(
          std::forward<T>(v));
}

// dynamic GType casting within GObject/interface hierarchy
template<typename T, typename I,
    typename std::enable_if<
        traits::is_object<T>::value &&
        traits::is_object<typename std::decay<I>::type>::value>::type * =
        nullptr>
inline T
object_cast(I &&t)
{
  if (!t || !g_type_is_a(t.gobj_type_(), T::get_type_())) {
    return T();
  } else {
    return wrap((typename T::BaseObjectType *)t.gobj_copy_(), transfer_full,
        direction_dummy);
  }
}

} // namespace gi

#endif // GI_WRAP_HPP
