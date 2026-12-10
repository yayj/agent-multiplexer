#ifndef AGENT_MULTIPLEXER_MISC_HPP
#define AGENT_MULTIPLEXER_MISC_HPP

#include <string>
#include <string_view>

namespace am {

extern void setup_logger(std::string_view log_file);
extern void setup_logger(std::ostream&);

extern void daemonize(std::string const& pid_file);

extern void        prepare_directory(std::string_view fn);
extern std::string replace_home(std::string_view orig);

}  // namespace am

#endif  // AGENT_MULTIPLEXER_MISC_HPP
