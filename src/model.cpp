#include "model.h"

const char* stateName(ProcState s) {
    switch (s) {
    case ProcState::New: return "NEW";
    case ProcState::Ready: return "READY";
    case ProcState::Running: return "RUNNING";
    case ProcState::Blocked: return "BLOCKED";
    case ProcState::Finished: return "FINISHED";
    }
    return "UNKNOWN";
}

const char* eventName(EventKind k) {
    switch (k) {
    case EventKind::Arrive: return "ARRIVE";
    case EventKind::Schedule: return "SCHEDULE";
    case EventKind::Complete: return "COMPLETE";
    case EventKind::Block: return "BLOCK";
    case EventKind::Wakeup: return "WAKEUP";
    case EventKind::Slice: return "SLICE";
    case EventKind::Idle: return "IDLE";
    }
    return "UNKNOWN";
}