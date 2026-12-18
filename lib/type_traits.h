#pragma once

template <typename T, T v>
struct false_true {
  static constexpr T value = v;
  using value_type = T;
  using type = false_true<T, v>;
  constexpr operator value_type() const noexcept { return value; }
  constexpr value_type operator()() const noexcept { return value; }
};

using true_type = false_true<bool, true>;
using false_type = false_true<bool, false>;

template <bool B, typename T = void>
struct enable_if {};

template <typename T>
struct enable_if<true, T> {
  typedef T type;
};

template <bool B, typename T, typename F>
struct conditional {
  using type = F;
};

template <typename T, typename F>
struct conditional<true, T, F> {
  using type = T;
};

template <typename T>
struct remove_reference {
  typedef T type;
};

template <typename T>
struct remove_reference<T&> {
  typedef T type;
};

template <typename T>
struct remove_reference<T&&> {
  typedef T type;
};

template <typename T>
struct remove_cv {
  using type = T;
};

template <typename T>
struct remove_cv<const T> : remove_cv<T> {};

template <typename T>
struct remove_cv<volatile T> : remove_cv<T> {};

template <typename T>
struct remove_cv<const volatile T> : remove_cv<T> {};

template <typename T>
struct decay {
  using type = typename remove_cv<typename remove_reference<T>::type>::type;
};

template <typename T, typename U>
struct is_same {
  enum { value = false };
};

template <typename T>
struct is_same<T, T> {
  enum { value = true };
};

template <typename T>
struct is_void {
  enum { value = false };
};

template <>
struct is_void<void> {
  enum { value = true };
};

template <typename T>
struct is_arithmetic {
  enum { value = false };
};

template <>
struct is_arithmetic<bool> {
  enum { value = true };
};
template <>
struct is_arithmetic<char> {
  enum { value = true };
};
template <>
struct is_arithmetic<signed char> {
  enum { value = true };
};
template <>
struct is_arithmetic<unsigned char> {
  enum { value = true };
};
template <>
struct is_arithmetic<short> {
  enum { value = true };
};
template <>
struct is_arithmetic<unsigned short> {
  enum { value = true };
};
template <>
struct is_arithmetic<int> {
  enum { value = true };
};
template <>
struct is_arithmetic<unsigned int> {
  enum { value = true };
};
template <>
struct is_arithmetic<long> {
  enum { value = true };
};
template <>
struct is_arithmetic<unsigned long> {
  enum { value = true };
};
template <>
struct is_arithmetic<long long> {
  enum { value = true };
};
template <>
struct is_arithmetic<unsigned long long> {
  enum { value = true };
};

template <>
struct is_arithmetic<float> {
  enum { value = true };
};
template <>
struct is_arithmetic<double> {
  enum { value = true };
};
template <>
struct is_arithmetic<long double> {
  enum { value = true };
};

template <typename T>
struct is_member_function_pointer {
  enum { value = false };
};

template <typename R, typename C, typename... Args>
struct is_member_function_pointer<R (C::*)(Args...)> {
  enum { value = true };
};

template <typename R, typename C, typename... Args>
struct is_member_function_pointer<R (C::*)(Args...) const> {
  enum { value = true };
};

template <typename R, typename C, typename... Args>
struct is_member_function_pointer<R (C::*)(Args...) volatile> {
  enum { value = true };
};

template <typename R, typename C, typename... Args>
struct is_member_function_pointer<R (C::*)(Args...) const volatile> {
  enum { value = true };
};
