#include "ProblemRepository.h"
#include <mongocxx/client.hpp>
#include <mongocxx/instance.hpp>
#include <mongocxx/uri.hpp>
#include <bsoncxx/json.hpp>
#include <bsoncxx/types.hpp>
#include <bsoncxx/builder/basic/document.hpp>
#include <bsoncxx/builder/basic/array.hpp>
#include <bsoncxx/builder/basic/kvp.hpp>

using bsoncxx::builder::basic::kvp;
using bsoncxx::builder::basic::make_document;

// -------------------------------------------------------
// Implementación interna del repositorio (pimpl)
// -------------------------------------------------------
struct ProblemRepository::Impl {
    // Instancia global de mongocxx (requerida por la librería)
    mongocxx::instance inst{};
    // Cliente para conectarse a MongoDB
    mongocxx::client client;
    // Base de datos donde trabajaremos
    mongocxx::database db;

    // Constructor: inicializa cliente y selección de BD
    Impl(const std::string& uri, const std::string& dbName)
        : client(mongocxx::uri{uri}), db(client[dbName]) {}
};

// Constructor público: sólo delega a la implementación interna
ProblemRepository::ProblemRepository(const std::string& mongoUri, const std::string& dbName)
    : impl(std::make_unique<Impl>(mongoUri, dbName)) {}

// Destructor por defecto
ProblemRepository::~ProblemRepository() = default;

// -------------------------------------------------------
// Convierte una estructura Problem a un documento BSON
// para poder guardarla en MongoDB (no se usa actualmente).
// -------------------------------------------------------
bsoncxx::document::value ProblemRepository::toBson(const Problem& p) {
    bsoncxx::builder::basic::array arr;

    // Recorremos la lista enlazada de casos de prueba
    for (ListNode<TestCase>* node = p.tests.head(); node != nullptr; node = node->next) {
        const auto& t = node->data;
        arr.append(make_document(
            kvp("input", t.input),
            kvp("expected_output", t.expected_output),
            kvp("time_limit_ms", t.time_limit_ms)
        ));
    }

    return make_document(
        kvp("title", p.title),
        kvp("statement", p.statement),
        kvp("category", p.category),
        kvp("solution_code", p.solution_code),
        kvp("tests", arr.extract())
    );
}

// -------------------------------------------------------
// Helper para convertir string_view de BSON a std::string
// -------------------------------------------------------
static inline std::string to_string_sv(bsoncxx::stdx::string_view sv) {
    return std::string{sv};
}

// -------------------------------------------------------
// Convierte un documento BSON (visto desde MongoDB) a
// nuestra estructura Problem (incluyendo la lista de tests).
// -------------------------------------------------------
Problem ProblemRepository::fromBson(const bsoncxx::document::view& v) {
    Problem p;

    // Obtenemos el _id del documento y lo convertimos a string
    if (auto el = v["_id"]) {
        if (el.type() == bsoncxx::type::k_oid) {
            p.id = el.get_oid().value.to_string();
        } else {
            p.id = bsoncxx::to_json(make_document(kvp("_id", el.get_value())).view());
        }
    }

    // Campos básicos del problema
    p.title         = to_string_sv(v["title"].get_string().value);
    p.statement     = to_string_sv(v["statement"].get_string().value);
    p.category      = to_string_sv(v["category"].get_string().value);
    p.solution_code = to_string_sv(v["solution_code"].get_string().value);

    // Leemos el arreglo de tests desde el documento
    auto arr = v["tests"].get_array().value;

    // Recorremos cada elemento del arreglo de tests
    for (auto&& e : arr) {
        auto tv = e.get_document().view();
        TestCase t;

        // Leemos campos obligatorios del test
        t.input           = to_string_sv(tv["input"].get_string().value);
        t.expected_output = to_string_sv(tv["expected_output"].get_string().value);

        // Si hay un campo time_limit_ms, lo usamos
        if (auto it = tv.find("time_limit_ms"); it != tv.end()) {
            if (it->type() == bsoncxx::type::k_int32) {
                t.time_limit_ms = it->get_int32().value;
            } else if (it->type() == bsoncxx::type::k_int64) {
                t.time_limit_ms = static_cast<int>(it->get_int64().value);
            }
        }

        // Agregamos el test a la lista enlazada del problema
        p.tests.push_back(t);
    }

    return p;
}

// -------------------------------------------------------
// Busca un problema por su _id en la colección "problems".
// Devuelve std::nullopt si no se encuentra o si el id es inválido.
// -------------------------------------------------------
std::optional<Problem> ProblemRepository::getById(const std::string& id) {
    auto coll = impl->db["problems"];
    try {
        // Construimos un ObjectId a partir del string
        bsoncxx::oid oid{id};

        // Buscamos un documento con ese _id
        auto doc = coll.find_one(make_document(kvp("_id", oid)));
        if (!doc) return std::nullopt;

        // Convertimos el documento a nuestra estructura Problem
        return fromBson(doc->view());
    } catch (...) {
        // Si hay cualquier error (por ejemplo id inválido), devolvemos nullopt
        return std::nullopt;
    }
}
