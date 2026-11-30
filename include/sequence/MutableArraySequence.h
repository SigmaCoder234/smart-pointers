#pragma once
#include "ArraySequence.h"

template <class T>
class MutableArraySequence : public ArraySequence<T> {
protected:
    explicit MutableArraySequence(const ShrdPtr<DynamicArray<T>>& sharedItems)
        : ArraySequence<T>(sharedItems) {}

    // Новая обёртка над тем же массивом: изменения видны и через исходный объект.
    UnqPtr<Sequence<T>> Instance() override {
        return UnqPtr<Sequence<T>>(new MutableArraySequence<T>(this->items));
    }

    UnqPtr<Sequence<T>> CreateEmpty() const override {
        return UnqPtr<Sequence<T>>(new MutableArraySequence<T>());
    }

public:
    MutableArraySequence() : ArraySequence<T>() {}

    MutableArraySequence(const T* items, int count)
        : ArraySequence<T>(items, count) {}

    MutableArraySequence(const ArraySequence<T>& other) : ArraySequence<T>() {
        for (int i = 0; i < other.GetCount(); ++i) {
            this->AppendInternal(other.Get(i));
        }
    }

    MutableArraySequence(const MutableArraySequence<T>& other) : ArraySequence<T>() {
        for (int i = 0; i < other.GetCount(); ++i) {
            this->AppendInternal(other.Get(i));
        }
    }
};
