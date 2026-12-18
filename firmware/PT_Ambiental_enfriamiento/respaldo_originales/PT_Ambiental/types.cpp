#include "types.h"

const char *mod_name(ModState state) {
    switch (state) {
    case ModState::Ok:
        return "OK";
    case ModState::Warning:
        return "WARNING";
    case ModState::Error:
        return "ERROR";
    case ModState::Offline:
        return "OFFLINE";
    }
    return "ERROR";
}

const char *run_name(NodeRun state) {
    switch (state) {
    case NodeRun::Boot:
        return "BOOT";
    case NodeRun::SelfTest:
        return "SELFTEST";
    case NodeRun::Run:
        return "RUN";
    case NodeRun::FailSafe:
        return "FAIL_SAFE";
    }
    return "FAIL_SAFE";
}

const char *health_name(NodeHealth state) {
    switch (state) {
    case NodeHealth::Normal:
        return "NORMAL";
    case NodeHealth::Degradado:
        return "DEGRADADO";
    case NodeHealth::Critico:
        return "CRITICO";
    }
    return "CRITICO";
}
