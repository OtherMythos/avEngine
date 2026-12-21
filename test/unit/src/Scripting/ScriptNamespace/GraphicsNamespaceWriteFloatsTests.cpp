#include "gtest/gtest.h"

#include <limits>

#include "Scripting/ScriptNamespace/GraphicsNamespace.h"

static bool fits(size_t blobSizeBytes, SQInteger offset, size_t count){
    return AV::GraphicsNamespace::writeFloatsFit(blobSizeBytes, offset, count);
}

TEST(GraphicsNamespaceWriteFloatsTests, writeFillingWholeBlobFits){
    EXPECT_TRUE(fits(60, 0, 15));
}

TEST(GraphicsNamespaceWriteFloatsTests, writeEndingExactlyAtEndFits){
    EXPECT_TRUE(fits(60, 56, 1));
}

TEST(GraphicsNamespaceWriteFloatsTests, writeOneFloatPastEndDoesNotFit){
    EXPECT_FALSE(fits(60, 0, 16));
    EXPECT_FALSE(fits(60, 57, 1));
}

TEST(GraphicsNamespaceWriteFloatsTests, offsetPastEndDoesNotFit){
    EXPECT_FALSE(fits(60, 64, 1));
    EXPECT_FALSE(fits(60, 64, 0));
}

TEST(GraphicsNamespaceWriteFloatsTests, negativeOffsetDoesNotFit){
    EXPECT_FALSE(fits(60, -4, 1));
}

TEST(GraphicsNamespaceWriteFloatsTests, noValuesAtEndFits){
    EXPECT_TRUE(fits(60, 60, 0));
}

TEST(GraphicsNamespaceWriteFloatsTests, unalignedOffsetFitsWhenRoomRemains){
    EXPECT_TRUE(fits(9, 1, 2));
    EXPECT_FALSE(fits(9, 2, 2));
}

TEST(GraphicsNamespaceWriteFloatsTests, hugeCountDoesNotOverflow){
    EXPECT_FALSE(fits(60, 0, std::numeric_limits<size_t>::max()));
}
