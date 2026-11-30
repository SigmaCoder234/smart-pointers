#include <gtest/gtest.h>

#include <stdexcept>
#include "sequence/DynamicArray.h"
#include "sequence/LinkedList.h"
#include "sequence/MutableArraySequence.h"
#include "sequence/MutableListSequence.h"

namespace {

struct ThrowsOnCopy {
    static inline int alive = 0;
    static inline int copiesLeft = -1;
    int value = 0;

    ThrowsOnCopy() { ++alive; }
    ThrowsOnCopy(const ThrowsOnCopy& other) : value(other.value) {
        Check();
        ++alive;
    }
    ThrowsOnCopy& operator=(const ThrowsOnCopy& other) {
        Check();
        value = other.value;
        return *this;
    }
    ~ThrowsOnCopy() { --alive; }

    static void Check() {
        if (copiesLeft == 0) throw std::runtime_error("copy failed");
        if (copiesLeft > 0) --copiesLeft;
    }
};

class ExceptionSafetyTest : public ::testing::Test {
    void SetUp() override { ThrowsOnCopy::copiesLeft = -1; }
    void TearDown() override {
        ThrowsOnCopy::copiesLeft = -1;
        EXPECT_EQ(ThrowsOnCopy::alive, 0);
    }
};

TEST_F(ExceptionSafetyTest, ArrayConstructorsReleaseStorageOnCopyFailure) {
    ThrowsOnCopy values[3];
    const int baseline = ThrowsOnCopy::alive;
    ThrowsOnCopy::copiesLeft = 1;
    EXPECT_THROW((DynamicArray<ThrowsOnCopy>(values, 3)), std::runtime_error);
    EXPECT_EQ(ThrowsOnCopy::alive, baseline);
    ThrowsOnCopy::copiesLeft = -1;
    DynamicArray<ThrowsOnCopy> source(values, 3);
    const int withSource = ThrowsOnCopy::alive;
    ThrowsOnCopy::copiesLeft = 1;
    EXPECT_THROW((DynamicArray<ThrowsOnCopy>(source)), std::runtime_error);
    EXPECT_EQ(ThrowsOnCopy::alive, withSource);
}

TEST_F(ExceptionSafetyTest, ArrayGrowthKeepsOldStorageOnCopyFailure) {
    DynamicArray<ThrowsOnCopy> array(2);
    ThrowsOnCopy value;
    value.value = 7;
    array.Set(0, value);
    const int baseline = ThrowsOnCopy::alive;
    ThrowsOnCopy::copiesLeft = 1;
    EXPECT_THROW(array.Resize(5), std::runtime_error);
    EXPECT_EQ(ThrowsOnCopy::alive, baseline);
    EXPECT_EQ(array.GetCount(), 2);
    EXPECT_EQ(array.Get(0).value, 7);
}

TEST_F(ExceptionSafetyTest, ArrayAssignmentKeepsOldValuesOnCopyFailure) {
    DynamicArray<ThrowsOnCopy> source(3);
    DynamicArray<ThrowsOnCopy> target(1);
    ThrowsOnCopy value;
    value.value = 42;
    target.Set(0, value);
    const int baseline = ThrowsOnCopy::alive;
    ThrowsOnCopy::copiesLeft = 1;
    EXPECT_THROW(target = source, std::runtime_error);
    EXPECT_EQ(ThrowsOnCopy::alive, baseline);
    EXPECT_EQ(target.GetCount(), 1);
    EXPECT_EQ(target.Get(0).value, 42);
}

TEST_F(ExceptionSafetyTest, ListConstructorsReleaseNodesOnCopyFailure) {
    ThrowsOnCopy values[3];
    const int baseline = ThrowsOnCopy::alive;
    ThrowsOnCopy::copiesLeft = 1;
    EXPECT_THROW((LinkedList<ThrowsOnCopy>(values, 3)), std::runtime_error);
    EXPECT_EQ(ThrowsOnCopy::alive, baseline);
    ThrowsOnCopy::copiesLeft = -1;
    LinkedList<ThrowsOnCopy> source(values, 3);
    const int withSource = ThrowsOnCopy::alive;
    ThrowsOnCopy::copiesLeft = 1;
    EXPECT_THROW((LinkedList<ThrowsOnCopy>(source)), std::runtime_error);
    EXPECT_EQ(ThrowsOnCopy::alive, withSource);
}

TEST_F(ExceptionSafetyTest, ListAssignmentKeepsOldValuesOnCopyFailure) {
    ThrowsOnCopy values[3];
    LinkedList<ThrowsOnCopy> source(values, 3);
    LinkedList<ThrowsOnCopy> target;
    values[0].value = 42;
    target.Append(values[0]);
    const int baseline = ThrowsOnCopy::alive;
    ThrowsOnCopy::copiesLeft = 1;
    EXPECT_THROW(target = source, std::runtime_error);
    EXPECT_EQ(ThrowsOnCopy::alive, baseline);
    EXPECT_EQ(target.GetCount(), 1);
    EXPECT_EQ(target.GetFirst().value, 42);
}

TEST(ContainerInputTest, NullArrayRequiresZeroCount) {
    EXPECT_THROW((DynamicArray<int>(nullptr, 1)), std::invalid_argument);
    EXPECT_THROW((LinkedList<int>(nullptr, 1)), std::invalid_argument);
    EXPECT_NO_THROW((DynamicArray<int>(nullptr, 0)));
    EXPECT_NO_THROW((LinkedList<int>(nullptr, 0)));
    EXPECT_THROW((DynamicArray<int>(-1)), std::invalid_argument);
    EXPECT_THROW((LinkedList<int>(nullptr, -1)), std::invalid_argument);
}

template<class S>
class CallbackInputTest : public ::testing::Test {};
using Sequences = ::testing::Types<MutableArraySequence<int>, MutableListSequence<int>>;
TYPED_TEST_SUITE(CallbackInputTest, Sequences);

TYPED_TEST(CallbackInputTest, NullCallbacksThrowEvenOnEmptySequence) {
    TypeParam sequence;
    EXPECT_THROW(sequence.Map(nullptr), std::invalid_argument);
    EXPECT_THROW(sequence.Where(nullptr), std::invalid_argument);
    EXPECT_THROW(sequence.Reduce(nullptr, 0), std::invalid_argument);
    sequence.Append(1);
    EXPECT_THROW(sequence.Map(nullptr), std::invalid_argument);
    EXPECT_THROW(sequence.Where(nullptr), std::invalid_argument);
    EXPECT_THROW(sequence.Reduce(nullptr, 0), std::invalid_argument);
    EXPECT_EQ(sequence.GetFirst(), 1);
}

} // namespace
