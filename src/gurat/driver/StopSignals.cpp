// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/driver/StopSignals.h"

#include "llvm/ADT/STLExtras.h"

// NOLINTNEXTLINE(modernize-deprecated-headers): see StopSignals.h
#include <signal.h>

using namespace gurat;

namespace {

// A signal handler can only use variables of this type.
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): see above
volatile sig_atomic_t ReceivedSignal = 0;
volatile sig_atomic_t ForwardProcess = 0;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

// NOLINTNEXTLINE(misc-include-cleaner): <signal.h> gives siginfo_t
void holdBack(int Signal, siginfo_t *Info, void * /*Context*/) {
  ReceivedSignal = Signal;
  // The terminal sends its signals from the kernel, and the program gets them
  // too. A signal from a process has a code of 0 or less.
  if (ForwardProcess != 0 && Info->si_code <= 0)
    ::kill(ForwardProcess, Signal);
}

} // namespace

// The calls in this file can fail only for a wrong signal number or a process
// that does not exist now, so their results have no use.

StopSignals::StopSignals() {
  ReceivedSignal = 0;
  for (auto [Signal, OldAction] : llvm::zip_equal(Signals, OldActions)) {
    ::sigaction(Signal, nullptr, &OldAction);
    // For example, nohup ignores SIGHUP. Then gurat also ignores it.
    if (OldAction.sa_handler == SIG_IGN)
      continue;
    // A program that gurat starts does not get a handler, but it would get a
    // signal that gurat ignores.
    struct sigaction Action = {};
    Action.sa_sigaction = holdBack;
    Action.sa_flags = SA_SIGINFO | SA_RESTART;
    ::sigaction(Signal, &Action, nullptr);
  }
}

StopSignals::~StopSignals() {
  for (const auto &[Signal, OldAction] : llvm::zip_equal(Signals, OldActions))
    ::sigaction(Signal, &OldAction, nullptr);
  if (ReceivedSignal != 0)
    static_cast<void>(::raise(ReceivedSignal));
}

// NOLINTBEGIN(readability-convert-member-functions-to-static): the signal
// handler needs global variables, but only the owner of the object can use them

bool StopSignals::hasSignal() const { return ReceivedSignal != 0; }

void StopSignals::forget() { ReceivedSignal = 0; }

bool StopSignals::stopWith(int Signal) {
  ReceivedSignal = llvm::is_contained(Signals, Signal) ? Signal : 0;
  return ReceivedSignal != 0;
}

void StopSignals::startForwarding(pid_t Process) {
  ForwardProcess = Process;
  // The signal can come after the start of the program and before this call.
  if (ReceivedSignal != 0)
    ::kill(Process, ReceivedSignal);
}

void StopSignals::stopForwarding() { ForwardProcess = 0; }

void StopSignals::block() {
  // NOLINTNEXTLINE(misc-include-cleaner): <signal.h> gives sigset_t
  sigset_t Blocked;
  ::sigemptyset(&Blocked);
  for (int Signal : Signals)
    ::sigaddset(&Blocked, Signal);
  ::pthread_sigmask(SIG_BLOCK, &Blocked, &OldMask);
}

void StopSignals::blockIgnored() {
  // NOLINTNEXTLINE(misc-include-cleaner): <signal.h> gives sigset_t
  sigset_t Blocked;
  ::sigemptyset(&Blocked);
  for (const auto &[Signal, OldAction] : llvm::zip_equal(Signals, OldActions))
    if (OldAction.sa_handler == SIG_IGN)
      ::sigaddset(&Blocked, Signal);
  ::pthread_sigmask(SIG_BLOCK, &Blocked, &OldMask);
}

void StopSignals::unblock() {
  ::pthread_sigmask(SIG_SETMASK, &OldMask, /*oldmask=*/nullptr);
}

// NOLINTEND(readability-convert-member-functions-to-static)
