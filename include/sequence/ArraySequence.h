#pragma once
#include "ShrdPtr.hpp"
#include "Sequence.h"
#include "DynamicArray.h"

template <class T>
class ArraySequence : public Sequence<T> {
protected:
    // Хранилище может принадлежать нескольким обёрткам (см. MutableArraySequence::Instance).
    ShrdPtr<DynamicArray<T>> items;

    explicit ArraySequence(const ShrdPtr<DynamicArray<T>>& sharedItems);

    // Внутренние методы модификации (наследуются из Sequence)
    void AppendInternal(const T& item) override;
    void PrependInternal(const T& item) override;
    void InsertAtInternal(const T& item, int index) override;
    void SetInternal(int index, const T& item) override;
    void RemoveAtInternal(int index) override;

public:
    // --- Конструкторы ---
    ArraySequence();
    ArraySequence(const T* items, int count);

    // Присваивание молча сделало бы хранилище общим, поэтому запрещено.
    ArraySequence& operator=(const ArraySequence&) = delete;

    // --- Чтение (наследуются из Sequence) ---
    const T& Get(int index) const override;
    const T& GetFirst() const override;
    const T& GetLast() const override;
    int GetCount() const override;
};

#include "tpps/ArraySequence.tpp"
