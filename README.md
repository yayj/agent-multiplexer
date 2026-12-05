# agent-multiplexer: an SSH agent multiplexer for long-lived processes

agent-multiplexer is an
[ssh-agent(1)](https://man.freebsd.org/cgi/man.cgi?query=ssh-agent&sektion=1) broker.
It presents a stable, valid SSH agent socket as its frontend
and dispatches each [`SSH_AGENTC_SIGN_REQUEST`](https://www.rfc-editor.org/info/rfc9987/#section-5.6)
to whichever real agent in the backend can actually sign it.

It is designed for long-lived processes on a server, such as the
[Emacs daemon](https://www.gnu.org/software/emacs/manual/html_node/emacs/Emacs-Server.html),
[GNU Screen](https://www.gnu.org/software/screen/), or [tmux](https://github.com/tmux/tmux),
so that they keep working with other available agents
after the SSH connection that started them is closed or broken.

## Getting Started

### Dependencies

* C++23
* Boost.Asio
* Boost.Log
* Boost.Program_options
* Range-v3

### Installation

agent-multiplexer is a regular C++ project built with [CMake](https://cmake.org/):

```bash
cmake -B build -S . && cmake --build build && cmake --build build --target install/strip
```

If you use [Nix](https://nixos.org/):

```bash
nix profile add .
```

### Usage

Command-line options:

```bash
$ am -h
Available options:
  -h [ --help ]                         Produce help message
  -b [ --backend ] arg (=~/.ssh/agent,/tmp)
                                        Directories of back-end agents, 
                                        separated by commas
  -d [ --daemon ]                       Daemonize
  -f [ --frontend ] arg (=~/.ssh/agent.sock)
                                        Fixed socket to accept connections
  -l [ --log-file ] arg (=/dev/null)    Log file, enabled only if --daemon 
                                        option specified
  -p [ --pid-file ] arg (=/dev/null)    PID file, enabled only if --daemon 
                                        option specified
```

In most cases, you only need to start the daemon at boot. For example, with
[crontab(5)](https://man.freebsd.org/cgi/man.cgi?query=crontab&sektion=5):

```bash
(crontab -l && echo "@reboot am -d -f ~/.ssh/am.sock -b ~/.ssh/agent,/tmp") | crontab -
```

Then point `SSH_AUTH_SOCK` at the multiplexer socket in each login shell,
for example in `~/.bash_login`:

```bash
export SSH_AUTH_SOCK="${HOME}/.ssh/am.sock"
```

## Motivation

Most programmers and operators have run into the problem of
locating a usable forwarded agent and handing it to long-lived processes.
The usual workaround is a pair of scripts in `~/.bash_login` and `~/.bash_logout`:

```bash
$ cat ~/.bash_login
ln -sf "${SSH_AUTH_SOCK}" "${FIXED_SSH_AUTH_SOCK}"
export SSH_AUTH_SOCK="${FIXED_SSH_AUTH_SOCK}"
$
$ cat ~/.bash_logout
ln -sf "$(find_an_alive_agent)" "${FIXED_SSH_AUTH_SOCK}"
```

This works until an SSH connection dies abnormally. In that case `~/.bash_logout` never runs,
because [sshd(8)](https://man.freebsd.org/cgi/man.cgi?query=sshd&sektion=8)
has no way to run cleanup code for a dropped session,
and the fixed socket is left pointing at a dead agent.

I had resigned myself to this until I read [@jmmv](https://github.com/jmmv)'s
[blog post](https://jmmv.dev/2023/11/ssh-agent-forwarding-and-tmux-done.html) on the problem.
Proposing such a solution is not hard, but few of us are willing to go that far.
[ssh-agent-switcher](https://github.com/jmmv/ssh-agent-switcher)
handles most cases well, but I wanted finer-grained behavior: instead of simply
forwarding a connection to one agent, agent-multiplexer dispatches each incoming
`SSH_AGENTC_SIGN_REQUEST` to the backend agent that actually holds the requested key.

I also considered contributing this to ssh-agent-switcher,
but I'm not a good [Rust](https://rust-lang.org/) player to submit a PR.

## How it works

agent-multiplexer runs 3 concurrent tasks:

* **Identity collection**: every 10 seconds, it gathers identities from all backend agents.
* **Request handling**: it accepts incoming requests on the frontend socket. It answers
  [`SSH_AGENTC_REQUEST_IDENTITIES`](https://www.rfc-editor.org/info/rfc9987/#section-5.5)
  with all collected identities and dispatches
  [`SSH_AGENTC_SIGN_REQUEST`](https://www.rfc-editor.org/info/rfc9987/#section-5.6)
  to the correct backend agent.
* **Signal handling**: it handles
  [POSIX signals](https://en.wikipedia.org/wiki/Signal_(IPC)) cleanly.

If any of these tasks exits, whether normally or with an error, agent-multiplexer exits.

Requests other than `SSH_AGENTC_REQUEST_IDENTITIES` and `SSH_AGENTC_SIGN_REQUEST`
are deliberately not implemented; the multiplexer replies
[`SSH_AGENT_FAILURE`](https://www.rfc-editor.org/info/rfc9987/#section-5.1) to them.

## Acknowledgements

Many thanks to [ssh-agent-switcher](https://github.com/jmmv/ssh-agent-switcher),
which inspired this project.
