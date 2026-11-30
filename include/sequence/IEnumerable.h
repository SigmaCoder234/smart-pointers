#pragma once
#include "UnqPtr.hpp"
#include "IEnumerator.h"

template <class T>
class IEnumerable {
public:
    virtual ~IEnumerable() = default;
    virtual UnqPtr<IEnumerator<T>> GetEnumerator() const = 0; // возвращает итератор
};
