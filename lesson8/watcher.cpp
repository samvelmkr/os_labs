#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <sys/inotify.h>
#include <sys/types.h>
#include <unistd.h>

#define BUFFER_SIZE 4096

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "Usage: " << argv[0] << " file_path\n";
    return EXIT_FAILURE;
  }

  int fd = inotify_init1(IN_CLOEXEC);
  if (fd == -1) {
    std::cerr << "inotify init: " << std::strerror(errno) << "\n";
    return EXIT_FAILURE;
  }

  // See inotify(7) for a description of the bits
  // that can be set in mask.
  // For example: With IN_OPEN it triggers an event if someone
  //              opens a file or a dir or a file within that dir
  int wd = inotify_add_watch(fd, argv[1], IN_OPEN);
  if (wd == -1) {
    std::cerr << "inotify_add_watch: " << std::strerror(errno) << "\n";
    return EXIT_FAILURE;
  }

  // aligning avoids ub from misaligned struct access
  alignas(struct inotify_event) char buffer[BUFFER_SIZE]{};

  for (;;) {
    ssize_t l = read(fd, buffer, sizeof(buffer));
    if (l == -1) {
      if (errno == EINTR) {
        continue;
      }
      std::cerr << "read: " << std::strerror(errno) << "\n";
      inotify_rm_watch(fd, wd);
      close(fd);
      return EXIT_FAILURE;
    }

    // Loop over all events in the buffer
    for (const char* ptr = buffer; ptr < buffer + l;) {
      auto event = reinterpret_cast<const struct inotify_event*>(ptr);
      if (event->mask & IN_OPEN) {
        const char* kind = (event->mask & IN_ISDIR) ? "directory" : "file";
        std::cout << kind << " opened: " << argv[1] << "\n";
      }

      ptr += sizeof(struct inotify_event) + event->len;
    }
  }

  inotify_rm_watch(fd, wd);
  close(fd);
  return 0;
}
