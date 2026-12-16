#pragma once

#include <filesystem>
#include <stdexcept>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

/// Makes writes survive a power loss, which closing a file does not.
namespace aviary::storage {

#ifdef _WIN32
inline void sync_file(const std::filesystem::path& path) {
  const int fd = ::_wopen(path.c_str(), _O_RDWR | _O_BINARY);
  const bool synced = fd >= 0 && ::_commit(fd) == 0;
  if (fd >= 0) ::_close(fd);
  if (!synced) throw std::runtime_error("storage: cannot flush " + path.string());
}

/// Windows records a rename without it.
inline void sync_directory(const std::filesystem::path&) {}
#else
inline void sync_path(const std::filesystem::path& path, int flags) {
  const int fd = ::open(path.c_str(), flags | O_CLOEXEC);
  const bool synced = fd >= 0 && ::fsync(fd) == 0;
  if (fd >= 0) ::close(fd);
  if (!synced) throw std::runtime_error("storage: cannot flush " + path.string());
}

inline void sync_file(const std::filesystem::path& path) { sync_path(path, O_RDONLY); }

/// Flushes the entries of a directory, so a rename in it is kept.
inline void sync_directory(const std::filesystem::path& path) {
  sync_path(path.empty() ? std::filesystem::path(".") : path, O_RDONLY | O_DIRECTORY);
}
#endif

}  // namespace aviary::storage
