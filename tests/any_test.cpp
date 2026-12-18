#include "any.h"

#include <gtest/gtest.h>

#include <iostream>
#include <string>

TEST(AnyTest, DefaultConstructor) {
  Any a;
  EXPECT_TRUE(a.isEmpty());
  EXPECT_FALSE(a.isVoid());
}

TEST(AnyTest, ValueConstructor) {
  Any a(42);
  EXPECT_FALSE(a.isEmpty());
  EXPECT_FALSE(a.isVoid());
  EXPECT_EQ(a.type(), typeid(int));
}

TEST(AnyTest, VoidCreation) {
  Any a = Any::createVoid();
  EXPECT_FALSE(a.isEmpty());
  EXPECT_TRUE(a.isVoid());
  EXPECT_EQ(a.type(), typeid(void));
}

TEST(AnyTest, CopyConstructor) {
  Any original(123);
  Any copy(original);

  EXPECT_FALSE(copy.isEmpty());
  EXPECT_FALSE(copy.isVoid());
  EXPECT_EQ(copy.cast<int>(), 123);
}

TEST(AnyTest, MoveConstructor) {
  Any original(456);
  Any moved(std::move(original));

  EXPECT_EQ(moved.type(), typeid(int));
  EXPECT_EQ(moved.cast<int>(), 456);
  EXPECT_TRUE(original.isEmpty());
}

TEST(AnyTest, CopyAssignment) {
  Any original(789);
  Any copy;
  copy = original;

  EXPECT_EQ(copy.type(), typeid(int));
  EXPECT_EQ(copy.cast<int>(), 789);
}

TEST(AnyTest, MoveAssignment) {
  Any original(101112);
  Any moved;
  moved = std::move(original);

  EXPECT_EQ(moved.type(), typeid(int));
  EXPECT_EQ(moved.cast<int>(), 101112);
  EXPECT_TRUE(original.isEmpty());
}

TEST(AnyTest, IsType) {
  Any intValue(42);
  Any floatValue(3.14f);
  Any stringValue(std::string("hello"));

  EXPECT_TRUE(intValue.isType<int>());
  EXPECT_FALSE(intValue.isType<float>());

  EXPECT_TRUE(floatValue.isType<float>());
  EXPECT_FALSE(floatValue.isType<int>());

  EXPECT_TRUE(stringValue.isType<std::string>());
  EXPECT_FALSE(stringValue.isType<int>());
}

TEST(AnyTest, Cast) {
  Any intValue(42);
  Any floatValue(3.14f);
  Any stringValue(std::string("hello"));

  EXPECT_EQ(intValue.cast<int>(), 42);
  EXPECT_EQ(floatValue.cast<float>(), 3.14f);
  EXPECT_EQ(stringValue.cast<std::string>(), "hello");

  EXPECT_EQ(intValue.cast<float>(), static_cast<float>(42));
  EXPECT_EQ(stringValue.cast<int>(), 0);
}

TEST(AnyTest, CastOrDefault) {
  Any intValue(42);

  EXPECT_EQ(intValue.castOrDefault<int>(), 42);
  EXPECT_EQ(intValue.castOrDefault<int>(100), 42);
  EXPECT_EQ(intValue.castOrDefault<float>(1.5f), 1.5f);
  EXPECT_EQ(intValue.castOrDefault<std::string>("default"), "default");
}

TEST(AnyTest, NumericTypes) {
  Any intValue(42);
  Any floatValue(3.14f);
  Any doubleValue(2.71828);

  EXPECT_FLOAT_EQ(floatValue.cast<float>(), 3.14f);
  EXPECT_DOUBLE_EQ(doubleValue.cast<double>(), 2.71828);

  Any intFromFloat(floatValue.cast<int>());
  EXPECT_EQ(intFromFloat.cast<int>(), 3);

  Any floatFromDouble(doubleValue.cast<float>());
  EXPECT_FLOAT_EQ(floatFromDouble.cast<float>(), 2.71828f);
}

TEST(AnyTest, ToString) {
  Any emptyValue;
  Any voidValue = Any::createVoid();
  Any intValue(42);
  Any floatValue(3.14f);
  Any boolValue(true);

  EXPECT_EQ(emptyValue.toString(), "<empty>");
  EXPECT_EQ(voidValue.toString(), "void");
  EXPECT_TRUE(intValue.toString().find("Int(42)") != std::string::npos);
  EXPECT_TRUE(floatValue.toString().find("Float(3.14") != std::string::npos);
  EXPECT_TRUE(boolValue.toString().find("Bool(true)") != std::string::npos);
}

TEST(AnyTest, ConstValuesAreStoredByValue) {
  const int value = 42;
  Any boxed(value);
  EXPECT_EQ(boxed.cast<int>(), 42);
  EXPECT_EQ(boxed.castOrDefault<int>(), 42);
}
