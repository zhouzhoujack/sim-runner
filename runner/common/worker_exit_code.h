#pragma once

enum class WorkerExitCode
{
    Success         = 0,
    Failure         = 1,
    InvalidArgument = 2,
    LoadLibFailed   = 3,
    IpcInitFailed   = 4,
    ExecFailed      = 127
};
