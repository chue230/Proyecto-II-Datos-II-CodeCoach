#include "LLMClient.h"
#include <cpr/cpr.h>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <iostream>

using json = nlohmann::json;

LLMClient::LLMClient(std::string apiKey, std::string model)
    : apiKey_(std::move(apiKey)),
      model_(std::move(model)) {}

std::string LLMClient::complete(const std::string& prompt) const {
    if (apiKey_.empty()) {
        throw std::runtime_error("LLM_API_KEY (Google AI Studio) no está configurada");
    }

    // Endpoint oficial de Google AI Studio / Gemini
    std::string url =
    "https://generativelanguage.googleapis.com/v1/models/" +
    model_ + ":generateContent?key=" + apiKey_;

    // DEBUG: para ver en logs que YA NO usamos DeepSeek
    std::cerr << "[LLMClient] URL usada: " << url << std::endl;

    std::string fullPrompt =
        "Eres un tutor de programación en C++ para estudiantes. "
        "Recibirás la descripción de un problema, el código del estudiante, "
        "y los resultados de ejecución (tests, errores, tiempo, memoria). "
        "Debes dar feedback sin revelar la solución completa ni escribir el código final. "
        "Solo da pistas, explica errores y sugiere mejoras.\n\n"
        "RESPONDE SIEMPRE con un JSON VÁLIDO, sin texto adicional, con la forma EXACTA:\n"
        "{\n"
        "  \"summary\": string,\n"
        "  \"hints\": [string],\n"
        "  \"suggestions\": [string],\n"
        "  \"warnings\": [string]\n"
        "}\n\n"
        "Contenido a analizar:\n" + prompt;

    json body;
    body["contents"] = json::array({
        {
            {"role", "user"},
            {"parts", json::array({
                { {"text", fullPrompt} }
            })}
        }
    });

    auto resp = cpr::Post(
        cpr::Url{url},
        cpr::Header{
            {"Content-Type", "application/json"}
        },
        cpr::Body{body.dump()}
    );

    if (resp.error) {
        throw std::runtime_error("LLM HTTP error: " + resp.error.message);
    }
    if (resp.status_code < 200 || resp.status_code >= 300) {
        throw std::runtime_error(
            "LLM HTTP status: " + std::to_string(resp.status_code) +
            " body: " + resp.text
        );
    }

    json jr = json::parse(resp.text);

    if (jr.contains("candidates") && !jr["candidates"].empty()) {
        auto& cand = jr["candidates"][0];
        if (cand.contains("content")
            && cand["content"].contains("parts")
            && !cand["content"]["parts"].empty()
            && cand["content"]["parts"][0].contains("text")) {

            return cand["content"]["parts"][0]["text"].get<std::string>();
        }
    }

    // Si la estructura no es la esperada, devolvemos todo el body
    return resp.text;
}
