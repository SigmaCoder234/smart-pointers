#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <new>

#include "ShrdPtr.hpp"

namespace {
bool failNextAllocation = false;

struct TrackedObject {
    int& destroyed;
    ~TrackedObject() { ++destroyed; }
};
}

// Подмена действует только в этом тестовом executable, не в приложении.
void* operator new(std::size_t size) {
    if (failNextAllocation) {
        failNextAllocation = false;
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

int main() {
    int destroyed = 0;

    // Сначала создаём объект, затем запрещаем выделение памяти для счётчика.
    auto* raw = new TrackedObject{destroyed};
    failNextAllocation = true;
    try {
        ShrdPtr<TrackedObject> ptr(raw);
        std::cerr << "Expected bad_alloc in constructor\n";
        return 1;
    } catch (const std::bad_alloc&) {
        if (destroyed != 1) return 2;
    }

    ShrdPtr<TrackedObject> existing(new TrackedObject{destroyed});
    auto* original = existing.Get();
    auto* replacement = new TrackedObject{destroyed};
    failNextAllocation = true;
    try {
        existing.Reset(replacement);
        std::cerr << "Expected bad_alloc in Reset\n";
        return 3;
    } catch (const std::bad_alloc&) {
        if (destroyed != 2) return 4;
        if (existing.Get() != original) return 5;
        if (existing.GetReferenceCount() != 1) return 6;
    }

    existing.Reset();
    if (destroyed != 3) return 7;
    std::cout << "Counter allocation failure checks passed\n";
}
