#ifndef AGENT_MULTIPLEXER_MISC_HPP
#define AGENT_MULTIPLEXER_MISC_HPP

#include <string>
#include <string_view>

namespace am {

extern void daemonize(std::string_view pid, std::string_view log);

extern std::string replace_home(std::string_view orig);

}  // namespace am

#endif  // AGENT_MULTIPLEXER_MISC_HPP
