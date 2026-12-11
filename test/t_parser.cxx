// SPDX-License-Identifier: BSD-2-Clause
// Copyright The Music Player Daemon Project

#include "config.h"
#include <mpd/pair.h>
#include <mpd/parser.h>
#include <mpd/song.h>

#include <gtest/gtest.h>

#ifdef HAVE_SETLOCALE
#include <locale.h>
#endif

#include <string.h>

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

static enum mpd_parser_result
Feed(struct mpd_parser *parser, const char *line) noexcept
{
	static char buffer[256];
	strcpy(buffer, line);
	return mpd_parser_feed(parser, buffer);
}

TEST(LineParser, Success)
{
	struct mpd_parser *parser = mpd_parser_new();
	ASSERT_NE(parser, nullptr);

	EXPECT_EQ(Feed(parser, "OK"), MPD_PARSER_SUCCESS);
	EXPECT_FALSE(mpd_parser_is_discrete(parser));

	EXPECT_EQ(Feed(parser, "list_OK"), MPD_PARSER_SUCCESS);
	EXPECT_TRUE(mpd_parser_is_discrete(parser));

	mpd_parser_free(parser);
}

TEST(LineParser, Pair)
{
	struct mpd_parser *parser = mpd_parser_new();
	ASSERT_NE(parser, nullptr);

	EXPECT_EQ(Feed(parser, "file: foo/bar.ogg"), MPD_PARSER_PAIR);
	EXPECT_STREQ(mpd_parser_get_name(parser), "file");
	EXPECT_STREQ(mpd_parser_get_value(parser), "foo/bar.ogg");

	/* only the first colon separates name and value */
	EXPECT_EQ(Feed(parser, "Title: a: b"), MPD_PARSER_PAIR);
	EXPECT_STREQ(mpd_parser_get_name(parser), "Title");
	EXPECT_STREQ(mpd_parser_get_value(parser), "a: b");

	/* an empty value */
	EXPECT_EQ(Feed(parser, "Title: "), MPD_PARSER_PAIR);
	EXPECT_STREQ(mpd_parser_get_name(parser), "Title");
	EXPECT_STREQ(mpd_parser_get_value(parser), "");

	mpd_parser_free(parser);
}

TEST(LineParser, Error)
{
	struct mpd_parser *parser = mpd_parser_new();
	ASSERT_NE(parser, nullptr);

	EXPECT_EQ(Feed(parser, "ACK [50@2] {play} No such song"),
		  MPD_PARSER_ERROR);
	EXPECT_EQ(mpd_parser_get_server_error(parser), MPD_SERVER_ERROR_NO_EXIST);
	EXPECT_EQ(mpd_parser_get_at(parser), 2u);
	EXPECT_STREQ(mpd_parser_get_message(parser), "No such song");

	/* without command and message */
	EXPECT_EQ(Feed(parser, "ACK [5@0] {}"), MPD_PARSER_ERROR);
	EXPECT_EQ(mpd_parser_get_server_error(parser), MPD_SERVER_ERROR_UNKNOWN_CMD);
	EXPECT_EQ(mpd_parser_get_at(parser), 0u);
	EXPECT_EQ(mpd_parser_get_message(parser), nullptr);

	mpd_parser_free(parser);
}

TEST(LineParser, Malformed)
{
	struct mpd_parser *parser = mpd_parser_new();
	ASSERT_NE(parser, nullptr);

	EXPECT_EQ(Feed(parser, "foo"), MPD_PARSER_MALFORMED);
	EXPECT_EQ(Feed(parser, "foo:bar"), MPD_PARSER_MALFORMED);
	EXPECT_EQ(Feed(parser, "ACK [50@2 {play} No such song"),
		  MPD_PARSER_MALFORMED);

	mpd_parser_free(parser);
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
