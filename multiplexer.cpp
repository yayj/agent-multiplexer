#include "multiplexer.hpp"
#include "misc.hpp"
#include <bit>
#include <boost/asio/experimental/parallel_group.hpp>
#include <filesystem>
#include <iostream>
#include <range/v3/all.hpp>
#include <sstream>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace am {

namespace fs    = std::filesystem;
namespace views = ranges::views;

using namespace std::literals;

using asio::experimental::make_parallel_group;
using asio::experimental::wait_for_all;
using asio::experimental::wait_for_one;

static bool belongs_to_me(fs::path const& path)
{
  using Stat = struct ::stat;
  auto fst   = Stat{};
  return ::stat(path.c_str(), &fst) == 0 && fst.st_uid == ::getuid();
}

static uint32_t parse_len(std::span<char> bytes)
{
  return std::byteswap(*reinterpret_cast<uint32_t const*>(ranges::data(bytes)));
}

template <std::integral Int, std::output_iterator<char> Iter> void write_int(Int num, Iter& it)
{
  ranges::copy(
      views::counted(reinterpret_cast<char const*>(&num), sizeof(Int)) | views::reverse,
      it
  );
  std::advance(it, sizeof(Int));
}

static Awaitable<std::string> read_message(stream::socket& s, uint32_t max = 1024)
{
  auto ret = std::string(max, 0);

  co_await asio::async_read(s, asio::buffer(ret, sizeof(uint32_t)), asio::use_awaitable);
  auto len = parse_len(ret);
  if (len > max - sizeof(uint32_t)) throw std::range_error{"Message is too long"};
  co_await asio::async_read(
      s,
      asio::buffer(std::span{ret}.subspan(sizeof(uint32_t)), len),
      asio::use_awaitable
  );
  ret.resize(sizeof(uint32_t) + len);
  co_return ret;
}

static Awaitable<std::vector<std::pair<std::string, std::string>>>
    request_ids(Socket s, Endpoint agent)
{
  co_await s.async_connect(agent, asio::use_awaitable);
  co_await asio::async_write(s, asio::buffer("\x00\x00\x00\x01\x0b"sv), asio::use_awaitable);

  auto rep = co_await read_message(s, 2048);

  if (rep[4] != 0x0c) throw std::invalid_argument{"Invalid response from agent"};

  auto ret  = std::vector<std::pair<std::string, std::string>>{};
  auto body = std::span{rep}.subspan(sizeof(uint32_t) * 2 + sizeof(char));
  for (auto i = parse_len(std::span{rep}.subspan(sizeof(uint32_t) + sizeof(char))); i > 0; --i) {
    auto identity = body.subspan(0, sizeof(uint32_t) + parse_len(body));
    body          = body.subspan(ranges::size(identity));
    auto comment  = body.subspan(0, sizeof(uint32_t) + parse_len(body));
    body          = body.subspan(ranges::size(comment));
    ret.emplace_back(
        std::string{ranges::begin(identity), ranges::end(identity)},
        std::string{ranges::begin(comment), ranges::end(comment)}
    );
  }

  std::clog << std::format("Found {} identities in agent {}\n", ranges::size(ret), agent.path());
  co_return ret;
}

Awaitable<void> Multiplexer::set_signal()
{
  sig_.add(SIGTERM);
  sig_.add(SIGINT);
  co_await sig_.async_wait(asio::use_awaitable);
}

void Multiplexer::tear_down(std::exception_ptr eptr)
{
  try {
    if (eptr) std::rethrow_exception(eptr);
  }
  catch (std::exception const& e) {
    std::clog << std::format("Unexpected exception: {}\n", e.what());
  }

  fs::remove(fn_);
}

Awaitable<void> Multiplexer::handle_list(Socket& s, std::span<char> msg)
{
  co_await asio::post(asio::bind_executor(strand_, asio::use_awaitable));

  auto oss = std::ostringstream{};
  oss << "\x00\x00\x00\x00"sv;
  oss << "\x00"sv;
  oss << "\x00\x00\x00\x00"sv;
  auto rep = ranges::fold_left(data_, std::move(oss), [](auto oss, auto&& item) {
               oss << item.first << item.second.first;
               return std::move(oss);
             }).str();
  auto it  = ranges::begin(rep);
  write_int<uint32_t>(ranges::size(rep) - sizeof(uint32_t), it);
  write_int<uint8_t>(0x0c, it);
  write_int<uint32_t>(ranges::size(data_), it);

  co_await asio::async_write(s, asio::buffer(rep), asio::use_awaitable);
}

Awaitable<void> Multiplexer::handle_sign(Socket& s, std::span<char> msg)
{
  co_await asio::post(asio::bind_executor(strand_, asio::use_awaitable));

  auto body = msg.subspan(sizeof(uint32_t) + 1);
  auto id   = body.subspan(0, sizeof(uint32_t) + parse_len(body));
  auto it   = data_.find(std::string{ranges::begin(id), ranges::end(id)});
  if (it == ranges::end(data_)) {
    co_await asio::async_write(s, asio::buffer("\x00\x00\x00\x01\x05"sv), asio::use_awaitable);
    co_return;
  }

  auto agent = Socket{s.get_executor()};
  co_await agent.async_connect(Endpoint{it->second.second}, asio::use_awaitable);
  co_await asio::async_write(agent, asio::buffer(msg), asio::use_awaitable);

  co_await asio::async_write(s, asio::buffer(co_await read_message(agent)), asio::use_awaitable);
}

Awaitable<void> Multiplexer::handle_session(Socket s)
{
  while (s.is_open()) {
    auto msg = co_await read_message(s);
    switch (msg[4]) {
    case 0x0b:
      co_await handle_list(s, msg);
      break;
    case 0x0d:
      co_await handle_sign(s, msg);
      break;
    default:
      std::clog << std::format("Unsupported code: {:02x}\n", msg[4]);
      co_await asio::async_write(s, asio::buffer("\x00\x00\x00\x01\x05"sv), asio::use_awaitable);
      break;
    }
  }
}

Awaitable<void> Multiplexer::collect(std::string dirs)
{
  auto ex    = strand_.get_inner_executor();
  auto paths = dirs | views::split(',') |
               views::filter([](auto&& piece) { return !ranges::empty(piece); }) |
               views::transform([](auto&& piece) {
                 auto fn = std::string_view{
                     std::addressof(*ranges::begin(piece)),
                     static_cast<size_t>(ranges::distance(piece))
                 };
                 return fs::path{replace_home(fn)};
               });

  while (true) {
    auto subs = paths | views::filter([](auto&& path) { return fs::is_directory(path); }) |
                views::transform([](auto&& path) {
                  return fs::recursive_directory_iterator{
                      path,
                      fs::directory_options::skip_permission_denied
                  };
                }) |
                views::join | views::transform([](auto&& entry) { return entry.path(); });
    auto agents =
        views::concat(subs, paths) |
        views::filter([](auto&& path) { return fs::is_socket(path) && belongs_to_me(path); }) |
        views::filter([this](auto&& path) { return !fs::equivalent(path, fn_); }) |
        views::transform([](auto&& path) { return path.string(); });
    auto tasks =
        make_parallel_group(ranges::to<std::vector>(agents | views::transform([=](auto&& name) {
                                                      return asio::co_spawn(
                                                          ex,
                                                          request_ids(Socket{ex}, name),
                                                          asio::deferred
                                                      );
                                                    })));

    timer_.expires_after(1s);
    auto [oo, io, eptrs, rs, ec] = co_await make_parallel_group(
                                       tasks.async_wait(wait_for_all(), asio::deferred),
                                       timer_.async_wait(asio::deferred)
    )
                                       .async_wait(wait_for_one(), asio::use_awaitable);

    auto data =
        views::zip(eptrs, rs | views::move, agents) |
        views::filter([](auto&& item) { return std::get<0>(item) == nullptr; }) |
        views::transform([](auto&& item) {
          return std::get<1>(item) | views::move |
                 views::transform([fn = std::get<2>(item)](auto&& k) {
                   auto [id, comment] = std::move(k);
                   return std::make_pair(std::move(id), std::make_pair(std::move(comment), fn));
                 });
        }) |
        views::join | ranges::to<Data>();

    co_await asio::post(asio::bind_executor(strand_, asio::use_awaitable));
    std::swap(data, data_);

    timer_.expires_after(10s);
    co_await timer_.async_wait(asio::use_awaitable);
  }
}

Awaitable<void> Multiplexer::accept()
{
  while (acceptor_.is_open()) {
    auto [ec, s] = co_await acceptor_.async_accept(asio::as_tuple);
    if (!ec)
      asio::co_spawn(strand_.get_inner_executor(), handle_session(std::move(s)), asio::detached);
  }
}

void Multiplexer::start(std::string dirs)
{
  auto ex = strand_.get_inner_executor();
  asio::co_spawn(
      ex,
      [this, ex, dirs = std::move(dirs)]() {
        return make_parallel_group(
                   asio::co_spawn(ex, collect(std::move(dirs)), asio::deferred),
                   asio::co_spawn(ex, accept(), asio::deferred),
                   asio::co_spawn(ex, set_signal(), asio::deferred)
        )
            .async_wait(wait_for_one(), asio::use_awaitable);
      },
      [this](auto eptr, auto&&...) { tear_down(eptr); }
  );
}

}  // namespace am
