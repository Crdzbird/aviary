#pragma once
/// Two connected stream sockets for tests that run both ends of a protocol in
/// one process: socketpair on POSIX, and on Windows, which has no socketpair,
/// a loopback TCP connection accepted from an ephemeral listener.

#include "../src/p2p/net_compat.hpp"

namespace aviary::test {

#if defined(_WIN32)

inline bool open_socket_pair(int sv[2]) {
  const int listener = net::open_tcp();
  if (listener < 0) return false;
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int len = sizeof(addr);
  const SOCKET ls = net::to_socket(listener);
  const bool bound = ::bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0 &&
                     ::listen(ls, 1) == 0 &&
                     ::getsockname(ls, reinterpret_cast<sockaddr*>(&addr), &len) == 0;
  const int client = bound ? net::open_tcp() : -1;
  const bool connected =
      client >= 0 &&
      ::connect(net::to_socket(client), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
  const int server = connected ? net::accept_socket(listener) : -1;
  net::close_socket(listener);
  if (server < 0) {
    if (client >= 0) net::close_socket(client);
    return false;
  }
  sv[0] = server;
  sv[1] = client;
  return true;
}

#else

inline bool open_socket_pair(int sv[2]) { return ::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0; }

#endif

inline void close_socket_pair(int sv[2]) {
  net::close_socket(sv[0]);
  net::close_socket(sv[1]);
}

}
