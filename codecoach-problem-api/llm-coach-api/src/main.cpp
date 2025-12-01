#include <crow.h>
#include <nlohmann/json.hpp>
#include "Models.h"
#include "Analyzer.h"
#include "LLMClient.h"
#include <cstdlib>

using json = nlohmann::json;

static std::string env(const char* k, const std::string& defv) {
    const char* v = std::getenv(k);
    return v ? std::string(v) : defv;
}

// Pequeño helper para respuestas JSON con CORS
static crow::response make_cors_json(int status, const std::string& body) {
    crow::response res(status);
    res.body = body;
    res.add_header("Content-Type", "application/json");
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("Access-Control-Allow-Headers", "Content-Type");
    res.add_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    return res;
}

// Helper para respuestas vacías / simples con CORS
static crow::response make_cors_text(int status, const std::string& body) {
    crow::response res(status);
    res.body = body;
    res.add_header("Content-Type", "text/plain; charset=utf-8");
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("Access-Control-Allow-Headers", "Content-Type");
    res.add_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    return res;
}

int main() {
    const std::string API_KEY = env("LLM_API_KEY", "");
    const std::string MODEL   = env("LLM_MODEL", "gemini-1.5-flash-latest");

    LLMClient llm(API_KEY, MODEL);
    Analyzer analyzer(llm);

    crow::SimpleApp app;

    // /health con CORS
    CROW_ROUTE(app, "/health").methods(crow::HTTPMethod::GET)([] {
        return make_cors_text(200, "ok");
    });

    // OPTIONS /analyze para preflight (por si acaso)
    CROW_ROUTE(app, "/analyze").methods(crow::HTTPMethod::OPTIONS)
    ([](const crow::request&) {
        // Sólo devolvemos los headers CORS
        crow::response res(200);
        res.add_header("Access-Control-Allow-Origin", "*");
        res.add_header("Access-Control-Allow-Headers", "Content-Type");
        res.add_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        return res;
    });

    // POST /analyze
    CROW_ROUTE(app, "/analyze").methods(crow::HTTPMethod::POST)
    ([&analyzer](const crow::request& req){
        try {
            json body = json::parse(req.body, nullptr, false);
            if (body.is_discarded()) {
                return make_cors_json(400, R"({"error":"invalid_json"})");
            }

            AnalyzeRequest ar;

            if (body.contains("problem")) {
                auto p = body["problem"];
                ar.problem_id        = p.value("id", "");
                ar.problem_title     = p.value("title", "");
                ar.problem_statement = p.value("statement", "");
            }

            if (body.contains("submission")) {
                auto s = body["submission"];
                ar.language    = s.value("language", "cpp");
                ar.source_code = s.value("source_code", "");
            }

            if (body.contains("evaluation")) {
                auto ev = body["evaluation"];
                ar.eval.compiled          = ev.value("compiled", false);
                ar.eval.ran_ok            = ev.value("ran_ok", false);
                ar.eval.passed_all        = ev.value("passed_all", false);
                ar.eval.failed_test_index = ev.value("failed_test_index", -1);
                ar.eval.last_exit_code    = ev.value("last_exit_code", 0);
                ar.eval.last_stdout       = ev.value("last_stdout", "");
                ar.eval.last_stderr       = ev.value("last_stderr", "");

                if (ev.contains("tests")) {
                    for (auto& t : ev["tests"]) {
                        TestResult tr;
                        tr.index      = t.value("index", 0);
                        tr.ok         = t.value("ok", false);
                        tr.reason     = t.value("reason", "");
                        tr.input      = t.value("input", "");
                        tr.expected   = t.value("expected", "");
                        tr.got        = t.value("got", "");
                        tr.exit_code  = t.value("exit_code", 0);
                        tr.time_ms    = t.value("time_ms", 0LL);
                        tr.memory_kb  = t.value("memory_kb", 0LL);
                        tr.stderr     = t.value("stderr", "");
                        ar.eval.tests.push_back(std::move(tr));
                    }
                }
            }

            auto r = analyzer.analyze(ar);

            json j;
            j["status"]                 = r.status;
            j["estimated_complexity"]   = r.estimated_complexity;
            j["complexity_explanation"] = r.complexity_explanation;
            j["algorithm_type"]         = r.algorithm_type;
            j["summary"]                = r.summary;
            j["hints"]                  = r.hints;
            j["suggestions"]            = r.suggestions;
            j["warnings"]               = r.warnings;

            return make_cors_json(200, j.dump());
        }
        catch (const std::exception& e) {
            json err = {{"error", e.what()}};
            return make_cors_json(500, err.dump());
        }
    });

    app.port(8100).multithreaded().run();
    return 0;
}
