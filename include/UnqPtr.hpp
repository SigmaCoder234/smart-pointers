#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>

// Единоличное владение объектом или массивом.
template<class T>
class UnqPtr {
    using Element = std::remove_extent_t<T>;

private:
    Element* ptr_ = nullptr; // сохранять инфу о количестве элементов

    static void Destroy(Element* ptr) {
        if constexpr (std::is_array_v<T>) {
            delete[] ptr;
        } else {
            delete ptr;
        }
    }

    void ResetAddress(Element* newPtr) {
        if (ptr_ == newPtr) return; // Защита от p.Reset(p.Get()).
        Destroy(ptr_);
        ptr_ = newPtr;
    }

public:
    UnqPtr() = default;
    explicit UnqPtr(Element* ptr) noexcept requires (!std::is_array_v<T>) : ptr_(ptr) {}
    explicit UnqPtr(std::nullptr_t) noexcept requires std::is_array_v<T> {}

    // Для массива можно добавить const, но нельзя заменить тип элемента на его базовый класс.
    template<class U>
        requires (std::is_array_v<T> && std::is_convertible_v<U (*)[], Element (*)[]>)
    explicit UnqPtr(U* ptr) noexcept : ptr_(ptr) {}

    ~UnqPtr() { Destroy(ptr_); }

    // Копирование запрещено: у объекта должен быть один владелец.
    UnqPtr(const UnqPtr&) = delete;
    UnqPtr& operator=(const UnqPtr&) = delete;

    // Перемещение: other отдаёт адрес и становится пустым.
    UnqPtr(UnqPtr&& other) noexcept : ptr_(other.Release()) {}

    // Сначала забираем адрес у other, потом удаляем свой объект:
    // other может находиться внутри этого объекта (head = std::move(head->next)).
    UnqPtr& operator=(UnqPtr&& other) {
        ResetAddress(other.Release());
        return *this;
    }

    // U* -> T* разрешает подтипизацию объектов и проверяет совместимость типов массивов.
    template<class U>
        requires std::is_convertible_v<U*, T*>
    UnqPtr(UnqPtr<U>&& other) noexcept : ptr_(other.Release()) {}

    template<class U>
        requires std::is_convertible_v<U*, T*>
    UnqPtr& operator=(UnqPtr<U>&& other) {
        ResetAddress(other.Release());
        return *this;
    }

    Element* Get() const { return ptr_; }

    Element* Release() {
        Element* released = ptr_;
        ptr_ = nullptr;
        return released;
    }

    void Reset(Element* newPtr = nullptr) requires (!std::is_array_v<T>) { ResetAddress(newPtr); }
    void Reset(std::nullptr_t = nullptr) requires std::is_array_v<T> { ResetAddress(nullptr); }

    template<class U>
        requires (std::is_array_v<T> && std::is_convertible_v<U (*)[], Element (*)[]>)
    void Reset(U* newPtr) { ResetAddress(newPtr); }

    void Swap(UnqPtr& other) { std::swap(ptr_, other.ptr_); }

    explicit operator bool() const { return ptr_ != nullptr; }
    T& operator*() const requires (!std::is_array_v<T>) { return *ptr_; }
    Element* operator->() const requires (!std::is_array_v<T>) { return ptr_; }
    Element& operator[](std::size_t index) const requires std::is_array_v<T> { return ptr_[index]; }
};

template<class T, class... Args>
    requires (!std::is_array_v<T>)
UnqPtr<T> MakeUnq(Args&&... args) {
    return UnqPtr<T>(new T(std::forward<Args>(args)...));
}

template<class T>
    requires std::is_unbounded_array_v<T>
UnqPtr<T> MakeUnq(std::size_t count) {
    using Element = std::remove_extent_t<T>;
    return UnqPtr<T>(new Element[count]{});
}

template<class T>
    requires std::is_bounded_array_v<T>
UnqPtr<T> MakeUnq() {
    using Element = std::remove_extent_t<T>;
    return UnqPtr<T>(new Element[std::extent_v<T>]{});
}
