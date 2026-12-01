#ifndef AGENT_MULTIPLEXER_MULTIPLEXER_HPP
#define AGENT_MULTIPLEXER_MULTIPLEXER_HPP

#include <boost/asio.hpp>
#include <span>
#include <string>
#include <unordered_map>

namespace am {

namespace asio = boost::asio;

using Strand   = asio::strand<asio::any_io_executor>;
using stream   = asio::local::stream_protocol;
using Acceptor = stream::acceptor;
using Socket   = stream::socket;
using Endpoint = stream::endpoint;
using Timer    = asio::system_timer;

template <typename T> using Awaitable = asio::awaitable<T>;

class Multiplexer {
private:
  using Data = std::unordered_map<std::string, std::pair<std::string, std::string>>;

  Awaitable<void> collect(std::string dirs);
  Awaitable<void> accept(std::string fn);

  Awaitable<void> handle_list(stream::socket& s, std::span<char> msg);
  Awaitable<void> handle_sign(stream::socket& s, std::span<char> msg);
  Awaitable<void> handle_session(stream::socket s);

public:
  template <boost::asio::execution::executor Executor>
  Multiplexer(Executor ex) : strand_{boost::asio::make_strand(ex)}, acceptor_{ex}, timer_{ex}
  {
  }

  void start(std::string const& fn, std::string const& dirs);

private:
  Strand   strand_;
  Acceptor acceptor_;
  Timer    timer_;
  Data     data_ = {};
};

}  // namespace am

#endif  // AGENT_MULTIPLEXER_MULTIPLEXER_HPP
