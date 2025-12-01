#pragma once
#include <string>
// Incluimos nuestra lista enlazada simple
#include "LinkedList.h"

// -------------------------------------------------------
// Estructura que representa un caso de prueba de un problema
// -------------------------------------------------------
struct TestCase {
    // Texto que se envía por stdin al programa del usuario
    std::string input;
    // Salida esperada exacta (tras aplicar trim)
    std::string expected_output;
    // Límite de tiempo para este test en milisegundos
    int time_limit_ms{2000};
};

// -------------------------------------------------------
// Estructura que representa un problema guardado en la BD
// -------------------------------------------------------
struct Problem {
    // Identificador en MongoDB (convertido a string)
    std::string id;
    // Título del problema
    std::string title;
    // Enunciado del problema
    std::string statement;
    // Categoría (por ejemplo "vectores", "estructuras", etc.)
    std::string category;
    // Solución de referencia (no se usa en este servicio, pero se guarda)
    std::string solution_code;
    // Lista enlazada de casos de prueba asociados al problema
    LinkedList<TestCase> tests;
};
