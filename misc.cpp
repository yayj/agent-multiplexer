#include "misc.hpp"
#include <format>
#include <range/v3/all.hpp>

namespace am {

void daemonize(std::string_view pid, std::string_view log)
{
  // To be done.
}

std::string replace_home(std::string_view orig)
{
  assert(!ranges::empty(orig));
  if (orig[0] != '~') return std::format("{}", orig);
  static auto home = std::string_view{::getenv("HOME")};
  return std::format("{}{}", home, orig.substr(1));
}

}  // namespace am
