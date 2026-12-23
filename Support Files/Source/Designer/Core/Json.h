// A small JSON value used for .fpf projects and settings. Parsing goes through
// yyjson (Third Party); writing is done here so the output is stable and readable.
// Objects keep their key order, so unknown keys round-trip untouched.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace fz {

class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Json() = default;
    Json(bool b) : type_(Type::Bool), b_(b) {}
    Json(int n) : type_(Type::Number), n_(n) {}
    Json(long long n) : type_(Type::Number), n_((double)n) {}
    Json(double n) : type_(Type::Number), n_(n) {}
    Json(const char* s) : type_(Type::String), s_(s) {}
    Json(std::string s) : type_(Type::String), s_(std::move(s)) {}
    static Json Array();
    static Json Object();

    Type type() const { return type_; }
    bool IsNull() const { return type_ == Type::Null; }
    bool IsObject() const { return type_ == Type::Object; }
    bool IsArray() const { return type_ == Type::Array; }
    bool IsString() const { return type_ == Type::String; }
    bool IsNumber() const { return type_ == Type::Number; }
    bool IsBool() const { return type_ == Type::Bool; }

    bool AsBool(bool d = false) const { return type_ == Type::Bool ? b_ : (type_ == Type::Number ? n_ != 0 : d); }
    double AsNumber(double d = 0) const { return type_ == Type::Number ? n_ : d; }
    int AsInt(int d = 0) const { return type_ == Type::Number ? (int)n_ : d; }
    const std::string& AsString() const { return s_; }
    std::string Str(const std::string& d = "") const { return type_ == Type::String ? s_ : d; }

    // Arrays
    size_t size() const { return type_ == Type::Array ? arr_.size() : (type_ == Type::Object ? obj_.size() : 0); }
    const Json& operator[](size_t i) const;
    Json& Push(Json v);
    std::vector<Json>& Items() { return arr_; }
    const std::vector<Json>& Items() const { return arr_; }

    // Objects
    bool Has(const std::string& k) const;
    const Json& Get(const std::string& k) const;        // Null when missing
    Json& Set(const std::string& k, Json v);            // keeps position if present
    void Erase(const std::string& k);
    std::vector<std::pair<std::string, Json>>& Members() { return obj_; }
    const std::vector<std::pair<std::string, Json>>& Members() const { return obj_; }

    std::string Dump(bool pretty = true) const;
    static bool Parse(const std::string& text, Json& out, std::string* error = nullptr);

private:
    void DumpTo(std::string& out, bool pretty, int indent) const;
    Type type_ = Type::Null;
    bool b_ = false;
    double n_ = 0;
    std::string s_;
    std::vector<Json> arr_;
    std::vector<std::pair<std::string, Json>> obj_;
};

} // namespace fz
