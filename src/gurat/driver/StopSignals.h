// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DRIVER_STOPSIGNALS_H
#define GURAT_DRIVER_STOPSIGNALS_H

#include <array>
// POSIX gives sigaction only in this header, not in <csignal>.
// NOLINTNEXTLINE(modernize-deprecated-headers): see above
#include <signal.h>
#include <sys/types.h>

namespace gurat {

/// Holds back the signals that stop a program, for example from Ctrl-C, while
/// gurat has temporary files. The destructor stops gurat with the signal, so
/// make this object before the temporary files. Only one object can exist at a
/// time.
class StopSignals {
public:
  StopSignals();
  ~StopSignals();
  StopSignals(const StopSignals &) = delete;
  StopSignals(StopSignals &&) = delete;
  StopSignals &operator=(const StopSignals &) = delete;
  StopSignals &operator=(StopSignals &&) = delete;

  /// The signal that gurat holds back, or 0.
  [[nodiscard]] int received() const;

  /// Forget the signal, because the program did not stop from it.
  void forget();

  /// From now on, also send the signals to this process. A terminal sends a
  /// signal to gurat and to the program, but an other process can send it only
  /// to gurat.
  void startForwarding(pid_t Process);
  void stopForwarding();

private:
  static constexpr std::array<int, 4> Signals = {SIGHUP, SIGINT, SIGQUIT,
                                                 SIGTERM};
  // The settings before this object, in the order of Signals.
  std::array<struct sigaction, Signals.size()> OldActions = {};
};

} // namespace gurat

#endif // GURAT_DRIVER_STOPSIGNALS_H
