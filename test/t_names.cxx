// SPDX-License-Identifier: BSD-2-Clause
// Copyright The Music Player Daemon Project

#include <mpd/tag.h>
#include <mpd/idle.h>
#include <mpd/feature.h>
#include <mpd/stringnormalization.h>
#include <mpd/status.h>
#include <mpd/playlist.h>
#include <mpd/replay_gain.h>
#include <mpd/fingerprint.h>
#include <mpd/position.h>
#include <mpd/sticker.h>
#include <mpd/pair.h>

#include <gtest/gtest.h>

TEST(Names, Tag)
{
	for (int i = 0; i < MPD_TAG_COUNT; ++i) {
		const auto type = (enum mpd_tag_type)i;
		const char *name = mpd_tag_name(type);
		ASSERT_NE(name, nullptr);
		EXPECT_EQ(mpd_tag_name_parse(name), type);
		EXPECT_EQ(mpd_tag_name_iparse(name), type);
	}

	EXPECT_STREQ(mpd_tag_name(MPD_TAG_ARTIST), "Artist");
	EXPECT_STREQ(mpd_tag_name(MPD_TAG_MUSICBRAINZ_RELEASETRACKID),
		     "MUSICBRAINZ_RELEASETRACKID");
	EXPECT_STREQ(mpd_tag_name(MPD_TAG_RELEASETYPE), "ReleaseType");
	EXPECT_EQ(mpd_tag_name(MPD_TAG_UNKNOWN), nullptr);
	EXPECT_EQ(mpd_tag_name(MPD_TAG_COUNT), nullptr);

	/* mpd_tag_name_parse() is case sensitive */
	EXPECT_EQ(mpd_tag_name_parse("artist"), MPD_TAG_UNKNOWN);
	EXPECT_EQ(mpd_tag_name_parse("Foo"), MPD_TAG_UNKNOWN);
	EXPECT_EQ(mpd_tag_name_parse(""), MPD_TAG_UNKNOWN);

	/* mpd_tag_name_iparse() is not */
	EXPECT_EQ(mpd_tag_name_iparse("artist"), MPD_TAG_ARTIST);
	EXPECT_EQ(mpd_tag_name_iparse("ALBUMARTIST"), MPD_TAG_ALBUM_ARTIST);
	EXPECT_EQ(mpd_tag_name_iparse("Art"), MPD_TAG_UNKNOWN);
	EXPECT_EQ(mpd_tag_name_iparse("Artists"), MPD_TAG_UNKNOWN);
	EXPECT_EQ(mpd_tag_name_iparse(""), MPD_TAG_UNKNOWN);
}

TEST(Names, Idle)
{
	EXPECT_STREQ(mpd_idle_name(MPD_IDLE_DATABASE), "database");
	EXPECT_STREQ(mpd_idle_name(MPD_IDLE_STORED_PLAYLIST), "stored_playlist");
	EXPECT_STREQ(mpd_idle_name(MPD_IDLE_QUEUE), "playlist");
	EXPECT_STREQ(mpd_idle_name(MPD_IDLE_MOUNT), "mount");

	/* not a single flag */
	EXPECT_EQ(mpd_idle_name((enum mpd_idle)(MPD_IDLE_PLAYER|MPD_IDLE_MIXER)),
		  nullptr);
	EXPECT_EQ(mpd_idle_name((enum mpd_idle)0), nullptr);

	EXPECT_EQ(mpd_idle_name_parse("player"), MPD_IDLE_PLAYER);
	EXPECT_EQ(mpd_idle_name_parse("playlist"), MPD_IDLE_QUEUE);
	EXPECT_EQ(mpd_idle_name_parse("neighbor"), MPD_IDLE_NEIGHBOR);
	EXPECT_EQ(mpd_idle_name_parse("foo"), 0);

	const struct mpd_pair changed{"changed", "mixer"};
	EXPECT_EQ(mpd_idle_parse_pair(&changed), MPD_IDLE_MIXER);

	const struct mpd_pair other{"foo", "mixer"};
	EXPECT_EQ(mpd_idle_parse_pair(&other), 0);
}

TEST(Names, ProtocolFeature)
{
	EXPECT_STREQ(mpd_feature_name(MPD_FEATURE_HIDE_PLAYLISTS_IN_ROOT),
		     "hide_playlists_in_root");
	EXPECT_EQ(mpd_feature_name(MPD_FEATURE_UNKNOWN), nullptr);
	EXPECT_EQ(mpd_feature_name(MPD_FEATURE_COUNT), nullptr);

	EXPECT_EQ(mpd_feature_name_parse("hide_playlists_in_root"),
		  MPD_FEATURE_HIDE_PLAYLISTS_IN_ROOT);
	EXPECT_EQ(mpd_feature_name_parse("foo"), MPD_FEATURE_UNKNOWN);
}

TEST(Names, StringNormalization)
{
	EXPECT_STREQ(mpd_stringnormalization_name(MPD_STRINGNORMALIZATION_STRIP_DIACRITICS),
		     "strip_diacritics");
	EXPECT_EQ(mpd_stringnormalization_name(MPD_STRINGNORMALIZATION_UNKNOWN),
		  nullptr);
	EXPECT_EQ(mpd_stringnormalization_name(MPD_STRINGNORMALIZATION_COUNT),
		  nullptr);

	EXPECT_EQ(mpd_stringnormalization_name_parse("strip_diacritics"),
		  MPD_STRINGNORMALIZATION_STRIP_DIACRITICS);
	EXPECT_EQ(mpd_stringnormalization_name_parse("foo"),
		  MPD_STRINGNORMALIZATION_UNKNOWN);
}

TEST(Names, SingleState)
{
	static constexpr struct {
		enum mpd_single_state state;
		const char *name;
	} states[] = {
		{ MPD_SINGLE_OFF, "0" },
		{ MPD_SINGLE_ON, "1" },
		{ MPD_SINGLE_ONESHOT, "oneshot" },
	};

	for (const auto &i : states) {
		EXPECT_STREQ(mpd_lookup_single_state(i.state), i.name);
		EXPECT_EQ(mpd_parse_single_state(i.name), i.state);
	}

	EXPECT_EQ(mpd_lookup_single_state(MPD_SINGLE_UNKNOWN), nullptr);
	EXPECT_EQ(mpd_parse_single_state("foo"), MPD_SINGLE_UNKNOWN);
}

TEST(Names, ConsumeState)
{
	static constexpr struct {
		enum mpd_consume_state state;
		const char *name;
	} states[] = {
		{ MPD_CONSUME_OFF, "0" },
		{ MPD_CONSUME_ON, "1" },
		{ MPD_CONSUME_ONESHOT, "oneshot" },
	};

	for (const auto &i : states) {
		EXPECT_STREQ(mpd_lookup_consume_state(i.state), i.name);
		EXPECT_EQ(mpd_parse_consume_state(i.name), i.state);
	}

	EXPECT_EQ(mpd_lookup_consume_state(MPD_CONSUME_UNKNOWN), nullptr);
	EXPECT_EQ(mpd_parse_consume_state("foo"), MPD_CONSUME_UNKNOWN);
}

TEST(Names, QueueSaveMode)
{
	static constexpr struct {
		enum mpd_queue_save_mode mode;
		const char *name;
	} modes[] = {
		{ MPD_QUEUE_SAVE_MODE_CREATE, "create" },
		{ MPD_QUEUE_SAVE_MODE_REPLACE, "replace" },
		{ MPD_QUEUE_SAVE_MODE_APPEND, "append" },
	};

	for (const auto &i : modes) {
		EXPECT_STREQ(mpd_lookup_queue_save_mode(i.mode), i.name);
		EXPECT_EQ(mpd_parse_queue_save_mode(i.name), i.mode);
	}

	EXPECT_EQ(mpd_lookup_queue_save_mode(MPD_QUEUE_SAVE_MODE_UNKNOWN),
		  nullptr);
	EXPECT_EQ(mpd_parse_queue_save_mode("foo"),
		  MPD_QUEUE_SAVE_MODE_UNKNOWN);
}

TEST(Names, ReplayGainMode)
{
	static constexpr struct {
		enum mpd_replay_gain_mode mode;
		const char *name;
	} modes[] = {
		{ MPD_REPLAY_OFF, "off" },
		{ MPD_REPLAY_TRACK, "track" },
		{ MPD_REPLAY_ALBUM, "album" },
		{ MPD_REPLAY_AUTO, "auto" },
	};

	for (const auto &i : modes) {
		EXPECT_STREQ(mpd_lookup_replay_gain_mode(i.mode), i.name);
		EXPECT_EQ(mpd_parse_replay_gain_name(i.name), i.mode);
	}

	EXPECT_EQ(mpd_lookup_replay_gain_mode(MPD_REPLAY_UNKNOWN), nullptr);
	EXPECT_EQ(mpd_parse_replay_gain_name("foo"), MPD_REPLAY_UNKNOWN);
}

TEST(Names, FingerprintType)
{
	EXPECT_EQ(mpd_parse_fingerprint_type("chromaprint"),
		  MPD_FINGERPRINT_TYPE_CHROMAPRINT);
	EXPECT_EQ(mpd_parse_fingerprint_type("foo"),
		  MPD_FINGERPRINT_TYPE_UNKNOWN);
}

TEST(Names, PositionWhence)
{
	EXPECT_STREQ(mpd_position_whence_char(MPD_POSITION_ABSOLUTE), "");
	EXPECT_STREQ(mpd_position_whence_char(MPD_POSITION_AFTER_CURRENT), "+");
	EXPECT_STREQ(mpd_position_whence_char(MPD_POSITION_BEFORE_CURRENT), "-");
}

TEST(Names, Sticker)
{
	size_t name_length;
	const char *value = mpd_parse_sticker("rating=5", &name_length);
	ASSERT_NE(value, nullptr);
	EXPECT_EQ(name_length, 6u);
	EXPECT_STREQ(value, "5");

	/* the value may contain '=' */
	value = mpd_parse_sticker("a=b=c", &name_length);
	ASSERT_NE(value, nullptr);
	EXPECT_EQ(name_length, 1u);
	EXPECT_STREQ(value, "b=c");

	/* an empty value */
	value = mpd_parse_sticker("a=", &name_length);
	ASSERT_NE(value, nullptr);
	EXPECT_EQ(name_length, 1u);
	EXPECT_STREQ(value, "");

	/* no '=' or an empty name */
	EXPECT_EQ(mpd_parse_sticker("rating", &name_length), nullptr);
	EXPECT_EQ(mpd_parse_sticker("=5", &name_length), nullptr);
}
