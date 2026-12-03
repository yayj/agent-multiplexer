#ifndef AGENT_MULTIPLEXER_MULTIPLEXER_HPP
#define AGENT_MULTIPLEXER_MULTIPLEXER_HPP

#include <boost/asio.hpp>
#include <span>
#include <string>
#include <unordered_map>

namespace am {

namespace asio = boost::asio;

using Strand = asio::strand<asio::any_io_executor>;
using stream = asio::local::stream_protocol;

template <typename T> using Awaitable = asio::awaitable<T>;

class Multiplexer {
private:
  using Data = std::unordered_map<std::string, std::pair<std::string, std::string>>;

  Awaitable<void> collect(std::string_view dirs);
  Awaitable<void> accept();
  Awaitable<void> setup_signal(std::string_view dirs);

  Awaitable<void> refresh(std::string_view dirs);
  Awaitable<void> handle_list(stream::socket& s, std::span<char> msg);
  Awaitable<void> handle_sign(stream::socket& s, std::span<char> msg);
  Awaitable<void> handle_session(stream::socket s);

  void tear_down(std::exception_ptr eptr);

public:
  template <boost::asio::execution::executor Executor>
  Multiplexer(Executor ex, std::string fn)
    : fn_{std::move(fn)}, strand_{boost::asio::make_strand(ex)}
  {
  }

  void start(std::string dirs);

private:
  std::string fn_;
  Strand      strand_;
  Data        data_ = {};
};

}  // namespace am

#endif  // AGENT_MULTIPLEXER_MULTIPLEXER_HPP
