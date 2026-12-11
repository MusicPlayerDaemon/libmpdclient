// SPDX-License-Identifier: BSD-2-Clause
// Copyright The Music Player Daemon Project

#include "config.h"
#include <mpd/connection.h>
#include <mpd/response.h>
#include <mpd/capabilities.h>
#include <mpd/queue.h>
#include <mpd/playlist.h>
#include <mpd/database.h>
#include <mpd/search.h>
#include <mpd/player.h>
#include <mpd/mount.h>
#include <mpd/sticker.h>
#include <mpd/mixer.h>
#include <mpd/output.h>
#include <mpd/partition.h>
#include <mpd/message.h>
#include <mpd/neighbor.h>
#include <mpd/fingerprint.h>
#include <mpd/albumart.h>
#include <mpd/readpicture.h>
#include <mpd/binary.h>
#include <mpd/password.h>
#include <mpd/idle.h>
#include <mpd/replay_gain.h>
#include <mpd/stringnormalization.h>
#include <mpd/status.h>
#include <mpd/stats.h>
#include <mpd/send.h>

extern "C" {
#include "capture.h"
}

#include <gtest/gtest.h>

#include <string>

#include <stdio.h>
#include <limits.h>

#ifdef HAVE_SETLOCALE
#include <locale.h>
#endif

class CommandTest : public ::testing::Test {
protected:
	struct test_capture capture;
	struct mpd_connection *c;

	void SetUp() override {
		c = test_capture_init(&capture);
		ASSERT_NE(c, nullptr);
	}

	void TearDown() override {
		if (c != nullptr) {
			mpd_connection_free(c);
			test_capture_deinit(&capture);
		}
	}

	/**
	 * Receive the command sent by libmpdclient and let "MPD"
	 * cancel it, so the connection can be used for the next
	 * command.
	 */
	std::string ReceiveAndCancel() {
		const char *s = test_capture_receive(&capture);
		test_capture_send(&capture, "ACK [5@0] {} cancel\n");
		mpd_response_finish(c);
		EXPECT_TRUE(mpd_connection_clear_error(c));
		return s != nullptr ? s : "(null)";
	}
};

TEST_F(CommandTest, Quote)
{
	EXPECT_TRUE(mpd_send_add(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "add \"foo\"\n");

	EXPECT_TRUE(mpd_send_add(c, ""));
	EXPECT_EQ(ReceiveAndCancel(), "add \"\"\n");

	EXPECT_TRUE(mpd_send_add(c, "'"));
	EXPECT_EQ(ReceiveAndCancel(), "add \"'\"\n");

	EXPECT_TRUE(mpd_send_add(c, "\""));
	EXPECT_EQ(ReceiveAndCancel(), "add \"\\\"\"\n");

	EXPECT_TRUE(mpd_send_add(c, "\\"));
	EXPECT_EQ(ReceiveAndCancel(), "add \"\\\\\"\n");

	/* CR and LF cannot be represented in the MPD protocol and are
	   thus illegal; libmpdclient will reject them */
	EXPECT_FALSE(mpd_send_add(c, "\n"));
	EXPECT_FALSE(mpd_send_add(c, "\r"));
}

TEST_F(CommandTest, CapabilitiesCommands)
{
	EXPECT_TRUE(mpd_send_allowed_commands(c));
	EXPECT_EQ(ReceiveAndCancel(), "commands\n");

	EXPECT_TRUE(mpd_send_disallowed_commands(c));
	EXPECT_EQ(ReceiveAndCancel(), "notcommands\n");

	EXPECT_TRUE(mpd_send_list_url_schemes(c));
	EXPECT_EQ(ReceiveAndCancel(), "urlhandlers\n");

	EXPECT_TRUE(mpd_send_list_tag_types(c));
	EXPECT_EQ(ReceiveAndCancel(), "tagtypes\n");

	static const enum mpd_tag_type types[] = {
		MPD_TAG_COMMENT,
		MPD_TAG_PERFORMER,
		MPD_TAG_MUSICBRAINZ_RELEASETRACKID,
	};

	EXPECT_TRUE(mpd_send_disable_tag_types(c, types, 3));
	EXPECT_EQ(ReceiveAndCancel(), "tagtypes disable Comment Performer MUSICBRAINZ_RELEASETRACKID\n");

	EXPECT_TRUE(mpd_send_enable_tag_types(c, types, 3));
	EXPECT_EQ(ReceiveAndCancel(), "tagtypes enable Comment Performer MUSICBRAINZ_RELEASETRACKID\n");

	EXPECT_TRUE(mpd_send_clear_tag_types(c));
	EXPECT_EQ(ReceiveAndCancel(), "tagtypes \"clear\"\n");
}

TEST_F(CommandTest, QueueCommands)
{
	EXPECT_TRUE(mpd_send_list_queue_meta(c));
	EXPECT_EQ(ReceiveAndCancel(), "playlistinfo\n");

	EXPECT_TRUE(mpd_send_list_queue_range_meta(c, 0, 1));
	EXPECT_EQ(ReceiveAndCancel(), "playlistinfo \"0:1\"\n");

	EXPECT_TRUE(mpd_send_list_queue_range_meta(c, 42, UINT_MAX));
	EXPECT_EQ(ReceiveAndCancel(), "playlistinfo \"42:\"\n");

	EXPECT_TRUE(mpd_send_get_queue_song_pos(c, 42));
	EXPECT_EQ(ReceiveAndCancel(), "playlistinfo \"42\"\n");

	EXPECT_TRUE(mpd_send_queue_changes_meta(c, 42));
	EXPECT_EQ(ReceiveAndCancel(), "plchanges \"42\"\n");

	EXPECT_TRUE(mpd_send_queue_changes_meta_range(c, 42, 6, 7));
	EXPECT_EQ(ReceiveAndCancel(), "plchanges \"42\" \"6:7\"\n");

	EXPECT_TRUE(mpd_send_queue_changes_brief(c, 42));
	EXPECT_EQ(ReceiveAndCancel(), "plchangesposid \"42\"\n");

	EXPECT_TRUE(mpd_send_queue_changes_meta_range(c, 42, 6, UINT_MAX));
	EXPECT_EQ(ReceiveAndCancel(), "plchanges \"42\" \"6:\"\n");

	EXPECT_TRUE(mpd_send_add_tag_id(c, 42, MPD_TAG_COMMENT, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "addtagid \"42\" \"Comment\" \"foo\"\n");

	EXPECT_TRUE(mpd_send_clear_tag_id(c, 42, MPD_TAG_COMMENT));
	EXPECT_EQ(ReceiveAndCancel(), "cleartagid \"42\" \"Comment\"\n");

	EXPECT_TRUE(mpd_send_clear_all_tags_id(c, 42));
	EXPECT_EQ(ReceiveAndCancel(), "cleartagid \"42\"\n");

	EXPECT_TRUE(mpd_send_range_id(c, 42, 0, 666));
	EXPECT_EQ(ReceiveAndCancel(), "rangeid \"42\" \"0.000:666.000\"\n");

	EXPECT_TRUE(mpd_send_range_id(c, 42, 6, -1));
	EXPECT_EQ(ReceiveAndCancel(), "rangeid \"42\" \"6.000:\"\n");
}

TEST_F(CommandTest, PlaylistCommands)
{
	EXPECT_TRUE(mpd_send_list_playlists(c));
	EXPECT_EQ(ReceiveAndCancel(), "listplaylists\n");

	EXPECT_TRUE(mpd_send_list_playlist(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "listplaylist \"foo\"\n");

	EXPECT_TRUE(mpd_send_list_playlist_meta(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "listplaylistinfo \"foo\"\n");

	EXPECT_TRUE(mpd_send_playlist_clear(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "playlistclear \"foo\"\n");

	EXPECT_TRUE(mpd_send_playlist_add(c, "foo", "bar"));
	EXPECT_EQ(ReceiveAndCancel(), "playlistadd \"foo\" \"bar\"\n");

	EXPECT_TRUE(mpd_send_save(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "save \"foo\"\n");

	EXPECT_TRUE(mpd_send_load(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "load \"foo\"\n");

	EXPECT_TRUE(mpd_send_load_range(c, "foo", 2, 5));
	EXPECT_EQ(ReceiveAndCancel(), "load \"foo\" \"2:5\"\n");

	EXPECT_TRUE(mpd_send_load_range(c, "foo", 2, UINT_MAX));
	EXPECT_EQ(ReceiveAndCancel(), "load \"foo\" \"2:\"\n");
}

TEST_F(CommandTest, PlaylistSearch)
{
	/* a search without window */
	EXPECT_TRUE(mpd_playlist_search_begin(c, "foo", "(Artist == \"Queen\")"));
	EXPECT_TRUE(mpd_playlist_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchplaylist \"foo\" \"(Artist == \\\"Queen\\\")\"\n");

	/* with a window */
	EXPECT_TRUE(mpd_playlist_search_begin(c, "foo", "(Artist == \"Queen\")"));
	EXPECT_TRUE(mpd_playlist_search_add_window(c, 0, 10));
	EXPECT_TRUE(mpd_playlist_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchplaylist \"foo\" \"(Artist == \\\"Queen\\\")\" window 0:10\n");

	/* an open-ended window */
	EXPECT_TRUE(mpd_playlist_search_begin(c, "foo", "(Artist == \"Queen\")"));
	EXPECT_TRUE(mpd_playlist_search_add_window(c, 5, UINT_MAX));
	EXPECT_TRUE(mpd_playlist_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchplaylist \"foo\" \"(Artist == \\\"Queen\\\")\" window 5:\n");
}

TEST_F(CommandTest, PlaylistSearchQuote)
{
	/* both the playlist name and the expression must be escaped */
	EXPECT_TRUE(mpd_playlist_search_begin(c, "double \" quote",
					      "back\\slash"));
	EXPECT_TRUE(mpd_playlist_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchplaylist \"double \\\" quote\" \"back\\\\slash\"\n");

	/* empty strings are passed through as empty quoted arguments */
	EXPECT_TRUE(mpd_playlist_search_begin(c, "", ""));
	EXPECT_TRUE(mpd_playlist_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchplaylist \"\" \"\"\n");
}

TEST_F(CommandTest, PlaylistSearchCancel)
{
	/* start a search, but cancel it */
	EXPECT_TRUE(mpd_playlist_search_begin(c, "foo", "(Artist == \"Queen\")"));
	EXPECT_TRUE(mpd_playlist_search_add_window(c, 0, 10));
	mpd_playlist_search_cancel(c);

	/* after cancelling, a new search can be started, and the
	   cancelled one leaves no remains */
	EXPECT_TRUE(mpd_playlist_search_begin(c, "bar", "(Album == \"News\")"));
	EXPECT_TRUE(mpd_playlist_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchplaylist \"bar\" \"(Album == \\\"News\\\")\"\n");
}

TEST_F(CommandTest, PlaylistSearchState)
{
	/* committing without a search in progress fails */
	EXPECT_FALSE(mpd_playlist_search_commit(c));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	/* so does adding a window */
	EXPECT_FALSE(mpd_playlist_search_add_window(c, 0, 10));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	/* a second mpd_playlist_search_begin() without commit fails */
	EXPECT_TRUE(mpd_playlist_search_begin(c, "foo", "(Artist == \"Queen\")"));
	EXPECT_FALSE(mpd_playlist_search_begin(c, "bar", "(Album == \"News\")"));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	/* the first search is still intact and can be committed */
	EXPECT_TRUE(mpd_playlist_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchplaylist \"foo\" \"(Artist == \\\"Queen\\\")\"\n");
}

TEST_F(CommandTest, DatabaseCommands)
{
	EXPECT_TRUE(mpd_send_list_files(c, "nfs://foo/bar"));
	EXPECT_EQ(ReceiveAndCancel(), "listfiles \"nfs://foo/bar\"\n");
}

TEST_F(CommandTest, Search)
{
	/* start a search, but cancel it */
	EXPECT_TRUE(mpd_search_queue_songs(c, false));
	EXPECT_TRUE(mpd_search_add_uri_constraint(c, MPD_OPERATOR_DEFAULT,
						  "foo"));
	mpd_search_cancel(c);

	/* start a new search */
	EXPECT_TRUE(mpd_search_db_songs(c, true));
	EXPECT_TRUE(mpd_search_add_base_constraint(c, MPD_OPERATOR_DEFAULT,
						   "foo"));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "Queen"));
	EXPECT_TRUE(mpd_search_add_any_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						      "Foo"));
	EXPECT_TRUE(mpd_search_add_sort_tag(c, MPD_TAG_DATE, false));
	EXPECT_TRUE(mpd_search_add_window(c, 7, 9));
	EXPECT_TRUE(mpd_search_commit(c));

	EXPECT_EQ(ReceiveAndCancel(), "find base \"foo\" Artist \"Queen\" any \"Foo\" sort Date window 7:9\n");

	/* another search */
	EXPECT_TRUE(mpd_search_db_songs(c, false));
	EXPECT_TRUE(mpd_search_add_base_constraint(c, MPD_OPERATOR_DEFAULT,
						   "foo"));
	EXPECT_TRUE(mpd_search_add_sort_tag(c, MPD_TAG_DATE, false));
	EXPECT_TRUE(mpd_search_add_window(c, 7, 9));
	EXPECT_TRUE(mpd_search_commit(c));

	EXPECT_EQ(ReceiveAndCancel(), "search base \"foo\" sort Date window 7:9\n");

	/* check backslash escape */
	EXPECT_TRUE(mpd_search_db_songs(c, false));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "double quote: \" and backslash: \\"));
	EXPECT_TRUE(mpd_search_commit(c));

	EXPECT_EQ(ReceiveAndCancel(), "search Artist \"double quote: \\\" and backslash: \\\\\"\n");
}

TEST_F(CommandTest, Expression)
{
	EXPECT_TRUE(mpd_search_db_songs(c, true));
	EXPECT_TRUE(mpd_search_add_expression(c, "(Artist == \"Queen\")"));
	EXPECT_TRUE(mpd_search_commit(c));

	EXPECT_EQ(ReceiveAndCancel(), "find \"(Artist == \\\"Queen\\\")\"\n");
}

TEST_F(CommandTest, List)
{
	EXPECT_TRUE(mpd_search_db_tags(c, MPD_TAG_ARTIST));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "list Artist\n");

	EXPECT_TRUE(mpd_search_db_tags(c, MPD_TAG_ALBUM));
	EXPECT_TRUE(mpd_search_add_group_tag(c, MPD_TAG_ARTIST));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "list Album group Artist\n");
}

TEST_F(CommandTest, Count)
{
	EXPECT_TRUE(mpd_count_db_songs(c));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "Queen"));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "count Artist \"Queen\"\n");

	EXPECT_TRUE(mpd_count_db_songs(c));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "Queen"));
	EXPECT_TRUE(mpd_search_add_group_tag(c, MPD_TAG_ALBUM));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "count Artist \"Queen\" group Album\n");
}

TEST_F(CommandTest, SearchAddDbSongsToPlaylist)
{
	/* mpd_search_add_db_songs_to_playlist() emits a trailing space;
	   without a constraint it is the last character of the command
	   (this pins the string truncation bug fixed in 4754e8da) */
	EXPECT_TRUE(mpd_search_add_db_songs_to_playlist(c, "foo"));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchaddpl \"foo\" \n");

	/* each constraint adds a leading space of its own, so there are
	   two spaces after the playlist name */
	EXPECT_TRUE(mpd_search_add_db_songs_to_playlist(c, "foo"));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "Queen"));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchaddpl \"foo\"  Artist \"Queen\"\n");

	/* with sort and window */
	EXPECT_TRUE(mpd_search_add_db_songs_to_playlist(c, "foo"));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "Queen"));
	EXPECT_TRUE(mpd_search_add_sort_tag(c, MPD_TAG_DATE, false));
	EXPECT_TRUE(mpd_search_add_window(c, 0, 10));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchaddpl \"foo\"  Artist \"Queen\" sort Date window 0:10\n");

	/* the playlist name must be escaped */
	EXPECT_TRUE(mpd_search_add_db_songs_to_playlist(c, "double \" quote"));
	EXPECT_TRUE(mpd_search_add_expression(c, "(Artist == \"Queen\")"));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchaddpl \"double \\\" quote\"  \"(Artist == \\\"Queen\\\")\"\n");

	/* an empty playlist name */
	EXPECT_TRUE(mpd_search_add_db_songs_to_playlist(c, ""));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchaddpl \"\" \n");

	/* a cancelled request leaves no remains */
	EXPECT_TRUE(mpd_search_add_db_songs_to_playlist(c, "foo"));
	mpd_search_cancel(c);
	EXPECT_TRUE(mpd_search_add_db_songs_to_playlist(c, "bar"));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "searchaddpl \"bar\" \n");

	/* a second request without commit fails */
	EXPECT_TRUE(mpd_search_add_db_songs_to_playlist(c, "foo"));
	EXPECT_FALSE(mpd_search_add_db_songs_to_playlist(c, "bar"));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));
	mpd_search_cancel(c);
}

TEST_F(CommandTest, StickerSearch)
{
	/* note: unlike the base URI and the name, the sticker type is
	   inserted into the command without quoting */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\"\n");

	/* a NULL base URI is equivalent to an empty one */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", "", "rating"));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\"\n");

	/* with a base URI */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", "foo/bar", "rating"));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"foo/bar\" \"rating\"\n");

	/* with a value constraint */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_TRUE(mpd_sticker_search_add_value_constraint(c, MPD_STICKER_OP_EQ,
							    "5"));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\" = \"5\"\n");

	/* everything combined */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", "foo/bar", "rating"));
	EXPECT_TRUE(mpd_sticker_search_add_value_constraint(c,
							    MPD_STICKER_OP_GT_INT,
							    "5"));
	EXPECT_TRUE(mpd_sticker_search_add_sort(c, MPD_STICKER_SORT_VALUE_INT,
					        false));
	EXPECT_TRUE(mpd_sticker_search_add_window(c, 0, 10));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"foo/bar\" \"rating\" gt \"5\" sort value_int window 0:10\n");

	/* an open-ended window */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_TRUE(mpd_sticker_search_add_window(c, 5, UINT_MAX));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\" window 5:\n");
}

TEST_F(CommandTest, StickerSearchOperators)
{
	static const struct {
		enum mpd_sticker_operator oper;
		const char *str;
	} operators[] = {
		{ MPD_STICKER_OP_EQ, "=" },
		{ MPD_STICKER_OP_GT, ">" },
		{ MPD_STICKER_OP_LT, "<" },
		{ MPD_STICKER_OP_EQ_INT, "eq" },
		{ MPD_STICKER_OP_GT_INT, "gt" },
		{ MPD_STICKER_OP_LT_INT, "lt" },
		{ MPD_STICKER_OP_CONTAINS, "contains" },
		{ MPD_STICKER_OP_STARTS_WITH, "starts_with" },
	};

	for (const auto &i : operators) {
		EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
		EXPECT_TRUE(mpd_sticker_search_add_value_constraint(c,
								    i.oper,
								    "5"));
		EXPECT_TRUE(mpd_sticker_search_commit(c));

		char expected[128];
		snprintf(expected, sizeof(expected),
			 "sticker find song \"\" \"rating\" %s \"5\"\n",
			 i.str);
		EXPECT_EQ(ReceiveAndCancel(), expected);
	}

	/* an unknown operator is rejected; the request is left intact
	   and must be cancelled by the caller */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_FALSE(mpd_sticker_search_add_value_constraint(c,
							     MPD_STICKER_OP_UNKNOWN,
							     "5"));
	mpd_sticker_search_cancel(c);
}

TEST_F(CommandTest, StickerSearchSort)
{
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_TRUE(mpd_sticker_search_add_sort(c, MPD_STICKER_SORT_URI, false));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\" sort uri\n");

	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_TRUE(mpd_sticker_search_add_sort(c, MPD_STICKER_SORT_VALUE, false));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\" sort value\n");

	/* descending sort is indicated by a "-" prefix */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_TRUE(mpd_sticker_search_add_sort(c, MPD_STICKER_SORT_VALUE_INT,
					        true));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\" sort -value_int\n");

	/* an unknown sort is rejected */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_FALSE(mpd_sticker_search_add_sort(c, MPD_STICKER_SORT_UNKNOWN,
					         false));
	mpd_sticker_search_cancel(c);
}

TEST_F(CommandTest, StickerSearchQuote)
{
	/* the base URI and the name must be escaped */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", "double \" quote",
					     "back\\slash"));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"double \\\" quote\" \"back\\\\slash\"\n");

	/* so must the constraint value */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_TRUE(mpd_sticker_search_add_value_constraint(c,
							    MPD_STICKER_OP_CONTAINS,
							    "double \" quote"));
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\" contains \"double \\\" quote\"\n");
}

TEST_F(CommandTest, StickerSearchState)
{
	/* committing without a search in progress fails */
	EXPECT_FALSE(mpd_sticker_search_commit(c));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	/* so do the "add" functions */
	EXPECT_FALSE(mpd_sticker_search_add_value_constraint(c,
							     MPD_STICKER_OP_EQ,
							     "5"));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	EXPECT_FALSE(mpd_sticker_search_add_sort(c, MPD_STICKER_SORT_URI, false));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	EXPECT_FALSE(mpd_sticker_search_add_window(c, 0, 10));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	/* a cancelled request leaves no remains */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	mpd_sticker_search_cancel(c);

	/* a second mpd_sticker_search_begin() without commit fails */
	EXPECT_TRUE(mpd_sticker_search_begin(c, "song", NULL, "rating"));
	EXPECT_FALSE(mpd_sticker_search_begin(c, "playlist", NULL, "foo"));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_STATE);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	/* the first search is still intact and can be committed */
	EXPECT_TRUE(mpd_sticker_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(),
		  "sticker find song \"\" \"rating\"\n");
}

TEST_F(CommandTest, PlayerCommands)
{
	EXPECT_TRUE(mpd_send_seek_pos(c, 2, 120));
	EXPECT_EQ(ReceiveAndCancel(), "seek \"2\" \"120\"\n");

	EXPECT_TRUE(mpd_send_seek_id(c, 2, 120));
	EXPECT_EQ(ReceiveAndCancel(), "seekid \"2\" \"120\"\n");

	EXPECT_TRUE(mpd_send_seek_id_float(c, 2, 120.5));
	EXPECT_EQ(ReceiveAndCancel(), "seekid \"2\" \"120.500\"\n");

	EXPECT_TRUE(mpd_send_seek_current(c, 42, false));
	EXPECT_EQ(ReceiveAndCancel(), "seekcur \"42.000\"\n");

	EXPECT_TRUE(mpd_send_seek_current(c, 42, true));
	EXPECT_EQ(ReceiveAndCancel(), "seekcur \"+42.000\"\n");

	EXPECT_TRUE(mpd_send_seek_current(c, -42, false));
	EXPECT_EQ(ReceiveAndCancel(), "seekcur \"-42.000\"\n");
}

TEST_F(CommandTest, MountCommands)
{
	EXPECT_TRUE(mpd_send_list_mounts(c));
	EXPECT_EQ(ReceiveAndCancel(), "listmounts\n");

	EXPECT_TRUE(mpd_send_mount(c, "foo", "nfs://server/share"));
	EXPECT_EQ(ReceiveAndCancel(), "mount \"foo\" \"nfs://server/share\"\n");

	EXPECT_TRUE(mpd_send_unmount(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "unmount \"foo\"\n");
}

TEST_F(CommandTest, PlaybackCommands)
{
	EXPECT_TRUE(mpd_send_current_song(c));
	EXPECT_EQ(ReceiveAndCancel(), "currentsong\n");

	EXPECT_TRUE(mpd_send_play(c));
	EXPECT_EQ(ReceiveAndCancel(), "play\n");

	EXPECT_TRUE(mpd_send_play_pos(c, 3));
	EXPECT_EQ(ReceiveAndCancel(), "play \"3\"\n");

	EXPECT_TRUE(mpd_send_play_id(c, 42));
	EXPECT_EQ(ReceiveAndCancel(), "playid \"42\"\n");

	EXPECT_TRUE(mpd_send_stop(c));
	EXPECT_EQ(ReceiveAndCancel(), "stop\n");

	EXPECT_TRUE(mpd_send_toggle_pause(c));
	EXPECT_EQ(ReceiveAndCancel(), "pause\n");

	EXPECT_TRUE(mpd_send_pause(c, true));
	EXPECT_EQ(ReceiveAndCancel(), "pause \"1\"\n");

	EXPECT_TRUE(mpd_send_pause(c, false));
	EXPECT_EQ(ReceiveAndCancel(), "pause \"0\"\n");

	EXPECT_TRUE(mpd_send_next(c));
	EXPECT_EQ(ReceiveAndCancel(), "next\n");

	EXPECT_TRUE(mpd_send_previous(c));
	EXPECT_EQ(ReceiveAndCancel(), "previous\n");

	EXPECT_TRUE(mpd_send_clearerror(c));
	EXPECT_EQ(ReceiveAndCancel(), "clearerror\n");
}

TEST_F(CommandTest, OptionsCommands)
{
	EXPECT_TRUE(mpd_send_repeat(c, true));
	EXPECT_EQ(ReceiveAndCancel(), "repeat \"1\"\n");

	EXPECT_TRUE(mpd_send_random(c, false));
	EXPECT_EQ(ReceiveAndCancel(), "random \"0\"\n");

	EXPECT_TRUE(mpd_send_single(c, true));
	EXPECT_EQ(ReceiveAndCancel(), "single \"1\"\n");

	EXPECT_TRUE(mpd_send_single_state(c, MPD_SINGLE_ONESHOT));
	EXPECT_EQ(ReceiveAndCancel(), "single \"oneshot\"\n");

	EXPECT_TRUE(mpd_send_consume(c, false));
	EXPECT_EQ(ReceiveAndCancel(), "consume \"0\"\n");

	EXPECT_TRUE(mpd_send_consume_state(c, MPD_CONSUME_ONESHOT));
	EXPECT_EQ(ReceiveAndCancel(), "consume \"oneshot\"\n");

	EXPECT_TRUE(mpd_send_crossfade(c, 5));
	EXPECT_EQ(ReceiveAndCancel(), "crossfade \"5\"\n");

	EXPECT_TRUE(mpd_send_mixrampdb(c, -17.5));
	EXPECT_EQ(ReceiveAndCancel(), "mixrampdb \"-17.500000\"\n");

	EXPECT_TRUE(mpd_send_mixrampdelay(c, 2));
	EXPECT_EQ(ReceiveAndCancel(), "mixrampdelay \"2.000000\"\n");

	EXPECT_TRUE(mpd_send_replay_gain_status(c));
	EXPECT_EQ(ReceiveAndCancel(), "replay_gain_status\n");

	EXPECT_TRUE(mpd_send_replay_gain_mode(c, MPD_REPLAY_ALBUM));
	EXPECT_EQ(ReceiveAndCancel(), "replay_gain_mode \"album\"\n");
}

TEST_F(CommandTest, InvalidEnums)
{
	/* invalid enum values are rejected without sending
	   anything */
	EXPECT_FALSE(mpd_send_single_state(c, MPD_SINGLE_UNKNOWN));
	EXPECT_FALSE(mpd_send_consume_state(c, MPD_CONSUME_UNKNOWN));

	EXPECT_FALSE(mpd_send_save_queue(c, "foo", MPD_QUEUE_SAVE_MODE_UNKNOWN));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_ARGUMENT);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	EXPECT_FALSE(mpd_send_replay_gain_mode(c, MPD_REPLAY_UNKNOWN));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_ARGUMENT);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	/* the connection is still usable */
	EXPECT_TRUE(mpd_send_stop(c));
	EXPECT_EQ(ReceiveAndCancel(), "stop\n");
}

TEST_F(CommandTest, MixerCommands)
{
	EXPECT_TRUE(mpd_send_set_volume(c, 42));
	EXPECT_EQ(ReceiveAndCancel(), "setvol \"42\"\n");

	EXPECT_TRUE(mpd_send_change_volume(c, -5));
	EXPECT_EQ(ReceiveAndCancel(), "volume \"-5\"\n");

	EXPECT_TRUE(mpd_send_get_volume(c));
	EXPECT_EQ(ReceiveAndCancel(), "getvol\n");
}

TEST_F(CommandTest, QueueEditCommands)
{
	EXPECT_TRUE(mpd_send_add_whence(c, "foo", 0, MPD_POSITION_AFTER_CURRENT));
	EXPECT_EQ(ReceiveAndCancel(), "add \"foo\" \"+0\"\n");

	EXPECT_TRUE(mpd_send_add_id(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "addid \"foo\"\n");

	EXPECT_TRUE(mpd_send_add_id_to(c, "foo", 5));
	EXPECT_EQ(ReceiveAndCancel(), "addid \"foo\" \"5\"\n");

	EXPECT_TRUE(mpd_send_add_id_whence(c, "foo", 2, MPD_POSITION_BEFORE_CURRENT));
	EXPECT_EQ(ReceiveAndCancel(), "addid \"foo\" \"-2\"\n");

	EXPECT_TRUE(mpd_send_delete(c, 3));
	EXPECT_EQ(ReceiveAndCancel(), "delete \"3\"\n");

	EXPECT_TRUE(mpd_send_delete_range(c, 3, 7));
	EXPECT_EQ(ReceiveAndCancel(), "delete \"3:7\"\n");

	EXPECT_TRUE(mpd_send_delete_range(c, 3, UINT_MAX));
	EXPECT_EQ(ReceiveAndCancel(), "delete \"3:\"\n");

	EXPECT_TRUE(mpd_send_delete_id(c, 42));
	EXPECT_EQ(ReceiveAndCancel(), "deleteid \"42\"\n");

	EXPECT_TRUE(mpd_send_shuffle(c));
	EXPECT_EQ(ReceiveAndCancel(), "shuffle\n");

	EXPECT_TRUE(mpd_send_shuffle_range(c, 1, 5));
	EXPECT_EQ(ReceiveAndCancel(), "shuffle \"1:5\"\n");

	EXPECT_TRUE(mpd_send_clear(c));
	EXPECT_EQ(ReceiveAndCancel(), "clear\n");

	EXPECT_TRUE(mpd_send_move(c, 1, 2));
	EXPECT_EQ(ReceiveAndCancel(), "move \"1\" \"2\"\n");

	EXPECT_TRUE(mpd_send_move_whence(c, 1, 0, MPD_POSITION_AFTER_CURRENT));
	EXPECT_EQ(ReceiveAndCancel(), "move \"1\" \"+0\"\n");

	EXPECT_TRUE(mpd_send_move_id(c, 42, 2));
	EXPECT_EQ(ReceiveAndCancel(), "moveid \"42\" \"2\"\n");

	EXPECT_TRUE(mpd_send_move_id_whence(c, 42, 1, MPD_POSITION_BEFORE_CURRENT));
	EXPECT_EQ(ReceiveAndCancel(), "moveid \"42\" \"-1\"\n");

	EXPECT_TRUE(mpd_send_move_range(c, 1, 3, 7));
	EXPECT_EQ(ReceiveAndCancel(), "move \"1:3\" \"7\"\n");

	EXPECT_TRUE(mpd_send_move_range_whence(c, 1, 3, 0, MPD_POSITION_AFTER_CURRENT));
	EXPECT_EQ(ReceiveAndCancel(), "move \"1:3\" \"+0\"\n");

	EXPECT_TRUE(mpd_send_swap(c, 1, 2));
	EXPECT_EQ(ReceiveAndCancel(), "swap \"1\" \"2\"\n");

	EXPECT_TRUE(mpd_send_swap_id(c, 42, 43));
	EXPECT_EQ(ReceiveAndCancel(), "swapid \"42\" \"43\"\n");

	EXPECT_TRUE(mpd_send_prio(c, 10, 3));
	EXPECT_EQ(ReceiveAndCancel(), "prio \"10\" \"3\"\n");

	EXPECT_TRUE(mpd_send_prio_range(c, 10, 3, 7));
	EXPECT_EQ(ReceiveAndCancel(), "prio \"10\" \"3:7\"\n");

	EXPECT_TRUE(mpd_send_prio_id(c, 10, 42));
	EXPECT_EQ(ReceiveAndCancel(), "prioid \"10\" \"42\"\n");

	EXPECT_TRUE(mpd_send_get_queue_song_id(c, 42));
	EXPECT_EQ(ReceiveAndCancel(), "playlistid \"42\"\n");

	EXPECT_TRUE(mpd_send_queue_changes_brief_range(c, 42, 6, 7));
	EXPECT_EQ(ReceiveAndCancel(), "plchangesposid \"42\" \"6:7\"\n");
}

TEST_F(CommandTest, UnsignedArguments)
{
	/* values above INT_MAX must not be formatted as negative
	   numbers */
	EXPECT_TRUE(mpd_send_add_tag_id(c, 3000000000u, MPD_TAG_COMMENT, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "addtagid \"3000000000\" \"Comment\" \"foo\"\n");

	EXPECT_TRUE(mpd_send_clear_tag_id(c, 3000000000u, MPD_TAG_COMMENT));
	EXPECT_EQ(ReceiveAndCancel(), "cleartagid \"3000000000\" \"Comment\"\n");

	EXPECT_TRUE(mpd_send_move_id_whence(c, 3000000000u, 1, MPD_POSITION_AFTER_CURRENT));
	EXPECT_EQ(ReceiveAndCancel(), "moveid \"3000000000\" \"+1\"\n");

	EXPECT_TRUE(mpd_send_move_range(c, 1, 3, 3000000000u));
	EXPECT_EQ(ReceiveAndCancel(), "move \"1:3\" \"3000000000\"\n");

	EXPECT_TRUE(mpd_send_output_set(c, 3000000000u, "dop", "1"));
	EXPECT_EQ(ReceiveAndCancel(), "outputset \"3000000000\" \"dop\" \"1\"\n");
}

TEST_F(CommandTest, StoredPlaylistCommands)
{
	EXPECT_TRUE(mpd_send_list_playlist_range(c, "foo", 2, 5));
	EXPECT_EQ(ReceiveAndCancel(), "listplaylist \"foo\" \"2:5\"\n");

	EXPECT_TRUE(mpd_send_list_playlist_range_meta(c, "foo", 2, UINT_MAX));
	EXPECT_EQ(ReceiveAndCancel(), "listplaylistinfo \"foo\" \"2:\"\n");

	EXPECT_TRUE(mpd_send_playlist_add_to(c, "foo", "bar", 3));
	EXPECT_EQ(ReceiveAndCancel(), "playlistadd \"foo\" \"bar\" \"3\"\n");

	EXPECT_TRUE(mpd_send_playlist_move(c, "foo", 1, 2));
	EXPECT_EQ(ReceiveAndCancel(), "playlistmove \"foo\" \"1\" \"2\"\n");

	EXPECT_TRUE(mpd_send_playlist_move_range(c, "foo", 1, 3, 7));
	EXPECT_EQ(ReceiveAndCancel(), "playlistmove \"foo\" \"1:3\" \"7\"\n");

	EXPECT_TRUE(mpd_send_playlist_delete(c, "foo", 3));
	EXPECT_EQ(ReceiveAndCancel(), "playlistdelete \"foo\" \"3\"\n");

	EXPECT_TRUE(mpd_send_playlist_delete_range(c, "foo", 3, 7));
	EXPECT_EQ(ReceiveAndCancel(), "playlistdelete \"foo\" \"3:7\"\n");

	EXPECT_TRUE(mpd_send_save_queue(c, "foo", MPD_QUEUE_SAVE_MODE_APPEND));
	EXPECT_EQ(ReceiveAndCancel(), "save \"foo\" \"append\"\n");

	EXPECT_TRUE(mpd_send_load_range_to(c, "foo", 2, 5, 0, MPD_POSITION_AFTER_CURRENT));
	EXPECT_EQ(ReceiveAndCancel(), "load \"foo\" \"2:5\" \"+0\"\n");

	EXPECT_TRUE(mpd_send_load_range_to(c, "foo", 0, UINT_MAX, 3, MPD_POSITION_ABSOLUTE));
	EXPECT_EQ(ReceiveAndCancel(), "load \"foo\" \"0:\" \"3\"\n");

	EXPECT_TRUE(mpd_send_rename(c, "foo", "bar"));
	EXPECT_EQ(ReceiveAndCancel(), "rename \"foo\" \"bar\"\n");

	EXPECT_TRUE(mpd_send_rm(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "rm \"foo\"\n");

	EXPECT_TRUE(mpd_send_playlistlength(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "playlistlength \"foo\"\n");
}

TEST_F(CommandTest, MoreDatabaseCommands)
{
	EXPECT_TRUE(mpd_send_list_all(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "listall \"foo\"\n");

	EXPECT_TRUE(mpd_send_list_all_meta(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "listallinfo \"foo\"\n");

	EXPECT_TRUE(mpd_send_list_meta(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "lsinfo \"foo\"\n");

	EXPECT_TRUE(mpd_send_read_comments(c, "foo.ogg"));
	EXPECT_EQ(ReceiveAndCancel(), "readcomments \"foo.ogg\"\n");

	EXPECT_TRUE(mpd_send_update(c, nullptr));
	EXPECT_EQ(ReceiveAndCancel(), "update\n");

	EXPECT_TRUE(mpd_send_update(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "update \"foo\"\n");

	EXPECT_TRUE(mpd_send_rescan(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "rescan \"foo\"\n");

	EXPECT_TRUE(mpd_send_getfingerprint(c, "foo.ogg"));
	EXPECT_EQ(ReceiveAndCancel(), "getfingerprint \"foo.ogg\"\n");

	EXPECT_TRUE(mpd_send_albumart(c, "foo.ogg", 8192));
	EXPECT_EQ(ReceiveAndCancel(), "albumart \"foo.ogg\" \"8192\"\n");

	EXPECT_TRUE(mpd_send_readpicture(c, "foo.ogg", 0));
	EXPECT_EQ(ReceiveAndCancel(), "readpicture \"foo.ogg\" \"0\"\n");
}

TEST_F(CommandTest, MoreSearch)
{
	EXPECT_TRUE(mpd_search_add_db_songs(c, true));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "Queen"));
	EXPECT_TRUE(mpd_search_add_position(c, 3, MPD_POSITION_ABSOLUTE));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "findadd Artist \"Queen\" position 3\n");

	EXPECT_TRUE(mpd_search_add_db_songs(c, false));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "Queen"));
	EXPECT_TRUE(mpd_search_add_position(c, 0, MPD_POSITION_AFTER_CURRENT));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "searchadd Artist \"Queen\" position +0\n");

	EXPECT_TRUE(mpd_searchcount_db_songs(c));
	EXPECT_TRUE(mpd_search_add_tag_constraint(c, MPD_OPERATOR_DEFAULT,
						  MPD_TAG_ARTIST, "Queen"));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "searchcount Artist \"Queen\"\n");

	EXPECT_TRUE(mpd_search_queue_songs(c, true));
	EXPECT_TRUE(mpd_search_add_modified_since_constraint(c, MPD_OPERATOR_DEFAULT,
							     1222632297));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "playlistfind modified-since \"2008-09-28T20:04:57Z\"\n");

	EXPECT_TRUE(mpd_search_db_songs(c, true));
	EXPECT_TRUE(mpd_search_add_added_since_constraint(c, MPD_OPERATOR_DEFAULT,
							  1700918707));
	EXPECT_TRUE(mpd_search_add_sort_name(c, "Last-Modified", true));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "find added-since \"2023-11-25T13:25:07Z\" sort -Last-Modified\n");

	EXPECT_TRUE(mpd_search_db_tags(c, MPD_TAG_ALBUM));
	EXPECT_TRUE(mpd_search_add_window(c, 0, 10));
	EXPECT_TRUE(mpd_search_commit(c));
	EXPECT_EQ(ReceiveAndCancel(), "list Album window 0:10\n");
}

TEST_F(CommandTest, StickerCommands)
{
	EXPECT_TRUE(mpd_send_sticker_set(c, "song", "foo.ogg", "rating", "5"));
	EXPECT_EQ(ReceiveAndCancel(), "sticker \"set\" \"song\" \"foo.ogg\" \"rating\" \"5\"\n");

	EXPECT_TRUE(mpd_send_sticker_inc(c, "song", "foo.ogg", "playcount", 1));
	EXPECT_EQ(ReceiveAndCancel(), "sticker \"inc\" \"song\" \"foo.ogg\" \"playcount\" \"1\"\n");

	EXPECT_TRUE(mpd_send_sticker_dec(c, "song", "foo.ogg", "playcount", 2));
	EXPECT_EQ(ReceiveAndCancel(), "sticker \"dec\" \"song\" \"foo.ogg\" \"playcount\" \"2\"\n");

	EXPECT_TRUE(mpd_send_sticker_delete(c, "song", "foo.ogg", "rating"));
	EXPECT_EQ(ReceiveAndCancel(), "sticker \"delete\" \"song\" \"foo.ogg\" \"rating\"\n");

	EXPECT_TRUE(mpd_send_sticker_get(c, "song", "foo.ogg", "rating"));
	EXPECT_EQ(ReceiveAndCancel(), "sticker \"get\" \"song\" \"foo.ogg\" \"rating\"\n");

	EXPECT_TRUE(mpd_send_sticker_list(c, "playlist", "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "sticker \"list\" \"playlist\" \"foo\"\n");

	EXPECT_TRUE(mpd_send_sticker_find(c, "song", nullptr, "rating"));
	EXPECT_EQ(ReceiveAndCancel(), "sticker \"find\" \"song\" \"\" \"rating\"\n");

	EXPECT_TRUE(mpd_send_sticker_find(c, "song", "foo", "rating"));
	EXPECT_EQ(ReceiveAndCancel(), "sticker \"find\" \"song\" \"foo\" \"rating\"\n");

	EXPECT_TRUE(mpd_send_stickernames(c));
	EXPECT_EQ(ReceiveAndCancel(), "stickernames\n");

	EXPECT_TRUE(mpd_send_stickertypes(c));
	EXPECT_EQ(ReceiveAndCancel(), "stickertypes\n");

	EXPECT_TRUE(mpd_send_stickernamestypes(c, nullptr));
	EXPECT_EQ(ReceiveAndCancel(), "stickernamestypes\n");

	EXPECT_TRUE(mpd_send_stickernamestypes(c, "song"));
	EXPECT_EQ(ReceiveAndCancel(), "stickernamestypes \"song\"\n");
}

TEST_F(CommandTest, OutputCommands)
{
	EXPECT_TRUE(mpd_send_outputs(c));
	EXPECT_EQ(ReceiveAndCancel(), "outputs\n");

	EXPECT_TRUE(mpd_send_enable_output(c, 1));
	EXPECT_EQ(ReceiveAndCancel(), "enableoutput \"1\"\n");

	EXPECT_TRUE(mpd_send_disable_output(c, 2));
	EXPECT_EQ(ReceiveAndCancel(), "disableoutput \"2\"\n");

	EXPECT_TRUE(mpd_send_toggle_output(c, 3));
	EXPECT_EQ(ReceiveAndCancel(), "toggleoutput \"3\"\n");

	EXPECT_TRUE(mpd_send_output_set(c, 1, "dop", "1"));
	EXPECT_EQ(ReceiveAndCancel(), "outputset \"1\" \"dop\" \"1\"\n");

	EXPECT_TRUE(mpd_send_move_output(c, "My ALSA Device"));
	EXPECT_EQ(ReceiveAndCancel(), "moveoutput \"My ALSA Device\"\n");
}

TEST_F(CommandTest, PartitionCommands)
{
	EXPECT_TRUE(mpd_send_newpartition(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "newpartition \"foo\"\n");

	EXPECT_TRUE(mpd_send_delete_partition(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "delpartition \"foo\"\n");

	EXPECT_TRUE(mpd_send_switch_partition(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "partition \"foo\"\n");

	EXPECT_TRUE(mpd_send_listpartitions(c));
	EXPECT_EQ(ReceiveAndCancel(), "listpartitions\n");
}

TEST_F(CommandTest, MessageCommands)
{
	EXPECT_TRUE(mpd_send_subscribe(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "subscribe \"foo\"\n");

	EXPECT_TRUE(mpd_send_unsubscribe(c, "foo"));
	EXPECT_EQ(ReceiveAndCancel(), "unsubscribe \"foo\"\n");

	EXPECT_TRUE(mpd_send_send_message(c, "foo", "hello world"));
	EXPECT_EQ(ReceiveAndCancel(), "sendmessage \"foo\" \"hello world\"\n");

	EXPECT_TRUE(mpd_send_read_messages(c));
	EXPECT_EQ(ReceiveAndCancel(), "readmessages\n");

	EXPECT_TRUE(mpd_send_channels(c));
	EXPECT_EQ(ReceiveAndCancel(), "channels\n");
}

TEST_F(CommandTest, MiscCommands)
{
	EXPECT_TRUE(mpd_send_status(c));
	EXPECT_EQ(ReceiveAndCancel(), "status\n");

	EXPECT_TRUE(mpd_send_stats(c));
	EXPECT_EQ(ReceiveAndCancel(), "stats\n");

	EXPECT_TRUE(mpd_send_password(c, "secret"));
	EXPECT_EQ(ReceiveAndCancel(), "password \"secret\"\n");

	EXPECT_TRUE(mpd_send_binarylimit(c, 65536));
	EXPECT_EQ(ReceiveAndCancel(), "binarylimit \"65536\"\n");

	EXPECT_TRUE(mpd_send_list_neighbors(c));
	EXPECT_EQ(ReceiveAndCancel(), "listneighbors\n");

	EXPECT_TRUE(mpd_send_command(c, "foo", "bar", "baz", nullptr));
	EXPECT_EQ(ReceiveAndCancel(), "foo \"bar\" \"baz\"\n");
}

TEST_F(CommandTest, MoreCapabilitiesCommands)
{
	static constexpr enum mpd_tag_type types[] = {
		MPD_TAG_ARTIST,
		MPD_TAG_TITLE,
	};

	EXPECT_TRUE(mpd_send_list_tag_types_available(c));
	EXPECT_EQ(ReceiveAndCancel(), "tagtypes \"available\"\n");

	EXPECT_TRUE(mpd_send_all_tag_types(c));
	EXPECT_EQ(ReceiveAndCancel(), "tagtypes \"all\"\n");

	EXPECT_TRUE(mpd_send_reset_tag_types(c, types, 2));
	EXPECT_EQ(ReceiveAndCancel(), "tagtypes reset Artist Title\n");

	static constexpr enum mpd_protocol_feature features[] = {
		MPD_FEATURE_HIDE_PLAYLISTS_IN_ROOT,
	};

	EXPECT_TRUE(mpd_send_list_protocol_features(c));
	EXPECT_EQ(ReceiveAndCancel(), "protocol\n");

	EXPECT_TRUE(mpd_send_list_protocol_features_available(c));
	EXPECT_EQ(ReceiveAndCancel(), "protocol \"available\"\n");

	EXPECT_TRUE(mpd_send_enable_protocol_features(c, features, 1));
	EXPECT_EQ(ReceiveAndCancel(), "protocol enable hide_playlists_in_root\n");

	EXPECT_TRUE(mpd_send_disable_protocol_features(c, features, 1));
	EXPECT_EQ(ReceiveAndCancel(), "protocol disable hide_playlists_in_root\n");

	EXPECT_TRUE(mpd_send_clear_protocol_features(c));
	EXPECT_EQ(ReceiveAndCancel(), "protocol \"clear\"\n");

	EXPECT_TRUE(mpd_send_all_protocol_features(c));
	EXPECT_EQ(ReceiveAndCancel(), "protocol \"all\"\n");

	static constexpr enum mpd_stringnormalization_option options[] = {
		MPD_STRINGNORMALIZATION_STRIP_DIACRITICS,
	};

	EXPECT_TRUE(mpd_send_list_stringnormalization(c));
	EXPECT_EQ(ReceiveAndCancel(), "stringnormalization\n");

	EXPECT_TRUE(mpd_send_list_stringnormalization_available(c));
	EXPECT_EQ(ReceiveAndCancel(), "stringnormalization \"available\"\n");

	EXPECT_TRUE(mpd_send_enable_stringnormalization(c, options, 1));
	EXPECT_EQ(ReceiveAndCancel(), "stringnormalization enable strip_diacritics\n");

	EXPECT_TRUE(mpd_send_disable_stringnormalization(c, options, 1));
	EXPECT_EQ(ReceiveAndCancel(), "stringnormalization disable strip_diacritics\n");

	EXPECT_TRUE(mpd_send_clear_stringnormalization(c));
	EXPECT_EQ(ReceiveAndCancel(), "stringnormalization \"clear\"\n");

	EXPECT_TRUE(mpd_send_all_stringnormalization(c));
	EXPECT_EQ(ReceiveAndCancel(), "stringnormalization \"all\"\n");

	/* invalid values are rejected */
	static constexpr enum mpd_tag_type bad_types[] = { MPD_TAG_UNKNOWN };
	EXPECT_FALSE(mpd_send_enable_tag_types(c, bad_types, 1));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_ARGUMENT);
	EXPECT_TRUE(mpd_connection_clear_error(c));

	static constexpr enum mpd_stringnormalization_option bad_options[] = { MPD_STRINGNORMALIZATION_UNKNOWN };
	EXPECT_FALSE(mpd_send_enable_stringnormalization(c, bad_options, 1));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_ARGUMENT);
	EXPECT_TRUE(mpd_connection_clear_error(c));
}

TEST_F(CommandTest, IdleCommands)
{
	EXPECT_TRUE(mpd_send_idle(c));
	EXPECT_EQ(ReceiveAndCancel(), "idle\n");

	EXPECT_TRUE(mpd_send_idle_mask(c, (enum mpd_idle)(MPD_IDLE_DATABASE|MPD_IDLE_PLAYER)));
	EXPECT_EQ(ReceiveAndCancel(), "idle database player\n");

	/* unsupported flags are rejected */
	EXPECT_FALSE(mpd_send_idle_mask(c, (enum mpd_idle)0x80000000u));
	EXPECT_EQ(mpd_connection_get_error(c), MPD_ERROR_ARGUMENT);
	EXPECT_TRUE(mpd_connection_clear_error(c));
}

#ifdef HAVE_SETLOCALE

TEST_F(CommandTest, Locale)
{
	/* choosing a locale that uses the comma instead of the dot as
	   the decimal separator to see if this affects libmpdclient
	   (it should not because MPD expects the dot) */
	setlocale(LC_ALL, "de_DE@UTF-8");

	EXPECT_TRUE(mpd_send_seek_current(c, -42.5, false));
	EXPECT_EQ(ReceiveAndCancel(), "seekcur \"-42.500\"\n");

	setlocale(LC_ALL, "C");
}

#endif // HAVE_SETLOCALE
