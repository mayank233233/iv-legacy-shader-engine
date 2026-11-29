#include "HarnessTypes.h"
#include <iostream>
#include <vector>

static void Usage() {
    std::cout << "HostFeasibility.exe [--probe] [--vm-test] [--sync-test] [--all] [--report-self-test] [--output <directory>] [--help]\n"
              << "Default: read-only process/OS/VA probe. --vm-test enables bounded VM tests; --sync-test enables bounded thread/atomic tests; --all runs both test suites. --report-self-test verifies staged report publication and rollback.\n";
}

int main(int argc, char** argv) {
    TrackedString output = ".";
    bool help = false;
    bool vmTest = false;
    bool syncTest = false;
    bool allTests = false;
    bool reportSelfTest = false;

    for (int i = 1; i < argc; ++i) {
        const TrackedString arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            help = true;
        } else if (arg == "--probe") {
            // Read-only probe is always collected.
        } else if (arg == "--vm-test") {
            vmTest = true;
        } else if (arg == "--sync-test") {
            syncTest = true;
        } else if (arg == "--all") {
            allTests = true;
        } else if (arg == "--report-self-test") {
            reportSelfTest = true;
        } else if (arg == "--output") {
            if (i + 1 >= argc || argv[i + 1][0] == '-') {
                std::cerr << "ERROR: --output requires a directory.\n";
                return 2;
            }
            output = argv[++i];
        } else {
            std::cerr << "ERROR: unknown or not-yet-implemented option: " << arg << "\n";
            Usage();
            return 2;
        }
    }

    if (help) {
        Usage();
        return 0;
    }

    if (reportSelfTest) {
        if (vmTest || syncTest || allTests || output != ".") {
            std::cerr << "ERROR: --report-self-test must run by itself.\n";
            return 2;
        }
        TrackedString reportError;
        if (!RunReportPublicationSelfTest(reportError)) {
            std::cerr << "FAIL: report-pair publication/rollback self-test: "
                      << reportError << "\n";
            return 1;
        }
        std::cout << "PASS: staged report-pair publication; rollback after injected second-file failure; replacement commit; directory-target rejection without partial replacement.\n";
        return 0;
    }

    if (allTests) {
        vmTest = true;
        syncTest = true;
    }

    RunMetadata run;
    LARGE_INTEGER qpcFrequency, qpcStart, qpcEnd;
    qpcFrequency.QuadPart = 0;
    qpcStart.QuadPart = 0;
    qpcEnd.QuadPart = 0;
    const bool qpcKnown = QueryPerformanceFrequency(&qpcFrequency) != FALSE &&
                          QueryPerformanceCounter(&qpcStart) != FALSE &&
                          qpcFrequency.QuadPart > 0;
    run.started_utc = UtcTimestamp();

    ProbeData data;
    TrackedVector<TestResult> results;
    bool ok = CollectProbe(data, results);

    if (vmTest) {
        if (!RunVirtualMemoryTests(results)) ok = false;
        if (!RunCppMetadataAccountingTest(results)) ok = false;
        if (!RunCppScalarNewTest(results)) ok = false;
        if (!RunVmApiErrorSelfTest(results)) ok = false;
    }
    if (syncTest) {
        const bool workersSafe = RunConcurrencyTests(results);
        if (!workersSafe) {
            ok = false;
        } else if (!RunAtomicTests(results)) {
            ok = false;
        }
    }
    for (size_t i = 0; i < results.size(); ++i) {
        if (results[i].status == TestStatus::Fail ||
            results[i].status == TestStatus::Aborted) {
            ok = false;
        }
    }

    run.ended_utc = UtcTimestamp();
    if (qpcKnown && QueryPerformanceCounter(&qpcEnd) != FALSE &&
        qpcEnd.QuadPart >= qpcStart.QuadPart) {
        const uint64_t ticks = static_cast<uint64_t>(qpcEnd.QuadPart - qpcStart.QuadPart);
        const uint64_t frequency = static_cast<uint64_t>(qpcFrequency.QuadPart);
        run.elapsed_ms = (ticks / frequency) * 1000ull +
                         ((ticks % frequency) * 1000ull) / frequency;
        run.timing_known = true;
    }

    run.cpp_heap.known = CaptureCppHeapSnapshot(run.cpp_heap);

    TrackedString error;
    if (!WriteReports(output, data, results, run, error)) {
        std::cerr << "ERROR: " << error << "\n";
        return 3;
    }

    std::cout << "Probe " << (ok ? "completed" : "completed with failures")
              << ". Reports: " << output << "\\HostFeasibilityReport.{json,txt}\n";
    return ok ? 0 : 1;
}
