// src/Analyzer.cpp
#include "Analyzer.h"
#include <algorithm>
#include <sstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

using json = nlohmann::json;

// helpers
static bool contains_ci(const std::string& haystack, const std::string& needle) {
    auto hs = haystack;
    auto nd = needle;
    std::transform(hs.begin(), hs.end(), hs.begin(), ::tolower);
    std::transform(nd.begin(), nd.end(), nd.begin(), ::tolower);
    return hs.find(nd) != std::string::npos;
}

// Extrae el primer objeto JSON { ... } de un string,
// respetando comillas y caracteres escapados.
static std::string extractFirstJsonObject(const std::string& raw) {
    std::size_t start = raw.find('{');
    if (start == std::string::npos) {
        throw std::runtime_error("No se encontró '{' en la respuesta del LLM");
    }

    int depth = 0;
    bool inString = false;
    bool escape = false;
    std::size_t end = std::string::npos;

    for (std::size_t i = start; i < raw.size(); ++i) {
        char c = raw[i];

        if (escape) {
            escape = false;
            continue;
        }

        if (c == '\\') {
            escape = true;
            continue;
        }

        if (c == '"') {
            inString = !inString;
            continue;
        }

        if (!inString) {
            if (c == '{') {
                ++depth;
            } else if (c == '}') {
                --depth;
                if (depth == 0) {
                    end = i;
                    break;
                }
            }
        }
    }

    if (end == std::string::npos) {
        throw std::runtime_error("No se encontró el cierre '}' del objeto JSON en la respuesta del LLM");
    }

    return raw.substr(start, end - start + 1);
}

Analyzer::Analyzer(LLMClient& llmClient)
    : llm_(llmClient) {}

std::string Analyzer::estimateComplexity(const std::string& code) const {
    // 1) Patrones algorítmicos "claros"
    if (contains_ci(code, "binary_search")) {
        return "O(log n)";
    }
    if (contains_ci(code, "sort(")) {
        return "O(n log n)";
    }
    // Heurística muy sencilla para DFS / BFS
    if (contains_ci(code, "dfs(") || contains_ci(code, "bfs(") ||
        (contains_ci(code, "queue<") && contains_ci(code, "while")) ||
        (contains_ci(code, "stack<") && contains_ci(code, "while"))) {
        // En teoría O(n + m), pero para efectos del curso lo mostramos como O(n)
        return "O(n)";
        }

    // 2) Heurística por cantidad de bucles
    int loopCount = 0;

    std::istringstream iss(code);
    std::string line;
    while (std::getline(iss, line)) {
        if (contains_ci(line, "for(") || contains_ci(line, "for ("))
            ++loopCount;
        if (contains_ci(line, "while(") || contains_ci(line, "while ("))
            ++loopCount;
    }

    if (loopCount == 0) {
        return "O(1)";
    } else if (loopCount == 1) {
        return "O(n)";
    } else if (loopCount == 2) {
        return "O(n^2)";
    } else {
        // 3 o más bucles detectados
        return "O(n^3)";
    }
}

std::string Analyzer::detectAlgorithmType(const std::string& code) const {
    if (contains_ci(code, "sort("))          return "Ordenamiento (sort)";
    if (contains_ci(code, "binary_search"))  return "Búsqueda binaria";
    if (contains_ci(code, "dfs("))           return "Búsqueda en profundidad (DFS)";
    if (contains_ci(code, "bfs("))           return "Búsqueda en anchura (BFS)";
    if (contains_ci(code, "queue<") && contains_ci(code, "while")) return "BFS / recorrido por niveles";
    if (contains_ci(code, "stack<") && contains_ci(code, "while")) return "DFS iterativo / uso de pila";
    if (contains_ci(code, "dp[") || contains_ci(code, "memo"))      return "Programación dinámica";

    return "Brute force / implementación directa";
}

std::string Analyzer::buildLLMPrompt(const AnalyzeRequest& req,
                                     const std::string& complexity,
                                     const std::string& algoType) const {
    std::ostringstream oss;
    oss << "Analiza la siguiente solución de estudiante.\n\n"
        << "Problema: " << req.problem_title << "\n"
        << "Enunciado:\n" << req.problem_statement << "\n\n"
        << "Lenguaje: " << req.language << "\n\n"
        << "Código del estudiante:\n"
        << "---------------------\n"
        << req.source_code << "\n"
        << "---------------------\n\n"
        << "Resultados del motor de evaluación:\n"
        << "- Compiló: " << (req.eval.compiled ? "sí" : "no") << "\n"
        << "- Pasó todos los tests: " << (req.eval.passed_all ? "sí" : "no") << "\n"
        << "- Índice del primer test fallado: " << req.eval.failed_test_index << "\n"
        << "- Último stdout:\n" << req.eval.last_stdout << "\n"
        << "- Último stderr:\n" << req.eval.last_stderr << "\n\n"
        << "Resumen de tests:\n";

    for (const auto& t : req.eval.tests) {
        oss << "  - Test #" << t.index
            << " | ok=" << (t.ok ? "true" : "false")
            << " | reason=" << t.reason
            << " | tiempo_ms=" << t.time_ms
            << " | memoria_kb=" << t.memory_kb
            << "\n"
            << "    input: " << t.input << "\n"
            << "    expected: " << t.expected << "\n"
            << "    got: " << t.got << "\n";
    }

    oss << "\nAnálisis estático previo:\n"
        << "- Complejidad estimada: " << complexity << "\n"
        << "- Tipo de algoritmo detectado: " << algoType << "\n\n"
        << "Tarea del tutor IA:\n"
        << "- Explica brevemente el estado de la solución.\n"
        << "- Si hay errores de compilación, explícalos sin corregir todo el código.\n"
        << "- Si hay errores de ejecución o tests fallidos, da pistas sobre casos límite o lógica.\n"
        << "- No escribas la solución completa ni el código final.\n"
        << "- Da entre 2 y 5 pistas concretas.\n"
        << "- Da sugerencias generales de mejora.\n"
        << "- Señala advertencias si hay malas prácticas.\n";

    return oss.str();
}

AnalyzeResponse Analyzer::analyze(const AnalyzeRequest& req) {
    AnalyzeResponse resp;
    resp.status = "ok";

    // 1) análisis estático
    std::string complexity = estimateComplexity(req.source_code);
    std::string algoType   = detectAlgorithmType(req.source_code);
    resp.estimated_complexity = complexity;
    resp.algorithm_type       = algoType;


    // Explicación de la complejidad, en lenguaje natural
    std::string cx;
    if (complexity == "O(1)") {
        cx = "No se detectaron bucles ni recursión; el programa realiza una cantidad constante de operaciones, por eso la complejidad es O(1).";
    } else if (complexity == "O(n)") {
        cx = "Se detectó un bucle principal (for/while) que recorre los datos una vez, por eso la complejidad se estima como O(n).";
    } else if (complexity == "O(n^2)") {
        cx = "Se detectaron dos bucles principales (posiblemente anidados), lo que sugiere una complejidad cuadrática O(n^2).";
    } else if (complexity == "O(n^3)") {
        cx = "Se detectaron varios bucles (3 o más), lo que sugiere una complejidad cúbica O(n^3).";
    } else if (complexity == "O(n log n)") {
        cx = "Se detectó el uso de algoritmos típicos como sort(), que suelen tener complejidad O(n log n).";
    } else if (complexity == "O(log n)") {
        cx = "Se detectó el uso de operaciones tipo búsqueda binaria, con complejidad O(log n).";
    } else {
        cx = "No se pudo determinar con precisión a partir de patrones simples en el código; la complejidad mostrada es una estimación heurística.";
    }
    resp.complexity_explanation = cx;

    // 2) construir prompt para el LLM
    std::string prompt = buildLLMPrompt(req, complexity, algoType);

    // 3) llamar al LLM
    std::string llmText;
    try {
        llmText = llm_.complete(prompt);
    } catch (const std::exception& e) {
        // si falla el LLM, devolvemos algo básico para no romper el API
        resp.summary = std::string("No se pudo contactar al LLM: ") + e.what();
        resp.warnings.push_back("El feedback de IA no está disponible actualmente.");
        return resp;
    }

    // 4) parsear respuesta del LLM como JSON
    // Esperamos algo así:
    // {
    //   "summary": "...",
    //   "hints": ["...", "..."],
    //   "suggestions": ["..."],
    //   "warnings": ["..."]
    // }
    try {
        // a) Extraer solo el objeto JSON, por si hay texto extra o ```json ... ```
        std::string jsonText = extractFirstJsonObject(llmText);

        // b) Parsear ese JSON
        auto j = json::parse(jsonText);

        resp.summary = j.value("summary", "");
        if (j.contains("hints") && j["hints"].is_array()) {
            for (auto& h : j["hints"]) {
                resp.hints.push_back(h.get<std::string>());
            }
        }
        if (j.contains("suggestions") && j["suggestions"].is_array()) {
            for (auto& s : j["suggestions"]) {
                resp.suggestions.push_back(s.get<std::string>());
            }
        }
        if (j.contains("warnings") && j["warnings"].is_array()) {
            for (auto& w : j["warnings"]) {
                resp.warnings.push_back(w.get<std::string>());
            }
        }

        // si por alguna razón el LLM no puso summary, añadimos uno mínimo
        if (resp.summary.empty()) {
            resp.summary = "Feedback generado por LLM, pero sin resumen explícito.";
        }

    } catch (const std::exception& e) {
        // si la IA respondió texto normal, no JSON, o hubo problema de parseo
        resp.summary = std::string(
            "El LLM respondió en un formato inesperado. Error de parseo: "
        ) + e.what() + "\nRespuesta cruda:\n" + llmText;
        resp.warnings.push_back("No se pudo parsear el JSON de la respuesta del LLM.");
    }

    return resp;
}
