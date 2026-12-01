#include "misc.hpp"
#include "multiplexer.hpp"
#include <boost/asio.hpp>
#include <boost/program_options.hpp>
#include <filesystem>
#include <iostream>
#include <range/v3/all.hpp>
#include <string>
#include <string_view>

namespace asio = boost::asio;
namespace fs   = std::filesystem;
namespace opts = boost::program_options;

template <asio::execution::executor Executor>
asio::awaitable<void> tear_down(Executor ex, std::string_view fn)
{
  auto sig = asio::signal_set{ex};
  sig.add(SIGTERM);
  sig.add(SIGINT);
  co_await sig.async_wait(asio::use_awaitable);
  fs::remove(fn);
  exit(1);
}

static void prepare_directory(std::string_view fn)
{
  auto path = fs::path{fn};
  if (fs::exists(path))
    throw std::system_error{
        std::make_error_code(std::errc::file_exists),
        std::format("{} exists", fn)
    };
  if (!fs::exists(path.parent_path())) fs::create_directories(path.parent_path());
}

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
     opts::value<std::string>(&fn)->default_value("~/.ssh/agent.sock"),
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
     "PID file, enabled only if --daemon option specified"
    );
  // clang-format on

  auto args = opts::variables_map{};
  opts::store(opts::parse_command_line(argc, argv, desc), args);
  opts::notify(args);

  if (args.count("help")) {
    std::cout << desc;
    return 1;
  }

  if (ranges::empty(fn)) fn = "~/.ssh/agent.sock";
  fn = am::replace_home(fn);

  prepare_directory(fn);

  if (args.count("daemon")) am::daemonize(pid, log);

  auto ctx = asio::io_context{};
  auto ex  = ctx.get_executor();

  asio::co_spawn(ex, tear_down(ex, fn), asio::detached);
  auto multiplexer = am::Multiplexer{ex};

  multiplexer.start(fn, dirs);

  ctx.run();

  return 0;
}
