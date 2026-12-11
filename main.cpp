#include "misc.hpp"
#include "multiplexer.hpp"
#include <boost/asio.hpp>
#include <boost/program_options.hpp>
#include <iostream>
#include <range/v3/all.hpp>
#include <string>

namespace asio = boost::asio;
namespace opts = boost::program_options;

int main(int argc, char* argv[])
{
  auto dirs = std::string{};
  auto fn   = std::string{};
  auto log  = std::string{};
  auto pid  = std::string{};

  // clang-format off
  auto desc = opts::options_description{"Available options"};
  desc.add_options()
    ("help,h", "Produce help message")
    (
     "backend,b",
     opts::value<std::string>(&dirs)->default_value("~/.ssh/agent,/tmp"),
     "Directories of back-end agents, separated by commas"
    )
    ("daemon,d", "Daemonize")
    (
     "frontend,f",
     opts::value<std::string>(&fn)->default_value("~/.ssh/am.sock"),
     "Fixed socket to accept connections"
    )
    (
     "log-file,l",
     opts::value<std::string>(&log)->default_value("/dev/null"),
     "Log file, enabled only if --daemon option specified"
    )
    (
     "pid-file,p",
     opts::value<std::string>(&pid)->default_value("/dev/null"),
     "PID file"
    );
  // clang-format on

  auto args = opts::variables_map{};
  opts::store(opts::parse_command_line(argc, argv, desc), args);
  opts::notify(args);

  if (args.count("help") || argc == 1) {
    std::cout << desc;
    return 1;
  }

  if (args.count("daemon")) {
    am::daemonize();
    am::setup_logger(am::replace_home(log));
  }
  else
    am::setup_logger(std::clog);

  auto ctx = asio::io_context{};
  auto ex  = ctx.get_executor();

  auto multiplexer = am::Multiplexer{ex, am::replace_home(fn)};
  multiplexer.start(std::move(dirs));

  auto pid_file = am::PidFile{am::replace_home(pid)};

  ctx.run();

  return 0;
}
