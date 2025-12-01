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

struct ProblemRepository::Impl {
    mongocxx::instance inst{};
    mongocxx::client client;
    mongocxx::database db;

    Impl(const std::string& uri, const std::string& dbName)
        : client(mongocxx::uri{uri}), db(client[dbName]) {}
};

ProblemRepository::ProblemRepository(const std::string& mongoUri, const std::string& dbName)
    : impl(std::make_unique<Impl>(mongoUri, dbName)) {}

// <-- destructor definido aquí, después de que Impl es tipo completo
ProblemRepository::~ProblemRepository() = default;

bsoncxx::document::value ProblemRepository::toBson(const Problem& p) {
    bsoncxx::builder::basic::array arr;

    for (ListNode<TestCase>* node = p.tests.head; node != nullptr; node = node->next) {
        const TestCase& t = node->value;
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

static inline std::string to_string_sv(bsoncxx::stdx::string_view sv) {
    // En drivers recientes, .value es string_view sin .to_string()
    return std::string{sv};
}

Problem ProblemRepository::fromBson(const bsoncxx::document::view& v) {
    Problem p;
    // _id como OID → string
    if (auto el = v["_id"]) {
        if (el.type() == bsoncxx::type::k_oid) {
            p.id = el.get_oid().value.to_string();
        } else {
            // fallback: serializa el documento entero si no es oid (caso raro)
            p.id = bsoncxx::to_json(make_document(kvp("_id", el.get_value())).view());
        }
    }

    p.title         = to_string_sv(v["title"].get_string().value);
    p.statement     = to_string_sv(v["statement"].get_string().value);
    p.category      = to_string_sv(v["category"].get_string().value);
    p.solution_code = to_string_sv(v["solution_code"].get_string().value);

    auto arr = v["tests"].get_array().value;
    for (auto&& e : arr) {
        auto tv = e.get_document().view();
        TestCase t;
        t.input           = to_string_sv(tv["input"].get_string().value);
        t.expected_output = to_string_sv(tv["expected_output"].get_string().value);
        if (auto it = tv.find("time_limit_ms"); it != tv.end()) {
            if (it->type() == bsoncxx::type::k_int32) {
                t.time_limit_ms = it->get_int32().value;
            } else if (it->type() == bsoncxx::type::k_int64) {
                t.time_limit_ms = static_cast<int>(it->get_int64().value);
            }
        }
        p.tests.push_back(t);   // <- sigue igual, pero ahora es LinkedList<TestCase>
    }
    return p;
}

std::string ProblemRepository::insertIfNotExists(const Problem& p) {
    auto coll = impl->db["problems"];
    auto existing = coll.find_one(make_document(
        kvp("title", p.title),
        kvp("category", p.category)
    ));
    if (existing) {
        // retorna _id existente (asumimos OID)
        auto v = existing->view();
        return v["_id"].get_oid().value.to_string();
    }
    auto res = coll.insert_one(toBson(p).view());
    return res->inserted_id().get_oid().value.to_string();
}

std::optional<Problem> ProblemRepository::getById(const std::string& id) {
    auto coll = impl->db["problems"];
    try {
        bsoncxx::oid oid{id};
        auto doc = coll.find_one(make_document(kvp("_id", oid)));
        if (!doc) return std::nullopt;
        return fromBson(doc->view());
    } catch (...) {
        return std::nullopt;
    }
}

LinkedList<Problem> ProblemRepository::listByCategory(const std::string& cat, int limit) {
    auto coll = impl->db["problems"];
    LinkedList<Problem> out;

    mongocxx::options::find opts;
    opts.limit(limit);

    auto cursor = coll.find(make_document(kvp("category", cat)), opts);
    for (auto&& doc : cursor) {
        Problem p = fromBson(doc);
        out.push_back(p);
    }
    return out;
}
