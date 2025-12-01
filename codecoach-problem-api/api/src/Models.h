#pragma once
#include <string>
#include "SimpleList.h"  // <- NUEVO

struct TestCase {
    std::string input;            // lo que va por stdin
    std::string expected_output;  // salida exacta esperada (tras trim)
    int time_limit_ms{2000};
};

struct Problem {
    std::string id;       // _id en Mongo, stringificado
    std::string title;
    std::string statement;
    std::string category;
    std::string solution_code; // solución de referencia (C++)
    LinkedList<TestCase> tests;  // <- ANTES: std::vector<TestCase>
};
