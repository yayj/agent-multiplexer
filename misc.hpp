#ifndef AGENT_MULTIPLEXER_MISC_HPP
#define AGENT_MULTIPLEXER_MISC_HPP

#include <string>
#include <string_view>

namespace am {

extern void setup_logger(std::string_view log_file);
extern void setup_logger(std::ostream&);

extern void daemonize();

extern void        prepare_directory(std::string_view fn);
extern std::string replace_home(std::string_view orig);

class PidFile {
public:
  explicit PidFile(std::string fn);
  ~PidFile();

private:
  std::string fn_;
};

}  // namespace am

#endif  // AGENT_MULTIPLEXER_MISC_HPP
