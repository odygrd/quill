// syslog.h, which SystemdSink.h includes, defines LOG_INFO and others
#ifndef QUILL_DISABLE_NON_PREFIXED_MACROS
  #define QUILL_DISABLE_NON_PREFIXED_MACROS
#endif

#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"

#include <cstddef>
#include <string>

#if defined(__linux__) && !defined(__ANDROID__)
  #include "quill/sinks/SystemdSink.h"

  #include <cerrno>
  #include <cstdint>
  #include <cstring>
  #include <map>
  #include <string_view>
  #include <utility>
  #include <vector>

  #include <dirent.h>
  #include <fcntl.h>
  #include <sys/socket.h>
  #include <sys/stat.h>
  #include <sys/syscall.h>
  #include <sys/time.h>
  #include <sys/un.h>
  #include <unistd.h>

namespace
{
/** Sends to the socket of the test rather than to the one of journald */
class TestSystemdSink : public quill::SystemdSink
{
public:
  TestSystemdSink(quill::SystemdSinkConfig config, std::string const& socket_path)
    : quill::SystemdSink(std::move(config), socket_path)
  {
  }
};

/** A datagram that the sink sent */
struct JournalEntry
{
  std::map<std::string, std::string> fields;
  std::string payload;
  bool from_memfd{false};
};

/** Parses the fields of the native protocol, `NAME=value\n` and `NAME\n<size><value>\n` */
std::map<std::string, std::string> parse_fields(std::string const& payload)
{
  std::map<std::string, std::string> fields;
  size_t pos{0};

  while (pos < payload.size())
  {
    size_t const name_end = payload.find_first_of("=\n", pos);
    REQUIRE_NE(name_end, std::string::npos);
    std::string const name = payload.substr(pos, name_end - pos);

    if (payload[name_end] == '=')
    {
      size_t const value_end = payload.find('\n', name_end + 1);
      REQUIRE_NE(value_end, std::string::npos);
      fields[name] = payload.substr(name_end + 1, value_end - name_end - 1);
      pos = value_end + 1;
      continue;
    }

    // The size of the value, 64-bit little endian
    uint64_t size{0};
    REQUIRE_LE(name_end + 1 + sizeof(size), payload.size());
    for (size_t byte = 0; byte < sizeof(size); ++byte)
    {
      size |= static_cast<uint64_t>(static_cast<unsigned char>(payload[name_end + 1 + byte])) << (8u * byte);
    }

    // The value and the new line after it
    size_t const value_begin = name_end + 1 + sizeof(size);
    REQUIRE_LT(size, payload.size() - value_begin);
    REQUIRE_EQ(payload[value_begin + size], '\n');
    fields[name] = payload.substr(value_begin, size);
    pos = value_begin + size + 1;
  }

  return fields;
}

/** Receives the next datagram, with the contents of the memfd it passes, if it passes one */
JournalEntry receive_entry(int journal_socket)
{
  std::vector<char> buffer(65536);
  iovec io{buffer.data(), buffer.size()};

  alignas(cmsghdr) char control[CMSG_SPACE(sizeof(int))] = {};

  msghdr message{};
  message.msg_iov = &io;
  message.msg_iovlen = 1;
  message.msg_control = control;
  message.msg_controllen = sizeof(control);

  ssize_t const received = ::recvmsg(journal_socket, &message, MSG_CMSG_CLOEXEC);
  REQUIRE_GE(received, 0);

  JournalEntry entry;
  cmsghdr const* const header = CMSG_FIRSTHDR(&message);

  if ((header != nullptr) && (header->cmsg_level == SOL_SOCKET) && (header->cmsg_type == SCM_RIGHTS))
  {
    // An empty datagram that passes a memfd, sealed so that journald can map it
    REQUIRE_EQ(received, 0);

    int memfd{-1};
    std::memcpy(&memfd, CMSG_DATA(header), sizeof(memfd));

  #if defined(F_GET_SEALS) && defined(F_SEAL_SEAL) && defined(F_SEAL_SHRINK) &&                    \
    defined(F_SEAL_GROW) && defined(F_SEAL_WRITE)
    // The kernel can add seals of its own, e.g. F_SEAL_EXEC with vm.memfd_noexec
    int const seals = ::fcntl(memfd, F_GET_SEALS);
    int const required_seals = F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE | F_SEAL_SEAL;
    REQUIRE_GE(seals, 0);
    REQUIRE_EQ(seals & required_seals, required_seals);
  #endif

    struct stat memfd_stat
    {
    };
    REQUIRE_EQ(::fstat(memfd, &memfd_stat), 0);

    entry.payload.resize(static_cast<size_t>(memfd_stat.st_size));
    REQUIRE_EQ(::pread(memfd, entry.payload.data(), entry.payload.size(), 0),
               static_cast<ssize_t>(entry.payload.size()));
    ::close(memfd);
    entry.from_memfd = true;
  }
  else
  {
    entry.payload.assign(buffer.data(), static_cast<size_t>(received));
  }

  entry.fields = parse_fields(entry.payload);
  return entry;
}

/**
 * @return true if a memfd can be created, as the sink creates one for a record too large for a
 * datagram, with the same system call and flags
 */
bool can_create_memfd()
{
  #if defined(__NR_memfd_create)
  // MFD_CLOEXEC | MFD_ALLOW_SEALING, and MFD_NOEXEC_SEAL where the kernel requires it
  long memfd = ::syscall(__NR_memfd_create, "systemd_sink_test", 0x0001U | 0x0002U);
  if ((memfd < 0) && (errno == EINVAL))
  {
    memfd = ::syscall(__NR_memfd_create, "systemd_sink_test", 0x0001U | 0x0002U | 0x0008U);
  }

  if (memfd >= 0)
  {
    ::close(static_cast<int>(memfd));
    return true;
  }
  #endif

  return false;
}

/** @return the number of files that the process has open */
size_t count_open_files()
{
  DIR* const directory = ::opendir("/proc/self/fd");
  REQUIRE_NE(directory, nullptr);

  size_t count{0};
  while (::readdir(directory) != nullptr)
  {
    ++count;
  }

  ::closedir(directory);
  return count;
}

/** @return a datagram socket bound to `path` */
int bind_socket(char const* path)
{
  sockaddr_un address{};
  std::string_view const socket_path{path};
  REQUIRE_LT(socket_path.size(), sizeof(address.sun_path));
  address.sun_family = AF_UNIX;
  socket_path.copy(address.sun_path, socket_path.size());

  ::unlink(path);

  int const socket_fd = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  REQUIRE_GE(socket_fd, 0);
  REQUIRE_EQ(::bind(socket_fd, reinterpret_cast<sockaddr const*>(&address), sizeof(address)), 0);

  return socket_fd;
}
} // namespace
#endif

/***/
TEST_CASE("systemd_sink")
{
#if defined(__linux__) && !defined(__ANDROID__)
  static constexpr char const* journal_path = "systemd_sink_test_journal.socket";
  static constexpr char const* stopped_journal_path = "systemd_sink_test_stopped.socket";
  static constexpr char const* missing_journal_path = "systemd_sink_test_missing.socket";

  // Stands in for the socket of journald
  int const journal_socket = bind_socket(journal_path);
  timeval const receive_timeout{10, 0};
  REQUIRE_EQ(
    ::setsockopt(journal_socket, SOL_SOCKET, SO_RCVTIMEO, &receive_timeout, sizeof(receive_timeout)), 0);

  // The socket of a journald that stopped: it exists, and no one reads from it
  ::close(bind_socket(stopped_journal_path));
  ::unlink(missing_journal_path);

  // The sink asks for a send buffer of 8 MiB, which the kernel can limit, and sends a datagram up
  // to about that buffer, so twice the buffer it gets goes in a memfd
  int const probe_socket = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  REQUIRE_GE(probe_socket, 0);
  int send_buffer_size{8 * 1024 * 1024};
  socklen_t option_size = sizeof(send_buffer_size);
  ::setsockopt(probe_socket, SOL_SOCKET, SO_SNDBUF, &send_buffer_size, sizeof(send_buffer_size));
  REQUIRE_EQ(::getsockopt(probe_socket, SOL_SOCKET, SO_SNDBUF, &send_buffer_size, &option_size), 0);
  ::close(probe_socket);

  // Where no memfd can be created, e.g. before Linux 3.17, the sink reports such a record rather
  // than sending it
  bool const has_memfd = can_create_memfd();

  // The values are written as sd_journal_send() writes them: up to a NUL byte, and without the
  // white space at their end
  quill::SystemdSinkConfig config;
  config.set_identifier("systemd_sink_test \t");

  // A sink creates its socket with its first record, so creating it needs no file descriptor
  size_t const open_files = count_open_files();
  {
    TestSystemdSink const unused_sink{config, journal_path};
    REQUIRE_EQ(count_open_files(), open_files);
  }

  // Read once the backend has stopped
  std::vector<std::string> journal_errors;

  // A NUL byte of an argument reaches the sink rather than being written as \x00
  quill::BackendOptions backend_options;
  backend_options.check_printable_char = {};
  backend_options.error_notifier = [&journal_errors](std::string const& error)
  {
    if (error.find("systemd journal") != std::string::npos)
    {
      journal_errors.push_back(error);
    }
  };
  quill::Backend::start(backend_options);

  quill::Logger* logger =
    quill::Frontend::create_or_get_logger("systemd_sink_test",
                                          quill::Frontend::create_or_get_sink<TestSystemdSink>(
                                            "systemd_sink_test", config, std::string{journal_path}));

  // The formatted statement, as set_format_message(true) sends it
  quill::SystemdSinkConfig formatted_config;
  formatted_config.set_identifier("systemd_sink_test");
  formatted_config.set_format_message(true);

  quill::Logger* formatted_logger = quill::Frontend::create_or_get_logger(
    "systemd_sink_test_formatted",
    quill::Frontend::create_or_get_sink<TestSystemdSink>(
      "systemd_sink_test_formatted", formatted_config, std::string{journal_path}),
    quill::PatternFormatterOptions{"%(log_level) %(message)"});

  quill::Logger* stopped_logger = quill::Frontend::create_or_get_logger(
    "systemd_sink_test_stopped",
    quill::Frontend::create_or_get_sink<TestSystemdSink>("systemd_sink_test_stopped", config,
                                                         std::string{stopped_journal_path}));

  quill::Logger* missing_logger = quill::Frontend::create_or_get_logger(
    "systemd_sink_test_missing",
    quill::Frontend::create_or_get_sink<TestSystemdSink>("systemd_sink_test_missing", config,
                                                         std::string{missing_journal_path}));

  size_t const info_line = __LINE__ + 1;
  QUILL_LOG_INFO(logger, "Request {} done", 7);

  size_t const multi_line = __LINE__ + 1;
  QUILL_LOG_WARNING(logger, "First line\nsecond line {} \r\n", "two");

  QUILL_LOG_INFO(logger, "  Indented {} \t", std::string{"left\0right", 10});
  QUILL_LOG_INFO(formatted_logger, "Request {} done  ", 8);

  std::string const large_message(2 * static_cast<size_t>(send_buffer_size), 'x');
  size_t const large_line = __LINE__ + 1;
  QUILL_LOG_ERROR(logger, "{}", large_message);

  // An error for the stopped journald, none for the missing one, as without journald
  QUILL_LOG_INFO(stopped_logger, "Request {} done", 9);
  QUILL_LOG_INFO(missing_logger, "Request {} done", 10);

  // Received before the loggers are flushed, so that a receive queue smaller than the records
  // cannot block the backend
  JournalEntry const info = receive_entry(journal_socket);
  JournalEntry const multi = receive_entry(journal_socket);
  JournalEntry const indented = receive_entry(journal_socket);
  JournalEntry const formatted = receive_entry(journal_socket);
  JournalEntry const large = has_memfd ? receive_entry(journal_socket) : JournalEntry{};

  for (quill::Logger* flushed_logger : {logger, formatted_logger, stopped_logger, missing_logger})
  {
    flushed_logger->flush_log();
    quill::Frontend::remove_logger(flushed_logger);
  }

  // Wait until the backend thread stops for test stability
  quill::Backend::stop();

  ::close(journal_socket);
  ::unlink(journal_path);
  ::unlink(stopped_journal_path);

  #if defined(QUILL_DISABLE_FILE_INFO)
  // The source location is compiled out, and its fields are empty
  std::string const code_file{};
  auto const code_line = [](size_t) { return std::string{}; };
  #else
  std::string const code_file{"SystemdSinkTest.cpp"};
  auto const code_line = [](size_t line_number) { return std::to_string(line_number); };
  #endif

  REQUIRE_FALSE(info.from_memfd);
  REQUIRE_EQ(info.fields.size(), 7);
  REQUIRE_EQ(info.fields.at("MESSAGE"), "Request 7 done");
  REQUIRE_EQ(info.fields.at("PRIORITY"), "6");
  REQUIRE_EQ(info.fields.at("SYSLOG_IDENTIFIER"), "systemd_sink_test");
  REQUIRE_EQ(info.fields.at("CODE_FILE"), code_file);
  REQUIRE_EQ(info.fields.at("CODE_LINE"), code_line(info_line));
  REQUIRE_FALSE(info.fields.at("TID").empty());
  REQUIRE_EQ(info.fields.count("CODE_FUNC"), 1);

  // A value with a new line has the size of the value before it, and only a new line at its end
  // is left out
  REQUIRE_FALSE(multi.from_memfd);
  REQUIRE_NE(multi.payload.find("MESSAGE\n"), std::string::npos);
  REQUIRE_EQ(multi.fields.at("MESSAGE"), "First line\nsecond line two");
  REQUIRE_EQ(multi.fields.at("PRIORITY"), "4");
  REQUIRE_EQ(multi.fields.at("CODE_LINE"), code_line(multi_line));

  // White space at the start stays, and a value ends at a NUL byte
  REQUIRE_EQ(indented.fields.at("MESSAGE"), "  Indented left");

  // The statement of the pattern, without the new line that ends it
  REQUIRE_EQ(formatted.fields.at("MESSAGE"), "INFO Request 8 done");
  REQUIRE_EQ(formatted.fields.at("SYSLOG_IDENTIFIER"), "systemd_sink_test");

  if (has_memfd)
  {
    REQUIRE(large.from_memfd);
    REQUIRE_EQ(large.fields.at("MESSAGE"), large_message);
    REQUIRE_EQ(large.fields.at("PRIORITY"), "3");
    REQUIRE_EQ(large.fields.at("CODE_LINE"), code_line(large_line));
    REQUIRE_EQ(journal_errors.size(), 1);
  }
  else
  {
    REQUIRE_EQ(journal_errors.size(), 2);
    REQUIRE_NE(journal_errors.front().find("Failed to create a memfd for the systemd journal"),
               std::string::npos);
  }

  // The record for the stopped journald, which comes after the large one
  REQUIRE_NE(journal_errors.back().find("Failed to send to the systemd journal"), std::string::npos);
#endif
}
