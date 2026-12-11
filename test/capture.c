// SPDX-License-Identifier: BSD-2-Clause
// Copyright The Music Player Daemon Project

#include "capture.h"

#include <mpd/connection.h>
#include <mpd/async.h>

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <winsock2.h>
#  include <basetsd.h> /* for SSIZE_T */
typedef SSIZE_T ssize_t;
#  define MSG_DONTWAIT 0
#else
#  include <sys/socket.h>
#  include <unistd.h>
#endif

#ifdef _WIN32

static void
close_socket(int fd)
{
	closesocket(fd);
}

/**
 * Our poor man's socketpair() implementation (from MPD's EventPipe):
 * connect two TCP sockets on the loopback device.
 */
static int
socketpair_tcp(int sv[2])
{
	WSADATA wsa_data;
	if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0)
		return -1;

	SOCKET listen_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (listen_fd == INVALID_SOCKET)
		return -1;

	struct sockaddr_in address;
	memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

	int address_length = sizeof(address);
	if (bind(listen_fd, (struct sockaddr *)&address, sizeof(address)) < 0 ||
	    listen(listen_fd, 1) < 0 ||
	    getsockname(listen_fd, (struct sockaddr *)&address,
			&address_length) < 0) {
		closesocket(listen_fd);
		return -1;
	}

	SOCKET fd0 = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (fd0 == INVALID_SOCKET) {
		closesocket(listen_fd);
		return -1;
	}

	struct sockaddr_in expected_peer;
	int expected_peer_length = sizeof(expected_peer);
	if (connect(fd0, (struct sockaddr *)&address, sizeof(address)) < 0 ||
	    getsockname(fd0, (struct sockaddr *)&expected_peer,
			&expected_peer_length) < 0) {
		closesocket(fd0);
		closesocket(listen_fd);
		return -1;
	}

	/* any local process may connect to the listener; accept only
	   the connection from fd0 */
	SOCKET fd1;
	while (true) {
		struct sockaddr_in peer;
		int peer_length = sizeof(peer);
		fd1 = accept(listen_fd, (struct sockaddr *)&peer, &peer_length);
		if (fd1 == INVALID_SOCKET)
			break;

		if (peer.sin_port == expected_peer.sin_port &&
		    peer.sin_addr.s_addr == expected_peer.sin_addr.s_addr)
			break;

		closesocket(fd1);
	}

	closesocket(listen_fd);

	if (fd1 == INVALID_SOCKET) {
		closesocket(fd0);
		return -1;
	}

	sv[0] = (int)fd0;
	sv[1] = (int)fd1;
	return 0;
}

#else

static void
close_socket(int fd)
{
	close(fd);
}

#endif

struct mpd_connection *
test_capture_init(struct test_capture *tc)
{
	int sv[2];

#ifdef _WIN32
	if (socketpair_tcp(sv) < 0) {
		fprintf(stderr, "socketpair_tcp() failed\n");
		return NULL;
	}
#else
	if (socketpair(AF_LOCAL, SOCK_STREAM, 0, sv) < 0) {
		perror("socketpair() failed");
		return NULL;
	}
#endif

	tc->fd = sv[0];

	struct mpd_async *async = mpd_async_new(sv[1]);
	if (async == NULL) {
		close_socket(sv[0]);
		close_socket(sv[1]);
		return NULL;
	}

	struct mpd_connection *c =
		mpd_connection_new_async(async, "OK MPD 0.21.0");
	if (c == NULL) {
		mpd_async_free(async);
		close_socket(sv[0]);
		return NULL;
	}

	return c;
}

void
test_capture_deinit(struct test_capture *tc)
{
	close_socket(tc->fd);
}

const char *
test_capture_receive(struct test_capture *tc)
{
	ssize_t nbytes = recv(tc->fd, tc->buffer, sizeof(tc->buffer) - 1,
			      MSG_DONTWAIT);
	if (nbytes < 0) {
		perror("recv() failed");
		return NULL;
	}

	tc->buffer[nbytes] = 0;
	return tc->buffer;
}

bool
test_capture_send(struct test_capture *tc, const char *response)
{
	ssize_t nbytes = send(tc->fd, response, strlen(response),
			      MSG_DONTWAIT);
	if (nbytes < 0) {
		perror("send() failed");
		return false;
	}

	return true;
}
