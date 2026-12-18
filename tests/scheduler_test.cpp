#include "scheduler.h"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

TEST(SchedulerTest, SimpleTask) {
  TTaskScheduler scheduler;

  auto taskId = scheduler.add([]() { return 42; });
  auto result = scheduler.getResult<int>(taskId);

  EXPECT_EQ(result, 42);
}

TEST(SchedulerTest, VoidTask) {
  TTaskScheduler scheduler;
  bool executed = false;

  auto taskId = scheduler.add([&executed]() { executed = true; });
  scheduler.getResult<void>(taskId);

  EXPECT_TRUE(executed);
}

TEST(SchedulerTest, TaskWithParameter) {
  TTaskScheduler scheduler;

  auto taskId = scheduler.add([](int x) { return x * 2; }, 21);
  auto result = scheduler.getResult<int>(taskId);

  EXPECT_EQ(result, 42);
}

TEST(SchedulerTest, TaskWithFutureParameter) {
  TTaskScheduler scheduler;

  auto task1Id = scheduler.add([]() { return 21; });
  auto future = scheduler.getFutureResult<int>(task1Id);

  auto task2Id = scheduler.add([](int x) { return x * 2; }, future);

  scheduler.executeAll();

  auto result = scheduler.getResult<int>(task2Id);

  EXPECT_EQ(result, 42);
}

TEST(SchedulerTest, MultipleDependentTasks) {
  TTaskScheduler scheduler;

  auto task1Id = scheduler.add([]() { return 10; });
  auto future1 = scheduler.getFutureResult<int>(task1Id);

  auto task2Id = scheduler.add([]() { return 20; });
  auto future2 = scheduler.getFutureResult<int>(task2Id);

  auto task3Id =
      scheduler.add([](int x, int y) { return x + y; }, future1, future2);

  scheduler.executeAll();

  auto result = scheduler.getResult<int>(task3Id);

  EXPECT_EQ(result, 30);
}

TEST(SchedulerTest, TaskChain) {
  TTaskScheduler scheduler;

  auto task1Id = scheduler.add([]() { return 1; });
  auto future1 = scheduler.getFutureResult<int>(task1Id);

  auto task2Id = scheduler.add([](int x) { return x + 1; }, future1);
  auto future2 = scheduler.getFutureResult<int>(task2Id);

  auto task3Id = scheduler.add([](int x) { return x + 1; }, future2);
  auto future3 = scheduler.getFutureResult<int>(task3Id);

  auto task4Id = scheduler.add([](int x) { return x + 1; }, future3);

  scheduler.executeAll();

  auto result = scheduler.getResult<int>(task4Id);
  EXPECT_EQ(result, 4);
}

TEST(SchedulerTest, MemberFunction) {
  class TestClass {
   public:
    int multiply(int x) const { return x * factor; }
    void setMessage(std::string msg) { message = msg; }

    int factor = 2;
    mutable std::string message;
  };

  TTaskScheduler scheduler;
  TestClass testObj;

  auto task1Id = scheduler.add(&TestClass::multiply, testObj, 21);
  auto result = scheduler.getResult<int>(task1Id);
  EXPECT_EQ(result, 42);

  scheduler.add(&TestClass::setMessage, testObj, std::string("Hello"));
  scheduler.executeAll();
  EXPECT_EQ(testObj.message, "Hello");
}

TEST(SchedulerTest, ExecuteAll) {
  TTaskScheduler scheduler;

  std::vector<int> executionOrder;

  auto task1Id = scheduler.add([&executionOrder]() {
    executionOrder.push_back(1);
    return 10;
  });

  auto task2Id = scheduler.add([&executionOrder]() {
    executionOrder.push_back(2);
    return 20;
  });

  auto future1 = scheduler.getFutureResult<int>(task1Id);
  auto future2 = scheduler.getFutureResult<int>(task2Id);

  auto task3Id = scheduler.add(
      [&executionOrder](int x, int y) {
        executionOrder.push_back(3);
        return x + y;
      },
      future1, future2);

  scheduler.executeAll();

  EXPECT_EQ(scheduler.getResult<int>(task1Id), 10);
  EXPECT_EQ(scheduler.getResult<int>(task2Id), 20);
  EXPECT_EQ(scheduler.getResult<int>(task3Id), 30);

  EXPECT_EQ(executionOrder.size(), 3);
  EXPECT_EQ(executionOrder[2], 3);
}

TEST(SchedulerTest, DifferentReturnTypes) {
  TTaskScheduler scheduler;

  auto intTaskId = scheduler.add([]() { return 42; });
  EXPECT_EQ(scheduler.getResult<int>(intTaskId), 42);

  auto floatTaskId = scheduler.add([]() { return 3.14f; });
  EXPECT_FLOAT_EQ(scheduler.getResult<float>(floatTaskId), 3.14f);

  auto doubleTaskId = scheduler.add([]() { return 2.71828; });
  EXPECT_DOUBLE_EQ(scheduler.getResult<double>(doubleTaskId), 2.71828);

  auto stringTaskId = scheduler.add([]() { return std::string("hello"); });
  EXPECT_EQ(scheduler.getResult<std::string>(stringTaskId), "hello");

  auto boolTaskId = scheduler.add([]() { return true; });
  EXPECT_TRUE(scheduler.getResult<bool>(boolTaskId));
}

TEST(SchedulerTest, TypeConversions) {
  TTaskScheduler scheduler;

  auto floatTaskId = scheduler.add([]() { return 3.14f; });
  EXPECT_EQ(scheduler.getResult<int>(floatTaskId), 3);

  auto doubleTaskId = scheduler.add([]() { return 2.71828; });
  EXPECT_FLOAT_EQ(scheduler.getResult<float>(doubleTaskId), 2.71828f);

  auto intTaskId = scheduler.add([]() { return 42; });
  EXPECT_FLOAT_EQ(scheduler.getResult<float>(intTaskId), 42.0f);
}

TEST(SchedulerTest, RejectsInvalidHandles) {
  TTaskScheduler scheduler;
  scheduler.add([] { return 7; });
  EXPECT_THROW(scheduler.getFutureResult<int>(42), std::out_of_range);
  EXPECT_THROW(scheduler.getResult<int>(42), std::out_of_range);
}

TEST(SchedulerTest, ReusesSharedInputsAndSkipsUnrelatedTasks) {
  TTaskScheduler scheduler;
  int calls = 0;
  bool unused = false;
  scheduler.add([&] { unused = true; });
  auto id = scheduler.add([&] { ++calls; return 7; });
  auto value = scheduler.getFutureResult<int>(id);
  auto sum = scheduler.add([](int a, int b) { return a + b; }, value, value);
  EXPECT_EQ(scheduler.getResult<int>(sum), 14);
  EXPECT_EQ(scheduler.getResult<int>(sum), 14);
  EXPECT_EQ(calls, 1);
  EXPECT_FALSE(unused);
}

TEST(SchedulerTest, RetriesOnlyFailedTasks) {
  TTaskScheduler scheduler;
  int calls = 0;
  int tries = 0;
  auto parent = scheduler.add([&] { ++calls; return 6; });
  auto child = scheduler.add([&](int n) {
    if (++tries == 1) throw std::runtime_error("first attempt");
    return n * 7;
  }, scheduler.getFutureResult<int>(parent));
  EXPECT_THROW(scheduler.getResult<int>(child), std::runtime_error);
  EXPECT_EQ(scheduler.getResult<int>(child), 42);
  EXPECT_EQ(calls, 1);
  EXPECT_EQ(tries, 2);
}

TEST(SchedulerTest, ReportsCyclesAndKeepsIndependentTasksRunnable) {
  TTaskScheduler scheduler;
  TTaskScheduler::TaskId id = 0;
  id = scheduler.add([&] { return scheduler.getResult<int>(id); });
  EXPECT_THROW(scheduler.getResult<int>(id), std::logic_error);
  auto independent = scheduler.add([] { return 42; });
  EXPECT_EQ(scheduler.getResult<int>(independent), 42);
}

TEST(SchedulerTest, ResolvesDeepChainsWithoutCallStackGrowth) {
  TTaskScheduler scheduler;
  auto last = scheduler.add([] { return 0; });
  for (int i = 0; i < 25000; ++i) {
    last = scheduler.add([](int n) { return n + 1; },
                         scheduler.getFutureResult<int>(last));
  }
  EXPECT_EQ(scheduler.getResult<int>(last), 25000);
}

TEST(SchedulerTest, OrdinaryObjectsWithIdsAreNotFutures) {
  struct Entity {
    int getId() const { return 11; }
  };
  TTaskScheduler scheduler;
  auto task = scheduler.add([](const Entity& e) { return e.getId(); }, Entity{});
  EXPECT_EQ(scheduler.getResult<int>(task), 11);
}

TEST(SchedulerTest, OwnsTemporaryCallablesAndCopiesFutureHandles) {
  TTaskScheduler scheduler;
  auto source = scheduler.add([p = std::make_unique<int>(21)] { return *p; });
  auto other = scheduler.add([] { return -1; });
  auto future = scheduler.getFutureResult<int>(source);
  auto twice = scheduler.add([](int v) { return 2 * v; }, future);
  future = scheduler.getFutureResult<int>(other);
  EXPECT_EQ(scheduler.getResult<int>(twice), 42);
}

TEST(SchedulerTest, SupportsMemberFunctionsAndMixedArguments) {
  struct Counter {
    int n = 0;
    void increment() { ++n; }
    int sum(int x, int y) const { return n + x + y; }
  };
  TTaskScheduler scheduler;
  Counter counter;
  auto increment = scheduler.add(&Counter::increment, counter);
  scheduler.getResult<void>(increment);
  auto number = scheduler.add([] { return 40; });
  auto sum = scheduler.add(&Counter::sum, counter, 1,
                           scheduler.getFutureResult<int>(number));
  EXPECT_EQ(scheduler.getResult<int>(sum), 42);
  EXPECT_EQ(counter.n, 1);
}
