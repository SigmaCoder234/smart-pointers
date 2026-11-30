#include <gtest/gtest.h>

#include <type_traits>

#include "ShrdPtr.hpp"
#include "UnqPtr.hpp"

TEST(PointerTypeTest, TraitsRejectInvalidConversions) {
    EXPECT_FALSE((std::is_constructible_v<UnqPtr<int>, UnqPtr<double>&&>));
    EXPECT_FALSE((std::is_assignable_v<UnqPtr<int>&, UnqPtr<double>&&>));
    EXPECT_FALSE((std::is_constructible_v<ShrdPtr<int>, const ShrdPtr<double>&>));
    EXPECT_FALSE((std::is_assignable_v<ShrdPtr<int>&, const ShrdPtr<double>&>));
    EXPECT_FALSE((std::is_constructible_v<ShrdPtr<int>, ShrdPtr<const int>&&>));
}
