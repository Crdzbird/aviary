#pragma once
/// The socket calls the TCP transport and the admission socket need, on POSIX
/// and on Windows (Winsock 2). Sockets are passed around as int, as on POSIX:
/// a Winsock SOCKET is a kernel handle index, small enough for an int, and
/// INVALID_SOCKET maps to -1. The *_failed_softly helpers name the two
/// recoverable errors (would block, interrupted) the same way on both.

#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace aviary::net {

#if defined(_WIN32)

using PollFd = WSAPOLLFD;
using IoResult = int;

/// Starts Winsock once per process; later calls only read the result.
inline bool startup() {
  static const bool ok = [] {
    WSADATA data;
    return ::WSAStartup(MAKEWORD(2, 2), &data) == 0;
  }();
  return ok;
}

inline int to_fd(SOCKET s) { return s == INVALID_SOCKET ? -1 : static_cast<int>(s); }
inline SOCKET to_socket(int fd) { return static_cast<SOCKET>(fd); }

inline int open_tcp() { return startup() ? to_fd(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)) : -1; }
inline void close_socket(int fd) { ::closesocket(to_socket(fd)); }
inline int accept_socket(int listener) { return to_fd(::accept(to_socket(listener), nullptr, nullptr)); }

inline void set_nonblocking(int fd) {
  u_long on = 1;
  ::ioctlsocket(to_socket(fd), FIONBIO, &on);
}

inline void set_int_option(int fd, int level, int name, int value) {
  ::setsockopt(to_socket(fd), level, name, reinterpret_cast<const char*>(&value), sizeof(value));
}

inline IoResult send_some(int fd, const std::uint8_t* p, std::size_t n) {
  return ::send(to_socket(fd), reinterpret_cast<const char*>(p), static_cast<int>(n), 0);
}

inline IoResult recv_some(int fd, std::uint8_t* p, std::size_t n) {
  return ::recv(to_socket(fd), reinterpret_cast<char*>(p), static_cast<int>(n), 0);
}

inline int poll_sockets(PollFd* fds, std::size_t n, int timeout_ms) {
  return ::WSAPoll(fds, static_cast<ULONG>(n), timeout_ms);
}

inline PollFd poll_entry(int fd, short events) { return PollFd{to_socket(fd), events, 0}; }

inline bool would_block() { return ::WSAGetLastError() == WSAEWOULDBLOCK; }
inline bool interrupted() { return ::WSAGetLastError() == WSAEINTR; }

/// Windows has no SIGPIPE: a send on a reset connection fails with an error.
inline void ignore_broken_pipe() {}

#else

using PollFd = pollfd;
using IoResult = ssize_t;

inline bool startup() { return true; }

inline int to_socket(int fd) { return fd; }

inline int open_tcp() { return ::socket(AF_INET, SOCK_STREAM, 0); }
inline void close_socket(int fd) { ::close(fd); }
inline int accept_socket(int listener) { return ::accept(listener, nullptr, nullptr); }

inline void set_nonblocking(int fd) { ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL, 0) | O_NONBLOCK); }

inline void set_int_option(int fd, int level, int name, int value) {
  ::setsockopt(fd, level, name, &value, sizeof(value));
}

inline IoResult send_some(int fd, const std::uint8_t* p, std::size_t n) { return ::send(fd, p, n, 0); }
inline IoResult recv_some(int fd, std::uint8_t* p, std::size_t n) { return ::recv(fd, p, n, 0); }

inline int poll_sockets(PollFd* fds, std::size_t n, int timeout_ms) {
  return ::poll(fds, static_cast<nfds_t>(n), timeout_ms);
}

inline PollFd poll_entry(int fd, short events) { return PollFd{fd, events, 0}; }

inline bool would_block() { return errno == EAGAIN || errno == EWOULDBLOCK; }
inline bool interrupted() { return errno == EINTR; }

/// A peer that vanishes mid-send must fail the send, not kill the process.
inline void ignore_broken_pipe() { ::signal(SIGPIPE, SIG_IGN); }

#endif

}
