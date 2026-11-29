#include "HarnessTypes.h"
#include <sstream>

namespace {
const LONG kWorkers = 2;
const LONG kIterationsPerWorker = 20000;
const DWORD kWaitTimeoutMs = 10000;
const DWORD kCancelJoinTimeoutMs = 5000;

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
}

bool RunConcurrencyTests(TrackedVector<TestResult>& results) {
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
            break;
        }
        ++created;
    }

    DWORD failureError = ERROR_SUCCESS;
    if (created != kWorkers) {
        InterlockedExchange(&g_srwTestState.stopRequested, 1);
        failureError = threadErrors[created] == ERROR_SUCCESS
            ? ERROR_NOT_ENOUGH_MEMORY : threadErrors[created];
    }

    bool allJoined = (created == 0);
    if (created > 0) {
        const DWORD wait = WaitForMultipleObjects(static_cast<DWORD>(created),
                                                   threads, TRUE, kWaitTimeoutMs);
        if (wait == WAIT_OBJECT_0) {
            allJoined = true;
        } else if (wait == WAIT_TIMEOUT) {
            InterlockedExchange(&g_srwTestState.stopRequested, 1);
            const DWORD cancelWait = WaitForMultipleObjects(static_cast<DWORD>(created),
                                                             threads, TRUE, kCancelJoinTimeoutMs);
            if (cancelWait == WAIT_OBJECT_0) {
                allJoined = true;
            } else {
                failureError = WAIT_TIMEOUT;
                allJoined = false;
            }
        } else {
            failureError = wait == WAIT_FAILED ? GetLastError() : ERROR_INVALID_DATA;
            allJoined = false;
        }
    }

    DWORD handleError = ERROR_SUCCESS;
    for (LONG i = 0; i < created; ++i) {
        if (threads[i] && !CloseHandle(threads[i]) && handleError == ERROR_SUCCESS)
            handleError = GetLastError();
    }
    if (failureError == ERROR_SUCCESS && handleError != ERROR_SUCCESS)
        failureError = handleError;

    const LONG expectedWorkersCompleted = allJoined ? created : 0;
    const LONG workersCompleted = InterlockedCompareExchange(
        &g_srwTestState.workersCompleted, 0, 0);
    const LONG maximumOwners = InterlockedCompareExchange(
        &g_srwTestState.maximumOwners, 0, 0);
    const LONG violation = InterlockedCompareExchange(
        &g_srwTestState.mutualExclusionViolation, 0, 0);
    const LONG64 expectedCounter = static_cast<LONG64>(created) * kIterationsPerWorker;
    const bool counterExact = allJoined && created == kWorkers &&
        g_srwTestState.protectedCounter == expectedCounter;
    const bool passed = allJoined && created == kWorkers &&
        workersCompleted == expectedWorkersCompleted &&
        counterExact && maximumOwners == 1 && violation == 0 &&
        failureError == ERROR_SUCCESS;

    TrackedOStringStream detail;
    detail << "workers_requested=" << kWorkers
           << "; workers_created=" << created
           << "; iterations_per_worker=" << kIterationsPerWorker
           << "; workers_completed=" << workersCompleted
           << "; expected_counter=" << expectedCounter
           << "; actual_counter=" << g_srwTestState.protectedCounter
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
    return passed;
}
