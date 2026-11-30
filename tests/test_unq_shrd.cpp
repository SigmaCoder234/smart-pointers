#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "ShrdPtr.hpp"
#include "UnqPtr.hpp"

namespace {

struct TrackedObject {
    int value;
    int& destroyed;
    ~TrackedObject() { ++destroyed; }
};

TEST(UnqPtrTest, EmptyAndNullPointersAreSafe) {
    UnqPtr<int> empty;
    UnqPtr<int> null(nullptr);
    EXPECT_FALSE(empty);
    EXPECT_EQ(null.Get(), nullptr);
    EXPECT_EQ(empty.Release(), nullptr);
    empty.Reset();
    empty.Swap(null);

    static_assert(!std::is_copy_constructible_v<UnqPtr<int>>);
    static_assert(!std::is_copy_assignable_v<UnqPtr<int>>);
    static_assert(!std::is_convertible_v<int*, UnqPtr<int>>);
    static_assert(sizeof(UnqPtr<int>) == sizeof(int*));
}

struct TrackedArrayElement {
    int* destroyed = nullptr;
    ~TrackedArrayElement() { ++*destroyed; }
};

TEST(UnqPtrArrayTest, ResetAndDestructionDeleteEveryElement) {
    int destroyed = 0;
    {
        UnqPtr<TrackedArrayElement[]> owner(new TrackedArrayElement[2]{{&destroyed}, {&destroyed}});
        owner.Reset(owner.Get());
        EXPECT_EQ(destroyed, 0);

        owner.Reset(new TrackedArrayElement[1]{{&destroyed}});
        EXPECT_EQ(destroyed, 2);
    }
    EXPECT_EQ(destroyed, 3);
}

TEST(UnqPtrArrayTest, MoveAndReleaseTransferArrayOwnership) {
    auto source = MakeUnq<int[]>(3);
    EXPECT_EQ(source[1], 0);
    source[1] = 42;

    UnqPtr<const int[]> destination(nullptr);
    destination = std::move(source);
    EXPECT_FALSE(source);
    EXPECT_EQ(destination[1], 42);

    const int* raw = destination.Release();
    EXPECT_FALSE(destination);
    EXPECT_EQ(raw[1], 42);
    delete[] raw;

    auto fixed = MakeUnq<int[2]>();
    EXPECT_EQ(fixed[1], 0);
    UnqPtr<int[]> dynamic(std::move(fixed));
    EXPECT_FALSE(fixed);
    dynamic.Reset();
    EXPECT_FALSE(dynamic);
}

struct ArrayBase { virtual ~ArrayBase() = default; };
struct ArrayDerived : ArrayBase {};

template<class Owner, class Pointer>
concept CanResetWith = requires(Owner& owner, Pointer ptr) { owner.Reset(ptr); };

static_assert(!std::is_constructible_v<UnqPtr<ArrayBase[]>, ArrayDerived*>);
static_assert(!std::is_constructible_v<UnqPtr<ArrayBase[]>, UnqPtr<ArrayDerived[]>&&>);
static_assert(!std::is_constructible_v<UnqPtr<int>, UnqPtr<int[]>&&>);
static_assert(!std::is_constructible_v<UnqPtr<int[]>, UnqPtr<int>&&>);
static_assert(!CanResetWith<UnqPtr<ArrayBase[]>, ArrayDerived*>);

TEST(UnqPtrTest, AccessAndDestruction) {
    int destroyed = 0;
    {
        const UnqPtr<TrackedObject> ptr(new TrackedObject{5, destroyed});
        EXPECT_TRUE(ptr);
        ptr->value = 7;
        EXPECT_EQ((*ptr).value, 7);
        EXPECT_EQ(destroyed, 0);
    }
    EXPECT_EQ(destroyed, 1);
}

TEST(UnqPtrTest, MoveConstructionTransfersOwnership) {
    int destroyed = 0;
    {
        UnqPtr<TrackedObject> source(new TrackedObject{5, destroyed});
        auto* raw = source.Get();
        UnqPtr<TrackedObject> destination(std::move(source));
        EXPECT_FALSE(source);
        EXPECT_EQ(destination.Get(), raw);
        EXPECT_EQ(destroyed, 0);
    }
    EXPECT_EQ(destroyed, 1);
}

TEST(UnqPtrTest, MoveAssignmentDeletesOldObject) {
    int destroyed = 0;
    {
        UnqPtr<TrackedObject> source(new TrackedObject{5, destroyed});
        UnqPtr<TrackedObject> destination(new TrackedObject{10, destroyed});
        EXPECT_EQ(&(destination = std::move(source)), &destination);
        EXPECT_FALSE(source);
        EXPECT_EQ(destination->value, 5);
        EXPECT_EQ(destroyed, 1);
    }
    EXPECT_EQ(destroyed, 2);
}

TEST(UnqPtrTest, ReleaseDoesNotDeleteObject) {
    int destroyed = 0;
    UnqPtr<TrackedObject> ptr(new TrackedObject{5, destroyed});
    auto* raw = ptr.Release();
    EXPECT_FALSE(ptr);
    EXPECT_EQ(destroyed, 0);
    delete raw;
    EXPECT_EQ(destroyed, 1);
}

TEST(UnqPtrTest, ResetReplacesAndClearsObject) {
    int destroyed = 0;
    UnqPtr<TrackedObject> ptr(new TrackedObject{5, destroyed});
    ptr.Reset(new TrackedObject{10, destroyed});
    EXPECT_EQ(destroyed, 1);
    EXPECT_EQ(ptr->value, 10);
    ptr.Reset();
    ptr.Reset();
    EXPECT_FALSE(ptr);
    EXPECT_EQ(destroyed, 2);
}

TEST(UnqPtrTest, SelfMoveResetAndSwapAreSafe) {
    int destroyed = 0;
    UnqPtr<TrackedObject> ptr(new TrackedObject{5, destroyed});
    auto& same = ptr;
    ptr = std::move(same);
    ptr.Reset(ptr.Get());
    ptr.Swap(same);
    EXPECT_EQ(ptr->value, 5);
    EXPECT_EQ(destroyed, 0);
}

TEST(UnqPtrTest, SwapWithObjectAndEmpty) {
    auto first = MakeUnq<int>(5);
    auto second = MakeUnq<int>(10);
    first.Swap(second);
    EXPECT_EQ(*first, 10);
    EXPECT_EQ(*second, 5);
    UnqPtr<int> empty;
    empty.Swap(first);
    EXPECT_FALSE(first);
    EXPECT_EQ(*empty, 10);
}

TEST(UnqPtrTest, AssignmentFromEmptyDeletesObject) {
    int destroyed = 0;
    UnqPtr<TrackedObject> ptr(new TrackedObject{5, destroyed});
    UnqPtr<TrackedObject> empty;
    ptr = std::move(empty);
    EXPECT_FALSE(ptr);
    EXPECT_EQ(destroyed, 1);
}

TEST(ShrdPtrTest, EmptyAndNullHaveNoCounter) {
    ShrdPtr<int> empty;
    ShrdPtr<int> null(nullptr);
    EXPECT_FALSE(empty);
    EXPECT_EQ(empty.Get(), nullptr);
    EXPECT_EQ(empty.GetReferenceCount(), 0u);
    EXPECT_EQ(null.GetReferenceCount(), 0u);
    ShrdPtr<int> copy(empty);
    ShrdPtr<int> moved(std::move(empty));
    copy.Swap(moved);
    moved.Reset();
    moved.Reset();
    EXPECT_FALSE(copy);
    EXPECT_FALSE(moved);
    static_assert(!std::is_convertible_v<int*, ShrdPtr<int>>);
    static_assert(!std::is_constructible_v<ShrdPtr<int>, UnqPtr<int>&>);
    static_assert(!std::is_constructible_v<ShrdPtr<int>, UnqPtr<int>&&>);
    static_assert(std::is_same_v<decltype(*copy), int&>);
}

TEST(ShrdPtrTest, RawConstructorAccessAndDestruction) {
    int destroyed = 0;
    {
        const ShrdPtr<TrackedObject> ptr(new TrackedObject{5, destroyed});
        EXPECT_TRUE(ptr);
        EXPECT_EQ(ptr.GetReferenceCount(), 1u);
        ptr->value = 10;
        EXPECT_EQ((*ptr).value, 10);
    }
    EXPECT_EQ(destroyed, 1);
}

TEST(ShrdPtrTest, CopiesShareObjectAndCounter) {
    auto first = MakeShrd<int>(5);
    {
        ShrdPtr<int> second(first);
        ShrdPtr<int> third(second);
        EXPECT_EQ(first.GetReferenceCount(), 3u);
        EXPECT_EQ(second.Get(), first.Get());
        *third = 10;
        EXPECT_EQ(*first, 10);
    }
    EXPECT_EQ(first.GetReferenceCount(), 1u);
}

TEST(ShrdPtrTest, ObjectSurvivesOriginalPointer) {
    int destroyed = 0;
    ShrdPtr<TrackedObject> survivor;
    {
        ShrdPtr<TrackedObject> original(new TrackedObject{5, destroyed});
        survivor = original;
    }
    EXPECT_EQ(destroyed, 0);
    EXPECT_EQ(survivor.GetReferenceCount(), 1u);
    EXPECT_EQ(survivor->value, 5);
    survivor.Reset();
    EXPECT_EQ(destroyed, 1);
}

TEST(ShrdPtrTest, CopyAssignmentReleasesPreviousObject) {
    int destroyed = 0;
    {
        ShrdPtr<TrackedObject> first(new TrackedObject{5, destroyed});
        ShrdPtr<TrackedObject> second(new TrackedObject{10, destroyed});
        EXPECT_EQ(&(first = second), &first);
        EXPECT_EQ(destroyed, 1);
        EXPECT_EQ(first.Get(), second.Get());
        EXPECT_EQ(first.GetReferenceCount(), 2u);
    }
    EXPECT_EQ(destroyed, 2);
}

TEST(ShrdPtrTest, CopyAssignmentBetweenAliasesPreservesCount) {
    auto first = MakeShrd<int>(5);
    auto second = first;
    first = second;
    EXPECT_EQ(first.GetReferenceCount(), 2u);
    ShrdPtr<int> empty;
    first = empty;
    EXPECT_FALSE(first);
    EXPECT_EQ(second.GetReferenceCount(), 1u);
}

TEST(ShrdPtrTest, MoveConstructionTransfersOneReference) {
    auto first = MakeShrd<int>(5);
    auto alias = first;
    ShrdPtr<int> moved(std::move(first));
    EXPECT_FALSE(first);
    EXPECT_EQ(first.GetReferenceCount(), 0u);
    EXPECT_EQ(moved.Get(), alias.Get());
    EXPECT_EQ(moved.GetReferenceCount(), 2u);
}

TEST(ShrdPtrTest, MoveAssignmentReleasesPreviousObject) {
    int destroyed = 0;
    {
        ShrdPtr<TrackedObject> first(new TrackedObject{5, destroyed});
        ShrdPtr<TrackedObject> second(new TrackedObject{10, destroyed});
        EXPECT_EQ(&(first = std::move(second)), &first);
        EXPECT_FALSE(second);
        EXPECT_EQ(second.GetReferenceCount(), 0u);
        EXPECT_EQ(first->value, 10);
        EXPECT_EQ(first.GetReferenceCount(), 1u);
        EXPECT_EQ(destroyed, 1);
    }
    EXPECT_EQ(destroyed, 2);
}

TEST(ShrdPtrTest, MoveAssignmentBetweenAliasesRemovesOneReference) {
    auto first = MakeShrd<int>(5);
    auto second = first;
    first = std::move(second);
    EXPECT_FALSE(second);
    EXPECT_EQ(*first, 5);
    EXPECT_EQ(first.GetReferenceCount(), 1u);
}

TEST(ShrdPtrTest, SelfAssignmentMoveSwapAndResetAreSafe) {
    auto ptr = MakeShrd<int>(5);
    auto alias = ptr;
    auto& same = ptr;
    ptr = same;
    ptr = std::move(same);
    ptr.Swap(same);
    ptr.Reset(ptr.Get());
    EXPECT_EQ(ptr.Get(), alias.Get());
    EXPECT_EQ(ptr.GetReferenceCount(), 2u);
    EXPECT_EQ(*ptr, 5);
}

TEST(ShrdPtrTest, ResetDetachesOnlyOneOwner) {
    int destroyed = 0;
    ShrdPtr<TrackedObject> first(new TrackedObject{5, destroyed});
    auto second = first;
    first.Reset(new TrackedObject{10, destroyed});
    EXPECT_EQ(first->value, 10);
    EXPECT_EQ(second->value, 5);
    EXPECT_EQ(first.GetReferenceCount(), 1u);
    EXPECT_EQ(second.GetReferenceCount(), 1u);
    EXPECT_EQ(destroyed, 0);
    first.Reset();
    second.Reset();
    second.Reset();
    EXPECT_EQ(destroyed, 2);
}

TEST(ShrdPtrTest, SwapExchangesObjectAndCounterTogether) {
    auto first = MakeShrd<int>(5);
    auto alias = first;
    auto second = MakeShrd<int>(10);
    first.Swap(second);
    EXPECT_EQ(*first, 10);
    EXPECT_EQ(first.GetReferenceCount(), 1u);
    EXPECT_EQ(second.Get(), alias.Get());
    EXPECT_EQ(second.GetReferenceCount(), 2u);
    ShrdPtr<int> empty;
    empty.Swap(second);
    EXPECT_FALSE(second);
    EXPECT_EQ(empty.GetReferenceCount(), 2u);
}

TEST(ShrdPtrTest, AssignmentFromEmptyReleasesObject) {
    int destroyed = 0;
    ShrdPtr<TrackedObject> ptr(new TrackedObject{5, destroyed});
    ShrdPtr<TrackedObject> empty;
    ptr = std::move(empty);
    EXPECT_FALSE(ptr);
    EXPECT_EQ(ptr.GetReferenceCount(), 0u);
    EXPECT_EQ(destroyed, 1);
}

// Узлы цепочки: следующий узел принадлежит предыдущему, как в связном списке.
struct UnqNode {
    int value;
    int& destroyed;
    UnqPtr<UnqNode> next;
    UnqNode(int v, int& count) : value(v), destroyed(count) {}
    ~UnqNode() { ++destroyed; }
};

struct ShrdNode {
    int value;
    int& destroyed;
    ShrdPtr<ShrdNode> next;
    ShrdNode(int v, int& count) : value(v), destroyed(count) {}
    ~ShrdNode() { ++destroyed; }
};

TEST(UnqPtrTest, MoveAssignmentFromOwnChildKeepsChild) {
    int destroyed = 0;
    UnqPtr<UnqNode> head(new UnqNode(1, destroyed));
    head->next = UnqPtr<UnqNode>(new UnqNode(2, destroyed));

    head = std::move(head->next);

    EXPECT_EQ(destroyed, 1);
    EXPECT_EQ(head->value, 2);
}

TEST(ShrdPtrTest, CopyAssignmentFromOwnChildKeepsChild) {
    int destroyed = 0;
    ShrdPtr<ShrdNode> head(new ShrdNode(1, destroyed));
    head->next = ShrdPtr<ShrdNode>(new ShrdNode(2, destroyed));

    head = head->next;

    EXPECT_EQ(destroyed, 1);
    EXPECT_EQ(head->value, 2);
    EXPECT_EQ(head.GetReferenceCount(), 1u);
}

TEST(ShrdPtrTest, MoveAssignmentFromOwnChildKeepsChild) {
    int destroyed = 0;
    ShrdPtr<ShrdNode> head(new ShrdNode(1, destroyed));
    head->next = ShrdPtr<ShrdNode>(new ShrdNode(2, destroyed));

    head = std::move(head->next);

    EXPECT_EQ(destroyed, 1);
    EXPECT_EQ(head->value, 2);
    EXPECT_EQ(head.GetReferenceCount(), 1u);
}

TEST(MoveTest, MoveConstructorsDoNotThrowSoVectorMovesInsteadOfCopies) {
    EXPECT_TRUE(std::is_nothrow_move_constructible_v<UnqPtr<int>>);
    EXPECT_TRUE(std::is_nothrow_move_constructible_v<ShrdPtr<int>>);
}

struct WithMoveOnlyArgument {
    UnqPtr<int> value;
    std::string name;
    WithMoveOnlyArgument(UnqPtr<int> ptr, std::string text)
        : value(std::move(ptr)), name(std::move(text)) {}
};

TEST(FactoryTest, ForwardsMultipleAndMoveOnlyArguments) {
    auto unique = MakeUnq<WithMoveOnlyArgument>(MakeUnq<int>(5), "unique");
    auto shared = MakeShrd<WithMoveOnlyArgument>(MakeUnq<int>(10), "shared");
    EXPECT_EQ(*unique->value, 5);
    EXPECT_EQ(unique->name, "unique");
    EXPECT_EQ(*shared->value, 10);
    EXPECT_EQ(shared->name, "shared");
    EXPECT_EQ(shared.GetReferenceCount(), 1u);
    EXPECT_EQ(*MakeUnq<int>(), 0);
    EXPECT_EQ(*MakeShrd<int>(), 0);
}

struct ThrowsOnConstruction {
    explicit ThrowsOnConstruction(int) { throw std::runtime_error("expected"); }
};

TEST(FactoryTest, PropagatesObjectConstructionFailure) {
    EXPECT_THROW(MakeUnq<ThrowsOnConstruction>(5), std::runtime_error);
    EXPECT_THROW(MakeShrd<ThrowsOnConstruction>(5), std::runtime_error);
}

TEST(ShrdPtrTest, MixedOperationsMatchIndependentReferenceModel) {
    int destroyed = 0;
    {
        std::vector<ShrdPtr<TrackedObject>> owners;
        for (int i = 0; i < 3; ++i) {
            owners.emplace_back(new TrackedObject{i, destroyed});
        }
        std::vector<ShrdPtr<TrackedObject>> slots(24);
        std::vector<int> expected(slots.size(), -1);
        std::uint32_t random = 42;
        auto next = [&random] {
            random = random * 1664525u + 1013904223u;
            return random;
        };

        for (int step = 0; step < 1200; ++step) {
            const auto left = next() % slots.size();
            const auto right = next() % slots.size();
            const int owner = static_cast<int>(next() % 3);
            switch (step % 6) {
            case 0:
                slots[left] = owners[owner];
                expected[left] = owner;
                break;
            case 1:
                slots[left] = slots[right];
                expected[left] = expected[right];
                break;
            case 2:
                slots[left] = std::move(slots[right]);
                if (left != right) {
                    expected[left] = expected[right];
                    expected[right] = -1;
                }
                break;
            case 3:
                slots[left].Swap(slots[right]);
                std::swap(expected[left], expected[right]);
                break;
            case 4:
                slots[left].Reset();
                expected[left] = -1;
                break;
            case 5: {
                ShrdPtr<TrackedObject> temporary(slots[right]);
                slots[left] = std::move(temporary);
                expected[left] = expected[right];
                break;
            }
            }

            std::size_t counts[3] = {1, 1, 1}; // Постоянные владельцы owners.
            for (std::size_t i = 0; i < slots.size(); ++i) {
                if (expected[i] < 0) {
                    ASSERT_FALSE(slots[i]) << "step " << step;
                    ASSERT_EQ(slots[i].GetReferenceCount(), 0u);
                } else {
                    ++counts[expected[i]];
                    ASSERT_EQ(slots[i].Get(), owners[expected[i]].Get());
                }
            }
            for (int i = 0; i < 3; ++i) {
                ASSERT_EQ(owners[i].GetReferenceCount(), counts[i]) << "step " << step;
            }
            ASSERT_EQ(destroyed, 0);
        }
    }
    EXPECT_EQ(destroyed, 3);
}

} // namespace
