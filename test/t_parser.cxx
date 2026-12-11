// SPDX-License-Identifier: BSD-2-Clause
// Copyright The Music Player Daemon Project

#include "config.h"
#include <mpd/pair.h>
#include <mpd/song.h>

#include <gtest/gtest.h>

#ifdef HAVE_SETLOCALE
#include <locale.h>
#endif

static struct mpd_song *
Begin(const char *name, const char *value) noexcept
{
	const struct mpd_pair pair{name, value};
	return mpd_song_begin(&pair);
}

static bool
Feed(struct mpd_song *song, const char *name, const char *value) noexcept
{
	const struct mpd_pair pair{name, value};
	return mpd_song_feed(song, &pair);
}

TEST(Song, Parser)
{
	EXPECT_EQ(Begin("invalid", "dummy"), nullptr);

	struct mpd_song *song = Begin("file", "foo.ogg");
	ASSERT_NE(song, nullptr);

	EXPECT_STREQ(mpd_song_get_uri(song), "foo.ogg");
	EXPECT_EQ(mpd_song_get_real_uri(song), nullptr);
	EXPECT_EQ(mpd_song_get_id(song), 0u);
	EXPECT_EQ(mpd_song_get_duration(song), 0u);
	EXPECT_EQ(mpd_song_get_duration_ms(song), 0u);
	EXPECT_EQ(mpd_song_get_start_ms(song), 0u);
	EXPECT_EQ(mpd_song_get_start(song), 0u);
	EXPECT_EQ(mpd_song_get_end_ms(song), 0u);
	EXPECT_EQ(mpd_song_get_end(song), 0u);

	EXPECT_TRUE(Feed(song, "Range", "3-4.1"));
	EXPECT_EQ(mpd_song_get_start_ms(song), 3000u);
	EXPECT_EQ(mpd_song_get_start(song), 3u);
	EXPECT_EQ(mpd_song_get_end_ms(song), 4100u);
	EXPECT_EQ(mpd_song_get_end(song), 4u);

	EXPECT_TRUE(Feed(song, "Range", "-5"));
	EXPECT_EQ(mpd_song_get_start_ms(song), 0u);
	EXPECT_EQ(mpd_song_get_start(song), 0u);
	EXPECT_EQ(mpd_song_get_end_ms(song), 5000u);
	EXPECT_EQ(mpd_song_get_end(song), 5u);

	EXPECT_TRUE(Feed(song, "RealUri", "bar.ogg"));
	EXPECT_STREQ(mpd_song_get_real_uri(song), "bar.ogg");
	EXPECT_TRUE(Feed(song, "RealUri", "leak.ogg"));
	EXPECT_STREQ(mpd_song_get_real_uri(song), "leak.ogg");

	EXPECT_TRUE(Feed(song, "Id", "42"));
	EXPECT_EQ(mpd_song_get_id(song), 42u);

	EXPECT_TRUE(Feed(song, "duration", "12.3456"));
	EXPECT_EQ(mpd_song_get_duration_ms(song), 12346u);
	EXPECT_EQ(mpd_song_get_duration(song), 12u);

	EXPECT_TRUE(Feed(song, "duration", "34.5"));
	EXPECT_EQ(mpd_song_get_duration_ms(song), 34500u);
	EXPECT_EQ(mpd_song_get_duration(song), 35u);

	EXPECT_TRUE(Feed(song, "Time", "33"));
	EXPECT_EQ(mpd_song_get_duration_ms(song), 34500u);
	EXPECT_EQ(mpd_song_get_duration(song), 33u);

	mpd_song_free(song);
}

#ifdef HAVE_SETLOCALE

TEST(Song, Locale)
{
	/* choosing a locale that uses the comma instead of the dot as
	   the decimal separator to see if this affects libmpdclient
	   (it should not because MPD expects the dot) */
	setlocale(LC_ALL, "de_DE@UTF-8");

	struct mpd_song *song = Begin("file", "foo.ogg");
	ASSERT_NE(song, nullptr);

	EXPECT_TRUE(Feed(song, "duration", "12.3456"));
	EXPECT_EQ(mpd_song_get_duration_ms(song), 12346u);
	EXPECT_EQ(mpd_song_get_duration(song), 12u);

	mpd_song_free(song);

	setlocale(LC_ALL, "C");
}

#endif // HAVE_SETLOCALE
