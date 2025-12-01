#pragma once
#include <string>
#include <vector>

struct TestResult {
    int    index{0};
    bool   ok{false};
    std::string reason;      // "OK", "WA", "CE", "RE", "TLE"
    std::string input;
    std::string expected;
    std::string got;
    int    exit_code{0};
    long long time_ms{0};
    long long memory_kb{0};
    std::string stderr;
};

struct EvaluationSummary {
    bool compiled{false};
    bool ran_ok{false};
    bool passed_all{false};
    int  failed_test_index{-1};
    int  last_exit_code{0};
    std::string last_stdout;
    std::string last_stderr;
    std::vector<TestResult> tests;
};

// Petición al analizador
struct AnalyzeRequest {
    std::string problem_id;
    std::string problem_title;
    std::string problem_statement;

    std::string language;        // "cpp", etc.
    std::string source_code;     // código del estudiante

    EvaluationSummary eval;      // resumen que viene del motor de evaluación
};

// Respuesta del analizador / LLM coach
struct AnalyzeResponse {
    std::string status;
    std::string algorithm_type;
    std::string estimated_complexity;
    std::string complexity_explanation;  // <-- NUEVO
    std::string summary;
    std::vector<std::string> hints;
    std::vector<std::string> suggestions;
    std::vector<std::string> warnings;
};
