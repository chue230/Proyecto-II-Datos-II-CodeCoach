#include <crow.h>
#include <nlohmann/json.hpp>
#include "ProblemRepository.h"
#include "Executor.h"

#include <cstdlib>

using json = nlohmann::json;

// -------------------------------------------------------
// Función auxiliar para leer variables de entorno con un
// valor por defecto si no existen.
// -------------------------------------------------------
static std::string env(const char* k, const std::string& defv) {
    const char* v = std::getenv(k);
    return v ? std::string(v) : defv;
}

// -------------------------------------------------------
// Agrega cabeceras CORS a la respuesta.
// Para desarrollo usamos "*" y luego se puede restringir.
// -------------------------------------------------------
static void add_cors_headers(crow::response& res) {
    res.add_header("Access-Control-Allow-Origin", "*");
    res.add_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    res.add_header("Access-Control-Allow-Headers", "Content-Type");
}

int main() {
    // ---------------------------------------------------
    // Configuración base (generalmente desde docker-compose)
    // ---------------------------------------------------
    const std::string MONGO_URI   = env("MONGO_URI", "mongodb://mongo:27017");
    const std::string DB_NAME     = env("DB_NAME", "codecoach_pm");
    const std::string DOCKER_IMG  = env("DOCKER_IMAGE_SANDBOX", "codecoach-sandbox:latest");
    const int         MAX_TIME_MS = std::stoi(env("MAX_TIME_MS", "2000"));
    const std::string VOL_NAME    = env("SHARED_VOLUME_NAME", "codecoach-scratch");
    const std::string SHARED_DIR  = env("SHARED_DIR_PATH", "/scratch");

    // Repositorio de problemas (MongoDB)
    ProblemRepository repo(MONGO_URI, DB_NAME);
    // Ejecutador que habla con el sandbox Docker
    Executor executor(DOCKER_IMG, MAX_TIME_MS, VOL_NAME, SHARED_DIR);

    // Aplicación Crow (HTTP)
    crow::SimpleApp app;

    // ---------------------------------------------------
    // Endpoint de salud simple: GET /health
    // ---------------------------------------------------
    CROW_ROUTE(app, "/health")
    ([] {
        crow::response res(200, "ok");
        add_cors_headers(res);
        return res;
    });

    // ---------------------------------------------------
    // Endpoint /evaluate
    // Maneja:
    //   - OPTIONS: para preflight CORS
    //   - POST: para evaluar una solución
    // ---------------------------------------------------
    CROW_ROUTE(app, "/evaluate")
        .methods(crow::HTTPMethod::POST, crow::HTTPMethod::OPTIONS)
    ([&repo, &executor](const crow::request& req) {
        // 1) Si es preflight (OPTIONS), respondemos sin cuerpo
        if (req.method == crow::HTTPMethod::OPTIONS) {
            crow::response res;
            res.code = 204; // No Content
            add_cors_headers(res);
            return res;
        }

        // 2) Solo aceptamos POST para la lógica principal
        if (req.method != crow::HTTPMethod::POST) {
            crow::response res;
            res.code = 405; // Method Not Allowed
            add_cors_headers(res);
            return res;
        }

        // 3) Lógica para evaluar el código recibido
        try {
            // Intentamos parsear el body como JSON, sin lanzar excepción
            json body = json::parse(req.body, nullptr, false);
            if (body.is_discarded()) {
                json err = {{"error", "invalid_json"}};
                crow::response res(400, err.dump());
                add_cors_headers(res);
                return res;
            }

            // Extraemos el id del problema y el código fuente del usuario
            std::string problem_id  = body.at("problem_id").get<std::string>();
            std::string source_code = body.at("source_code").get<std::string>();

            // Buscamos el problema en MongoDB
            auto pOpt = repo.getById(problem_id);
            if (!pOpt) {
                crow::response res(404, R"({"error":"problem_not_found"})");
                add_cors_headers(res);
                return res;
            }
            auto problem = *pOpt;

            // Evaluamos la solución contra la lista de tests del problema
            auto resEval = executor.validateAll(source_code, problem.tests);

            // Armamos la respuesta JSON que consumirá el frontend
            json j;
            if (!resEval.compiled) {
                j["status"] = "compile_error";
            } else if (!resEval.ran_ok) {
                j["status"] = "runtime_error_or_timeout";
            } else if (!resEval.passed_all) {
                j["status"] = "failed_tests";
            } else {
                j["status"] = "passed_all";
            }

            j["compiled"]          = resEval.compiled;
            j["ran_ok"]            = resEval.ran_ok;
            j["passed_all"]        = resEval.passed_all;
            j["failed_test_index"] = resEval.failed_index;
            j["last_stdout"]       = resEval.last_stdout;
            j["last_stderr"]       = resEval.last_stderr;
            j["last_exit_code"]    = resEval.last_exit_code;

            // Creamos un arreglo JSON con el detalle de cada test
            j["tests"] = json::array();

            // Recorremos la lista enlazada de resultados de test
            std::size_t index = 0;
            for (ListNode<TestRun>* node = resEval.tests.head(); node != nullptr; node = node->next, ++index) {
                const auto& t = node->data;

                json one = {
                    {"index",     static_cast<int>(index)},
                    {"ok",        t.ok},
                    {"reason",    t.reason},      // "OK","WA","CE","RE","TLE"
                    {"input",     t.input},
                    {"expected",  t.expected},
                    {"got",       t.got},
                    {"exit_code", t.exit_code},
                    {"stderr",    t.stderr},
                    {"time_ms",   t.time_ms},
                    {"memory_kb", t.memory_kb}
                };

                j["tests"].push_back(one);
            }

            // Devolvemos la respuesta con estado 200
            crow::response res(200, j.dump());
            add_cors_headers(res);
            return res;

        } catch (const std::exception& e) {
            // Si ocurre una excepción inesperada, devolvemos 500
            json err = {{"error", e.what()}};
            crow::response res(500, err.dump());
            add_cors_headers(res);
            return res;
        }
    });

    // Arrancamos el servidor HTTP en el puerto 8090 usando varios hilos
    app.port(8090).multithreaded().run();
    return 0;
}
