#ifndef HELPER_HPP
#define HELPER_HPP

#include <cstddef>
#include <type_traits>
#include <utility>

namespace helper {

template <typename T, typename Parameter> class NamedType {
public:
    explicit NamedType(T const& value) : value_(value) {}
    template <typename T_ = T>
    explicit NamedType(
        T&& value,
        typename std::enable_if_t<!std::is_reference<T_>{}, std::nullptr_t> /*unused*/ = nullptr)
        : value_(std::move(value)) {}

    T& get() {
        return value_;
    }
    T const& get() const {
        return value_;
    }

    // Functor interface - same functionality as get()
    T& operator()() {
        return value_;
    }
    T const& operator()() const {
        return value_;
    }

private:
    T value_;
};

} // namespace helper

#endif // HELPER_HPP