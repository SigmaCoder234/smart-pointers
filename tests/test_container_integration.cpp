#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include "ShrdPtr.hpp"
#include "UnqPtr.hpp"

// Совместимость указателей со стандартным контейнером. Sequence проверяется в test_sequence.cpp.
namespace {

struct TrackedObject {
    int& destroyed;
    explicit TrackedObject(int& count) : destroyed(count) {}
    ~TrackedObject() { ++destroyed; }
};

TEST(ContainerIntegrationTest, UniquePointersSurviveReallocationAndErase) {
    int destroyed = 0;
    {
        std::vector<UnqPtr<TrackedObject>> objects;
        for (int i = 0; i < 64; ++i) {
            objects.push_back(MakeUnq<TrackedObject>(destroyed));
        }
        EXPECT_EQ(destroyed, 0);
        auto extracted = std::move(objects.back());
        objects.pop_back();
        EXPECT_TRUE(extracted);
        objects.erase(objects.begin() + 10, objects.begin() + 40);
        EXPECT_EQ(destroyed, 30);
        EXPECT_EQ(objects.size(), 33u);
        for (const auto& object : objects) EXPECT_TRUE(object);
    }
    EXPECT_EQ(destroyed, 64);
}

TEST(ContainerIntegrationTest, SharedPointersCountCopiesAcrossReallocation) {
    int destroyed = 0;
    ShrdPtr<TrackedObject> owner(new TrackedObject(destroyed));
    std::vector<ShrdPtr<TrackedObject>> copies;
    for (int i = 0; i < 64; ++i) {
        copies.push_back(owner);
        ASSERT_EQ(owner.GetReferenceCount(), copies.size() + 1);
    }
    copies.erase(copies.begin() + 10, copies.begin() + 40);
    EXPECT_EQ(owner.GetReferenceCount(), copies.size() + 1);
    for (const auto& copy : copies) EXPECT_EQ(copy.Get(), owner.Get());
    copies.clear();
    EXPECT_EQ(owner.GetReferenceCount(), 1u);
    EXPECT_EQ(destroyed, 0);
    owner.Reset();
    EXPECT_EQ(destroyed, 1);
}

TEST(ContainerIntegrationTest, CopyingContainerSharesRatherThanClonesObjects) {
    int destroyed = 0;
    {
        std::vector<ShrdPtr<TrackedObject>> original;
        for (int i = 0; i < 16; ++i) {
            original.push_back(MakeShrd<TrackedObject>(destroyed));
        }
        auto copied = original;
        for (std::size_t i = 0; i < original.size(); ++i) {
            EXPECT_EQ(original[i].Get(), copied[i].Get());
            EXPECT_EQ(copied[i].GetReferenceCount(), 2u);
        }
        original.clear();
        EXPECT_EQ(destroyed, 0);
        for (const auto& object : copied) EXPECT_EQ(object.GetReferenceCount(), 1u);
    }
    EXPECT_EQ(destroyed, 16);
}

} // namespace
