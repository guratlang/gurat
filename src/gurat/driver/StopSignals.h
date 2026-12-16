// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DRIVER_STOPSIGNALS_H
#define GURAT_DRIVER_STOPSIGNALS_H

#include <array>
// POSIX gives sigaction only in this header, not in <csignal>.
// NOLINTNEXTLINE(modernize-deprecated-headers): see above
#include <signal.h>
#include <sys/types.h>

namespace gurat {

/// Holds back the signals that stop a program, for example from Ctrl-C or from
/// a closed pipe, while gurat has temporary files. The destructor stops gurat
/// with the signal, so make this object before the temporary files. Only one
/// object can exist at a time.
class StopSignals {
public:
  StopSignals();
  ~StopSignals();
  StopSignals(const StopSignals &) = delete;
  StopSignals(StopSignals &&) = delete;
  StopSignals &operator=(const StopSignals &) = delete;
  StopSignals &operator=(StopSignals &&) = delete;

  /// True when gurat holds a signal back.
  [[nodiscard]] bool hasSignal() const;

  /// Forget the signal, because the program did not stop from it.
  void forget();

  /// Make the destructor stop gurat with the signal that stopped the program.
  /// Give false for a signal that this object does not hold back, for example
  /// SIGSEGV. Then gurat does not stop with a signal.
  bool stopWith(int Signal);

  /// From now on, also send the signals to this process. A terminal sends a
  /// signal to gurat and to the program, but an other process can send it only
  /// to gurat.
  void startForwarding(pid_t Process);
  void stopForwarding();

  /// Between these two calls, a signal waits and no signal handler runs. A
  /// library that has its own signal handlers needs this.
  void block();
  void unblock();

  /// Block only the signals that gurat ignores, until unblock(). A program that
  /// starts between the two calls does not get them, also when it has its own
  /// signal handlers.
  void blockIgnored();

private:
  static constexpr std::array<int, 5> Signals = {
      SIGHUP, SIGINT, SIGPIPE, SIGQUIT, SIGTERM,
  };
  // The settings before this object, in the order of Signals.
  std::array<struct sigaction, Signals.size()> OldActions = {};
  // The signals that were blocked before block() or blockIgnored().
  sigset_t OldMask = {};
};

} // namespace gurat

#endif // GURAT_DRIVER_STOPSIGNALS_H
