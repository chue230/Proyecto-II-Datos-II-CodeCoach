#include <crow.h>
#include <nlohmann/json.hpp>
#include "ProblemRepository.h"
#include "Executor.h"
#include "SimpleList.h"   // para LinkedList y ListNode
#include <cstdlib>
#include <iostream>

using json = nlohmann::json;

static std::string env(const char* k, const std::string& defv) {
    const char* v = std::getenv(k);
    return v ? std::string(v) : defv;
}

// ==== Helper para CORS ====
static crow::response with_cors(crow::response&& res) {
    res.set_header("Access-Control-Allow-Origin", "*");              // o "http://localhost:5500"
    res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
    return std::move(res);
}

int main() {
    const std::string MONGO_URI = env("MONGO_URI", "mongodb://mongo:27017");
    const std::string DB_NAME   = env("DB_NAME", "codecoach_pm");
    const std::string DOCKER_IMG= env("DOCKER_IMAGE_SANDBOX", "codecoach-sandbox:latest");
    const int MAX_TIME_MS       = std::stoi(env("MAX_TIME_MS", "2000"));

    const std::string VOL_NAME  = env("SHARED_VOLUME_NAME", "codecoach-scratch");
    const std::string SHARED_DIR= env("SHARED_DIR_PATH", "/scratch");

    ProblemRepository repo(MONGO_URI, DB_NAME);
    Executor executor(DOCKER_IMG, MAX_TIME_MS, VOL_NAME, SHARED_DIR);

    crow::SimpleApp app;

    // ========== HEALTH ==========
    CROW_ROUTE(app, "/health").methods(crow::HTTPMethod::GET)([] {
        return with_cors(crow::response(200, "ok"));
    });

    // ========== POST /problems ==========
    // Crea problema sólo si compila y pasa todas las pruebas
    CROW_ROUTE(app, "/problems").methods(crow::HTTPMethod::POST)
    ([&repo, &executor](const crow::request& req){
        try {
            // Parse seguro: NO lanza excepciones (allow_exceptions = false)
            json body = json::parse(req.body, nullptr, false /*no exceptions*/);
            if (body.is_discarded()) {
                json err = {{"error", "invalid_json"}};
                return with_cors(crow::response(400, err.dump()));
            }

            Problem p;
            p.title         = body.at("title").get<std::string>();
            p.statement     = body.at("statement").get<std::string>();
            p.category      = body.at("category").get<std::string>();
            p.solution_code = body.at("solution_code").get<std::string>();

            // tests viene del JSON (ahí sí se puede usar range-based for)
            for (auto& t : body.at("tests")) {
                TestCase tc;
                tc.input           = t.at("input").get<std::string>();
                tc.expected_output = t.at("expected_output").get<std::string>();
                tc.time_limit_ms   = t.value("time_limit_ms", 2000);
                p.tests.push_back(tc);   // LinkedList<TestCase>
            }

            // Validar en sandbox
            auto res = executor.validateAll(p.solution_code, p.tests);

            if (!res.compiled) {
                json j = {
                    {"status","compile_error"},
                    {"failed_test_index", res.failed_index},
                    {"last_stdout", res.last_stdout},
                    {"last_stderr", res.last_stderr},
                    {"last_exit_code", res.last_exit_code},
                    {"tests", json::array()}
                };

                int idx = 0;
                for (ListNode<TestRun>* node = res.tests.head;
                     node != nullptr;
                     node = node->next, ++idx)
                {
                    const TestRun& t = node->value;
                    json one = {
                        {"ok", t.ok},
                        {"reason", t.reason},            // "CE"
                        {"case_index", idx},
                        {"input", t.input},
                        {"expected", t.expected},
                        {"got", t.got},
                        {"exit_code", t.exit_code},
                        {"stderr", t.stderr},
                        {"time_ms", t.time_ms},
                        {"memory_kb", t.memory_kb}
                    };
                    j["tests"].push_back(one);
                }
                return with_cors(crow::response(400, j.dump()));
            }

            if (!res.passed_all) {
                json j = {
                    {"status","failed_tests"},
                    {"failed_test_index", res.failed_index}, // 0-based
                    {"last_stdout",res.last_stdout},
                    {"last_stderr",res.last_stderr},
                    {"last_exit_code",res.last_exit_code},
                    {"tests", json::array()}
                };

                int idx = 0;
                for (ListNode<TestRun>* node = res.tests.head;
                     node != nullptr;
                     node = node->next, ++idx)
                {
                    const TestRun& t = node->value;
                    json one = {
                        {"ok", t.ok},
                        {"reason", t.reason},            // "OK","WA","RE","TLE"
                        {"case_index", idx},
                        {"input", t.input},
                        {"expected", t.expected},
                        {"got", t.got},
                        {"exit_code", t.exit_code},
                        {"stderr", t.stderr},
                        {"time_ms", t.time_ms},
                        {"memory_kb", t.memory_kb}
                    };
                    j["tests"].push_back(one);
                }
                return with_cors(crow::response(400, j.dump()));
            }

            // Guardar en MongoDB
            auto id = repo.insertIfNotExists(p);
            json ok = {{"status","stored"}, {"id",id}};
            return with_cors(crow::response(201, ok.dump()));

        } catch (const std::exception& e) {
            // Cualquier excepción aquí devuelve 400 con el mensaje
            json err = {{"error", e.what()}};
            return with_cors(crow::response(400, err.dump()));
        }
    });

    // ========== GET /problems?category=... ==========
    CROW_ROUTE(app, "/problems").methods(crow::HTTPMethod::GET)
    ([&repo](const crow::request& req){
        auto cat = req.url_params.get("category");
        if (!cat) return with_cors(crow::response(400, R"({"error":"category is required"})"));

        auto list = repo.listByCategory(cat);
        json arr = json::array();

        for (ListNode<Problem>* node = list.head;
             node != nullptr;
             node = node->next)
        {
            const Problem& p = node->value;
            arr.push_back(json{
                {"id", p.id},
                {"title", p.title},
                {"category", p.category}
            });
        }

        return with_cors(crow::response(200, arr.dump()));
    });

    // ========== GET /problems/:id ==========
    CROW_ROUTE(app, "/problems/<string>").methods(crow::HTTPMethod::GET)
    ([&repo](const std::string& id){
        auto p = repo.getById(id);
        if (!p) return with_cors(crow::response(404, R"({"error":"not_found"})"));

        json j{
            {"id", p->id},
            {"title", p->title},
            {"statement", p->statement},
            {"category", p->category},
            {"tests", json::array()}
        };

        for (ListNode<TestCase>* node = p->tests.head;
             node != nullptr;
             node = node->next)
        {
            const TestCase& t = node->value;
            j["tests"].push_back(json{
                {"input", t.input},
                {"expected_output", t.expected_output},
                {"time_limit_ms", t.time_limit_ms}
            });
        }

        return with_cors(crow::response(200, j.dump()));
    });

    // ========== OPTIONS (preflight CORS) ==========
    // Preflight para /problems
    CROW_ROUTE(app, "/problems").methods(crow::HTTPMethod::OPTIONS)
    ([](const crow::request&){
        crow::response res(204);
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        return res;
    });

    // Preflight para /problems/<id>
    CROW_ROUTE(app, "/problems/<string>").methods(crow::HTTPMethod::OPTIONS)
    ([](const crow::request&, const std::string&){
        crow::response res(204);
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        return res;
    });

    app.port(8080).multithreaded().run();
    return 0;
}
