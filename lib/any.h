#pragma once

#include <memory>
#include <string>
#include <typeinfo>

#include "type_traits.h"

class Any {
 private:
  struct BaseHolder {
    virtual ~BaseHolder() = default;
    virtual std::unique_ptr<BaseHolder> clone() const = 0;
    virtual const std::type_info& type() const = 0;
    virtual bool isVoid() const { return false; }
    virtual std::string toString() const = 0;
  };

  template <typename T>
  struct Holder : BaseHolder {
    T value;

    explicit Holder(const T& v) : value(v) {}
    explicit Holder(T&& v) : value(std::move(v)) {}

    std::unique_ptr<BaseHolder> clone() const override {
      return std::make_unique<Holder<T>>(value);
    }

    const std::type_info& type() const override { return typeid(T); }

    std::string toString() const override {
      if constexpr (is_arithmetic<T>::value) {
        return std::to_string(value);
      }
      return "Holder<" + std::string(typeid(T).name()) + ">";
    }
  };

  struct VoidHolder : BaseHolder {
    std::unique_ptr<BaseHolder> clone() const override {
      return std::make_unique<VoidHolder>();
    }

    const std::type_info& type() const override { return typeid(void); }

    bool isVoid() const override { return true; }

    std::string toString() const override { return "void"; }
  };

  std::unique_ptr<BaseHolder> content;

 public:
  Any() = default;

  template <typename T,
            typename = typename enable_if<
                !is_same<typename decay<T>::type, Any>::value>::type>
  Any(T&& value)
      : content(std::make_unique<Holder<typename decay<T>::type>>(
            std::forward<T>(value))) {}

  Any(const Any& other)
      : content(other.content ? other.content->clone() : nullptr) {}

  Any(Any&& other) noexcept : content(std::move(other.content)) {}

  Any& operator=(const Any& other) {
    if (this != &other) {
      content = other.content ? other.content->clone() : nullptr;
    }
    return *this;
  }

  Any& operator=(Any&& other) noexcept {
    if (this != &other) {
      content = std::move(other.content);
    }
    return *this;
  }

  static Any createVoid() {
    Any result;
    result.content = std::make_unique<VoidHolder>();
    return result;
  }

  bool isEmpty() const { return content == nullptr; }

  bool isVoid() const { return content && content->isVoid(); }

  const std::type_info& type() const {
    return content ? content->type() : typeid(void);
  }

  template <typename T>
  bool isType() const {
    return content && content->type() == typeid(T);
  }

  std::string toString() const {
    if (!content) {
      return "<empty>";
    }

    if (isType<float>()) {
      return "Float(" + std::to_string(cast<float>()) + ")";
    } else if (isType<int>()) {
      return "Int(" + std::to_string(cast<int>()) + ")";
    } else if (isType<double>()) {
      return "Double(" + std::to_string(cast<double>()) + ")";
    } else if (isType<bool>()) {
      return "Bool(" + std::string(cast<bool>() ? "true" : "false") + ")";
    } else {
      return content->toString();
    }
  }

  template <typename T>
  T cast() const {
    if (!content || isVoid()) {
      return T{};
    }

    if (content->type() == typeid(T)) {
      using Stored = Holder<typename decay<T>::type>;
      auto* holder = static_cast<const Stored*>(content.get());
      return holder->value;
    }

    if constexpr (is_arithmetic<T>::value) {
      if (content->type() == typeid(int)) {
        auto* intHolder = static_cast<Holder<int>*>(content.get());
        return static_cast<T>(intHolder->value);
      } else if (content->type() == typeid(float)) {
        auto* floatHolder = static_cast<Holder<float>*>(content.get());
        return static_cast<T>(floatHolder->value);
      } else if (content->type() == typeid(double)) {
        auto* doubleHolder = static_cast<Holder<double>*>(content.get());
        return static_cast<T>(doubleHolder->value);
      }
    }

    return T{};
  }

  template <typename T>
  T castOrDefault(const T& defaultValue = T{}) const {
    if (!content || isVoid() || content->type() != typeid(T)) {
      return defaultValue;
    }

    using Stored = Holder<typename decay<T>::type>;
    auto* holder = static_cast<const Stored*>(content.get());
    return holder->value;
  }
};
