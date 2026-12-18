#include "type_traits.h"

#include <gtest/gtest.h>

TEST(TypeTraitsTest, TrueAndFalseType) {
  EXPECT_TRUE(true_type::value);
  EXPECT_FALSE(false_type::value);

  true_type t;
  false_type f;
  EXPECT_TRUE(t());
  EXPECT_FALSE(f());
  EXPECT_TRUE(static_cast<bool>(t));
  EXPECT_FALSE(static_cast<bool>(f));
}

TEST(TypeTraitsTest, EnableIf) {
  using type1 = enable_if<true, int>::type;
  EXPECT_TRUE((is_same<type1, int>::value));
}

TEST(TypeTraitsTest, RemoveReference) {
  EXPECT_TRUE((is_same<remove_reference<int>::type, int>::value));
  EXPECT_TRUE((is_same<remove_reference<int&>::type, int>::value));
  EXPECT_TRUE((is_same<remove_reference<int&&>::type, int>::value));
  EXPECT_TRUE((is_same<remove_reference<const int&>::type, const int>::value));
}

TEST(TypeTraitsTest, Decay) {
  EXPECT_TRUE((is_same<decay<int>::type, int>::value));
  EXPECT_TRUE((is_same<decay<int&>::type, int>::value));
  EXPECT_TRUE((is_same<decay<int&&>::type, int>::value));
  EXPECT_TRUE((is_same<decay<const volatile int&>::type, int>::value));
}

TEST(TypeTraitsTest, IsSame) {
  EXPECT_TRUE((is_same<int, int>::value));
  EXPECT_FALSE((is_same<int, float>::value));
  EXPECT_FALSE((is_same<int, int&>::value));
  EXPECT_TRUE((is_same<float, float>::value));
}

TEST(TypeTraitsTest, IsVoid) {
  EXPECT_TRUE(is_void<void>::value);
  EXPECT_FALSE(is_void<int>::value);
  EXPECT_FALSE(is_void<float>::value);
  EXPECT_FALSE(is_void<void*>::value);
}

TEST(TypeTraitsTest, IsArithmetic) {
  EXPECT_TRUE(is_arithmetic<bool>::value);
  EXPECT_TRUE(is_arithmetic<char>::value);
  EXPECT_TRUE(is_arithmetic<signed char>::value);
  EXPECT_TRUE(is_arithmetic<unsigned char>::value);
  EXPECT_TRUE(is_arithmetic<short>::value);
  EXPECT_TRUE(is_arithmetic<unsigned short>::value);
  EXPECT_TRUE(is_arithmetic<int>::value);
  EXPECT_TRUE(is_arithmetic<unsigned int>::value);
  EXPECT_TRUE(is_arithmetic<long>::value);
  EXPECT_TRUE(is_arithmetic<unsigned long>::value);
  EXPECT_TRUE(is_arithmetic<long long>::value);
  EXPECT_TRUE(is_arithmetic<unsigned long long>::value);
  EXPECT_TRUE(is_arithmetic<float>::value);
  EXPECT_TRUE(is_arithmetic<double>::value);
  EXPECT_TRUE(is_arithmetic<long double>::value);

  EXPECT_FALSE(is_arithmetic<void>::value);
  EXPECT_FALSE(is_arithmetic<int*>::value);
  EXPECT_FALSE(is_arithmetic<std::nullptr_t>::value);
  EXPECT_FALSE(is_arithmetic<struct Test>::value);
}

class TestClass {
 public:
  void method1() {}
  void method2() const {}
  int method3(int x) { return x; }
  int method4(int x) const { return x; }
  void method5(int) volatile {}
  void method6(int) const volatile {}
};

TEST(TypeTraitsTest, IsMemberFunctionPointer) {
  EXPECT_TRUE(
      (is_member_function_pointer<decltype(&TestClass::method1)>::value));
  EXPECT_TRUE(
      (is_member_function_pointer<decltype(&TestClass::method2)>::value));
  EXPECT_TRUE(
      (is_member_function_pointer<decltype(&TestClass::method3)>::value));
  EXPECT_TRUE(
      (is_member_function_pointer<decltype(&TestClass::method4)>::value));
  EXPECT_TRUE(
      (is_member_function_pointer<decltype(&TestClass::method5)>::value));
  EXPECT_TRUE(
      (is_member_function_pointer<decltype(&TestClass::method6)>::value));

  EXPECT_FALSE((is_member_function_pointer<void (*)()>::value));
  EXPECT_FALSE((is_member_function_pointer<int>::value));
  EXPECT_FALSE((is_member_function_pointer<int*>::value));
  EXPECT_FALSE((is_member_function_pointer<TestClass>::value));
}
