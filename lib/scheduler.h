#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "any.h"
#include "type_traits.h"

template <bool IsMemberFunctionPointer>
struct CallHelper {
  template <typename Callable, typename T1, typename T2>
  static auto call(Callable&& callable, T1&& arg1, T2&& arg2) {
    return callable(std::forward<T1>(arg1), std::forward<T2>(arg2));
  }

  template <typename Callable, typename T1, typename T2, typename T3>
  static auto call(Callable&& callable, T1&& arg1, T2&& arg2, T3&& arg3) {
    return callable(std::forward<T1>(arg1), std::forward<T2>(arg2),
                    std::forward<T3>(arg3));
  }
};

template <>
struct CallHelper<true> {
  template <typename Callable, typename T1, typename T2>
  static auto call(Callable&& callable, T1&& arg1, T2&& arg2) {
    return (arg1.*callable)(std::forward<T2>(arg2));
  }

  template <typename Callable, typename T1, typename T2, typename T3>
  static auto call(Callable&& callable, T1&& arg1, T2&& arg2, T3&& arg3) {
    return (arg1.*callable)(std::forward<T2>(arg2), std::forward<T3>(arg3));
  }
};

class TTaskScheduler;

template <typename Callable, typename Arg1, typename Arg2>
class Task2;

template <typename Callable, typename Arg1, typename Arg2>
class Task2Void;

template <typename Class, typename RetType, typename Arg>
class MemberTask;

template <typename Class, typename Arg>
class MemberTaskVoid;

template <typename T>
struct IsFuture;

template <typename... Args>
class ArgPack;

template <typename Callable, typename... Args>
class TaskN;

class TTaskScheduler {
 public:
  using TaskId = size_t;

  template <typename T>
  class Future {
   public:
    using value_type = T;
    explicit Future(TaskId id) : id_(id) {}
    TaskId getId() const { return id_; }

   private:
    TaskId id_;
  };

  class ITask {
   public:
    virtual ~ITask() = default;
    virtual Any execute(TTaskScheduler* scheduler) = 0;
    virtual std::vector<TaskId> getDependencies() const = 0;
    virtual bool returnsVoid() const = 0;
    virtual std::string getName() const { return "ITask"; }
  };

 private:
  template <typename T>
  struct IsFuture {
    template <typename U>
    static constexpr auto test(int)
        -> decltype(std::declval<U>().getId(), true_type()) {
      return true_type();
    }

    template <typename U>
    static constexpr false_type test(...) {
      return false_type();
    }

    static constexpr bool value = decltype(test<T>(0))::value;
  };

  template <typename T, typename = void>
  struct FutureValueType {
    using type = T;
  };

  template <typename T>
  struct FutureValueType<T, typename enable_if<IsFuture<T>::value>::type> {
    using type = typename T::value_type;
  };

  template <typename Callable>
  class Task0 : public ITask {
   public:
    explicit Task0(Callable callable) : callable_(callable) {}

    Any execute(TTaskScheduler*) override {
      auto result = callable_();
      return result;
    }

    std::vector<TaskId> getDependencies() const override { return {}; }

    bool returnsVoid() const override { return false; }

    std::string getName() const override { return "Task0"; }

   private:
    Callable callable_;
  };

  template <typename Callable>
  class Task0Void : public ITask {
   public:
    explicit Task0Void(Callable callable) : callable_(callable) {}

    Any execute(TTaskScheduler*) override {
      callable_();
      return Any::createVoid();
    }

    std::vector<TaskId> getDependencies() const override { return {}; }

    bool returnsVoid() const override { return true; }

    std::string getName() const override { return "Task0Void"; }

   private:
    Callable callable_;
  };

  template <typename Callable, typename Arg>
  class Task1 : public ITask {
   public:
    Task1(Callable callable, Arg arg)
        : callable_(callable), arg_(arg), dependencies_() {
      collectDependencies();
    }

    Any execute(TTaskScheduler* scheduler) override {
      if constexpr (IsFuture<typename remove_reference<Arg>::type>::value) {
        using ValueType = typename remove_reference<Arg>::type::value_type;
        ValueType value = scheduler->getResult<ValueType>(arg_.getId());
        if constexpr (is_void<decltype(callable_(value))>::value) {
          callable_(value);
          return Any::createVoid();
        } else {
          auto result = callable_(value);
          return Any(result);
        }
      } else {
        if constexpr (is_void<decltype(callable_(arg_))>::value) {
          callable_(arg_);
          return Any::createVoid();
        } else {
          auto result = callable_(arg_);
          return Any(result);
        }
      }
    }

    std::vector<TaskId> getDependencies() const override {
      return dependencies_;
    }

    bool returnsVoid() const override {
      if constexpr (IsFuture<typename remove_reference<Arg>::type>::value) {
        using ValueType = typename remove_reference<Arg>::type::value_type;
        return is_void<decltype(callable_(std::declval<ValueType>()))>::value;
      } else {
        return is_void<decltype(callable_(arg_))>::value;
      }
    }

    std::string getName() const override { return "Task1"; }

   private:
    Callable callable_;
    Arg arg_;
    std::vector<TaskId> dependencies_;

    void collectDependencies() {
      if constexpr (IsFuture<typename remove_reference<Arg>::type>::value) {
        dependencies_.push_back(arg_.getId());
      }
    }
  };

  template <typename F, typename... Args>
  struct ReturnTypeHelper {
    template <typename U,
              typename = decltype(std::declval<U>()(std::declval<Args>()...))>
    static auto test(int)
        -> decltype(std::declval<U>()(std::declval<Args>()...));

    template <typename>
    static void test(...);

    using type = decltype(test<F>(0));
  };

  template <typename R, typename... Args>
  struct ReturnTypeHelper<R (*)(Args...), Args...> {
    using type = R;
  };

  template <typename C, typename R, typename... Args>
  struct ReturnTypeHelper<R (C::*)(Args...), C, Args...> {
    using type = R;
  };

  template <typename C, typename R, typename... Args>
  struct ReturnTypeHelper<R (C::*)(Args...) const, C, Args...> {
    using type = R;
  };

  template <typename F, typename... Args>
  using ReturnType = typename ReturnTypeHelper<F, Args...>::type;

  template <typename F, typename... Args>
  struct ReturnsVoid {
    enum { value = is_void<ReturnType<F, Args...>>::value };
  };

  std::unordered_map<TaskId, std::unique_ptr<ITask>> tasks_;
  std::unordered_map<TaskId, Any> results_;
  TaskId nextId_ = 0;

  bool hasTask(TaskId id) const { return tasks_.find(id) != tasks_.end(); }

  bool hasResult(TaskId id) const {
    return results_.find(id) != results_.end();
  }

  bool taskReturnsVoid(TaskId id) const {
    auto it = tasks_.find(id);
    return it != tasks_.end() && it->second->returnsVoid();
  }

  void executeTask(TaskId id) {
    if (results_.find(id) != results_.end()) {
      return;
    }

    if (tasks_.find(id) == tasks_.end()) {
      return;
    }

    auto& task = tasks_[id];
    auto dependencies = task->getDependencies();
    for (auto depId : dependencies) {
      executeTask(depId);
    }

    results_[id] = task->execute(this);
  }

 public:
  TTaskScheduler() = default;

  template <typename Callable>
  typename enable_if<!ReturnsVoid<Callable>::value, TaskId>::type add(
      Callable&& callable) {
    TaskId id = nextId_++;
    auto task =
        std::make_unique<Task0<Callable>>(std::forward<Callable>(callable));
    tasks_[id] = std::move(task);
    return id;
  }

  template <typename Callable>
  typename enable_if<ReturnsVoid<Callable>::value, TaskId>::type add(
      Callable&& callable) {
    TaskId id = nextId_++;
    auto task =
        std::make_unique<Task0Void<Callable>>(std::forward<Callable>(callable));
    tasks_[id] = std::move(task);
    return id;
  }

  template <typename Callable, typename Arg>
  typename enable_if<!ReturnsVoid<Callable, Arg>::value, TaskId>::type add(
      Callable&& callable, Arg&& arg) {
    TaskId id = nextId_++;
    auto task = std::make_unique<Task1<Callable, Arg>>(
        std::forward<Callable>(callable), std::forward<Arg>(arg));
    tasks_[id] = std::move(task);
    return id;
  }

  template <typename Callable, typename Arg>
  typename enable_if<ReturnsVoid<Callable, Arg>::value, TaskId>::type add(
      Callable&& callable, Arg&& arg) {
    TaskId id = nextId_++;
    auto task = std::make_unique<Task1<Callable, Arg>>(
        std::forward<Callable>(callable), std::forward<Arg>(arg));
    tasks_[id] = std::move(task);
    return id;
  }

  template <typename Callable, typename Arg1, typename Arg2>
  struct IsVoidCall {
    template <typename C, typename A1, typename A2>
    static auto test(int) -> typename is_void<decltype(std::declval<C>()(
        std::declval<typename conditional<
            IsFuture<typename remove_reference<A1>::type>::value,
            typename remove_reference<A1>::type::value_type, A1>::type>(),
        std::declval<typename conditional<
            IsFuture<typename remove_reference<A2>::type>::value,
            typename remove_reference<A2>::type::value_type, A2>::type>()))>::
        type;

    template <typename, typename, typename>
    static auto test(...) -> false_type;

    template <typename C, typename Class, typename A1>
    static auto testMember(int) ->
        typename is_void<decltype((std::declval<Class>().*std::declval<C>())(
            std::declval<typename conditional<
                IsFuture<typename remove_reference<A1>::type>::value,
                typename remove_reference<A1>::type::value_type,
                A1>::type>()))>::type;

    template <typename, typename, typename>
    static auto testMember(...) -> false_type;

    static constexpr bool value =
        is_member_function_pointer<typename decay<Callable>::type>::value
            ? decltype(testMember<Callable, Arg1, Arg2>(0))::value
            : decltype(test<Callable, Arg1, Arg2>(0))::value;
  };

  template <typename Callable, typename Arg1, typename Arg2>
  TaskId add(Callable&& callable, Arg1&& arg1, Arg2&& arg2) {
    TaskId id = nextId_++;

    if constexpr (IsVoidCall<Callable, Arg1, Arg2>::value) {
      auto task = std::make_unique<Task2Void<Callable, Arg1, Arg2>>(
          std::forward<Callable>(callable), std::forward<Arg1>(arg1),
          std::forward<Arg2>(arg2));
      tasks_[id] = std::move(task);
    } else {
      auto task = std::make_unique<Task2<Callable, Arg1, Arg2>>(
          std::forward<Callable>(callable), std::forward<Arg1>(arg1),
          std::forward<Arg2>(arg2));
      tasks_[id] = std::move(task);
    }

    return id;
  }

  template <typename Class, typename RetType, typename Arg>
  TaskId add(RetType (Class::*fn)(Arg) const, const Class& obj, Arg&& arg) {
    return add(fn, obj, std::forward<Arg>(arg));
  }

  template <typename Class, typename Arg>
  TaskId add(void (Class::*fn)(Arg) const, const Class& obj, Arg&& arg) {
    return add(fn, obj, std::forward<Arg>(arg));
  }

  template <typename Callable, typename... Args>
  struct IsVariadicVoidCall {
    template <typename C, typename... As>
    static auto test(int) -> typename is_void<decltype(std::declval<C>()(
        std::declval<typename conditional<
            IsFuture<typename remove_reference<As>::type>::value,
            typename remove_reference<As>::type::value_type,
            As>::type>()...))>::type;

    template <typename, typename...>
    static auto test(...) -> false_type;

    static constexpr bool value = decltype(test<Callable, Args...>(0))::value;
  };

  template <typename Callable, typename... Args>
  TaskId add(Callable&& callable, Args&&... args) {
    TaskId id = nextId_++;
    auto task = std::make_unique<TaskN<Callable, Args...>>(
        std::forward<Callable>(callable), std::forward<Args>(args)...);
    tasks_[id] = std::move(task);
    return id;
  }

  template <typename T>
  Future<T> getFutureResult(TaskId id) {
    if (!hasTask(id)) {
      return Future<T>(0);
    }

    return Future<T>(id);
  }

  template <typename T>
  T getResult(TaskId id) {
    if (!hasTask(id)) {
      if constexpr (is_void<T>::value) {
        return;
      } else {
        return T{};
      }
    }

    if (!hasResult(id)) {
      executeTask(id);
    }

    if constexpr (is_void<T>::value) {
      return;
    } else {
      if (taskReturnsVoid(id) && is_arithmetic<T>::value) {
        return T{};
      }

      if (results_[id].isVoid() && is_arithmetic<T>::value) {
        return T{};
      }

      if constexpr (is_arithmetic<T>::value) {
        if (results_[id].isType<float>() && !is_same<T, float>::value) {
          float value = results_[id].cast<float>();
          return static_cast<T>(value);
        } else if (results_[id].isType<double>() &&
                   !is_same<T, double>::value) {
          double value = results_[id].cast<double>();
          return static_cast<T>(value);
        } else if (results_[id].isType<int>() && !is_same<T, int>::value) {
          int value = results_[id].cast<int>();
          return static_cast<T>(value);
        }
      }

      auto result = results_[id].cast<T>();
      return result;
    }
  }

  void executeAll() {
    for (const auto& [id, task] : tasks_) {
      if (results_.find(id) == results_.end()) {
        executeTask(id);
      }
    }
  }

  void printAllResults() {}

  void execute() {
    for (const auto& [id, task] : tasks_) {
      if (results_.find(id) == results_.end()) {
        results_[id] = task->execute(this);
      }
    }
  }
};

template <typename T>
struct IsFuture {
  template <typename U>
  static constexpr auto test(int)
      -> decltype(std::declval<U>().getId(), true_type()) {
    return true_type();
  }

  template <typename U>
  static constexpr false_type test(...) {
    return false_type();
  }

  static constexpr bool value = decltype(test<T>(0))::value;
};

template <typename... Args>
class ArgPack;

template <>
class ArgPack<> {
 public:
  ArgPack() = default;

  template <typename Callable>
  auto call(Callable&& callable, TTaskScheduler*) const {
    if constexpr (is_void<decltype(callable())>::value) {
      callable();
      return 0;
    } else {
      auto result = callable();
      return result;
    }
  }

  void collectDependencies(std::vector<TTaskScheduler::TaskId>&) {}
};

template <typename First, typename... Rest>
class ArgPack<First, Rest...> {
 public:
  ArgPack(First first, Rest... rest) : first_(first), rest_(rest...) {}

  template <typename Callable>
  auto call(Callable&& callable, TTaskScheduler* scheduler) const {
    using FirstType = typename remove_reference<First>::type;
    if constexpr (IsFuture<FirstType>::value) {
      using ValueType = typename FirstType::value_type;
      ValueType resolvedFirst = scheduler->getResult<ValueType>(first_.getId());
      return callWithRest(callable, scheduler, resolvedFirst);
    } else {
      return callWithRest(callable, scheduler, first_);
    }
  }

  void collectDependencies(std::vector<TTaskScheduler::TaskId>& dependencies) {
    collectDependency(dependencies, first_);
    rest_.collectDependencies(dependencies);
  }

 private:
  First first_;
  ArgPack<Rest...> rest_;

  template <typename Callable, typename ResolvedFirst>
  auto callWithRest(Callable&& callable, TTaskScheduler* scheduler,
                    ResolvedFirst&& resolvedFirst) const {
    return rest_.call(
        [&callable, &resolvedFirst](auto&&... args) {
          if constexpr (is_member_function_pointer<
                            typename decay<Callable>::type>::value) {
            if constexpr (is_void<decltype((resolvedFirst.*callable)(
                              std::forward<decltype(args)>(args)...))>::value) {
              (resolvedFirst.*callable)(std::forward<decltype(args)>(args)...);
              return 0;
            } else {
              auto result = (resolvedFirst.*
                             callable)(std::forward<decltype(args)>(args)...);
              return result;
            }
          } else {
            if constexpr (is_void<decltype(callable(
                              resolvedFirst,
                              std::forward<decltype(args)>(args)...))>::value) {
              callable(resolvedFirst, std::forward<decltype(args)>(args)...);
              return 0;
            } else {
              auto result = callable(resolvedFirst,
                                     std::forward<decltype(args)>(args)...);
              return result;
            }
          }
        },
        scheduler);
  }

  template <typename T>
  auto collectDependency(std::vector<TTaskScheduler::TaskId>& dependencies,
                         const T& arg) ->
      typename enable_if<IsFuture<typename remove_reference<T>::type>::value,
                         void>::type {
    dependencies.push_back(arg.getId());
  }

  template <typename T>
  auto collectDependency(std::vector<TTaskScheduler::TaskId>&, const T&) ->
      typename enable_if<!IsFuture<typename remove_reference<T>::type>::value,
                         void>::type {}
};

template <typename Callable, typename... Args>
class TaskN : public TTaskScheduler::ITask {
 private:
  Callable callable_;
  ArgPack<Args...> args_;
  std::vector<TTaskScheduler::TaskId> dependencies_;

 public:
  TaskN(Callable callable, Args... args)
      : callable_(callable), args_(args...), dependencies_() {
    args_.collectDependencies(dependencies_);
  }

  Any execute(TTaskScheduler* scheduler) override {
    if constexpr (is_void<decltype(args_.call(callable_, scheduler))>::value) {
      args_.call(callable_, scheduler);
      return Any::createVoid();
    } else {
      auto result = args_.call(callable_, scheduler);
      return Any(result);
    }
  }

  std::vector<TTaskScheduler::TaskId> getDependencies() const override {
    return dependencies_;
  }

  bool returnsVoid() const override {
    return is_void<decltype(args_.call(
        callable_, std::declval<TTaskScheduler*>()))>::value;
  }

  std::string getName() const override { return "TaskN"; }
};

template <typename Callable, typename Arg1, typename Arg2>
class Task2 : public TTaskScheduler::ITask {
 private:
  Callable callable_;
  Arg1 arg1_;
  Arg2 arg2_;
  std::vector<TTaskScheduler::TaskId> dependencies_;

 public:
  Task2(Callable callable, Arg1 arg1, Arg2 arg2)
      : callable_(callable), arg1_(arg1), arg2_(arg2), dependencies_() {
    collectDependencies();
  }

  Any execute(TTaskScheduler* scheduler) override {
    if constexpr (IsFuture<typename remove_reference<Arg1>::type>::value &&
                  IsFuture<typename remove_reference<Arg2>::type>::value) {
      auto value1 = getFutureValue(scheduler, arg1_);
      auto value2 = getFutureValue(scheduler, arg2_);

      if constexpr (is_void<
                        decltype(CallHelper<is_member_function_pointer<
                                     typename decay<Callable>::type>::value>::
                                     call(std::declval<Callable>(), value1,
                                          value2))>::value) {
        CallHelper<is_member_function_pointer<
            typename decay<Callable>::type>::value>::call(callable_, value1,
                                                          value2);
        return Any::createVoid();
      } else {
        auto result = CallHelper<is_member_function_pointer<
            typename decay<Callable>::type>::value>::call(callable_, value1,
                                                          value2);
        return Any(result);
      }
    } else if constexpr (IsFuture<
                             typename remove_reference<Arg1>::type>::value) {
      auto value1 = getFutureValue(scheduler, arg1_);

      if constexpr (is_void<
                        decltype(CallHelper<is_member_function_pointer<
                                     typename decay<Callable>::type>::value>::
                                     call(std::declval<Callable>(), value1,
                                          std::declval<Arg2>()))>::value) {
        CallHelper<is_member_function_pointer<
            typename decay<Callable>::type>::value>::call(callable_, value1,
                                                          arg2_);
        return Any::createVoid();
      } else {
        auto result = CallHelper<is_member_function_pointer<
            typename decay<Callable>::type>::value>::call(callable_, value1,
                                                          arg2_);
        return Any(result);
      }
    } else if constexpr (IsFuture<
                             typename remove_reference<Arg2>::type>::value) {
      auto value2 = getFutureValue(scheduler, arg2_);

      if constexpr (is_void<
                        decltype(CallHelper<is_member_function_pointer<
                                     typename decay<Callable>::type>::value>::
                                     call(std::declval<Callable>(),
                                          std::declval<Arg1>(),
                                          value2))>::value) {
        CallHelper<is_member_function_pointer<
            typename decay<Callable>::type>::value>::call(callable_, arg1_,
                                                          value2);
        return Any::createVoid();
      } else {
        auto result = CallHelper<is_member_function_pointer<
            typename decay<Callable>::type>::value>::call(callable_, arg1_,
                                                          value2);
        return Any(result);
      }
    } else {
      if constexpr (is_void<
                        decltype(CallHelper<is_member_function_pointer<
                                     typename decay<Callable>::type>::value>::
                                     call(std::declval<Callable>(),
                                          std::declval<Arg1>(),
                                          std::declval<Arg2>()))>::value) {
        CallHelper<is_member_function_pointer<
            typename decay<Callable>::type>::value>::call(callable_, arg1_,
                                                          arg2_);
        return Any::createVoid();
      } else {
        auto result = CallHelper<is_member_function_pointer<
            typename decay<Callable>::type>::value>::call(callable_, arg1_,
                                                          arg2_);
        return Any(result);
      }
    }
  }

  std::vector<TTaskScheduler::TaskId> getDependencies() const override {
    return dependencies_;
  }

  bool returnsVoid() const override {
    if constexpr (IsFuture<typename remove_reference<Arg1>::type>::value &&
                  IsFuture<typename remove_reference<Arg2>::type>::value) {
      return is_void<
          decltype(CallHelper<is_member_function_pointer<
                       typename decay<Callable>::type>::value>::
                       call(std::declval<Callable>(),
                            std::declval<typename remove_reference<
                                typename remove_reference<
                                    Arg1>::type::value_type>::type>(),
                            std::declval<typename remove_reference<
                                typename remove_reference<
                                    Arg2>::type::value_type>::type>()))>::value;
    } else if constexpr (IsFuture<
                             typename remove_reference<Arg1>::type>::value) {
      return is_void<decltype(CallHelper<is_member_function_pointer<
                                  typename decay<Callable>::type>::value>::
                                  call(std::declval<Callable>(),
                                       std::declval<typename remove_reference<
                                           typename remove_reference<Arg1>::
                                               type::value_type>::type>(),
                                       std::declval<Arg2>()))>::value;
    } else if constexpr (IsFuture<
                             typename remove_reference<Arg2>::type>::value) {
      return is_void<
          decltype(CallHelper<is_member_function_pointer<
                       typename decay<Callable>::type>::value>::
                       call(std::declval<Callable>(), std::declval<Arg1>(),
                            std::declval<typename remove_reference<
                                typename remove_reference<
                                    Arg2>::type::value_type>::type>()))>::value;
    } else {
      return is_void<decltype(CallHelper<is_member_function_pointer<
                                  typename decay<Callable>::type>::value>::
                                  call(std::declval<Callable>(),
                                       std::declval<Arg1>(),
                                       std::declval<Arg2>()))>::value;
    }
  }

  std::string getName() const override { return "Task2"; }

 private:
  template <typename T>
  typename enable_if<IsFuture<typename remove_reference<T>::type>::value,
                     typename remove_reference<T>::type::value_type>::type
  getFutureValue(TTaskScheduler* scheduler, const T& arg) {
    using ValueType = typename remove_reference<T>::type::value_type;
    return scheduler->getResult<ValueType>(arg.getId());
  }

  template <typename T>
  typename enable_if<!IsFuture<typename remove_reference<T>::type>::value,
                     T>::type
  getFutureValue(TTaskScheduler*, const T& arg) {
    return arg;
  }

  void collectDependencies() {
    if constexpr (IsFuture<typename remove_reference<Arg1>::type>::value) {
      dependencies_.push_back(arg1_.getId());
    }
    if constexpr (IsFuture<typename remove_reference<Arg2>::type>::value) {
      dependencies_.push_back(arg2_.getId());
    }
  }
};

template <typename Callable, typename Arg1, typename Arg2>
class Task2Void : public TTaskScheduler::ITask {
 private:
  Callable callable_;
  Arg1 arg1_;
  Arg2 arg2_;
  std::vector<TTaskScheduler::TaskId> dependencies_;

 public:
  Task2Void(Callable callable, Arg1 arg1, Arg2 arg2)
      : callable_(callable), arg1_(arg1), arg2_(arg2), dependencies_() {
    collectDependencies();
  }

  Any execute(TTaskScheduler* scheduler) override {
    if constexpr (IsFuture<typename remove_reference<Arg1>::type>::value &&
                  IsFuture<typename remove_reference<Arg2>::type>::value) {
      auto value1 = getFutureValue(scheduler, arg1_);
      auto value2 = getFutureValue(scheduler, arg2_);
      CallHelper<is_member_function_pointer<
          typename decay<Callable>::type>::value>::call(callable_, value1,
                                                        value2);
    } else if constexpr (IsFuture<
                             typename remove_reference<Arg1>::type>::value) {
      auto value1 = getFutureValue(scheduler, arg1_);
      CallHelper<is_member_function_pointer<
          typename decay<Callable>::type>::value>::call(callable_, value1,
                                                        arg2_);
    } else if constexpr (IsFuture<
                             typename remove_reference<Arg2>::type>::value) {
      auto value2 = getFutureValue(scheduler, arg2_);
      CallHelper<is_member_function_pointer<
          typename decay<Callable>::type>::value>::call(callable_, arg1_,
                                                        value2);
    } else {
      CallHelper<is_member_function_pointer<
          typename decay<Callable>::type>::value>::call(callable_, arg1_,
                                                        arg2_);
    }
    return Any::createVoid();
  }

  std::vector<TTaskScheduler::TaskId> getDependencies() const override {
    return dependencies_;
  }

  bool returnsVoid() const override { return true; }

  std::string getName() const override { return "Task2Void"; }

 private:
  template <typename T>
  typename enable_if<IsFuture<typename remove_reference<T>::type>::value,
                     typename remove_reference<T>::type::value_type>::type
  getFutureValue(TTaskScheduler* scheduler, const T& arg) {
    using ValueType = typename remove_reference<T>::type::value_type;
    return scheduler->getResult<ValueType>(arg.getId());
  }

  template <typename T>
  typename enable_if<!IsFuture<typename remove_reference<T>::type>::value,
                     T>::type
  getFutureValue(TTaskScheduler*, const T& arg) {
    return arg;
  }

  void collectDependencies() {
    if constexpr (IsFuture<typename remove_reference<Arg1>::type>::value) {
      dependencies_.push_back(arg1_.getId());
    }
    if constexpr (IsFuture<typename remove_reference<Arg2>::type>::value) {
      dependencies_.push_back(arg2_.getId());
    }
  }
};

template <typename Class, typename RetType, typename Arg>
class MemberTask : public TTaskScheduler::ITask {
 public:
  MemberTask(RetType (Class::*fn)(Arg) const, const Class& obj, Arg arg)
      : fn_(fn), obj_(obj), arg_(arg), dependencies_() {
    collectDependencies();
  }

  Any execute(TTaskScheduler* scheduler) override {
    auto resolvedArg = getFutureValue(scheduler, arg_);
    RetType result = (obj_.*fn_)(resolvedArg);
    return Any(result);
  }

  std::vector<TTaskScheduler::TaskId> getDependencies() const override {
    return dependencies_;
  }

  bool returnsVoid() const override { return false; }

  std::string getName() const override { return "MemberTask"; }

 private:
  RetType (Class::*fn_)(Arg) const;
  Class obj_;
  Arg arg_;
  std::vector<TTaskScheduler::TaskId> dependencies_;

  template <typename T>
  typename enable_if<IsFuture<typename remove_reference<T>::type>::value,
                     typename remove_reference<T>::type::value_type>::type
  getFutureValue(TTaskScheduler* scheduler, const T& arg) {
    using ValueType = typename remove_reference<T>::type::value_type;
    return scheduler->getResult<ValueType>(arg.getId());
  }

  template <typename T>
  typename enable_if<!IsFuture<typename remove_reference<T>::type>::value,
                     T>::type
  getFutureValue(TTaskScheduler*, const T& arg) {
    return arg;
  }

  void collectDependencies() {
    if constexpr (IsFuture<typename remove_reference<Arg>::type>::value) {
      dependencies_.push_back(arg_.getId());
    }
  }
};

template <typename Class, typename Arg>
class MemberTaskVoid : public TTaskScheduler::ITask {
 public:
  MemberTaskVoid(void (Class::*fn)(Arg) const, const Class& obj, Arg arg)
      : fn_(fn), obj_(obj), arg_(arg), dependencies_() {
    collectDependencies();
  }

  Any execute(TTaskScheduler* scheduler) override {
    auto resolvedArg = getFutureValue(scheduler, arg_);
    (obj_.*fn_)(resolvedArg);
    return Any::createVoid();
  }

  std::vector<TTaskScheduler::TaskId> getDependencies() const override {
    return dependencies_;
  }

  bool returnsVoid() const override { return true; }

  std::string getName() const override { return "MemberTaskVoid"; }

 private:
  void (Class::*fn_)(Arg) const;
  Class obj_;
  Arg arg_;
  std::vector<TTaskScheduler::TaskId> dependencies_;

  template <typename T>
  typename enable_if<IsFuture<typename remove_reference<T>::type>::value,
                     typename remove_reference<T>::type::value_type>::type
  getFutureValue(TTaskScheduler* scheduler, const T& arg) {
    using ValueType = typename remove_reference<T>::type::value_type;
    return scheduler->getResult<ValueType>(arg.getId());
  }

  template <typename T>
  typename enable_if<!IsFuture<typename remove_reference<T>::type>::value,
                     T>::type
  getFutureValue(TTaskScheduler*, const T& arg) {
    return arg;
  }

  void collectDependencies() {
    if constexpr (IsFuture<typename remove_reference<Arg>::type>::value) {
      dependencies_.push_back(arg_.getId());
    }
  }
};
