// SPDX-License-Identifier: BSD-2-Clause
// Copyright The Music Player Daemon Project

#include <mpd/settings.h>

#include <gtest/gtest.h>

/* all tests pass explicit host, port and timeout values, so the
   environment variables MPD_HOST, MPD_PORT and MPD_TIMEOUT are not
   used */

TEST(Settings, Explicit)
{
	struct mpd_settings *settings =
		mpd_settings_new("example.com", 6601, 5000, nullptr, nullptr);
	ASSERT_NE(settings, nullptr);

	EXPECT_STREQ(mpd_settings_get_host(settings), "example.com");
	EXPECT_EQ(mpd_settings_get_port(settings), 6601u);
	EXPECT_EQ(mpd_settings_get_timeout_ms(settings), 5000u);
	EXPECT_EQ(mpd_settings_get_password(settings), nullptr);

	mpd_settings_free(settings);
}

TEST(Settings, Password)
{
	struct mpd_settings *settings =
		mpd_settings_new("example.com", 6601, 5000, nullptr, "secret");
	ASSERT_NE(settings, nullptr);
	EXPECT_STREQ(mpd_settings_get_host(settings), "example.com");
	EXPECT_STREQ(mpd_settings_get_password(settings), "secret");
	mpd_settings_free(settings);

	/* "password@host" */
	settings = mpd_settings_new("secret@example.com", 6601, 5000,
				    nullptr, nullptr);
	ASSERT_NE(settings, nullptr);
	EXPECT_STREQ(mpd_settings_get_host(settings), "example.com");
	EXPECT_STREQ(mpd_settings_get_password(settings), "secret");
	mpd_settings_free(settings);

	/* ... takes precedence over the password parameter */
	settings = mpd_settings_new("secret@example.com", 6601, 5000,
				    nullptr, "other");
	ASSERT_NE(settings, nullptr);
	EXPECT_STREQ(mpd_settings_get_host(settings), "example.com");
	EXPECT_STREQ(mpd_settings_get_password(settings), "secret");
	mpd_settings_free(settings);
}

TEST(Settings, LocalSocket)
{
	/* local sockets have no port */
	struct mpd_settings *settings =
		mpd_settings_new("/run/mpd/socket", 6601, 5000, nullptr, nullptr);
	ASSERT_NE(settings, nullptr);
	EXPECT_STREQ(mpd_settings_get_host(settings), "/run/mpd/socket");
	EXPECT_EQ(mpd_settings_get_port(settings), 0u);
	EXPECT_EQ(mpd_settings_get_password(settings), nullptr);
	mpd_settings_free(settings);

	settings = mpd_settings_new("secret@/run/mpd/socket", 6601, 5000,
				    nullptr, nullptr);
	ASSERT_NE(settings, nullptr);
	EXPECT_STREQ(mpd_settings_get_host(settings), "/run/mpd/socket");
	EXPECT_EQ(mpd_settings_get_port(settings), 0u);
	EXPECT_STREQ(mpd_settings_get_password(settings), "secret");
	mpd_settings_free(settings);

	/* a leading '@' is an abstract socket, not an empty
	   password */
	settings = mpd_settings_new("@mpd", 6601, 5000, nullptr, nullptr);
	ASSERT_NE(settings, nullptr);
	EXPECT_STREQ(mpd_settings_get_host(settings), "@mpd");
	EXPECT_EQ(mpd_settings_get_port(settings), 0u);
	EXPECT_EQ(mpd_settings_get_password(settings), nullptr);
	mpd_settings_free(settings);
}
