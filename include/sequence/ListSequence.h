#pragma once
#include "ShrdPtr.hpp"
#include "Sequence.h"
#include "LinkedList.h"

template <class T>
class ListSequence : public Sequence<T> {
protected:
    // Хранилище может принадлежать нескольким обёрткам (см. MutableListSequence::Instance).
    ShrdPtr<LinkedList<T>> items;

    explicit ListSequence(const ShrdPtr<LinkedList<T>>& sharedItems);

    // Внутренние методы модификации (наследуются из Sequence)
    void AppendInternal(const T& item) override;
    void PrependInternal(const T& item) override;
    void InsertAtInternal(const T& item, int index) override;
    void SetInternal(int index, const T& item) override;
    void RemoveAtInternal(int index) override;

public:
    // --- Конструкторы ---
    ListSequence();
    ListSequence(const T* items_arr, int count);

    // Присваивание молча сделало бы хранилище общим, поэтому запрещено.
    ListSequence& operator=(const ListSequence&) = delete;

    // --- Чтение (наследуются из Sequence) ---
    const T& Get(int index) const override;
    const T& GetFirst() const override;
    const T& GetLast() const override;
    int GetCount() const override;
};

#include "tpps/ListSequence.tpp"
