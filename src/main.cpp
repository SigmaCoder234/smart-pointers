#include <iostream>
#include <utility>

#include "ShrdPtr.hpp"
#include "UnqPtr.hpp"
#include "sequence/ImmutableArraySequence.h"
#include "sequence/MutableListSequence.h"
#include "sequence/SequencePrint.h"

int main() {
    auto unique = MakeUnq<int>(42);
    auto moved = std::move(unique);
    std::cout << "UnqPtr: source empty = " << std::boolalpha << !unique
              << ", moved value = " << *moved << '\n';

    auto shared = MakeShrd<int>(7);
    {
        auto copy = shared;
        std::cout << "ShrdPtr: owners = " << shared.GetReferenceCount() << '\n';
    }
    std::cout << "ShrdPtr: owners after scope = " << shared.GetReferenceCount() << '\n';

    MutableListSequence<int> mutableSequence;
    mutableSequence.Append(1)->Append(2);
    std::cout << "Mutable source: " << mutableSequence << '\n';

    ImmutableArraySequence<int> immutableSequence;
    auto result = immutableSequence.Append(3)->Append(4);
    std::cout << "Immutable source: " << immutableSequence << ", result: " << *result << '\n';
}
