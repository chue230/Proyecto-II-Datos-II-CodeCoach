#include "Executor.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <iostream>
#include <filesystem>
#include <cmath> // std::stod, std::stoll

using namespace std;
namespace fs = std::filesystem;

// ==== Helper para extraer tiempo y memoria desde stderr ====
static void parseMetricsFromStderr(const std::string& rawErr,
                                   long long& outTimeMs,
                                   long long& outMemKb,
                                   std::string& cleanedErr) {
    outTimeMs = 0;
    outMemKb  = 0;

    std::istringstream iss(rawErr);
    std::string line;
    std::ostringstream rest;

    while (std::getline(iss, line)) {
        if (line.rfind("CC_TIME_SEC=", 0) == 0) {
            try {
                double sec = std::stod(line.substr(std::string("CC_TIME_SEC=").size()));
                outTimeMs = static_cast<long long>(sec * 1000.0);
            } catch (...) {
                // ignorar parse error
            }
        } else if (line.rfind("CC_MEM_KB=", 0) == 0) {
            try {
                outMemKb = std::stoll(line.substr(std::string("CC_MEM_KB=").size()));
            } catch (...) {
                // ignorar parse error
            }
        } else {
            // líneas normales de stderr que queremos conservar
            rest << line << '\n';
        }
    }

    cleanedErr = rest.str();
}

// ==== Métodos de Executor ====

Executor::Executor(std::string image, int maxTimeMs,
                   std::string volumeName, std::string sharedDir)
    : image_(std::move(image)),
      maxTimeMs_(maxTimeMs),
      volumeName_(std::move(volumeName)),
      sharedDir_(std::move(sharedDir)) {}

string Executor::writeTempFile(const string& content, const string& suffix) {
    fs::create_directories(sharedDir_);
    fs::path p = fs::path(sharedDir_) / fs::path("codecoach_" + to_string(rand()) + suffix);
    ofstream f(p);
    f << content;
    f.close();
    return p.string();
}

static string readAll(const string& path) {
    ifstream f(path);
    stringstream ss; ss << f.rdbuf();
    return ss.str();
}

string Executor::trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    if (a==string::npos) return "";
    return s.substr(a, b-a+1);
}

string Executor::baseName(const string& path) {
    return fs::path(path).filename().string();
}

int Executor::runDocker(const string& srcPath, const string& inputPath,
                        string& outStdout, string& outStderr, int timeoutMs) {
    std::stringstream cmd;
    cmd << "docker run --rm "
        << "--network none "
        << "--cpus=0.5 --memory=256m --pids-limit=128 "
        << "--mount source=" << volumeName_ << ",type=volume,target=/work "
        << "--entrypoint /usr/local/bin/run_sandbox.sh "
        << image_ << " "
        << "\"/work/" << baseName(srcPath) << "\" "
        << "\"/work/" << baseName(inputPath) << "\" "
        << "\"" << timeoutMs << "\"";

    std::string full = "/bin/sh -c '" + cmd.str() + " 2>/tmp/err_capture'";
    FILE* pipe = popen(full.c_str(), "r");
    if (!pipe) { outStderr="popen failed"; return -1; }
    char buffer[4096];
    std::stringstream ss;
    while (fgets(buffer, sizeof(buffer), pipe)) ss << buffer;
    int rc = pclose(pipe);
    outStdout = ss.str();
    outStderr = readAll("/tmp/err_capture");
    if (WIFEXITED(rc)) return WEXITSTATUS(rc);
    return -1;
}

ExecutionResult Executor::validateAll(const string& solutionCode,
                                      const LinkedList<TestCase>& tests) {
    ExecutionResult R;
    string src = writeTempFile(solutionCode, ".cpp");

    int i = 0;  // índice para failed_index

    for (ListNode<TestCase>* node = tests.head; node != nullptr; node = node->next, ++i) {
        const TestCase& tc = node->value;

        string in = writeTempFile(tc.input, ".in");
        string out, err;
        int code = runDocker(src, in, out, err,
                             tc.time_limit_ms > 0 ? tc.time_limit_ms : maxTimeMs_);

        long long tMs = 0;
        long long memKb = 0;
        std::string cleanErr;
        parseMetricsFromStderr(err, tMs, memKb, cleanErr);
        err = cleanErr;

        R.last_stdout = out;
        R.last_stderr = err;
        R.last_exit_code = code;

        TestRun tr;
        tr.exit_code = code;
        tr.stderr = err;
        tr.input = tc.input;
        tr.time_ms = tMs;
        tr.memory_kb = memKb;

        if (code == 100) {          // compile error
            tr.reason = "CE";
            tr.ok = false;
            tr.got = trim(out);
            tr.expected = trim(tc.expected_output);
            R.tests.push_back(tr);

            R.compiled = false; R.ran_ok = false; R.passed_all = false;
            R.failed_index = i;
            return R;
        }
        if (code == 124) {          // timeout
            tr.reason = "TLE";
            tr.ok = false;
            tr.got = trim(out);
            tr.expected = trim(tc.expected_output);
            R.tests.push_back(tr);

            R.compiled = true; R.ran_ok = false; R.passed_all = false;
            R.failed_index = i;
            return R;
        }
        if (code != 0) {            // runtime error
            tr.reason = "RE";
            tr.ok = false;
            tr.got = trim(out);
            tr.expected = trim(tc.expected_output);
            R.tests.push_back(tr);

            R.compiled = true; R.ran_ok = false; R.passed_all = false;
            R.failed_index = i;
            return R;
        }

        // ejecutó bien: comparamos salida
        R.compiled = true; R.ran_ok = true;
        auto got = trim(out);
        auto exp = trim(tc.expected_output);

        tr.got = got;
        tr.expected = exp;
        if (got == exp) {
            tr.reason = "OK";
            tr.ok = true;
            R.tests.push_back(tr);
        } else {
            tr.reason = "WA";
            tr.ok = false;
            R.tests.push_back(tr);

            R.passed_all = false;
            R.failed_index = i;
            return R;
        }
    }

    R.passed_all = true;
    R.failed_index = -1;
    return R;
}
