#ifndef HEADLESSRUNNER_H
#define HEADLESSRUNNER_H

namespace HeadlessRunner {

enum ExitCode {
    Ok = 0,
    InvalidArguments = 2,
    ScriptNotFound = 3,
    NotApproved = 4,
    Unsafe = 5,
    TargetUnavailable = 6,
    PlaybackFailed = 7,
    Busy = 8
};

int runScheduled(int scriptId);

} // namespace HeadlessRunner

#endif // HEADLESSRUNNER_H
