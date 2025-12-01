#pragma once
#include "Models.h"
#include <optional>
#include <memory>
#include <bsoncxx/document/value.hpp>

// -------------------------------------------------------
// Repositorio de problemas: se encarga de hablar con MongoDB
// para obtener problemas por su _id.
// -------------------------------------------------------
class ProblemRepository {
public:
    // Constructor: recibe la URI de MongoDB y el nombre de la BD
    ProblemRepository(const std::string& mongoUri, const std::string& dbName);

    // Destructor por defecto (para el pimpl)
    ~ProblemRepository();

    // Busca un problema por id. Devuelve std::nullopt si no existe
    std::optional<Problem> getById(const std::string& id);

private:
    // Implementación oculta (pimpl) para no exponer detalles de mongocxx
    struct Impl;
    std::unique_ptr<Impl> impl;

    // Convierte un Problem en un documento BSON (no se usa pero lo dejamos)
    static bsoncxx::document::value toBson(const Problem& p);
    // Convierte un documento BSON en un Problem (rellena también la lista de tests)
    static Problem fromBson(const bsoncxx::document::view& v);
};
