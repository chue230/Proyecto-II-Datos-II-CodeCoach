#pragma once
#include "Models.h"
#include "SimpleList.h"   // <- NUEVO
#include <string>

struct TestRun {
    bool ok{false};
    std::string reason;     // "OK", "WA", "CE", "RE", "TLE"
    std::string got;
    std::string expected;
    std::string input;
    int exit_code{0};
    std::string stderr;

    long long time_ms{0};
    long long memory_kb{0};
};

struct ExecutionResult {
    bool compiled{false};
    bool ran_ok{false};
    bool passed_all{false};
    std::string last_stdout;
    std::string last_stderr;
    int last_exit_code{0};

    LinkedList<TestRun> tests;   // <- ANTES: std::vector<TestRun>
    int failed_index{-1};        // 0-based, o -1 si pasó todo
};

class Executor {
public:
    Executor(std::string image, int maxTimeMs,
             std::string volumeName = "codecoach-scratch",
             std::string sharedDir = "/scratch");

    ExecutionResult validateAll(const std::string& solutionCode,
                                const LinkedList<TestCase>& tests);  // <- ANTES: std::vector

private:
    std::string image_;
    int maxTimeMs_;
    std::string volumeName_;
    std::string sharedDir_;

    std::string writeTempFile(const std::string& content, const std::string& suffix);
    std::string trim(const std::string& s);
    std::string baseName(const std::string& path);

    int runDocker(const std::string& srcPath, const std::string& inputPath,
                  std::string& outStdout, std::string& outStderr, int timeoutMs);
};
