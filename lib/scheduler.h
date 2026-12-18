#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "any.h"
#include "type_traits.h"

class TTaskScheduler {
 public:
  using TaskId = std::size_t;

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

  template <typename Callable, typename... Args>
  TaskId add(Callable&& callable, Args&&... args) {
    std::vector<TaskId> dependencies;
    (collect(dependencies, args), ...);
    auto operation = [fn = std::forward<Callable>(callable),
                      ... resolve = bind(std::forward<Args>(args))](
                         TTaskScheduler& scheduler) mutable -> decltype(auto) {
      return invoke(fn, resolve(scheduler)...);
    };

    auto task = std::make_unique<Task<decltype(operation)>>(
        std::move(operation), std::move(dependencies));
    tasks_.push_back(std::move(task));
    return tasks_.size() - 1;
  }

  template <typename T>
  Future<T> getFutureResult(TaskId id) const {
    validate(id);
    return Future<T>(id);
  }

  template <typename T>
  T getResult(TaskId id) {
    validate(id);
    if (tasks_[id]->state != State::done) {
      executeTask(id);
    }
    if constexpr (!is_void<T>::value) {
      return tasks_[id]->result.cast<T>();
    }
  }

  void executeAll() {
    const auto count = tasks_.size();
    for (TaskId id = 0; id < count; ++id) {
      getResult<void>(id);
    }
  }

  void execute() { executeAll(); }

 private:
  enum class State { pending, running, done };

  struct Entry : ITask {
    explicit Entry(std::vector<TaskId> deps) : dependencies(std::move(deps)) {}
    std::vector<TaskId> getDependencies() const override { return dependencies; }

    std::vector<TaskId> dependencies;
    Any result;
    State state = State::pending;
  };

  template <typename Operation>
  struct Task final : Entry {
    Task(Operation op, std::vector<TaskId> deps)
        : Entry(std::move(deps)), operation(std::move(op)) {}

    using Result = decltype(std::declval<Operation&>()(
        std::declval<TTaskScheduler&>()));

    Any execute(TTaskScheduler* scheduler) override {
      if constexpr (is_void<Result>::value) {
        operation(*scheduler);
        return Any::createVoid();
      } else {
        return Any(operation(*scheduler));
      }
    }

    bool returnsVoid() const override { return is_void<Result>::value; }

    Operation operation;
  };

  template <typename T>
  struct IsFuture : false_type {};

  template <typename T>
  struct IsFuture<Future<T>> : true_type {};

  template <typename T>
  static void collect(std::vector<TaskId>& dependencies, const T& arg) {
    if constexpr (IsFuture<T>::value) {
      dependencies.push_back(arg.getId());
    }
  }

  template <typename T>
  static auto bind(T&& arg) {
    using Value = typename decay<T>::type;
    if constexpr (IsFuture<Value>::value) {
      return [id = arg.getId()](TTaskScheduler& scheduler) {
        return scheduler.getResult<typename Value::value_type>(id);
      };
    } else if constexpr (is_same<T, T&>::value) {
      return [&arg](TTaskScheduler&) -> T& { return arg; };
    } else {
      return [value = std::forward<T>(arg)](TTaskScheduler&) mutable -> auto& {
        return value;
      };
    }
  }

  template <typename F, typename... Args>
  static decltype(auto) invoke(F& fn, Args&&... args) {
    return fn(std::forward<Args>(args)...);
  }

  template <typename F, typename Object, typename... Args>
    requires requires(F& fn, Object& obj, Args&&... args) {
      (obj.*fn)(std::forward<Args>(args)...);
    }
  static decltype(auto) invoke(F& fn, Object&& obj, Args&&... args) {
    return (obj.*fn)(std::forward<Args>(args)...);
  }

  void validate(TaskId id) const {
    if (id >= tasks_.size()) {
      throw std::out_of_range("Unknown task ID");
    }
  }

  void executeTask(TaskId id) {
    struct Frame {
      Entry* task;
      std::size_t next = 0;
    };
    std::vector<Frame> stack;
    auto visit = [&](TaskId current) {
      validate(current);
      auto* task = tasks_[current].get();
      if (task->state == State::running) {
        throw std::logic_error("Cyclic task dependency");
      }
      if (task->state == State::pending) {
        stack.push_back({task});
        task->state = State::running;
      }
    };

    try {
      visit(id);
      while (!stack.empty()) {
        auto& frame = stack.back();
        auto& task = *frame.task;
        if (frame.next < task.dependencies.size()) {
          visit(task.dependencies[frame.next++]);
          continue;
        }
        task.result = task.execute(this);
        task.state = State::done;
        stack.pop_back();
      }
    } catch (...) {
      for (const auto& frame : stack) {
        frame.task->state = State::pending;
      }
      throw;
    }
  }

  std::vector<std::unique_ptr<Entry>> tasks_;
};
