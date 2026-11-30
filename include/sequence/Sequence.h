#pragma once
#include <stdexcept>
#include "UnqPtr.hpp"
#include "Option.h"

// Операции изменения возвращают UnqPtr: вызывающему больше не нужно решать,
// удалять результат или нет. Результат освободится сам.
template <class T>
class Sequence {
protected:
    // Новая обёртка: над тем же хранилищем (Mutable) или над его копией (Immutable)
    virtual UnqPtr<Sequence<T>> Instance() = 0;

    // Создает новый пустой экземпляр такого же типа
    virtual UnqPtr<Sequence<T>> CreateEmpty() const = 0;

    // Внутренние методы модификации — реализуются в ArraySequence/ListSequence
    virtual void AppendInternal(const T& item) = 0;
    virtual void PrependInternal(const T& item) = 0;
    virtual void InsertAtInternal(const T& item, int index) = 0;

    virtual void SetInternal(int index, const T& item) = 0;
    virtual void RemoveAtInternal(int index) = 0;

public:
    virtual ~Sequence() = default;

    // --- Чтение ---
    virtual const T& Get(int index) const = 0;
    virtual const T& GetFirst() const = 0;
    virtual const T& GetLast() const = 0;
    virtual int GetCount() const = 0;

    UnqPtr<Sequence<T>> GetSubSequence(int startIndex, int endIndex) const {
        if (startIndex < 0 || endIndex >= GetCount() || startIndex > endIndex) {
            throw std::out_of_range("Invalid indices for subsequence");
        }
        UnqPtr<Sequence<T>> result = CreateEmpty();
        for (int i = startIndex; i <= endIndex; ++i) {
            result->AppendInternal(Get(i));
        }
        return result;
    }

    // --- Try-методы (используют Option) ---
    Option<T> TryGet(int index) const {
        if (index < 0 || index >= GetCount())
            return Option<T>();         // пустой
        return Option<T>(Get(index));   // со значением
    }

    Option<T> TryGetFirst() const {
        if (GetCount() == 0)
            return Option<T>();
        return Option<T>(GetFirst());
    }

    Option<T> TryGetLast() const {
        if (GetCount() == 0)
            return Option<T>();
        return Option<T>(GetLast());
    }

    // --- Модификация ---
    UnqPtr<Sequence<T>> Append(const T& item) {
        UnqPtr<Sequence<T>> result = Instance();
        result->AppendInternal(item);
        return result;
    }

    UnqPtr<Sequence<T>> Concat(const Sequence<T>& list) {
        UnqPtr<Sequence<T>> result = Instance();
        const int count = list.GetCount(); // При s.Concat(s) размер растёт во время цикла.
        for (int i = 0; i < count; ++i) {
            result->AppendInternal(list.Get(i));
        }
        return result;
    }

    UnqPtr<Sequence<T>> Prepend(const T& item) {
        UnqPtr<Sequence<T>> result = Instance();
        result->PrependInternal(item);
        return result;
    }

    UnqPtr<Sequence<T>> InsertAt(const T& item, int index) {
        UnqPtr<Sequence<T>> result = Instance();
        result->InsertAtInternal(item, index);
        return result;
    }

    UnqPtr<Sequence<T>> Set(int index, const T& item) {
        UnqPtr<Sequence<T>> result = Instance();
        result->SetInternal(index, item);
        return result;
    }

    UnqPtr<Sequence<T>> RemoveAt(int index) {
        UnqPtr<Sequence<T>> result = Instance();
        result->RemoveAtInternal(index);
        return result;
    }

    UnqPtr<Sequence<T>> Map(T (*mapper)(const T&)) {
        UnqPtr<Sequence<T>> result = Instance();
        for (int i = 0; i < result->GetCount(); ++i) {
            result->SetInternal(i, mapper(result->Get(i)));
        }
        return result;
    }

    UnqPtr<Sequence<T>> Where(bool (*predicate)(const T&)) {
        UnqPtr<Sequence<T>> result = Instance();
        for (int i = 0; i < result->GetCount(); ++i) {
            if (!predicate(result->Get(i))) {
                result->RemoveAtInternal(i);
                i--;
            }
        }
        return result;
    }

    T Reduce(T (*reducer)(const T&, const T&), const T& startValue) const {
        auto result = startValue;

        // Проходимся по всем элементам
        for (int i = 0; i < GetCount(); ++i) {
            // Берем текущий result и следующий элемент
            // Передаем их в reducer и обновляем result
            result = reducer(result, Get(i));
        }

        return result;
    }
};
