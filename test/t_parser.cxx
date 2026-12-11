// SPDX-License-Identifier: BSD-2-Clause
// Copyright The Music Player Daemon Project

#include "config.h"
#include <mpd/audio_format.h>
#include <mpd/pair.h>
#include <mpd/parser.h>
#include <mpd/song.h>
#include <mpd/status.h>
#include <mpd/stats.h>
#include <mpd/output.h>
#include <mpd/directory.h>
#include <mpd/playlist.h>
#include <mpd/entity.h>
#include <mpd/mount.h>
#include <mpd/neighbor.h>
#include <mpd/partition.h>
#include <mpd/message.h>

#include <gtest/gtest.h>

#ifdef HAVE_SETLOCALE
#include <locale.h>
#endif

#include <initializer_list>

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

template<typename T, typename R>
static void
FeedAll(T *object, R (*feed)(T *, const struct mpd_pair *),
	std::initializer_list<struct mpd_pair> pairs) noexcept
{
	for (const auto &pair : pairs)
		feed(object, &pair);
}

TEST(Song, Attributes)
{
	EXPECT_EQ(Begin("file", ""), nullptr);

	struct mpd_song *song = Begin("file", "foo.ogg");
	ASSERT_NE(song, nullptr);

	EXPECT_EQ(mpd_song_get_tag(song, MPD_TAG_ARTIST, 0), nullptr);
	EXPECT_EQ(mpd_song_get_last_modified(song), 0);
	EXPECT_EQ(mpd_song_get_added(song), 0);
	EXPECT_EQ(mpd_song_get_prio(song), 0u);
	EXPECT_EQ(mpd_song_get_audio_format(song), nullptr);

	FeedAll(song, mpd_song_feed, {
		{"Artist", "Foo"},
		{"Artist", "Bar"},
		{"Title", ""},
		{"Album", "Baz"},
		{"Last-Modified", "2008-09-28T20:04:57Z"},
		{"Added", "2023-11-25T13:25:07Z"},
		{"Pos", "7"},
		{"Prio", "42"},
		{"Format", "48000:24:2"},
		{"Unknown", "ignored"},
	});

	EXPECT_STREQ(mpd_song_get_tag(song, MPD_TAG_ARTIST, 0), "Foo");
	EXPECT_STREQ(mpd_song_get_tag(song, MPD_TAG_ARTIST, 1), "Bar");
	EXPECT_EQ(mpd_song_get_tag(song, MPD_TAG_ARTIST, 2), nullptr);
	EXPECT_STREQ(mpd_song_get_tag(song, MPD_TAG_ALBUM, 0), "Baz");

	/* empty values are ignored */
	EXPECT_EQ(mpd_song_get_tag(song, MPD_TAG_TITLE, 0), nullptr);

	EXPECT_EQ(mpd_song_get_last_modified(song), 1222632297);
	EXPECT_EQ(mpd_song_get_added(song), 1700918707);
	EXPECT_EQ(mpd_song_get_pos(song), 7u);
	EXPECT_EQ(mpd_song_get_prio(song), 42u);

	const struct mpd_audio_format *af = mpd_song_get_audio_format(song);
	ASSERT_NE(af, nullptr);
	EXPECT_EQ(af->sample_rate, 48000u);
	EXPECT_EQ(af->bits, 24u);
	EXPECT_EQ(af->channels, 2u);

	mpd_song_set_pos(song, 3);
	EXPECT_EQ(mpd_song_get_pos(song), 3u);

	/* the next song begins */
	EXPECT_FALSE(Feed(song, "file", "bar.ogg"));

	struct mpd_song *dup = mpd_song_dup(song);
	ASSERT_NE(dup, nullptr);
	mpd_song_free(song);

	EXPECT_STREQ(mpd_song_get_uri(dup), "foo.ogg");
	EXPECT_STREQ(mpd_song_get_tag(dup, MPD_TAG_ARTIST, 0), "Foo");
	EXPECT_STREQ(mpd_song_get_tag(dup, MPD_TAG_ARTIST, 1), "Bar");
	EXPECT_STREQ(mpd_song_get_tag(dup, MPD_TAG_ALBUM, 0), "Baz");
	EXPECT_EQ(mpd_song_get_last_modified(dup), 1222632297);
	EXPECT_EQ(mpd_song_get_added(dup), 1700918707);
	EXPECT_EQ(mpd_song_get_pos(dup), 3u);
	EXPECT_EQ(mpd_song_get_prio(dup), 42u);
	ASSERT_NE(mpd_song_get_audio_format(dup), nullptr);
	EXPECT_EQ(mpd_song_get_audio_format(dup)->sample_rate, 48000u);

	mpd_song_free(dup);
}

TEST(Status, Defaults)
{
	struct mpd_status *status = mpd_status_begin();
	ASSERT_NE(status, nullptr);

	EXPECT_EQ(mpd_status_get_volume(status), -1);
	EXPECT_FALSE(mpd_status_get_repeat(status));
	EXPECT_FALSE(mpd_status_get_random(status));
	EXPECT_EQ(mpd_status_get_single_state(status), MPD_SINGLE_OFF);
	EXPECT_EQ(mpd_status_get_consume_state(status), MPD_CONSUME_OFF);
	EXPECT_EQ(mpd_status_get_queue_version(status), 0u);
	EXPECT_EQ(mpd_status_get_queue_length(status), 0u);
	EXPECT_EQ(mpd_status_get_state(status), MPD_STATE_UNKNOWN);
	EXPECT_EQ(mpd_status_get_song_pos(status), -1);
	EXPECT_EQ(mpd_status_get_song_id(status), -1);
	EXPECT_EQ(mpd_status_get_next_song_pos(status), -1);
	EXPECT_EQ(mpd_status_get_next_song_id(status), -1);
	EXPECT_EQ(mpd_status_get_elapsed_time(status), 0u);
	EXPECT_EQ(mpd_status_get_elapsed_ms(status), 0u);
	EXPECT_EQ(mpd_status_get_total_time(status), 0u);
	EXPECT_EQ(mpd_status_get_kbit_rate(status), 0u);
	EXPECT_EQ(mpd_status_get_audio_format(status), nullptr);
	EXPECT_EQ(mpd_status_get_crossfade(status), 0u);
	EXPECT_EQ(mpd_status_get_mixrampdb(status), 100.0f);
	EXPECT_EQ(mpd_status_get_mixrampdelay(status), -1.0f);
	EXPECT_EQ(mpd_status_get_update_id(status), 0u);
	EXPECT_EQ(mpd_status_get_partition(status), nullptr);
	EXPECT_EQ(mpd_status_get_last_loaded_playlist(status), nullptr);
	EXPECT_EQ(mpd_status_get_error(status), nullptr);

	mpd_status_free(status);
}

TEST(Status, Parser)
{
	struct mpd_status *status = mpd_status_begin();
	ASSERT_NE(status, nullptr);

	FeedAll(status, mpd_status_feed, {
		{"volume", "50"},
		{"repeat", "1"},
		{"random", "0"},
		{"single", "oneshot"},
		{"consume", "1"},
		{"partition", "default"},
		{"playlist", "42"},
		{"playlistlength", "7"},
		{"mixrampdb", "-17.5"},
		{"mixrampdelay", "1.5"},
		{"state", "pause"},
		{"song", "3"},
		{"songid", "4"},
		{"nextsong", "5"},
		{"nextsongid", "6"},
		{"time", "12:300"},
		{"elapsed", "12.345"},
		{"bitrate", "320"},
		{"xfade", "5"},
		{"audio", "44100:16:2"},
		{"updating_db", "8"},
		{"error", "Failed to open"},
		{"lastloadedplaylist", "foo"},
		{"unknown", "ignored"},
	});

	EXPECT_EQ(mpd_status_get_volume(status), 50);
	EXPECT_TRUE(mpd_status_get_repeat(status));
	EXPECT_FALSE(mpd_status_get_random(status));
	EXPECT_EQ(mpd_status_get_single_state(status), MPD_SINGLE_ONESHOT);
	EXPECT_EQ(mpd_status_get_consume_state(status), MPD_CONSUME_ON);
	EXPECT_STREQ(mpd_status_get_partition(status), "default");
	EXPECT_EQ(mpd_status_get_queue_version(status), 42u);
	EXPECT_EQ(mpd_status_get_queue_length(status), 7u);
	EXPECT_EQ(mpd_status_get_mixrampdb(status), -17.5f);
	EXPECT_EQ(mpd_status_get_mixrampdelay(status), 1.5f);
	EXPECT_EQ(mpd_status_get_state(status), MPD_STATE_PAUSE);
	EXPECT_EQ(mpd_status_get_song_pos(status), 3);
	EXPECT_EQ(mpd_status_get_song_id(status), 4);
	EXPECT_EQ(mpd_status_get_next_song_pos(status), 5);
	EXPECT_EQ(mpd_status_get_next_song_id(status), 6);
	EXPECT_EQ(mpd_status_get_elapsed_time(status), 12u);
	EXPECT_EQ(mpd_status_get_elapsed_ms(status), 12345u);
	EXPECT_EQ(mpd_status_get_total_time(status), 300u);
	EXPECT_EQ(mpd_status_get_kbit_rate(status), 320u);
	EXPECT_EQ(mpd_status_get_crossfade(status), 5u);
	EXPECT_EQ(mpd_status_get_update_id(status), 8u);
	EXPECT_STREQ(mpd_status_get_error(status), "Failed to open");
	EXPECT_STREQ(mpd_status_get_last_loaded_playlist(status), "foo");

	const struct mpd_audio_format *af = mpd_status_get_audio_format(status);
	ASSERT_NE(af, nullptr);
	EXPECT_EQ(af->sample_rate, 44100u);
	EXPECT_EQ(af->bits, 16u);
	EXPECT_EQ(af->channels, 2u);

	mpd_status_free(status);
}

TEST(Status, State)
{
	static constexpr struct {
		const char *value;
		enum mpd_state state;
	} states[] = {
		{ "play", MPD_STATE_PLAY },
		{ "pause", MPD_STATE_PAUSE },
		{ "stop", MPD_STATE_STOP },
		{ "foo", MPD_STATE_UNKNOWN },
	};

	for (const auto &i : states) {
		struct mpd_status *status = mpd_status_begin();
		ASSERT_NE(status, nullptr);
		FeedAll(status, mpd_status_feed, {{"state", i.value}});
		EXPECT_EQ(mpd_status_get_state(status), i.state) << i.value;
		mpd_status_free(status);
	}
}

TEST(Status, AudioFormat)
{
	static constexpr struct {
		const char *value;
		unsigned sample_rate;
		unsigned bits;
		unsigned channels;
	} formats[] = {
		{ "44100:16:2", 44100, 16, 2 },
		{ "48000:f:2", 48000, MPD_SAMPLE_FORMAT_FLOAT, 2 },
		{ "352800:dsd:2", 352800, MPD_SAMPLE_FORMAT_DSD, 2 },
		{ "dsd64:2", 2822400 / 8, MPD_SAMPLE_FORMAT_DSD, 2 },
		{ "dsd512:6", 22579200 / 8, MPD_SAMPLE_FORMAT_DSD, 6 },
		{ "96000:24", 96000, 24, 0 },
		{ "96000", 96000, 0, 0 },
	};

	for (const auto &i : formats) {
		struct mpd_status *status = mpd_status_begin();
		ASSERT_NE(status, nullptr);
		FeedAll(status, mpd_status_feed, {{"audio", i.value}});

		const struct mpd_audio_format *af =
			mpd_status_get_audio_format(status);
		ASSERT_NE(af, nullptr) << i.value;
		EXPECT_EQ(af->sample_rate, i.sample_rate) << i.value;
		EXPECT_EQ(af->bits, i.bits) << i.value;
		EXPECT_EQ(af->channels, i.channels) << i.value;

		mpd_status_free(status);
	}
}

TEST(Stats, Parser)
{
	struct mpd_stats *stats = mpd_stats_begin();
	ASSERT_NE(stats, nullptr);

	FeedAll(stats, mpd_stats_feed, {
		{"artists", "3"},
		{"albums", "4"},
		{"songs", "5"},
		{"uptime", "6"},
		{"db_playtime", "7"},
		{"db_update", "1222632297"},
		{"playtime", "8"},
	});

	EXPECT_EQ(mpd_stats_get_number_of_artists(stats), 3u);
	EXPECT_EQ(mpd_stats_get_number_of_albums(stats), 4u);
	EXPECT_EQ(mpd_stats_get_number_of_songs(stats), 5u);
	EXPECT_EQ(mpd_stats_get_uptime(stats), 6ul);
	EXPECT_EQ(mpd_stats_get_db_play_time(stats), 7ul);
	EXPECT_EQ(mpd_stats_get_db_update_time(stats), 1222632297ul);
	EXPECT_EQ(mpd_stats_get_play_time(stats), 8ul);

	mpd_stats_free(stats);
}

TEST(Output, Parser)
{
	const struct mpd_pair wrong{"foo", "2"};
	EXPECT_EQ(mpd_output_begin(&wrong), nullptr);

	const struct mpd_pair first{"outputid", "2"};
	struct mpd_output *output = mpd_output_begin(&first);
	ASSERT_NE(output, nullptr);

	EXPECT_EQ(mpd_output_get_id(output), 2u);
	EXPECT_EQ(mpd_output_get_name(output), nullptr);
	EXPECT_EQ(mpd_output_get_plugin(output), nullptr);
	EXPECT_FALSE(mpd_output_get_enabled(output));
	EXPECT_EQ(mpd_output_first_attribute(output), nullptr);

	FeedAll(output, mpd_output_feed, {
		{"outputname", "My ALSA Device"},
		{"plugin", "alsa"},
		{"outputenabled", "1"},
		{"attribute", "dop=0"},
		{"attribute", "allowed_formats="},
		{"attribute", "=invalid"},
		{"attribute", "invalid"},
	});

	EXPECT_STREQ(mpd_output_get_name(output), "My ALSA Device");
	EXPECT_STREQ(mpd_output_get_plugin(output), "alsa");
	EXPECT_TRUE(mpd_output_get_enabled(output));
	EXPECT_STREQ(mpd_output_get_attribute(output, "dop"), "0");
	EXPECT_STREQ(mpd_output_get_attribute(output, "allowed_formats"), "");
	EXPECT_EQ(mpd_output_get_attribute(output, "foo"), nullptr);

	const struct mpd_pair *a = mpd_output_first_attribute(output);
	ASSERT_NE(a, nullptr);
	EXPECT_STREQ(a->name, "dop");
	EXPECT_STREQ(a->value, "0");

	a = mpd_output_next_attribute(output);
	ASSERT_NE(a, nullptr);
	EXPECT_STREQ(a->name, "allowed_formats");
	EXPECT_STREQ(a->value, "");

	EXPECT_EQ(mpd_output_next_attribute(output), nullptr);

	/* the next output begins */
	const struct mpd_pair next{"outputid", "3"};
	EXPECT_FALSE(mpd_output_feed(output, &next));

	mpd_output_free(output);
}

TEST(Directory, Parser)
{
	static constexpr const char *invalid[] = { "", "/foo", "foo/" };
	for (const char *path : invalid) {
		const struct mpd_pair pair{"directory", path};
		EXPECT_EQ(mpd_directory_begin(&pair), nullptr) << path;
	}

	const struct mpd_pair wrong{"file", "foo"};
	EXPECT_EQ(mpd_directory_begin(&wrong), nullptr);

	const struct mpd_pair first{"directory", "foo/bar"};
	struct mpd_directory *directory = mpd_directory_begin(&first);
	ASSERT_NE(directory, nullptr);

	EXPECT_STREQ(mpd_directory_get_path(directory), "foo/bar");
	EXPECT_EQ(mpd_directory_get_last_modified(directory), 0);

	const struct mpd_pair lm{"Last-Modified", "2008-09-28T20:04:57Z"};
	EXPECT_TRUE(mpd_directory_feed(directory, &lm));
	EXPECT_EQ(mpd_directory_get_last_modified(directory), 1222632297);

	const struct mpd_pair next{"directory", "foo/baz"};
	EXPECT_FALSE(mpd_directory_feed(directory, &next));

	struct mpd_directory *dup = mpd_directory_dup(directory);
	ASSERT_NE(dup, nullptr);
	mpd_directory_free(directory);

	EXPECT_STREQ(mpd_directory_get_path(dup), "foo/bar");
	EXPECT_EQ(mpd_directory_get_last_modified(dup), 1222632297);
	mpd_directory_free(dup);
}

TEST(Playlist, Parser)
{
	static constexpr const char *invalid[] = { "", "/foo", "foo/" };
	for (const char *path : invalid) {
		const struct mpd_pair pair{"playlist", path};
		EXPECT_EQ(mpd_playlist_begin(&pair), nullptr) << path;
	}

	const struct mpd_pair wrong{"file", "foo"};
	EXPECT_EQ(mpd_playlist_begin(&wrong), nullptr);

	const struct mpd_pair first{"playlist", "foo"};
	struct mpd_playlist *playlist = mpd_playlist_begin(&first);
	ASSERT_NE(playlist, nullptr);

	EXPECT_STREQ(mpd_playlist_get_path(playlist), "foo");
	EXPECT_EQ(mpd_playlist_get_last_modified(playlist), 0);

	const struct mpd_pair lm{"Last-Modified", "2008-09-28T20:04:57Z"};
	EXPECT_TRUE(mpd_playlist_feed(playlist, &lm));
	EXPECT_EQ(mpd_playlist_get_last_modified(playlist), 1222632297);

	const struct mpd_pair next{"playlist", "bar"};
	EXPECT_FALSE(mpd_playlist_feed(playlist, &next));

	struct mpd_playlist *dup = mpd_playlist_dup(playlist);
	ASSERT_NE(dup, nullptr);
	mpd_playlist_free(playlist);

	EXPECT_STREQ(mpd_playlist_get_path(dup), "foo");
	EXPECT_EQ(mpd_playlist_get_last_modified(dup), 1222632297);
	mpd_playlist_free(dup);
}

TEST(Entity, Parser)
{
	const struct mpd_pair file{"file", "foo.ogg"};
	struct mpd_entity *entity = mpd_entity_begin(&file);
	ASSERT_NE(entity, nullptr);
	EXPECT_EQ(mpd_entity_get_type(entity), MPD_ENTITY_TYPE_SONG);

	const struct mpd_pair artist{"Artist", "Foo"};
	EXPECT_TRUE(mpd_entity_feed(entity, &artist));

	const struct mpd_pair directory{"directory", "foo"};
	EXPECT_FALSE(mpd_entity_feed(entity, &directory));

	const struct mpd_song *song = mpd_entity_get_song(entity);
	ASSERT_NE(song, nullptr);
	EXPECT_STREQ(mpd_song_get_uri(song), "foo.ogg");
	EXPECT_STREQ(mpd_song_get_tag(song, MPD_TAG_ARTIST, 0), "Foo");
	mpd_entity_free(entity);

	entity = mpd_entity_begin(&directory);
	ASSERT_NE(entity, nullptr);
	EXPECT_EQ(mpd_entity_get_type(entity), MPD_ENTITY_TYPE_DIRECTORY);
	EXPECT_STREQ(mpd_directory_get_path(mpd_entity_get_directory(entity)),
		     "foo");
	mpd_entity_free(entity);

	const struct mpd_pair playlist{"playlist", "bar"};
	entity = mpd_entity_begin(&playlist);
	ASSERT_NE(entity, nullptr);
	EXPECT_EQ(mpd_entity_get_type(entity), MPD_ENTITY_TYPE_PLAYLIST);
	EXPECT_STREQ(mpd_playlist_get_path(mpd_entity_get_playlist(entity)),
		     "bar");
	mpd_entity_free(entity);

	const struct mpd_pair unknown{"foo", "bar"};
	entity = mpd_entity_begin(&unknown);
	ASSERT_NE(entity, nullptr);
	EXPECT_EQ(mpd_entity_get_type(entity), MPD_ENTITY_TYPE_UNKNOWN);
	EXPECT_TRUE(mpd_entity_feed(entity, &artist));
	mpd_entity_free(entity);

	/* an invalid song URI */
	const struct mpd_pair empty_file{"file", ""};
	EXPECT_EQ(mpd_entity_begin(&empty_file), nullptr);
}

TEST(Mount, Parser)
{
	const struct mpd_pair wrong{"foo", "bar"};
	EXPECT_EQ(mpd_mount_begin(&wrong), nullptr);

	const struct mpd_pair first{"mount", "foo"};
	struct mpd_mount *mnt = mpd_mount_begin(&first);
	ASSERT_NE(mnt, nullptr);

	EXPECT_STREQ(mpd_mount_get_uri(mnt), "foo");
	EXPECT_EQ(mpd_mount_get_storage(mnt), nullptr);

	const struct mpd_pair storage{"storage", "nfs://server/share"};
	EXPECT_TRUE(mpd_mount_feed(mnt, &storage));
	EXPECT_STREQ(mpd_mount_get_storage(mnt), "nfs://server/share");

	const struct mpd_pair next{"mount", "bar"};
	EXPECT_FALSE(mpd_mount_feed(mnt, &next));

	mpd_mount_free(mnt);
}

TEST(Neighbor, Parser)
{
	const struct mpd_pair wrong{"foo", "bar"};
	EXPECT_EQ(mpd_neighbor_begin(&wrong), nullptr);

	const struct mpd_pair first{"neighbor", "smb://FOO"};
	struct mpd_neighbor *neighbor = mpd_neighbor_begin(&first);
	ASSERT_NE(neighbor, nullptr);

	EXPECT_STREQ(mpd_neighbor_get_uri(neighbor), "smb://FOO");
	EXPECT_EQ(mpd_neighbor_get_display_name(neighbor), nullptr);

	const struct mpd_pair name{"name", "Foo (Samba)"};
	EXPECT_TRUE(mpd_neighbor_feed(neighbor, &name));
	EXPECT_STREQ(mpd_neighbor_get_display_name(neighbor), "Foo (Samba)");

	const struct mpd_pair next{"neighbor", "smb://BAR"};
	EXPECT_FALSE(mpd_neighbor_feed(neighbor, &next));

	mpd_neighbor_free(neighbor);
}

TEST(Partition, Parser)
{
	const struct mpd_pair wrong{"foo", "bar"};
	EXPECT_EQ(mpd_partition_new(&wrong), nullptr);

	const struct mpd_pair pair{"partition", "default"};
	struct mpd_partition *partition = mpd_partition_new(&pair);
	ASSERT_NE(partition, nullptr);
	EXPECT_STREQ(mpd_partition_get_name(partition), "default");
	mpd_partition_free(partition);
}

TEST(Message, Parser)
{
	const struct mpd_pair wrong{"foo", "bar"};
	EXPECT_EQ(mpd_message_begin(&wrong), nullptr);

	const struct mpd_pair first{"channel", "foo"};
	struct mpd_message *message = mpd_message_begin(&first);
	ASSERT_NE(message, nullptr);

	EXPECT_STREQ(mpd_message_get_channel(message), "foo");
	EXPECT_EQ(mpd_message_get_text(message), nullptr);

	const struct mpd_pair text{"message", "hello"};
	EXPECT_TRUE(mpd_message_feed(message, &text));
	EXPECT_STREQ(mpd_message_get_text(message), "hello");

	const struct mpd_pair next{"channel", "bar"};
	EXPECT_FALSE(mpd_message_feed(message, &next));

	mpd_message_free(message);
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
