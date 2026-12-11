#include "misc.hpp"
#include <boost/log/core.hpp>
#include <boost/log/expressions.hpp>
#include <boost/log/support/date_time.hpp>
#include <boost/log/trivial.hpp>
#include <boost/log/utility/setup.hpp>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <range/v3/all.hpp>
#include <sys/stat.h>
#include <unistd.h>

namespace am {

using namespace std::literals;

namespace fs       = std::filesystem;
namespace log      = boost::log;
namespace expr     = log::expressions;
namespace keywords = log::keywords;

static auto mk_fmt()
{
  return expr::stream
         << "["
         << expr::format_date_time<boost::posix_time::ptime>("TimeStamp", "%Y-%m-%d %H:%M:%S")
         << " " << expr::attr<log::trivial::severity_level>("Severity") << "] " << expr::smessage;
}

static void init_logger(log::trivial::severity_level level = log::trivial::debug)
{
  log::add_common_attributes();
  log::core::get()->set_filter(log::trivial::severity >= level);
}

void setup_logger(std::ostream& stream)
{
  init_logger();
  log::add_console_log(stream, keywords::auto_flush = true, keywords::format = mk_fmt());
}

void setup_logger(std::string_view log_file)
{
  init_logger();
  log::add_file_log(
      log_file,
      keywords::auto_flush = true,
      keywords::open_mode  = std::ios_base::app,
      keywords::format     = mk_fmt()
  );
}

void daemonize()
{
  auto pid = ::fork();
  if (pid < 0) ::exit(EXIT_FAILURE);
  if (pid > 0) ::exit(EXIT_SUCCESS);
  if (::setsid() < 0) ::exit(EXIT_FAILURE);

  pid = ::fork();
  if (pid < 0) ::exit(EXIT_FAILURE);
  if (pid > 0) ::exit(EXIT_SUCCESS);

  std::cin.rdbuf(nullptr);
  std::cout.rdbuf(nullptr);
  std::cerr.rdbuf(nullptr);
  std::clog.rdbuf(nullptr);

  fs::current_path("/");
  ::umask(0);
}

void prepare_directory(std::string_view fn)
{
  auto path = fs::path{fn};
  if (fs::exists(path))
    throw std::system_error{
        std::make_error_code(std::errc::file_exists),
        std::format("{} exists", fn)
    };
  if (!fs::exists(path.parent_path())) fs::create_directories(path.parent_path());
}

std::string replace_home(std::string_view orig)
{
  assert(!ranges::empty(orig));
  if (orig[0] != '~') return std::format("{}", orig);
  static auto home = std::string_view{::getenv("HOME")};
  return std::format("{}{}", home, orig.substr(1));
}

PidFile::PidFile(std::string fn) : fn_{std::move(fn)}
{
  auto ofs = std::ofstream{fn_};
  ofs << static_cast<int>(::getpid());
}

PidFile::~PidFile()
{
  auto ec = std::error_code{};
  fs::remove(fn_, ec);
}

}  // namespace am
