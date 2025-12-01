// src/Analyzer.h
#pragma once
#include "Models.h"
#include "LLMClient.h"
#include <string>

class Analyzer {
public:
    explicit Analyzer(LLMClient& llmClient);

    AnalyzeResponse analyze(const AnalyzeRequest& req);

    std::string estimateComplexity(const std::string& code) const;
    std::string detectAlgorithmType(const std::string& code) const;

private:
    LLMClient& llm_; // referencia al cliente de LLM

    std::string buildLLMPrompt(const AnalyzeRequest& req,
                               const std::string& complexity,
                               const std::string& algoType) const;
};
