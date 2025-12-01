#include "Executor.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <iostream>
#include <filesystem>

using namespace std;
namespace fs = std::filesystem;

// -------------------------------------------------------
// Función auxiliar para extraer métricas de tiempo y memoria
// desde el stderr que genera el sandbox, y limpiar ese stderr
// dejándolo solo con los mensajes "normales".
// -------------------------------------------------------
static void parseMetricsFromStderr(const std::string& rawErr,
                                   long long& outTimeMs,
                                   long long& outMemKb,
                                   std::string& cleanedErr) {
    // Inicialmente no tenemos métricas
    outTimeMs = 0;
    outMemKb  = 0;

    // Leemos stderr línea por línea
    std::istringstream iss(rawErr);
    std::string line;
    std::ostringstream rest;

    while (std::getline(iss, line)) {
        // Línea con tiempo en segundos emitido por el sandbox
        if (line.rfind("CC_TIME_SEC=", 0) == 0) {
            try {
                double sec = std::stod(line.substr(std::string("CC_TIME_SEC=").size()));
                outTimeMs = static_cast<long long>(sec * 1000.0);
            } catch (...) {
                // Si falla el parseo, lo ignoramos
            }
        }
        // Línea con memoria máxima usada (en KB)
        else if (line.rfind("CC_MEM_KB=", 0) == 0) {
            try {
                outMemKb = std::stoll(line.substr(std::string("CC_MEM_KB=").size()));
            } catch (...) {
                // Si falla el parseo, lo ignoramos
            }
        }
        // Cualquier otra línea la consideramos stderr "normal"
        else {
            rest << line << '\n';
        }
    }

    // Devolvemos el stderr limpio
    cleanedErr = rest.str();
}

// -------------------------------------------------------
// Constructor del Executor: solo guarda la configuración
// -------------------------------------------------------
Executor::Executor(std::string image, int maxTimeMs,
                   std::string volumeName, std::string sharedDir)
    : image_(std::move(image)),
      maxTimeMs_(maxTimeMs),
      volumeName_(std::move(volumeName)),
      sharedDir_(std::move(sharedDir)) {}

// -------------------------------------------------------
// Crea un archivo temporal dentro del directorio compartido
// y escribe en él el contenido recibido.
// -------------------------------------------------------
string Executor::writeTempFile(const string& content, const string& suffix) {
    // Nos aseguramos de que el directorio exista
    fs::create_directories(sharedDir_);

    // Armamos una ruta con un nombre pseudo-aleatorio
    fs::path p = fs::path(sharedDir_) / fs::path("codecoach_" + to_string(rand()) + suffix);

    // Escribimos el contenido al archivo
    ofstream f(p);
    f << content;
    f.close();

    // Devolvemos la ruta completa como string
    return p.string();
}

// -------------------------------------------------------
// Lee todo el contenido de un archivo y lo devuelve como string
// -------------------------------------------------------
static string readAll(const string& path) {
    ifstream f(path);
    stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// -------------------------------------------------------
// Elimina espacios en blanco al inicio y al final de una cadena
// -------------------------------------------------------
string Executor::trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    if (a == string::npos) return "";
    return s.substr(a, b - a + 1);
}

// -------------------------------------------------------
// Devuelve solo el nombre de archivo de una ruta completa
// -------------------------------------------------------
string Executor::baseName(const string& path) {
    return fs::path(path).filename().string();
}

// -------------------------------------------------------
// Ejecuta el sandbox dentro de Docker con un código fuente
// y un archivo de entrada, usando un timeout dado.
// Recoge stdout directamente y stderr en un archivo temporal.
// -------------------------------------------------------
int Executor::runDocker(const string& srcPath, const string& inputPath,
                        string& outStdout, string& outStderr, int timeoutMs) {
    // Construimos el comando docker run
    std::stringstream cmd;
    cmd << "docker run --rm "
        << "--network none "
        << "--cpus=0.5 --memory=256m --pids-limit=128 "
        << "--mount source=" << volumeName_ << ",type=volume,target=/work "
        << "--entrypoint /usr/local/bin/run_sandbox.sh "
        << image_ << " "
        << "\"/work/" << baseName(srcPath) << "\" "
        << "\"/work/" << baseName(inputPath) << "\" "
        << "\"" << timeoutMs << "\"";

    // Redirigimos stderr a un archivo temporal en /tmp
    std::string full = "/bin/sh -c '" + cmd.str() + " 2>/tmp/err_capture'";

    // Abrimos un pipe para leer stdout
    FILE* pipe = popen(full.c_str(), "r");
    if (!pipe) {
        outStderr = "popen failed";
        return -1;
    }

    // Leemos todo stdout del proceso
    char buffer[4096];
    std::stringstream ss;
    while (fgets(buffer, sizeof(buffer), pipe)) {
        ss << buffer;
    }

    // Cerramos el pipe y obtenemos el código de retorno
    int rc = pclose(pipe);
    outStdout = ss.str();

    // Leemos el stderr capturado en el archivo temporal
    outStderr = readAll("/tmp/err_capture");

    // Si el proceso terminó normalmente, extraemos el exit code
    if (WIFEXITED(rc)) return WEXITSTATUS(rc);
    return -1;
}

// -------------------------------------------------------
// Evalúa un código fuente C++ contra una lista enlazada de
// casos de prueba, ejecutando cada uno en el sandbox Docker.
// -------------------------------------------------------
ExecutionResult Executor::validateAll(const string& solutionCode,
                                      const LinkedList<TestCase>& tests) {
    // Estructura donde iremos acumulando el resultado
    ExecutionResult R;

    // Guardamos el código fuente en un archivo temporal compartido
    string src = writeTempFile(solutionCode, ".cpp");

    // Índice de test (para failed_index)
    std::size_t i = 0;

    // Recorremos la lista enlazada de casos de prueba
    for (ListNode<TestCase>* node = tests.head(); node != nullptr; node = node->next, ++i) {
        // Caso de prueba actual
        const auto& tc = node->data;

        // Escribimos la entrada en un archivo temporal
        string in = writeTempFile(tc.input, ".in");
        string out, err;

        // Usamos el límite de tiempo específico del test si existe, o el global
        int code = runDocker(
            src,
            in,
            out,
            err,
            tc.time_limit_ms > 0 ? tc.time_limit_ms : maxTimeMs_
        );

        // Extraer métricas de tiempo y memoria, y limpiar stderr
        long long tMs   = 0;
        long long memKb = 0;
        std::string cleanErr;
        parseMetricsFromStderr(err, tMs, memKb, cleanErr);
        err = cleanErr;

        // Guardamos lo último que vimos
        R.last_stdout   = out;
        R.last_stderr   = err;
        R.last_exit_code = code;

        // Creamos el resultado individual del test
        TestRun tr;
        tr.exit_code  = code;
        tr.stderr     = err;
        tr.input      = tc.input;
        tr.time_ms    = tMs;
        tr.memory_kb  = memKb;

        // Si hubo error de compilación
        if (code == 100) {
            tr.reason   = "CE";
            tr.ok       = false;
            tr.got      = trim(out);
            tr.expected = trim(tc.expected_output);
            R.tests.push_back(tr);

            R.compiled     = false;
            R.ran_ok       = false;
            R.passed_all   = false;
            R.failed_index = static_cast<int>(i);
            return R;
        }

        // Si hubo timeout
        if (code == 124) {
            tr.reason   = "TLE";
            tr.ok       = false;
            tr.got      = trim(out);
            tr.expected = trim(tc.expected_output);
            R.tests.push_back(tr);

            R.compiled     = true;
            R.ran_ok       = false;
            R.passed_all   = false;
            R.failed_index = static_cast<int>(i);
            return R;
        }

        // Cualquier otro código distinto de 0 lo tomamos como error en tiempo de ejecución
        if (code != 0) {
            tr.reason   = "RE";
            tr.ok       = false;
            tr.got      = trim(out);
            tr.expected = trim(tc.expected_output);
            R.tests.push_back(tr);

            R.compiled     = true;
            R.ran_ok       = false;
            R.passed_all   = false;
            R.failed_index = static_cast<int>(i);
            return R;
        }

        // Si el código fue 0, el programa se ejecutó correctamente
        R.compiled = true;
        R.ran_ok   = true;

        // Comparamos la salida producida con la esperada
        auto got = trim(out);
        auto exp = trim(tc.expected_output);

        tr.got      = got;
        tr.expected = exp;

        // Si coinciden exactamente, el test pasa
        if (got == exp) {
            tr.reason = "OK";
            tr.ok     = true;
            R.tests.push_back(tr);
        } else {
            // Si no coinciden, es un Wrong Answer
            tr.reason = "WA";
            tr.ok     = false;
            R.tests.push_back(tr);

            R.passed_all   = false;
            R.failed_index = static_cast<int>(i);
            return R;
        }
    }

    // Si llegamos aquí es que todos los tests pasaron
    R.passed_all   = true;
    R.failed_index = -1;
    return R;
}
