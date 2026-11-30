#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

#include "ShrdPtr.hpp"
#include "UnqPtr.hpp"

namespace {

struct Animal {
    int value = 5;
    virtual ~Animal() = default;
};

struct Dog : Animal {
    int* destroyed = nullptr;
    ~Dog() override { if (destroyed != nullptr) ++(*destroyed); }
};

TEST(UnqPtrSubtypingTest, ConvertingMovePreservesAddressAndDeletesDerived) {
    int destroyed = 0;
    {
        auto derived = MakeUnq<Dog>();
        derived->destroyed = &destroyed;
        Animal* expected = derived.Get();
        UnqPtr<Animal> base(std::move(derived));
        EXPECT_FALSE(derived);
        EXPECT_EQ(base.Get(), expected);
        EXPECT_EQ(base->value, 5);
    }
    EXPECT_EQ(destroyed, 1);
}

TEST(UnqPtrSubtypingTest, ConvertingAssignmentReleasesOldObject) {
    int destroyed = 0;
    UnqPtr<Animal> base(new Dog);
    static_cast<Dog*>(base.Get())->destroyed = &destroyed;
    auto derived = MakeUnq<Dog>();
    base = std::move(derived);
    EXPECT_FALSE(derived);
    EXPECT_TRUE(base);
    EXPECT_EQ(destroyed, 1);
}

TEST(UnqPtrSubtypingTest, CanAddConstAndConvertEmpty) {
    auto source = MakeUnq<int>(5);
    UnqPtr<const int> constant(std::move(source));
    EXPECT_EQ(*constant, 5);
    EXPECT_FALSE(source);
    UnqPtr<Dog> empty;
    UnqPtr<Animal> base(std::move(empty));
    EXPECT_FALSE(base);
}

TEST(ShrdPtrSubtypingTest, ConvertingCopySharesCountAndOutlivesSource) {
    int destroyed = 0;
    ShrdPtr<Animal> base;
    {
        auto derived = MakeShrd<Dog>();
        derived->destroyed = &destroyed;
        base = derived;
        EXPECT_EQ(base.Get(), static_cast<Animal*>(derived.Get()));
        EXPECT_EQ(base.GetReferenceCount(), 2u);
    }
    EXPECT_EQ(destroyed, 0);
    EXPECT_EQ(base.GetReferenceCount(), 1u);
    EXPECT_EQ(base->value, 5);
    base.Reset();
    EXPECT_EQ(destroyed, 1);
}

TEST(ShrdPtrSubtypingTest, ConvertingMoveTransfersCount) {
    auto derived = MakeShrd<Dog>();
    auto alias = derived;
    ShrdPtr<Animal> base(std::move(derived));
    EXPECT_FALSE(derived);
    EXPECT_EQ(derived.GetReferenceCount(), 0u);
    EXPECT_EQ(base.Get(), static_cast<Animal*>(alias.Get()));
    EXPECT_EQ(base.GetReferenceCount(), 2u);
}

TEST(ShrdPtrSubtypingTest, ConvertingAssignmentsReleaseOldObject) {
    int destroyed = 0;
    ShrdPtr<Animal> base(new Dog);
    static_cast<Dog*>(base.Get())->destroyed = &destroyed;
    auto derived = MakeShrd<Dog>();
    base = derived;
    EXPECT_EQ(destroyed, 1);
    EXPECT_EQ(base.GetReferenceCount(), 2u);
    base = std::move(derived);
    EXPECT_FALSE(derived);
    EXPECT_EQ(base.GetReferenceCount(), 1u);
}

TEST(ShrdPtrSubtypingTest, ConstConversionCanBeChained) {
    auto derived = MakeShrd<Dog>();
    ShrdPtr<Animal> base(derived);
    ShrdPtr<const Animal> constant(base);
    EXPECT_EQ(constant.Get(), static_cast<const Animal*>(derived.Get()));
    EXPECT_EQ(constant.GetReferenceCount(), 3u);
    static_assert(std::is_same_v<decltype(*constant), const Animal&>);

    auto integer = MakeShrd<int>(5);
    ShrdPtr<const int> constInteger(std::move(integer));
    EXPECT_FALSE(integer);
    EXPECT_EQ(*constInteger, 5);
}

struct Left {
    int left = 1;
    virtual ~Left() = default;
};
struct Right {
    int right = 2;
    virtual ~Right() = default;
};
struct Multiple : Left, Right {
    int& destroyed;
    explicit Multiple(int& count) : destroyed(count) {}
    ~Multiple() override { ++destroyed; }
};
struct VirtualDerived : virtual Animal {
    int& destroyed;
    explicit VirtualDerived(int& count) : destroyed(count) {}
    ~VirtualDerived() override { ++destroyed; }
};

TEST(ShrdPtrSubtypingTest, MultipleInheritanceAdjustsPointerAndDeletesOnce) {
    int destroyed = 0;
    ShrdPtr<Right> right;
    {
        auto derived = MakeShrd<Multiple>(destroyed);
        ShrdPtr<Left> left(derived);
        right = derived;
        EXPECT_EQ(left.Get(), static_cast<Left*>(derived.Get()));
        EXPECT_EQ(right.Get(), static_cast<Right*>(derived.Get()));
        EXPECT_EQ(right->right, 2);
        EXPECT_EQ(right.GetReferenceCount(), 3u);
    }
    EXPECT_EQ(destroyed, 0);
    right.Reset();
    EXPECT_EQ(destroyed, 1);
}

TEST(ShrdPtrSubtypingTest, VirtualInheritanceAdjustsPointerAndDeletesOnce) {
    int destroyed = 0;
    ShrdPtr<Animal> base;
    {
        auto derived = MakeShrd<VirtualDerived>(destroyed);
        Animal* expected = derived.Get();
        base = std::move(derived);
        EXPECT_FALSE(derived);
        EXPECT_EQ(base.Get(), expected);
    }
    base.Reset();
    EXPECT_EQ(destroyed, 1);
}

TEST(ShrdPtrSubtypingTest, EmptyConversionsAndAssignmentsAreSafe) {
    ShrdPtr<Dog> empty;
    ShrdPtr<Animal> copy(empty);
    ShrdPtr<const Animal> moved(std::move(empty));
    EXPECT_FALSE(copy);
    EXPECT_FALSE(moved);
    EXPECT_EQ(copy.GetReferenceCount(), 0u);
    auto nonempty = MakeShrd<Animal>();
    nonempty = empty;
    EXPECT_FALSE(nonempty);
    nonempty = std::move(empty);
    EXPECT_EQ(nonempty.GetReferenceCount(), 0u);
}

} // namespace
