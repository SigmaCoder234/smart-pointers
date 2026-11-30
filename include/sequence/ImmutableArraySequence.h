#pragma once
#include "ArraySequence.h"

template <class T>
class ImmutableArraySequence : public ArraySequence<T> {
protected:
    // Новая обёртка над копией массива: исходный объект не меняется.
    UnqPtr<Sequence<T>> Instance() override {
        return UnqPtr<Sequence<T>>(new ImmutableArraySequence<T>(*this));
    }

    UnqPtr<Sequence<T>> CreateEmpty() const override {
        return UnqPtr<Sequence<T>>(new ImmutableArraySequence<T>());
    }

public:
    ImmutableArraySequence() : ArraySequence<T>() {}

    ImmutableArraySequence(const T* items, int count)
        : ArraySequence<T>(items, count) {}

    // конструктор копирования от базового класса
    ImmutableArraySequence(const ArraySequence<T>& other) : ArraySequence<T>() {
        for (int i = 0; i < other.GetCount(); ++i) {
            this->AppendInternal(other.Get(i));
        }
    }

    // конструктор копирования точного типа
    ImmutableArraySequence(const ImmutableArraySequence<T>& other) : ArraySequence<T>() {
        for (int i = 0; i < other.GetCount(); ++i) {
            this->AppendInternal(other.Get(i));
        }
    }
};
