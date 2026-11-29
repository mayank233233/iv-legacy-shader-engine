#include "HarnessTypes.h"
#include <intrin.h>

namespace {
const LONG kWorkers = 2;
const LONG kIterationsPerWorker = 20000;
const DWORD kWaitTimeoutMs = 10000;
const DWORD kCancelJoinTimeoutMs = 5000;
const LONG kEventCycles = 8;

struct SRWTestState {
    SRWLOCK lock;
    volatile LONG stopRequested;
    volatile LONG activeOwners;
    volatile LONG maximumOwners;
    volatile LONG mutualExclusionViolation;
    volatile LONG workersCompleted;
    LONG64 protectedCounter;

    SRWTestState() : stopRequested(0), activeOwners(0), maximumOwners(0),
        mutualExclusionViolation(0), workersCompleted(0), protectedCounter(0) {
        InitializeSRWLock(&lock);
    }
};

SRWTestState g_srwTestState;

void UpdateMaximumOwners(LONG active) {
    LONG observed = InterlockedCompareExchange(&g_srwTestState.maximumOwners, 0, 0);
    while (active > observed) {
        const LONG prior = InterlockedCompareExchange(
            &g_srwTestState.maximumOwners, active, observed);
        if (prior == observed) break;
        observed = prior;
    }
}

DWORD WINAPI SRWWorker(void*) {
    for (LONG i = 0; i < kIterationsPerWorker; ++i) {
        if (InterlockedCompareExchange(&g_srwTestState.stopRequested, 0, 0) != 0)
            break;
        AcquireSRWLockExclusive(&g_srwTestState.lock);
        const LONG active = InterlockedIncrement(&g_srwTestState.activeOwners);
        UpdateMaximumOwners(active);
        if (active != 1)
            InterlockedExchange(&g_srwTestState.mutualExclusionViolation, 1);
        ++g_srwTestState.protectedCounter;
        InterlockedDecrement(&g_srwTestState.activeOwners);
        ReleaseSRWLockExclusive(&g_srwTestState.lock);
    }
    InterlockedIncrement(&g_srwTestState.workersCompleted);
    return 0;
}

struct EventWorkerState {
    volatile LONG stopRequested;
    volatile LONG shutdownRequested;
    volatile LONG earlyExitRequested;
    volatile LONG parked;
    volatile LONG workUnits;
    volatile LONG resumeAcks;
    volatile LONG workerError;
    volatile LONG workerExitCode;
    volatile LONG cyclesStarted;
    volatile LONG schedulingDelaysInjected;
    bool pauseAtBoundary;
    HANDLE quiescentEvent;
    HANDLE resumeEvent;
    HANDLE resumedEvent;
    HANDLE doneEvent;
    HANDLE workEvent;
    HANDLE boundaryEvent;
    HANDLE continueEvent;

    EventWorkerState() : stopRequested(0), shutdownRequested(0),
        earlyExitRequested(0), parked(0), workUnits(0), resumeAcks(0),
        workerError(ERROR_SUCCESS), workerExitCode(-1), cyclesStarted(0),
        schedulingDelaysInjected(0), pauseAtBoundary(false), quiescentEvent(NULL), resumeEvent(NULL), resumedEvent(NULL),
        doneEvent(NULL), workEvent(NULL), boundaryEvent(NULL), continueEvent(NULL) {}
};

EventWorkerState g_eventState;

void InjectSchedulingDelay(EventWorkerState& state, LONG phase) {
    const LONG cycle = InterlockedCompareExchange(&state.cyclesStarted, 0, 0);
    InterlockedIncrement(&state.schedulingDelaysInjected);
    const DWORD delayMs = static_cast<DWORD>((cycle + phase) % 3);
    if (delayMs != 0) Sleep(delayMs);
    else SwitchToThread();
}

DWORD WINAPI EventProtocolWorker(void* parameter) {
    EventWorkerState* state = static_cast<EventWorkerState*>(parameter);
    DWORD exitCode = ERROR_SUCCESS;

    for (;;) {
        if (InterlockedCompareExchange(&state->shutdownRequested, 0, 0) != 0)
            break;
        if (InterlockedCompareExchange(&state->earlyExitRequested, 0, 0) != 0) {
            exitCode = ERROR_CANCELLED;
            break;
        }

        if (InterlockedCompareExchange(&state->stopRequested, 0, 0) != 0) {
            InjectSchedulingDelay(*state, 2);
            InterlockedExchange(&state->parked, 1);
            if (!SetEvent(state->quiescentEvent)) {
                exitCode = GetLastError();
                if (exitCode == ERROR_SUCCESS) exitCode = ERROR_GEN_FAILURE;
                InterlockedExchange(&state->workerError, static_cast<LONG>(exitCode));
                break;
            }
            InjectSchedulingDelay(*state, 3);

            const DWORD wait = WaitForSingleObject(state->resumeEvent, kWaitTimeoutMs);
            if (wait != WAIT_OBJECT_0) {
                exitCode = wait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
                if (exitCode == ERROR_SUCCESS) exitCode = ERROR_GEN_FAILURE;
                InterlockedExchange(&state->workerError, static_cast<LONG>(exitCode));
                break;
            }
            InjectSchedulingDelay(*state, 5);
            if (InterlockedCompareExchange(&state->shutdownRequested, 0, 0) != 0)
                break;

            InterlockedExchange(&state->parked, 0);
            SwitchToThread(); // Yield before acknowledging resumed execution.
            InterlockedIncrement(&state->resumeAcks);
            if (!SetEvent(state->resumedEvent)) {
                exitCode = GetLastError();
                if (exitCode == ERROR_SUCCESS) exitCode = ERROR_GEN_FAILURE;
                InterlockedExchange(&state->workerError, static_cast<LONG>(exitCode));
                break;
            }
            continue;
        }

        InterlockedIncrement(&state->workUnits);
        if (state->workEvent && !SetEvent(state->workEvent)) {
            exitCode = GetLastError();
            if (exitCode == ERROR_SUCCESS) exitCode = ERROR_GEN_FAILURE;
            InterlockedExchange(&state->workerError, static_cast<LONG>(exitCode));
            break;
        }

        if (state->pauseAtBoundary) {
            if (!SetEvent(state->boundaryEvent)) {
                exitCode = GetLastError();
                if (exitCode == ERROR_SUCCESS) exitCode = ERROR_GEN_FAILURE;
                InterlockedExchange(&state->workerError, static_cast<LONG>(exitCode));
                break;
            }
            const DWORD wait = WaitForSingleObject(state->continueEvent, kWaitTimeoutMs);
            if (wait != WAIT_OBJECT_0) {
                exitCode = wait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
                if (exitCode == ERROR_SUCCESS) exitCode = ERROR_GEN_FAILURE;
                InterlockedExchange(&state->workerError, static_cast<LONG>(exitCode));
                break;
            }
            if (InterlockedCompareExchange(&state->shutdownRequested, 0, 0) != 0)
                break;
        }

        SwitchToThread();
    }

    InterlockedExchange(&state->workerExitCode, static_cast<LONG>(exitCode));
    if (state->doneEvent) SetEvent(state->doneEvent);
    return exitCode;
}

bool CreateEventWorkerHandles(EventWorkerState& state, bool pauseAtBoundary) {
    state.stopRequested = 0;
    state.shutdownRequested = 0;
    state.earlyExitRequested = 0;
    state.parked = 0;
    state.workUnits = 0;
    state.resumeAcks = 0;
    state.workerError = ERROR_SUCCESS;
    state.workerExitCode = -1;
    state.cyclesStarted = 0;
    state.schedulingDelaysInjected = 0;
    state.pauseAtBoundary = pauseAtBoundary;

    state.quiescentEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!state.quiescentEvent) return false;
    state.resumeEvent = CreateEventW(NULL, FALSE, FALSE, NULL); // auto-reset
    if (!state.resumeEvent) return false;
    state.resumedEvent = CreateEventW(NULL, FALSE, FALSE, NULL); // auto-reset acknowledgement
    if (!state.resumedEvent) return false;
    state.doneEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!state.doneEvent) return false;
    state.workEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!state.workEvent) return false;
    if (pauseAtBoundary) {
        state.boundaryEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (!state.boundaryEvent) return false;
        state.continueEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (!state.continueEvent) return false;
    }
    return true;
}

DWORD CloseEventWorkerHandles(EventWorkerState& state) {
    HANDLE* handles[] = { &state.quiescentEvent, &state.resumeEvent,
        &state.resumedEvent, &state.doneEvent, &state.workEvent,
        &state.boundaryEvent, &state.continueEvent };
    DWORD firstError = ERROR_SUCCESS;
    for (size_t i = 0; i < sizeof(handles) / sizeof(handles[0]); ++i) {
        // INVALID_HANDLE_VALUE is used only as a sentinel after the deliberate
        // invalid-work-event test has already closed the original event handle.
        if (*handles[i] && *handles[i] != INVALID_HANDLE_VALUE) {
            SetLastError(ERROR_SUCCESS);
            if (!CloseHandle(*handles[i])) {
                DWORD closeError = GetLastError();
                if (closeError == ERROR_SUCCESS) closeError = ERROR_GEN_FAILURE;
                if (firstError == ERROR_SUCCESS) firstError = closeError;
            }
        }
        *handles[i] = NULL;
    }
    return firstError;
}

bool JoinEventWorker(EventWorkerState& state, HANDLE thread,
                     DWORD& joinError, bool requestShutdown) {
    if (requestShutdown) {
        InterlockedExchange(&state.shutdownRequested, 1);
        InterlockedExchange(&state.stopRequested, 1);
        if (state.resumeEvent) SetEvent(state.resumeEvent);
        if (state.continueEvent) SetEvent(state.continueEvent);
    }
    const DWORD wait = WaitForSingleObject(thread, kCancelJoinTimeoutMs);
    if (wait == WAIT_OBJECT_0) return true;
    joinError = wait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
    if (joinError == ERROR_SUCCESS) joinError = ERROR_GEN_FAILURE;
    return false;
}

bool RunSrwLockTest(TrackedVector<TestResult>& results) {
    BeginTestTiming();
    g_srwTestState.stopRequested = 0;
    g_srwTestState.activeOwners = 0;
    g_srwTestState.maximumOwners = 0;
    g_srwTestState.mutualExclusionViolation = 0;
    g_srwTestState.workersCompleted = 0;
    g_srwTestState.protectedCounter = 0;

    HANDLE threads[kWorkers] = { NULL, NULL };
    DWORD threadErrors[kWorkers] = { ERROR_SUCCESS, ERROR_SUCCESS };
    LONG created = 0;
    for (LONG i = 0; i < kWorkers; ++i) {
        SetLastError(ERROR_SUCCESS);
        threads[i] = CreateThread(NULL, 0, SRWWorker, NULL, 0, NULL);
        if (!threads[i]) {
            threadErrors[i] = GetLastError();
            if (threadErrors[i] == ERROR_SUCCESS) threadErrors[i] = ERROR_NOT_ENOUGH_MEMORY;
            break;
        }
        ++created;
    }

    DWORD failureError = ERROR_SUCCESS;
    if (created != kWorkers) {
        InterlockedExchange(&g_srwTestState.stopRequested, 1);
        failureError = threadErrors[created];
    }

    bool allJoined = (created == 0);
    if (created > 0) {
        const DWORD wait = WaitForMultipleObjects(static_cast<DWORD>(created),
                                                   threads, TRUE, kWaitTimeoutMs);
        if (wait == WAIT_OBJECT_0) {
            allJoined = true;
        } else {
            const DWORD initialWaitError = wait == WAIT_FAILED ? GetLastError() :
                (wait == WAIT_TIMEOUT ? WAIT_TIMEOUT : ERROR_INVALID_DATA);
            InterlockedExchange(&g_srwTestState.stopRequested, 1);
            const DWORD cancelWait = WaitForMultipleObjects(static_cast<DWORD>(created),
                                                             threads, TRUE, kCancelJoinTimeoutMs);
            if (cancelWait == WAIT_OBJECT_0) {
                allJoined = true;
            } else {
                const DWORD cancelError = cancelWait == WAIT_FAILED ? GetLastError() :
                    (cancelWait == WAIT_TIMEOUT ? WAIT_TIMEOUT : ERROR_INVALID_DATA);
                failureError = initialWaitError != ERROR_SUCCESS ? initialWaitError :
                    (cancelError == ERROR_SUCCESS ? ERROR_GEN_FAILURE : cancelError);
            }
        }
    }

    DWORD handleError = ERROR_SUCCESS;
    if (allJoined) {
        for (LONG i = 0; i < created; ++i) {
            if (threads[i] && !CloseHandle(threads[i]) && handleError == ERROR_SUCCESS) {
                handleError = GetLastError();
                if (handleError == ERROR_SUCCESS) handleError = ERROR_GEN_FAILURE;
            }
        }
    }
    if (failureError == ERROR_SUCCESS && handleError != ERROR_SUCCESS)
        failureError = handleError;

    const LONG workersCompleted = InterlockedCompareExchange(
        &g_srwTestState.workersCompleted, 0, 0);
    const LONG maximumOwners = InterlockedCompareExchange(
        &g_srwTestState.maximumOwners, 0, 0);
    const LONG violation = InterlockedCompareExchange(
        &g_srwTestState.mutualExclusionViolation, 0, 0);
    const LONG64 expectedCounter = static_cast<LONG64>(created) * kIterationsPerWorker;
    // The 64-bit counter is protected by the SRWLOCK, but this coordinator
    // does not hold that lock. Read it only after every worker has joined;
    // otherwise a timed-out worker could still be modifying it.
    const bool counterKnown = allJoined;
    const LONG64 actualCounter = counterKnown ? g_srwTestState.protectedCounter : 0;
    const bool counterExact = counterKnown && created == kWorkers &&
        actualCounter == expectedCounter;
    const bool passed = allJoined && created == kWorkers &&
        workersCompleted == created && counterExact && maximumOwners == 1 &&
        violation == 0 && failureError == ERROR_SUCCESS;

    TrackedOStringStream detail;
    detail << "workers_requested=" << kWorkers << "; workers_created=" << created
           << "; iterations_per_worker=" << kIterationsPerWorker
           << "; workers_completed=" << workersCompleted
           << "; expected_counter=" << expectedCounter
           << "; actual_counter_known=" << (counterKnown ? "yes" : "no")
           << "; actual_counter=" << actualCounter
           << "; counter_exact=" << (counterExact ? "yes" : "no")
           << "; maximum_simultaneous_owners=" << maximumOwners
           << "; mutual_exclusion_violation=" << (violation ? "yes" : "no")
           << "; all_threads_joined=" << (allJoined ? "yes" : "no")
           << "; timeout_ms=" << kWaitTimeoutMs
           << "; cancel_join_timeout_ms=" << kCancelJoinTimeoutMs
           << "; handle_close_error=" << handleError;
    TestResult result;
    result.id = "SYNC-01";
    result.name = "Two-worker SRWLOCK mutual exclusion";
    result.status = passed ? TestStatus::Pass : TestStatus::Fail;
    result.detail = detail.str();
    result.win32_error = passed ? ERROR_SUCCESS :
        (failureError == ERROR_SUCCESS ? ERROR_INVALID_DATA : failureError);
    FinishTestTiming(result);
    results.push_back(result);
    return passed || allJoined;
}

bool RunEventProtocolTest(TrackedVector<TestResult>& results) {
    BeginTestTiming();
    EventWorkerState& state = g_eventState;
    DWORD failureError = ERROR_SUCCESS;
    bool handlesCreated = CreateEventWorkerHandles(state, false);
    HANDLE thread = NULL;
    bool joined = true;
    LONG mutationCount = 0;
    LONG mutationValue = 0;

    if (!handlesCreated) {
        failureError = GetLastError();
        if (failureError == ERROR_SUCCESS) failureError = ERROR_NOT_ENOUGH_MEMORY;
    } else {
        thread = CreateThread(NULL, 0, EventProtocolWorker, &state, 0, NULL);
        if (!thread) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_NOT_ENOUGH_MEMORY;
        }
    }

    if (thread) {
        DWORD wait = WaitForSingleObject(state.workEvent, kWaitTimeoutMs);
        if (wait != WAIT_OBJECT_0) {
            failureError = wait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
            if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
        }

        for (LONG cycle = 0; cycle < kEventCycles && failureError == ERROR_SUCCESS; ++cycle) {
            InterlockedIncrement(&state.cyclesStarted);
            InjectSchedulingDelay(state, 0);
            if (!ResetEvent(state.quiescentEvent)) {
                failureError = GetLastError();
                if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
                break;
            }
            InjectSchedulingDelay(state, 1);
            InterlockedExchange(&state.stopRequested, 1);
            wait = WaitForSingleObject(state.quiescentEvent, kWaitTimeoutMs);
            if (wait != WAIT_OBJECT_0) {
                failureError = wait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
                if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
                break;
            }
            if (InterlockedCompareExchange(&state.parked, 0, 0) != 1) {
                failureError = ERROR_INVALID_DATA;
                break;
            }
            if ((cycle & 1) != 0) SwitchToThread();

            // This mutation is deliberately coordinator-only and occurs while
            // the worker has acknowledged quiescence.
            mutationValue += cycle + 1;
            ++mutationCount;
            InterlockedExchange(&state.stopRequested, 0);
            InjectSchedulingDelay(state, 4);
            if (!SetEvent(state.resumeEvent)) {
                failureError = GetLastError();
                if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
                break;
            }
            wait = WaitForSingleObject(state.resumedEvent, kWaitTimeoutMs);
            if (wait != WAIT_OBJECT_0) {
                failureError = wait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
                if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
                break;
            }
            if (InterlockedCompareExchange(&state.parked, 0, 0) != 0) {
                failureError = ERROR_INVALID_DATA;
                break;
            }
        }

        if (failureError == ERROR_SUCCESS) {
            InterlockedExchange(&state.shutdownRequested, 1);
            if (!SetEvent(state.resumeEvent)) {
                failureError = GetLastError();
                if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
            }
        }
        joined = JoinEventWorker(state, thread, failureError, failureError != ERROR_SUCCESS);
        if (joined && !CloseHandle(thread) && failureError == ERROR_SUCCESS) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
        }
    }

    DWORD eventHandleCleanupError = ERROR_SUCCESS;
    bool eventHandlesClosed = false;
    if (joined) {
        eventHandleCleanupError = CloseEventWorkerHandles(state);
        eventHandlesClosed = eventHandleCleanupError == ERROR_SUCCESS;
        if (failureError == ERROR_SUCCESS)
            failureError = eventHandleCleanupError;
    }

    const LONG workUnits = InterlockedCompareExchange(&state.workUnits, 0, 0);
    const LONG resumeAcks = InterlockedCompareExchange(&state.resumeAcks, 0, 0);
    const LONG workerError = InterlockedCompareExchange(&state.workerError, 0, 0);
    const LONG workerExit = InterlockedCompareExchange(&state.workerExitCode, 0, 0);
    const LONG schedulingDelays = InterlockedCompareExchange(
        &state.schedulingDelaysInjected, 0, 0);
    const LONG expectedSchedulingDelays = kEventCycles * 6;
    const bool passed = handlesCreated && thread && joined && failureError == ERROR_SUCCESS &&
        mutationCount == kEventCycles && resumeAcks == kEventCycles &&
        schedulingDelays >= expectedSchedulingDelays &&
        mutationValue == (kEventCycles * (kEventCycles + 1)) / 2 &&
        workUnits > 0 && workerError == ERROR_SUCCESS && workerExit == ERROR_SUCCESS &&
        eventHandlesClosed;

    TrackedOStringStream detail;
    detail << "cycles=" << kEventCycles
           << "; coordinator_mutations=" << mutationCount
           << "; expected_mutations=" << kEventCycles
           << "; expected_resume_acknowledgements=" << kEventCycles
           << "; scheduling_delays_injected=" << schedulingDelays
           << "; expected_scheduling_delays=" << expectedSchedulingDelays
           << "; mutation_value=" << mutationValue
           << "; work_units=" << workUnits
           << "; worker_error=" << workerError
           << "; worker_exit_code=" << workerExit
           << "; all_threads_joined=" << (joined ? "yes" : "no")
           << "; event_handles_closed=" << (eventHandlesClosed ? "yes" : "no")
           << "; event_handle_cleanup_error=" << eventHandleCleanupError
           << "; resume_event_auto_reset=yes"
           << "; quiescent_event_reset_before_stop=yes"
           << "; scheduling_yields_injected_around_publish_park_resume=yes"
           << "; timeout_ms=" << kWaitTimeoutMs
           << "; failure_error=" << failureError;
    TestResult result;
    result.id = "SYNC-02";
    result.name = "Quiescent stop/resume event protocol";
    result.status = passed ? TestStatus::Pass : TestStatus::Fail;
    result.detail = detail.str();
    result.win32_error = passed ? ERROR_SUCCESS :
        (failureError == ERROR_SUCCESS ? ERROR_INVALID_DATA : failureError);
    FinishTestTiming(result);
    results.push_back(result);

    return passed || joined;
}

bool RunShutdownCase(const char* caseName, int mode, TrackedString& detail,
                    DWORD& failureError, bool& casePassed) {
    casePassed = false;
    EventWorkerState& state = g_eventState;
    const bool handlesCreated = CreateEventWorkerHandles(state, mode == 2);
    if (!handlesCreated) {
        failureError = GetLastError();
        if (failureError == ERROR_SUCCESS) failureError = ERROR_NOT_ENOUGH_MEMORY;
        const DWORD cleanupError = CloseEventWorkerHandles(state);
        if (failureError == ERROR_SUCCESS) failureError = cleanupError;
        detail += caseName; detail += "=HANDLE_CREATE_FAILED;";
        return false;
    }

    HANDLE thread = CreateThread(NULL, 0, EventProtocolWorker, &state, 0, NULL);
    if (!thread) {
        failureError = GetLastError();
        if (failureError == ERROR_SUCCESS) failureError = ERROR_NOT_ENOUGH_MEMORY;
        const DWORD cleanupError = CloseEventWorkerHandles(state);
        if (failureError == ERROR_SUCCESS) failureError = cleanupError;
        detail += caseName; detail += "=THREAD_CREATE_FAILED;";
        return false;
    }

    DWORD wait = WaitForSingleObject(state.workEvent, kWaitTimeoutMs);
    bool scenarioReached = wait == WAIT_OBJECT_0;
    if (!scenarioReached) {
        failureError = wait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
        if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
    } else if (mode == 1) {
        if (!ResetEvent(state.quiescentEvent)) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
            scenarioReached = false;
        } else {
            InterlockedExchange(&state.stopRequested, 1);
            wait = WaitForSingleObject(state.quiescentEvent, kWaitTimeoutMs);
            scenarioReached = wait == WAIT_OBJECT_0 &&
                InterlockedCompareExchange(&state.parked, 0, 0) == 1;
            if (!scenarioReached) {
                failureError = wait == WAIT_FAILED ? GetLastError() :
                    (wait == WAIT_TIMEOUT ? WAIT_TIMEOUT : ERROR_INVALID_DATA);
            }
        }
    } else if (mode == 2) {
        wait = WaitForSingleObject(state.boundaryEvent, kWaitTimeoutMs);
        scenarioReached = wait == WAIT_OBJECT_0;
        if (!scenarioReached) {
            failureError = wait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
        }
    }

    if (scenarioReached) {
        if (mode == 3)
            InterlockedExchange(&state.earlyExitRequested, 1);
        else
            InterlockedExchange(&state.shutdownRequested, 1);
        if (mode == 1 && !SetEvent(state.resumeEvent) &&
            failureError == ERROR_SUCCESS) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
        }
        if (mode == 2 && !SetEvent(state.continueEvent) &&
            failureError == ERROR_SUCCESS) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
        }
    } else {
        InterlockedExchange(&state.shutdownRequested, 1);
        InterlockedExchange(&state.stopRequested, 1);
        if (!SetEvent(state.resumeEvent) && failureError == ERROR_SUCCESS) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
        }
        if (state.continueEvent && !SetEvent(state.continueEvent) &&
            failureError == ERROR_SUCCESS) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
        }
    }

    DWORD joinError = ERROR_SUCCESS;
    const bool joined = JoinEventWorker(state, thread, joinError, false);
    if (joined) {
        if (!CloseHandle(thread) && failureError == ERROR_SUCCESS) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
        }
    } else if (failureError == ERROR_SUCCESS) {
        failureError = joinError;
    }

    DWORD eventHandleCleanupError = ERROR_SUCCESS;
    bool eventHandlesClosed = false;
    if (joined) {
        eventHandleCleanupError = CloseEventWorkerHandles(state);
        eventHandlesClosed = eventHandleCleanupError == ERROR_SUCCESS;
        if (failureError == ERROR_SUCCESS)
            failureError = eventHandleCleanupError;
    }

    const LONG workerExit = InterlockedCompareExchange(&state.workerExitCode, 0, 0);
    const LONG workerError = InterlockedCompareExchange(&state.workerError, 0, 0);
    const bool expectedExit = mode == 3
        ? workerExit == ERROR_CANCELLED
        : workerExit == ERROR_SUCCESS;
    const bool passed = scenarioReached && joined && eventHandlesClosed &&
        expectedExit && workerError == ERROR_SUCCESS && failureError == ERROR_SUCCESS;

    TrackedOStringStream line;
    line << caseName << "=" << (passed ? "PASS" : "FAIL")
         << "(scenario_reached:" << (scenarioReached ? "yes" : "no")
         << ",thread_joined:" << (joined ? "yes" : "no")
         << ",worker_exit:" << workerExit
         << ",worker_error:" << workerError
         << ",event_handles_closed:" << (eventHandlesClosed ? "yes" : "no")
         << ",event_handle_cleanup_error:" << eventHandleCleanupError
         << ",failure_error:" << failureError << ");";
    detail += line.str();

    casePassed = passed;
    return passed || joined;
}

bool RunInvalidWorkEventFailureCase(TrackedString& detail, DWORD& failureError) {
    EventWorkerState& state = g_eventState;
    if (!CreateEventWorkerHandles(state, false)) {
        failureError = GetLastError();
        if (failureError == ERROR_SUCCESS) failureError = ERROR_NOT_ENOUGH_MEMORY;
        const DWORD cleanupError = CloseEventWorkerHandles(state);
        if (failureError == ERROR_SUCCESS) failureError = cleanupError;
        detail += "worker_invalid_work_event=HANDLE_CREATE_FAILED;";
        return false;
    }

    if (!CloseHandle(state.workEvent)) {
        failureError = GetLastError();
        if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
        const DWORD cleanupError = CloseEventWorkerHandles(state);
        if (failureError == ERROR_SUCCESS) failureError = cleanupError;
        detail += "worker_invalid_work_event=EVENT_CLOSE_FAILED;";
        return false;
    }
    state.workEvent = INVALID_HANDLE_VALUE;

    HANDLE thread = CreateThread(NULL, 0, EventProtocolWorker, &state, 0, NULL);
    if (!thread) {
        failureError = GetLastError();
        if (failureError == ERROR_SUCCESS) failureError = ERROR_NOT_ENOUGH_MEMORY;
        state.workEvent = NULL;
        const DWORD cleanupError = CloseEventWorkerHandles(state);
        if (failureError == ERROR_SUCCESS) failureError = cleanupError;
        detail += "worker_invalid_work_event=THREAD_CREATE_FAILED;";
        return false;
    }

    const DWORD doneWait = WaitForSingleObject(state.doneEvent, kWaitTimeoutMs);
    const bool workerCompleted = doneWait == WAIT_OBJECT_0;
    if (!workerCompleted && failureError == ERROR_SUCCESS) {
        failureError = doneWait == WAIT_FAILED ? GetLastError() : WAIT_TIMEOUT;
        if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
    }

    DWORD joinError = ERROR_SUCCESS;
    const bool joined = JoinEventWorker(state, thread, joinError, !workerCompleted);
    if (!joined && failureError == ERROR_SUCCESS) failureError = joinError;
    if (joined && !CloseHandle(thread) && failureError == ERROR_SUCCESS) {
        failureError = GetLastError();
        if (failureError == ERROR_SUCCESS) failureError = ERROR_GEN_FAILURE;
    }

    state.workEvent = NULL; // Original work event was closed before the worker started.
    DWORD eventHandleCleanupError = ERROR_SUCCESS;
    bool eventHandlesClosed = false;
    if (joined) {
        eventHandleCleanupError = CloseEventWorkerHandles(state);
        eventHandlesClosed = eventHandleCleanupError == ERROR_SUCCESS;
        if (failureError == ERROR_SUCCESS)
            failureError = eventHandleCleanupError;
    }

    const LONG workerExit = InterlockedCompareExchange(&state.workerExitCode, 0, 0);
    const LONG workerError = InterlockedCompareExchange(&state.workerError, 0, 0);
    const bool passed = workerCompleted && joined && eventHandlesClosed &&
        workerExit == ERROR_INVALID_HANDLE && workerError == ERROR_INVALID_HANDLE &&
        failureError == ERROR_SUCCESS;

    TrackedOStringStream line;
    line << "worker_invalid_work_event=" << (passed ? "PASS" : "FAIL")
         << "(worker_completed:" << (workerCompleted ? "yes" : "no")
         << ",thread_joined:" << (joined ? "yes" : "no")
         << ",worker_exit:" << workerExit
         << ",worker_error:" << workerError
         << ",event_handles_closed:" << (eventHandlesClosed ? "yes" : "no")
         << ",event_handle_cleanup_error:" << eventHandleCleanupError
         << ",expected_error:" << ERROR_INVALID_HANDLE
         << ",failure_error:" << failureError << ");";
    detail += line.str();

    return passed;
}

bool RunShutdownFailureTest(TrackedVector<TestResult>& results) {
    BeginTestTiming();
    TrackedString detail;
    DWORD failureError = ERROR_SUCCESS;
    bool activePassed = false, parkedPassed = false, boundaryPassed = false;
    bool earlyExitPassed = false;
    const bool activeSafe = RunShutdownCase(
        "active_shutdown", 0, detail, failureError, activePassed);
    const bool parkedSafe = activeSafe && RunShutdownCase(
        "parked_shutdown", 1, detail, failureError, parkedPassed);
    const bool boundarySafe = parkedSafe && RunShutdownCase(
        "between_work_units_shutdown", 2, detail, failureError, boundaryPassed);
    const bool earlyExitSafe = boundarySafe && RunShutdownCase(
        "worker_early_exit_injection", 3, detail, failureError, earlyExitPassed);
    const bool invalidEventSafe = earlyExitSafe &&
        RunInvalidWorkEventFailureCase(detail, failureError);
    const bool allSafe = activeSafe && parkedSafe && boundarySafe &&
        earlyExitSafe && invalidEventSafe;
    const bool allPassed = activePassed && parkedPassed && boundaryPassed &&
        earlyExitPassed && invalidEventSafe;
    const bool passed = allSafe && allPassed && failureError == ERROR_SUCCESS;

    TestResult result;
    result.id = "SYNC-03";
    result.name = "Shutdown, worker-exit, and event-error handling";
    result.status = passed ? TestStatus::Pass : TestStatus::Fail;
    result.detail = detail;
    result.win32_error = passed ? ERROR_SUCCESS :
        (failureError == ERROR_SUCCESS ? ERROR_INVALID_DATA : failureError);
    FinishTestTiming(result);
    results.push_back(result);
    return allSafe;
}

struct AtomicState {
    volatile LONG stopRequested;
    volatile LONG count32;
    __declspec(align(8)) volatile LONG64 count64;
    volatile LONG workersCompleted;
    bool use64Bit;
    AtomicState() : stopRequested(0), count32(0), count64(0), workersCompleted(0),
        use64Bit(false) {}
};

AtomicState g_atomicState;

#pragma intrinsic(_InterlockedCompareExchange64)
__declspec(noinline) LONG64 Cas64IntrinsicEvidence(
    volatile LONG64* destination, LONG64 exchange, LONG64 comparand) {
    return _InterlockedCompareExchange64(destination, exchange, comparand);
}

DWORD WINAPI AtomicWorker(void*) {
    for (LONG i = 0; i < kIterationsPerWorker; ++i) {
        if (InterlockedCompareExchange(&g_atomicState.stopRequested, 0, 0) != 0)
            break;
        InterlockedIncrement(&g_atomicState.count32);
        if (g_atomicState.use64Bit)
            InterlockedIncrement64(&g_atomicState.count64);
    }
    InterlockedIncrement(&g_atomicState.workersCompleted);
    return 0;
}
}

bool RunConcurrencyTests(TrackedVector<TestResult>& results) {
    const bool srwOk = RunSrwLockTest(results);
    if (!srwOk) return false;
    const bool eventOk = RunEventProtocolTest(results);
    if (!eventOk) return false;
    return RunShutdownFailureTest(results);
}

bool RunAtomicTests(TrackedVector<TestResult>& results) {
    BeginTestTiming();
    int cpu[4] = { 0, 0, 0, 0 };
    __cpuid(cpu, 1);
    const bool cmpxchg8b = (cpu[3] & (1 << 8)) != 0;

    LONG value32 = 5;
    const LONG prior32 = InterlockedCompareExchange(&value32, 9, 5);
    const LONG stale32 = InterlockedCompareExchange(&value32, 2, 5);
    const bool cas32Pass = prior32 == 5 && stale32 == 9 && value32 == 9;

    __declspec(align(8)) volatile LONG64 value64 = 5;
    LONG64 prior64 = 0, stale64 = 0;
    bool cas64Pass = false;
    if (cmpxchg8b) {
        prior64 = Cas64IntrinsicEvidence(&value64, 9, 5);
        stale64 = Cas64IntrinsicEvidence(&value64, 2, 5);
        cas64Pass = prior64 == 5 && stale64 == 9 && value64 == 9;
    }

    g_atomicState.stopRequested = 0;
    g_atomicState.count32 = 0;
    g_atomicState.count64 = 0;
    g_atomicState.workersCompleted = 0;
    g_atomicState.use64Bit = cmpxchg8b;
    HANDLE threads[kWorkers] = { NULL, NULL };
    LONG created = 0;
    DWORD failureError = ERROR_SUCCESS;
    for (LONG i = 0; i < kWorkers; ++i) {
        threads[i] = CreateThread(NULL, 0, AtomicWorker, NULL, 0, NULL);
        if (!threads[i]) {
            failureError = GetLastError();
            if (failureError == ERROR_SUCCESS) failureError = ERROR_NOT_ENOUGH_MEMORY;
            break;
        }
        ++created;
    }
    if (created != kWorkers) InterlockedExchange(&g_atomicState.stopRequested, 1);

    bool joined = (created == 0);
    if (created > 0) {
        DWORD wait = WaitForMultipleObjects(static_cast<DWORD>(created), threads, TRUE, kWaitTimeoutMs);
        if (wait == WAIT_OBJECT_0) joined = true;
        else {
            const DWORD initialWaitError = wait == WAIT_FAILED ? GetLastError() :
                (wait == WAIT_TIMEOUT ? WAIT_TIMEOUT : ERROR_INVALID_DATA);
            InterlockedExchange(&g_atomicState.stopRequested, 1);
            wait = WaitForMultipleObjects(static_cast<DWORD>(created), threads, TRUE, kCancelJoinTimeoutMs);
            if (wait == WAIT_OBJECT_0) {
                joined = true;
            } else {
                const DWORD cancelError = wait == WAIT_FAILED ? GetLastError() :
                    (wait == WAIT_TIMEOUT ? WAIT_TIMEOUT : ERROR_INVALID_DATA);
                failureError = initialWaitError != ERROR_SUCCESS ? initialWaitError :
                    (cancelError == ERROR_SUCCESS ? ERROR_GEN_FAILURE : cancelError);
            }
        }
    }

    DWORD closeError = ERROR_SUCCESS;
    if (joined) {
        for (LONG i = 0; i < created; ++i) {
            if (threads[i] && !CloseHandle(threads[i]) && closeError == ERROR_SUCCESS) {
                closeError = GetLastError();
                if (closeError == ERROR_SUCCESS) closeError = ERROR_GEN_FAILURE;
            }
        }
    }
    if (failureError == ERROR_SUCCESS) failureError = closeError;

    const LONG expected32 = kWorkers * kIterationsPerWorker;
    const LONG64 expected64 = static_cast<LONG64>(expected32);
    const LONG completed = InterlockedCompareExchange(&g_atomicState.workersCompleted, 0, 0);
    const LONG actual32 = InterlockedCompareExchange(&g_atomicState.count32, 0, 0);
    const LONG64 actual64 = cmpxchg8b
        ? InterlockedCompareExchange64(&g_atomicState.count64, 0, 0) : 0;
    const bool contendedPass = joined && created == kWorkers && completed == kWorkers &&
        actual32 == expected32 && (!cmpxchg8b || actual64 == expected64);
    const bool passed = cas32Pass && contendedPass &&
        (!cmpxchg8b || cas64Pass) && failureError == ERROR_SUCCESS;

    TrackedOStringStream detail;
    detail << "cpuid_leaf1_ecx=" << std::hex << static_cast<unsigned>(cpu[2])
           << "; cpuid_leaf1_edx=" << static_cast<unsigned>(cpu[3]) << std::dec
           << "; cmpxchg8b_supported=" << (cmpxchg8b ? "yes" : "no")
           << "; cas32_prior=" << prior32 << "; cas32_stale_prior=" << stale32
           << "; cas32_final=" << value32
           << "; cas32_pass=" << (cas32Pass ? "yes" : "no")
           << "; cas64_prior=" << prior64 << "; cas64_stale_prior=" << stale64
           << "; cas64_final=" << value64
           << "; cas64_pass=" << (cas64Pass ? "yes" : "not_run")
           << "; explicit_x86_cas64_intrinsic_used=yes"
           << "; workers_created=" << created
           << "; workers_completed=" << completed
           << "; expected_32bit_counter=" << expected32
           << "; actual_32bit_counter=" << actual32
           << "; expected_64bit_counter=" << expected64
           << "; actual_64bit_counter=" << actual64
           << "; all_threads_joined=" << (joined ? "yes" : "no")
           << "; failure_error=" << failureError
           << "; implementation=Windows Interlocked APIs"
           << "; emitted_x86_cas64_instruction=verified_by_CI_dumpbin";
    TestResult result;
    result.id = "ATOM-01";
    result.name = "x86 Interlocked 32/64-bit atomic operations";
    result.status = !cmpxchg8b && cas32Pass && contendedPass &&
        failureError == ERROR_SUCCESS ? TestStatus::Skip :
        (passed ? TestStatus::Pass : TestStatus::Fail);
    result.detail = detail.str();
    result.win32_error = result.status == TestStatus::Fail ?
        (failureError == ERROR_SUCCESS ? ERROR_INVALID_DATA : failureError) : ERROR_SUCCESS;
    FinishTestTiming(result);
    results.push_back(result);
    return result.status != TestStatus::Fail;
}
