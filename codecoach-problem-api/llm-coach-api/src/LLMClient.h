#pragma once
#include <string>

class LLMClient {
public:
    // apiKey: clave de Google AI Studio (Gemini)
    // model:  p.ej. "gemini-1.5-flash-latest"
    LLMClient(std::string apiKey, std::string model);

    // Devuelve el texto que responde el modelo (en nuestro caso, JSON como texto)
    std::string complete(const std::string& prompt) const;

private:
    std::string apiKey_;
    std::string model_;
};
