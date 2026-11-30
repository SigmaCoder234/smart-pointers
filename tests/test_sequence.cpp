#include <gtest/gtest.h>

#include <stdexcept>

#include "ShrdPtr.hpp"
#include "UnqPtr.hpp"
#include "sequence/DynamicArray.h"
#include "sequence/ImmutableArraySequence.h"
#include "sequence/ImmutableListSequence.h"
#include "sequence/LinkedList.h"
#include "sequence/MutableArraySequence.h"
#include "sequence/MutableListSequence.h"

// Проверяем, что Sequence из второй лабораторной корректно работает
// на умных указателях: нет утечек, лишних владельцев и висячих ссылок.
namespace {

struct Tracked {
    static inline int alive = 0;
    int value;
    explicit Tracked(int v = 0) : value(v) { ++alive; }
    Tracked(const Tracked& other) : value(other.value) { ++alive; }
    Tracked& operator=(const Tracked&) = default;
    ~Tracked() { --alive; }
};

using Item = ShrdPtr<Tracked>;

template<class S>
class MutableItemsTest : public ::testing::Test {};
using MutableItemTypes =
    ::testing::Types<MutableArraySequence<Item>, MutableListSequence<Item>>;
TYPED_TEST_SUITE(MutableItemsTest, MutableItemTypes);

template<class S>
class MutableIntsTest : public ::testing::Test {};
using MutableIntTypes =
    ::testing::Types<MutableArraySequence<int>, MutableListSequence<int>>;
TYPED_TEST_SUITE(MutableIntsTest, MutableIntTypes);

template<class S>
class ImmutableIntsTest : public ::testing::Test {};
using ImmutableIntTypes =
    ::testing::Types<ImmutableArraySequence<int>, ImmutableListSequence<int>>;
TYPED_TEST_SUITE(ImmutableIntsTest, ImmutableIntTypes);

int Twice(const int& x) { return x * 2; }
bool IsEven(const int& x) { return x % 2 == 0; }
int Add(const int& a, const int& b) { return a + b; }

TYPED_TEST(MutableItemsTest, ObjectsAreReleasedWithSequence) {
    {
        TypeParam sequence;
        for (int i = 0; i < 100; ++i) sequence.Append(MakeShrd<Tracked>(i));
        EXPECT_EQ(Tracked::alive, 100);
        EXPECT_EQ(sequence.Get(99)->value, 99);
    }
    EXPECT_EQ(Tracked::alive, 0);
}

TYPED_TEST(MutableItemsTest, SequenceSharesObjectInsteadOfCopyingIt) {
    auto owner = MakeShrd<Tracked>(5);
    {
        TypeParam sequence;
        sequence.Append(owner);
        EXPECT_EQ(owner.GetReferenceCount(), 2u);
        EXPECT_EQ(sequence.Get(0).Get(), owner.Get());
        EXPECT_EQ(Tracked::alive, 1);
    }
    EXPECT_EQ(owner.GetReferenceCount(), 1u);
}

TYPED_TEST(MutableItemsTest, RemoveAtDropsExactlyOneReference) {
    auto first = MakeShrd<Tracked>(1);
    auto second = MakeShrd<Tracked>(2);
    auto third = MakeShrd<Tracked>(3);
    TypeParam sequence;
    sequence.Append(first);
    sequence.Append(second);
    sequence.Append(third);

    sequence.RemoveAt(0);

    EXPECT_EQ(sequence.GetCount(), 2);
    EXPECT_EQ(first.GetReferenceCount(), 1u);
    EXPECT_EQ(second.GetReferenceCount(), 2u);
    EXPECT_EQ(third.GetReferenceCount(), 2u); // Хвост не должен держать лишнюю ссылку.
}

TYPED_TEST(MutableItemsTest, RemovingLastOwnerDestroysObject) {
    TypeParam sequence;
    sequence.Append(MakeShrd<Tracked>(1));
    sequence.Append(MakeShrd<Tracked>(2));

    sequence.RemoveAt(1);

    EXPECT_EQ(Tracked::alive, 1);
}

TYPED_TEST(MutableItemsTest, SetReleasesReplacedObject) {
    TypeParam sequence;
    sequence.Append(MakeShrd<Tracked>(1));

    sequence.Set(0, MakeShrd<Tracked>(2));

    EXPECT_EQ(Tracked::alive, 1);
    EXPECT_EQ(sequence.Get(0)->value, 2);
}

TYPED_TEST(MutableItemsTest, AppendingOwnElementWhileGrowingIsSafe) {
    auto owner = MakeShrd<Tracked>(7);
    TypeParam sequence;
    sequence.Append(owner);

    for (int i = 0; i < 64; ++i) sequence.Append(sequence.Get(0));

    EXPECT_EQ(sequence.GetCount(), 65);
    EXPECT_EQ(sequence.GetLast().Get(), owner.Get());
    EXPECT_EQ(owner.GetReferenceCount(), 66u);
}

TYPED_TEST(MutableIntsTest, ResultSharesStorageWithSource) {
    TypeParam sequence;

    auto result = sequence.Append(1);
    result->Append(2);

    EXPECT_EQ(sequence.GetCount(), 2);
    EXPECT_EQ(result->GetCount(), 2);
    EXPECT_EQ(sequence.Get(1), 2);
}

TYPED_TEST(MutableIntsTest, ResultOutlivesSource) {
    UnqPtr<Sequence<int>> result;
    {
        TypeParam sequence;
        result = sequence.Append(5);
    }
    EXPECT_EQ(result->GetCount(), 1);
    EXPECT_EQ(result->Get(0), 5);
}

TYPED_TEST(MutableIntsTest, ConcatWithItselfDoublesOnce) {
    TypeParam sequence;
    sequence.Append(1);
    sequence.Append(2);

    sequence.Concat(sequence);

    ASSERT_EQ(sequence.GetCount(), 4);
    EXPECT_EQ(sequence.Get(3), 2);
}

TYPED_TEST(MutableIntsTest, CopyIsIndependent) {
    TypeParam sequence;
    sequence.Append(1);

    TypeParam copy(sequence);
    copy.Append(2);

    EXPECT_EQ(sequence.GetCount(), 1);
    EXPECT_EQ(copy.GetCount(), 2);
}

TYPED_TEST(MutableIntsTest, MapWhereReduceAndInsert) {
    TypeParam sequence;
    for (int i = 1; i <= 4; ++i) sequence.Append(i);
    sequence.Prepend(0);
    sequence.InsertAt(9, 1);

    sequence.Map(Twice);
    EXPECT_EQ(sequence.Get(1), 18);

    sequence.Where(IsEven);
    EXPECT_EQ(sequence.GetCount(), 6);
    EXPECT_EQ(sequence.Reduce(Add, 0), 38);
}

TYPED_TEST(MutableIntsTest, SubSequenceIsInclusiveAndOwned) {
    TypeParam sequence;
    for (int i = 0; i < 5; ++i) sequence.Append(i);

    UnqPtr<Sequence<int>> part = sequence.GetSubSequence(1, 3);

    ASSERT_EQ(part->GetCount(), 3);
    EXPECT_EQ(part->GetFirst(), 1);
    EXPECT_EQ(part->GetLast(), 3);
}

TYPED_TEST(MutableIntsTest, InvalidIndexesThrow) {
    TypeParam sequence;
    sequence.Append(1);

    EXPECT_THROW(sequence.Get(1), std::out_of_range);
    EXPECT_THROW(sequence.Get(-1), std::out_of_range);
    EXPECT_THROW(sequence.RemoveAt(1), std::out_of_range);
    EXPECT_THROW(sequence.InsertAt(1, 2), std::out_of_range);
    EXPECT_THROW(sequence.GetSubSequence(0, 1), std::out_of_range);
}

TYPED_TEST(MutableIntsTest, TryGetReportsMissingValue) {
    TypeParam sequence;
    EXPECT_FALSE(sequence.TryGetFirst().HasValue());

    sequence.Append(4);

    EXPECT_EQ(sequence.TryGet(0).GetValue(), 4);
    EXPECT_FALSE(sequence.TryGet(1).HasValue());
    EXPECT_THROW(sequence.TryGet(1).GetValue(), std::out_of_range);
}

TYPED_TEST(ImmutableIntsTest, ModificationsReturnNewSequence) {
    TypeParam sequence;

    auto first = sequence.Append(1);
    auto second = first->Append(2);

    EXPECT_EQ(sequence.GetCount(), 0);
    EXPECT_EQ(first->GetCount(), 1);
    ASSERT_EQ(second->GetCount(), 2);
    EXPECT_EQ(second->Get(1), 2);
}

TYPED_TEST(ImmutableIntsTest, ConcatAndRemoveLeaveSourceIntact) {
    const int values[] = {1, 2, 3};
    TypeParam sequence(values, 3);

    auto doubled = sequence.Concat(sequence);
    auto shorter = sequence.RemoveAt(0);

    EXPECT_EQ(sequence.GetCount(), 3);
    EXPECT_EQ(doubled->GetCount(), 6);
    EXPECT_EQ(shorter->GetFirst(), 2);
}

TEST(SequenceOwnershipTest, ImmutableChainReleasesEveryIntermediateResult) {
    {
        ImmutableArraySequence<Item> sequence;
        auto current = sequence.Append(MakeShrd<Tracked>(1));
        for (int i = 0; i < 10; ++i) current = current->Append(MakeShrd<Tracked>(i));
        EXPECT_EQ(current->GetCount(), 11);
        EXPECT_EQ(Tracked::alive, 11);
    }
    EXPECT_EQ(Tracked::alive, 0);
}

TEST(SequenceOwnershipTest, SequenceIsUsableThroughBasePointer) {
    UnqPtr<Sequence<int>> sequence = MakeUnq<MutableArraySequence<int>>();
    sequence->Append(3);
    EXPECT_EQ(sequence->GetFirst(), 3);
}

struct Base {
    virtual ~Base() = default;
    virtual int Id() const { return 1; }
};
struct Derived : Base {
    int Id() const override { return 2; }
};

TEST(SequenceOwnershipTest, DerivedOwnerCanBeStoredAsBaseOwner) {
    MutableListSequence<ShrdPtr<Base>> sequence;
    auto derived = MakeShrd<Derived>();

    sequence.Append(derived);

    EXPECT_EQ(sequence.Get(0)->Id(), 2);
    EXPECT_EQ(derived.GetReferenceCount(), 2u);
}

struct CopyCounter {
    static inline long long assignments = 0;
    CopyCounter() = default;
    CopyCounter(const CopyCounter&) = default;
    CopyCounter& operator=(const CopyCounter&) {
        ++assignments;
        return *this;
    }
};

TEST(DynamicArrayTest, RepeatedGrowthIsAmortized) {
    constexpr int kSize = 4096;
    CopyCounter::assignments = 0;
    DynamicArray<CopyCounter> array(0);

    for (int i = 1; i <= kSize; ++i) array.Resize(i);

    // Удвоение ёмкости даёт не больше 2N копий элементов; без него их порядка N²/2.
    EXPECT_LE(CopyCounter::assignments, 2 * kSize);
}

TEST(DynamicArrayTest, ShrinkingReleasesDroppedElements) {
    DynamicArray<Item> array(2);
    array.Set(1, MakeShrd<Tracked>(1));

    array.Resize(1);

    EXPECT_EQ(Tracked::alive, 0);
}

TEST(EnumeratorTest, ArrayEnumeratorVisitsAllElementsAndResets) {
    const int values[] = {1, 2, 3};
    DynamicArray<int> array(values, 3);

    UnqPtr<IEnumerator<int>> enumerator = array.GetEnumerator();
    int sum = 0;
    while (enumerator->MoveNext()) sum += enumerator->Current();
    enumerator->Reset();

    EXPECT_EQ(sum, 6);
    EXPECT_TRUE(enumerator->MoveNext());
    EXPECT_EQ(enumerator->Current(), 1);
}

TEST(EnumeratorTest, ListEnumeratorVisitsAllElements) {
    const int values[] = {4, 5};
    LinkedList<int> list(values, 2);

    UnqPtr<IEnumerator<int>> enumerator = list.GetEnumerator();
    int sum = 0;
    while (enumerator->MoveNext()) sum += enumerator->Current();

    EXPECT_EQ(sum, 9);
}

TEST(LinkedListTest, SubListIncludesBothEnds) {
    const int values[] = {1, 2, 3, 4};
    LinkedList<int> list(values, 4);

    UnqPtr<LinkedList<int>> part = list.GetSubList(1, 2);

    ASSERT_EQ(part->GetCount(), 2);
    EXPECT_EQ(part->GetLast(), 3);
}

TEST(LinkedListTest, ConcatReturnsOwnedList) {
    const int values[] = {1, 2};
    LinkedList<int> list(values, 2);

    UnqPtr<LinkedList<int>> joined = list.Concat(&list);

    EXPECT_EQ(joined->GetCount(), 4);
    EXPECT_EQ(list.GetCount(), 2);
}

} // namespace
