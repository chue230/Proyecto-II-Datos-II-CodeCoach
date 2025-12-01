#pragma once
#include "Models.h"
#include "SimpleList.h"          // <- NUEVO
#include <optional>
#include <memory>
#include <bsoncxx/document/value.hpp>

class ProblemRepository {
public:
    ProblemRepository(const std::string& mongoUri, const std::string& dbName);
    ~ProblemRepository();

    std::string insertIfNotExists(const Problem& p);
    std::optional<Problem> getById(const std::string& id);

    LinkedList<Problem> listByCategory(const std::string& cat, int limit=50);  // <- ANTES: std::vector

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    static bsoncxx::document::value toBson(const Problem& p);
    static Problem fromBson(const bsoncxx::document::view& v);
};
