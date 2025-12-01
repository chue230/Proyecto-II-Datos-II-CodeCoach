#pragma once
#include "Models.h"
#include "LinkedList.h"
#include <string>

// -------------------------------------------------------
// Resultado de la ejecución de UN test dentro del sandbox
// -------------------------------------------------------
struct TestRun {
    // Indica si el test se consideró correcto o no
    bool ok{false};
    // Motivo: "OK", "WA", "CE", "RE", "TLE"
    std::string reason;
    // Salida obtenida (stdout) ya con trim
    std::string got;
    // Salida esperada (también con trim)
    std::string expected;
    // Entrada que se mandó por stdin a este test
    std::string input;
    // Código de salida que devolvió el sandbox
    int exit_code{0};
    // Mensajes de error enviados por stderr
    std::string stderr;

    // Tiempo de ejecución en milisegundos (rellenado desde el sandbox)
    long long time_ms{0};
    // Memoria usada en KB (rellenado desde el sandbox)
    long long memory_kb{0};
};

// -------------------------------------------------------
// Resultado global de evaluar una solución contra varios tests
// -------------------------------------------------------
struct ExecutionResult {
    // Indica si el código llegó a compilar
    bool compiled{false};
    // Indica si el ejecutable llegó a correr (sin RE ni TLE)
    bool ran_ok{false};
    // Indica si todos los tests fueron aprobados
    bool passed_all{false};

    // Último stdout visto (del último test ejecutado)
    std::string last_stdout;
    // Último stderr visto (del último test ejecutado)
    std::string last_stderr;
    // Último código de salida visto (del último test ejecutado)
    int last_exit_code{0};

    // Lista enlazada con los resultados de cada test (en orden)
    LinkedList<TestRun> tests;
    // Índice (0-based) del primer test que falló, o -1 si todos pasaron
    int failed_index{-1};
};

// -------------------------------------------------------
// Clase que se encarga de:
// 1) Guardar el código y entradas en archivos temporales
// 2) Lanzar el contenedor Docker sandbox
// 3) Recoger salidas y armar los ExecutionResult
// -------------------------------------------------------
class Executor {
public:
    // Constructor: recibe imagen de Docker, tiempo máximo global,
    // nombre del volumen compartido y ruta local del directorio compartido.
    Executor(std::string image, int maxTimeMs,
             std::string volumeName = "codecoach-scratch",
             std::string sharedDir = "/scratch");

    // Evalúa una solución C++ contra una lista de casos de prueba.
    ExecutionResult validateAll(const std::string& solutionCode,
                                const LinkedList<TestCase>& tests);

private:
    // Nombre de la imagen de Docker que contiene el sandbox
    std::string image_;
    // Tiempo máximo por defecto en milisegundos
    int maxTimeMs_;
    // Nombre del volumen Docker compartido
    std::string volumeName_;
    // Ruta local donde se ve ese volumen
    std::string sharedDir_;

    // Escribe contenido en un archivo temporal bajo sharedDir_
    std::string writeTempFile(const std::string& content, const std::string& suffix);
    // Elimina espacios en blanco al inicio y fin de una cadena
    std::string trim(const std::string& s);
    // Extrae solo el nombre de archivo de una ruta
    std::string baseName(const std::string& path);

    // Lanza el contenedor Docker sandbox con un código fuente y un archivo de entrada.
    // Devuelve el código de salida y llena stdout/stderr.
    int runDocker(const std::string& srcPath, const std::string& inputPath,
                  std::string& outStdout, std::string& outStderr, int timeoutMs);
};
