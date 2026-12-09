// SPDX-License-Identifier: MIT
#pragma once

#include <atomic>
#include <cstddef>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace eo::detail {

struct owner_control {
  using destroy_fn = void (*)(owner_control*) noexcept;

  explicit owner_control(destroy_fn fn) noexcept: destroy(fn) {}

  // The final release is the only code that can reuse the counter storage as a queue link.
  union {
    std::atomic<std::size_t> references{1};
    owner_control* next;
  };
  destroy_fn destroy;
};

// A single thread drains the controls it drops. Destructors may drop other controls, which
// join the pending list so that destroying a long chain uses bounded stack space.
[[gnu::cold]] inline void destroy_last_owner(owner_control* control) noexcept {
  thread_local owner_control** draining = nullptr;
  if (draining != nullptr) {
    std::construct_at(&control->next, *draining);
    *draining = control;
    return;
  }
  std::construct_at(&control->next, nullptr);
  auto* pending = control;
  draining = &pending;
  while (pending != nullptr) {
    auto* entry = pending;
    pending = entry->next;
    entry->destroy(entry);
  }
  draining = nullptr;
}

inline void retain_owner(owner_control* control) noexcept {
  if (control != nullptr) {
    control->references.fetch_add(1, std::memory_order_relaxed);
  }
}

inline void release_owner(owner_control* control) noexcept {
  if (control != nullptr && control->references.fetch_sub(1, std::memory_order_acq_rel) == 1) {
    destroy_last_owner(control);
  }
}

template<typename T>
class shared_owner {
  template<typename>
  friend class shared_owner;

  template<typename U, typename... Args>
  friend auto make_owner(Args&&... args) -> shared_owner<U>;

  template<typename U>
  friend auto make_array_owner(std::size_t count) -> shared_owner<U>;

public:
  shared_owner() noexcept = default;
  shared_owner(std::nullptr_t) noexcept {}

  shared_owner(const shared_owner& other) noexcept: shared_owner(other, other.get()) {}
  shared_owner(shared_owner&& other) noexcept: shared_owner(std::move(other), other.get()) {}

  template<typename U>
    requires std::is_convertible_v<U*, T*>
  shared_owner(const shared_owner<U>& other) noexcept: shared_owner(other, other.get()) {}

  template<typename U>
    requires std::is_convertible_v<U*, T*>
  shared_owner(shared_owner<U>&& other) noexcept: shared_owner(std::move(other), other.get()) {}

  template<typename U>
  shared_owner(const shared_owner<U>& other, T* target) noexcept: address_(target), control_(other.control_) {
    retain_owner(control_);
  }

  template<typename U>
  shared_owner(shared_owner<U>&& other, T* target) noexcept
    : address_(target), control_(std::exchange(other.control_, nullptr)) {
    other.address_ = nullptr;
  }

  ~shared_owner() {
    release_owner(control_);
  }

  auto operator=(const shared_owner& other) noexcept -> shared_owner& {
    shared_owner copy(other);
    swap(copy);
    return *this;
  }

  auto operator=(shared_owner&& other) noexcept -> shared_owner& {
    shared_owner candidate(std::move(other));
    swap(candidate);
    return *this;
  }

  // Transfers the address and one retained control to a compact tagged representation.
  // The recipient releases the control with release_owner().
  auto detach() && noexcept -> std::pair<T*, owner_control*> {
    return {std::exchange(address_, nullptr), std::exchange(control_, nullptr)};
  }

  auto get() const noexcept -> T* { return address_; }
  explicit operator bool() const noexcept { return address_ != nullptr; }
  friend auto operator==(const shared_owner& owner, std::nullptr_t) noexcept -> bool {
    return owner.address_ == nullptr;
  }

  void swap(shared_owner& other) noexcept {
    std::swap(address_, other.address_);
    std::swap(control_, other.control_);
  }

private:
  shared_owner(T* address, owner_control* control) noexcept: address_(address), control_(control) {}

  T* address_ = nullptr;
  owner_control* control_ = nullptr;
};

template<typename T>
struct object_owner : owner_control {
  template<typename... Args>
  explicit object_owner(Args&&... args)
    : owner_control([](owner_control* object) noexcept { delete static_cast<object_owner*>(object); }),
      value(std::forward<Args>(args)...) {}

  T value;
};

template<typename T, typename... Args>
auto make_owner(Args&&... args) -> shared_owner<T> {
  auto* object = new object_owner<T>(std::forward<Args>(args)...);
  return shared_owner<T>{std::addressof(object->value), object};
}

template<typename T>
struct alignas(alignof(T) < alignof(owner_control) ? alignof(owner_control) : alignof(T)) array_owner : owner_control {
  explicit array_owner(std::size_t size)
    : owner_control([](owner_control* object) noexcept {
        auto* array = static_cast<array_owner*>(object);
        if constexpr (!std::is_trivially_destructible_v<T>) {
          auto* first = array->data();
          for (auto i = array->count; i > 0; --i) {
            std::destroy_at(first + i - 1);
          }
        }
        std::destroy_at(array);
        deallocate(array);
      }),
      count(size) {}

  auto data() noexcept -> T* { return std::launder(reinterpret_cast<T*>(this + 1)); }

  static auto allocate(std::size_t bytes) -> void* {
    if constexpr (alignof(array_owner) > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
      return ::operator new(bytes, std::align_val_t{alignof(array_owner)});
    }
    return ::operator new(bytes);
  }

  static void deallocate(void* storage) noexcept {
    if constexpr (alignof(array_owner) > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
      ::operator delete(storage, std::align_val_t{alignof(array_owner)});
    } else {
      ::operator delete(storage);
    }
  }

  std::size_t count;
};

template<typename T>
auto make_array_owner(std::size_t count) -> shared_owner<T> {
  using storage = array_owner<T>;
  if (count > (std::numeric_limits<std::size_t>::max() - sizeof(storage)) / sizeof(T)) {
    throw std::bad_array_new_length();
  }
  auto* block = storage::allocate(sizeof(storage) + count * sizeof(T));
  auto* owner = std::construct_at(static_cast<storage*>(block), count);
  try {
    auto* first = ::new (static_cast<void*>(owner + 1)) T[count]{};
    return shared_owner<T>{first, owner};
  } catch (...) {
    std::destroy_at(owner);
    storage::deallocate(block);
    throw;
  }
}

template<typename T, typename U>
auto static_owner_cast(shared_owner<U> owner) noexcept -> shared_owner<T> {
  auto* address = static_cast<T*>(owner.get());
  return {std::move(owner), address};
}

template<typename T, typename U>
auto const_owner_cast(shared_owner<U> owner) noexcept -> shared_owner<T> {
  auto* address = const_cast<T*>(owner.get());
  return {std::move(owner), address};
}

} // namespace eo::detail
