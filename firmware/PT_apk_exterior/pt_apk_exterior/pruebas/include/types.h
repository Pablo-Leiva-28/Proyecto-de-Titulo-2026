#pragma once

enum class ModState {
    Ok,
    Warning,
    Error,
    Offline,
};

enum class NodeRun {
    Boot,
    SelfTest,
    Run,
    FailSafe,
};

enum class NodeHealth {
    Normal,
    Degradado,
    Critico,
};

const char *mod_name(ModState state);
const char *run_name(NodeRun state);
const char *health_name(NodeHealth state);
