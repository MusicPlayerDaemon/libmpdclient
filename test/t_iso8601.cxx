// SPDX-License-Identifier: BSD-2-Clause
// Copyright The Music Player Daemon Project

extern "C" {
#include "iso8601.h"
}

#include <gtest/gtest.h>

#include <time.h>

TEST(ISO8601, FormatParse)
{
	char buffer[64];
	const time_t now = time(nullptr);
	ASSERT_TRUE(iso8601_datetime_format(buffer, sizeof(buffer), now));
	EXPECT_EQ(iso8601_datetime_parse(buffer), now);
}
