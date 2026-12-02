#include "misc.hpp"
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <range/v3/all.hpp>
#include <sys/stat.h>
#include <unistd.h>

namespace am {

namespace fs = std::filesystem;

void daemonize(std::string const& pid_file, std::string const& log_file)
{
  auto pid = ::fork();
  if (pid < 0) ::exit(EXIT_FAILURE);
  if (pid > 0) ::exit(EXIT_SUCCESS);
  if (::setsid() < 0) ::exit(EXIT_FAILURE);

  pid = ::fork();
  if (pid < 0) ::exit(EXIT_FAILURE);
  if (pid > 0) ::exit(EXIT_SUCCESS);

  auto pf = std::ofstream{pid_file};
  pf << static_cast<int>(::getpid());

  std::cin.rdbuf(nullptr);
  std::cout.rdbuf(nullptr);
  std::cerr.rdbuf(nullptr);

  static auto lf = std::ofstream{log_file, std::ios_base::app};

  std::clog.rdbuf(lf.rdbuf());
  std::clog << std::unitbuf;

  fs::current_path("/");
  ::umask(0);
}

std::string replace_home(std::string_view orig)
{
  assert(!ranges::empty(orig));
  if (orig[0] != '~') return std::format("{}", orig);
  static auto home = std::string_view{::getenv("HOME")};
  return std::format("{}{}", home, orig.substr(1));
}

}  // namespace am
