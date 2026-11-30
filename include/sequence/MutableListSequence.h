#pragma once
#include "ListSequence.h"

template <class T>
class MutableListSequence : public ListSequence<T> {
protected:
    explicit MutableListSequence(const ShrdPtr<LinkedList<T>>& sharedItems)
        : ListSequence<T>(sharedItems) {}

    // Новая обёртка над тем же списком: изменения видны и через исходный объект.
    UnqPtr<Sequence<T>> Instance() override {
        return UnqPtr<Sequence<T>>(new MutableListSequence<T>(this->items));
    }

    UnqPtr<Sequence<T>> CreateEmpty() const override {
        return UnqPtr<Sequence<T>>(new MutableListSequence<T>());
    }

public:
    MutableListSequence() : ListSequence<T>() {}

    MutableListSequence(const T* items, int count)
        : ListSequence<T>(items, count) {}

    MutableListSequence(const ListSequence<T>& other) : ListSequence<T>() {
        for (int i = 0; i < other.GetCount(); ++i) {
            this->AppendInternal(other.Get(i));
        }
    }

    MutableListSequence(const MutableListSequence<T>& other) : ListSequence<T>() {
        for (int i = 0; i < other.GetCount(); ++i) {
            this->AppendInternal(other.Get(i));
        }
    }
};
